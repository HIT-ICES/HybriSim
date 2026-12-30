#include "runtime/deferred_http_server.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <list>
#include <limits>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <hv/EventLoop.h>
#include <hv/HttpContext.h>
#include <hv/HttpServer.h>

#include "network/http_header_codec.hpp"

namespace hybrisim::runtime {

namespace {

using SteadyClock = std::chrono::steady_clock;

constexpr std::uint64_t kTimeoutWheelTickMs = 10;
constexpr std::size_t kTimeoutWheelBucketCount = 4096;

struct EventLoopMetrics {
  std::size_t active_responses = 0;
  std::size_t max_active_responses = 0;
  std::size_t pending_timeouts = 0;
  std::size_t max_pending_timeouts = 0;
  std::uint64_t timeouts_scheduled = 0;
  std::uint64_t timeouts_cancelled = 0;
  std::uint64_t timeouts_fired = 0;
  std::uint64_t response_dispatch_count = 0;
  std::uint64_t response_dispatch_wait_us_total = 0;
  std::uint64_t response_dispatch_wait_us_max = 0;
};

// The event-loop thread is the sole writer of EventLoopMetrics. Diagnostics
// readers observe this low-frequency atomic snapshot instead of sharing a hot
// cache line with every request and response transition.
struct alignas(64) PublishedMetrics {
  void publish(const EventLoopMetrics& source) noexcept {
    version.fetch_add(1, std::memory_order_acq_rel);
    active_responses.store(source.active_responses, std::memory_order_relaxed);
    max_active_responses.store(source.max_active_responses,
                               std::memory_order_relaxed);
    pending_timeouts.store(source.pending_timeouts,
                           std::memory_order_relaxed);
    max_pending_timeouts.store(source.max_pending_timeouts,
                               std::memory_order_relaxed);
    timeouts_scheduled.store(source.timeouts_scheduled,
                             std::memory_order_relaxed);
    timeouts_cancelled.store(source.timeouts_cancelled,
                             std::memory_order_relaxed);
    timeouts_fired.store(source.timeouts_fired, std::memory_order_relaxed);
    response_dispatch_count.store(source.response_dispatch_count,
                                  std::memory_order_relaxed);
    response_dispatch_wait_us_total.store(
        source.response_dispatch_wait_us_total, std::memory_order_relaxed);
    response_dispatch_wait_us_max.store(
        source.response_dispatch_wait_us_max, std::memory_order_relaxed);
    version.fetch_add(1, std::memory_order_release);
  }

  DeferredHttpServerDiagnostics snapshot() const noexcept {
    DeferredHttpServerDiagnostics result;
    for (;;) {
      const auto before = version.load(std::memory_order_acquire);
      if ((before & 1U) != 0) continue;
      result.active_responses =
          active_responses.load(std::memory_order_relaxed);
      result.max_active_responses =
          max_active_responses.load(std::memory_order_relaxed);
      result.pending_timeouts =
          pending_timeouts.load(std::memory_order_relaxed);
      result.max_pending_timeouts =
          max_pending_timeouts.load(std::memory_order_relaxed);
      result.timeouts_scheduled =
          timeouts_scheduled.load(std::memory_order_relaxed);
      result.timeouts_cancelled =
          timeouts_cancelled.load(std::memory_order_relaxed);
      result.timeouts_fired =
          timeouts_fired.load(std::memory_order_relaxed);
      result.response_dispatch_count =
          response_dispatch_count.load(std::memory_order_relaxed);
      result.response_dispatch_wait_us_total =
          response_dispatch_wait_us_total.load(std::memory_order_relaxed);
      result.response_dispatch_wait_us_max =
          response_dispatch_wait_us_max.load(std::memory_order_relaxed);
      if (version.load(std::memory_order_acquire) == before) break;
    }
    return result;
  }

  std::atomic<std::uint64_t> version{0};
  std::atomic<std::size_t> active_responses{0};
  std::atomic<std::size_t> max_active_responses{0};
  std::atomic<std::size_t> pending_timeouts{0};
  std::atomic<std::size_t> max_pending_timeouts{0};
  std::atomic<std::uint64_t> timeouts_scheduled{0};
  std::atomic<std::uint64_t> timeouts_cancelled{0};
  std::atomic<std::uint64_t> timeouts_fired{0};
  std::atomic<std::uint64_t> response_dispatch_count{0};
  std::atomic<std::uint64_t> response_dispatch_wait_us_total{0};
  std::atomic<std::uint64_t> response_dispatch_wait_us_max{0};
};

std::string lower_header_name(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char ch) {
                   return static_cast<char>(std::tolower(ch));
                 });
  return value;
}

std::string build_header_json(const HttpRequestPtr& request) {
  hybrisim::network::HttpHeaderFields fields;
  fields.reserve(request->headers.size() + 1);
  bool has_cookie_header = false;
  for (const auto& [name, value] : request->headers) {
    fields.emplace_back(name, value);
    has_cookie_header = has_cookie_header || lower_header_name(name) == "cookie";
  }

  // libhv parses Cookie separately from the ordinary header map. Reconstruct
  // the field here so session cookies enter the same safe-header transport as
  // Authorization and other end-to-end request headers.
  if (!has_cookie_header && !request->cookies.empty()) {
    std::string cookie_header;
    for (const auto& cookie : request->cookies) {
      if (cookie.name.empty() && cookie.kv.empty()) continue;
      if (!cookie_header.empty()) cookie_header += "; ";
      cookie_header += cookie.dump();
    }
    if (!cookie_header.empty()) {
      fields.emplace_back("Cookie", std::move(cookie_header));
    }
  }
  return hybrisim::network::encode_safe_http_headers(
      hybrisim::network::HttpHeaderDirection::Request, fields);
}

void restore_response_headers(HttpResponse* response,
                              const std::string& encoded_headers) {
  if (!response) return;
  const auto fields = hybrisim::network::decode_safe_http_headers(
      hybrisim::network::HttpHeaderDirection::Response, encoded_headers);
  std::unordered_set<std::string> restored_names;
  for (const auto& [name, value] : fields) {
    const std::string lower = lower_header_name(name);
    if (lower == "set-cookie") {
      HttpCookie cookie;
      if (cookie.parse(value)) response->AddCookie(cookie);
      continue;
    }
    if (restored_names.insert(lower).second) {
      response->SetHeader(name.c_str(), value);
    } else {
      response->SetHeader(
          name.c_str(), response->GetHeader(name.c_str()) + ", " + value);
    }
  }
}

}  // namespace

class DeferredHttpServerCore final
    : public std::enable_shared_from_this<DeferredHttpServerCore> {
 public:
  using TimeoutCallback = std::function<void()>;

  std::uint64_t register_response(const hv::EventLoopPtr& loop) {
    loop->assertInLoopThread();
    if (!accepting_.load(std::memory_order_acquire)) return 0;
    ensure_scheduler(loop);

    std::uint64_t response_id = next_response_id_++;
    while (response_id == 0 || records_.contains(response_id)) {
      response_id = next_response_id_++;
    }
    records_.emplace(response_id, ResponseRecord{});
    ++metrics_.active_responses;
    metrics_.max_active_responses =
        std::max(metrics_.max_active_responses, metrics_.active_responses);
    return response_id;
  }

  void schedule_timeout(std::uint64_t response_id,
                        std::chrono::milliseconds timeout,
                        TimeoutCallback callback) {
    assert_in_loop();
    if (!accepting_.load(std::memory_order_relaxed) || !callback) return;
    const auto found = records_.find(response_id);
    if (found == records_.end() || found->second.timeout_pending) return;

    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            SteadyClock::now().time_since_epoch())
                            .count();
    const auto safe_now_ms = static_cast<std::uint64_t>(
        std::max<std::int64_t>(0, now_ms));
    const auto deadline_ms =
        safe_now_ms + static_cast<std::uint64_t>(timeout.count());
    const auto deadline_tick =
        (deadline_ms + kTimeoutWheelTickMs - 1) / kTimeoutWheelTickMs;
    const std::size_t bucket_index = static_cast<std::size_t>(
        deadline_tick % kTimeoutWheelBucketCount);

    auto& bucket = timeout_wheel_[bucket_index];
    auto timer = bucket.insert(
        bucket.end(), TimeoutEntry{response_id, deadline_tick});
    auto& record = found->second;
    record.timeout_pending = true;
    record.timeout_bucket = bucket_index;
    record.timeout_entry = timer;
    record.timeout_callback = std::move(callback);

    ++metrics_.pending_timeouts;
    metrics_.max_pending_timeouts =
        std::max(metrics_.max_pending_timeouts, metrics_.pending_timeouts);
    ++metrics_.timeouts_scheduled;
  }

  void retire_response(std::uint64_t response_id) {
    assert_in_loop();
    const auto found = records_.find(response_id);
    if (found == records_.end()) return;
    cancel_timeout(found->second);
    records_.erase(found);
    if (metrics_.active_responses > 0) --metrics_.active_responses;
  }

  void note_dispatch_wait(SteadyClock::time_point queued_at) {
    assert_in_loop();
    const auto wait_us = static_cast<std::uint64_t>(
        std::max<std::int64_t>(
            0, std::chrono::duration_cast<std::chrono::microseconds>(
                   SteadyClock::now() - queued_at)
                   .count()));
    ++metrics_.response_dispatch_count;
    metrics_.response_dispatch_wait_us_total += wait_us;
    metrics_.response_dispatch_wait_us_max =
        std::max(metrics_.response_dispatch_wait_us_max, wait_us);
  }

  void abandon_response(std::uint64_t response_id,
                        const hv::EventLoopPtr& loop) {
    if (response_id == 0 || !loop || !loop->isRunning()) return;
    const auto self = shared_from_this();
    loop->runInLoop([self, response_id] {
      self->retire_response(response_id);
    });
  }

  bool accepting() const noexcept {
    return accepting_.load(std::memory_order_acquire);
  }

  void begin_shutdown() noexcept {
    accepting_.store(false, std::memory_order_release);
  }

  void shutdown_after_loop() {
    // HttpServer::stop has joined the event loop before this method runs, so
    // the former event-loop-owned state can be finalized without a barrier or
    // a cross-thread timer operation.
    scheduler_timer_id_ = INVALID_TIMER_ID;
    metrics_.timeouts_cancelled += metrics_.pending_timeouts;
    metrics_.pending_timeouts = 0;
    metrics_.active_responses = 0;
    records_.clear();
    for (auto& bucket : timeout_wheel_) bucket.clear();
    published_.publish(metrics_);
  }

  DeferredHttpServerDiagnostics diagnostics() const noexcept {
    return published_.snapshot();
  }

 private:
  struct TimeoutEntry {
    std::uint64_t response_id = 0;
    std::uint64_t deadline_tick = 0;
  };
  using TimeoutBucket = std::list<TimeoutEntry>;

  struct ResponseRecord {
    bool timeout_pending = false;
    std::size_t timeout_bucket = 0;
    TimeoutBucket::iterator timeout_entry{};
    TimeoutCallback timeout_callback;
  };

  void assert_in_loop() const {
    if (loop_) loop_->assertInLoopThread();
  }

  void ensure_scheduler(const hv::EventLoopPtr& loop) {
    if (!loop_) {
      loop_ = loop;
      const auto now_ms =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              SteadyClock::now().time_since_epoch())
              .count();
      const auto safe_now_ms = static_cast<std::uint64_t>(
          std::max<std::int64_t>(0, now_ms));
      next_tick_ = safe_now_ms / kTimeoutWheelTickMs + 1;
    }
    if (scheduler_timer_id_ != INVALID_TIMER_ID) return;

    const std::weak_ptr<DeferredHttpServerCore> weak_self =
        shared_from_this();
    scheduler_timer_id_ = loop_->setInterval(
        static_cast<int>(kTimeoutWheelTickMs),
        [weak_self](hv::TimerID) {
          if (const auto self = weak_self.lock()) self->on_scheduler_tick();
        });
  }

  void on_scheduler_tick() {
    assert_in_loop();
    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            SteadyClock::now().time_since_epoch())
                            .count();
    const auto safe_now_ms = static_cast<std::uint64_t>(
        std::max<std::int64_t>(0, now_ms));
    const std::uint64_t now_tick = safe_now_ms / kTimeoutWheelTickMs;
    while (next_tick_ <= now_tick) {
      process_bucket(next_tick_, now_tick);
      ++next_tick_;
    }
    published_.publish(metrics_);
  }

  void process_bucket(std::uint64_t tick, std::uint64_t now_tick) {
    auto& bucket = timeout_wheel_[static_cast<std::size_t>(
        tick % kTimeoutWheelBucketCount)];
    auto entry = bucket.begin();
    while (entry != bucket.end()) {
      if (entry->deadline_tick > now_tick) {
        ++entry;
        continue;
      }

      const std::uint64_t response_id = entry->response_id;
      const auto found = records_.find(response_id);
      if (found == records_.end() || !found->second.timeout_pending ||
          found->second.timeout_entry != entry) {
        entry = bucket.erase(entry);
        continue;
      }

      auto callback = std::move(found->second.timeout_callback);
      found->second.timeout_pending = false;
      if (metrics_.pending_timeouts > 0) --metrics_.pending_timeouts;
      ++metrics_.timeouts_fired;
      entry = bucket.erase(entry);
      if (callback) callback();
    }
  }

  void cancel_timeout(ResponseRecord& record) {
    if (!record.timeout_pending) return;
    timeout_wheel_[record.timeout_bucket].erase(record.timeout_entry);
    record.timeout_pending = false;
    record.timeout_callback = {};
    if (metrics_.pending_timeouts > 0) --metrics_.pending_timeouts;
    ++metrics_.timeouts_cancelled;
  }

  hv::EventLoopPtr loop_;
  hv::TimerID scheduler_timer_id_ = INVALID_TIMER_ID;
  std::atomic<bool> accepting_{true};
  std::uint64_t next_response_id_ = 1;
  std::uint64_t next_tick_ = 0;
  std::unordered_map<std::uint64_t, ResponseRecord> records_;
  std::array<TimeoutBucket, kTimeoutWheelBucketCount> timeout_wheel_;
  EventLoopMetrics metrics_;
  PublishedMetrics published_;
};

struct DeferredHttpResponse::State {
  State(HttpContextPtr value, hv::EventLoopPtr owner_loop,
        std::shared_ptr<DeferredHttpServerCore> owner_core)
      : context(std::move(value)),
        loop(std::move(owner_loop)),
        core(std::move(owner_core)),
        response_id(core->register_response(loop)) {}

  ~State() {
    if (!retired.exchange(true, std::memory_order_acq_rel) && core) {
      core->abandon_response(response_id, loop);
    }
  }

  HttpContextPtr context;
  const hv::EventLoopPtr loop;
  const std::shared_ptr<DeferredHttpServerCore> core;
  const std::uint64_t response_id;
  std::atomic<bool> completed{false};
  std::atomic<bool> connected{true};
  std::atomic<bool> retired{false};
};

struct DeferredHttpServer::Impl {
  hv::HttpService service;
  hv::HttpServer server{&service};
  Handler handler;
  std::shared_ptr<DeferredHttpServerCore> core =
      std::make_shared<DeferredHttpServerCore>();
  std::atomic<bool> running{false};
  std::mutex lifecycle_mutex;
};

void DeferredHttpResponse::retire_in_loop(
    const std::shared_ptr<State>& state) {
  state->loop->assertInLoopThread();
  if (!state->retired.exchange(true, std::memory_order_acq_rel)) {
    state->core->retire_response(state->response_id);
  }
}

void DeferredHttpResponse::note_dispatch_wait(
    const std::shared_ptr<State>& state, SteadyClock::time_point queued_at) {
  state->core->note_dispatch_wait(queued_at);
}

DeferredHttpResponse::DeferredHttpResponse(std::shared_ptr<State> state)
    : state_(std::move(state)) {}

bool DeferredHttpResponse::send(int status_code, std::string body, std::string content_type,
                                std::string header_json) const {
  const auto state = state_;
  if (!state || !state->connected.load(std::memory_order_acquire) ||
      !state->core->accepting() || !state->loop ||
      !state->loop->isRunning()) {
    return false;
  }

  bool expected = false;
  if (!state->completed.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
    return false;
  }
  const auto queued_at = SteadyClock::now();
  state->loop->runInLoop([state, status_code, body = std::move(body),
                          content_type = std::move(content_type),
                          header_json = std::move(header_json), queued_at]() mutable {
    state->loop->assertInLoopThread();
    retire_in_loop(state);
    note_dispatch_wait(state, queued_at);
    state->connected.store(false, std::memory_order_release);
    const auto context = std::move(state->context);
    if (!context || !context->writer || !context->writer->isConnected()) {
      return;
    }

    context->response->status_code = static_cast<http_status>(std::clamp(status_code, 100, 599));
    context->response->body = std::move(body);
    context->response->SetHeader("Content-Type", content_type);
    if (!header_json.empty()) {
      restore_response_headers(context->response.get(), header_json);
    }
    context->writer->End();
  });
  return true;
}

bool DeferredHttpResponse::close() const {
  const auto state = state_;
  if (!state || !state->connected.load(std::memory_order_acquire) ||
      !state->core->accepting() || !state->loop ||
      !state->loop->isRunning()) {
    return false;
  }

  bool expected = false;
  if (!state->completed.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
    return false;
  }
  const auto queued_at = SteadyClock::now();
  state->loop->runInLoop([state, queued_at] {
    state->loop->assertInLoopThread();
    retire_in_loop(state);
    note_dispatch_wait(state, queued_at);
    state->connected.store(false, std::memory_order_release);
    const auto context = std::move(state->context);
    if (context && context->writer) context->writer->close(true);
  });
  return true;
}

bool DeferredHttpResponse::connected() const {
  return state_ && !state_->completed.load(std::memory_order_acquire) &&
         state_->connected.load(std::memory_order_acquire) &&
         state_->core->accepting() && state_->loop &&
         state_->loop->isRunning();
}

bool DeferredHttpResponse::completed() const {
  return !state_ || state_->completed.load(std::memory_order_acquire);
}

void DeferredHttpResponse::on_timeout(
    std::chrono::milliseconds timeout,
    std::function<void(const DeferredHttpResponse&)> callback) const {
  if (!state_ || completed() || !callback) return;

  const auto bounded = std::clamp<long long>(timeout.count(), 1, std::numeric_limits<int>::max());
  const auto loop = state_->loop;
  if (!loop || !loop->isRunning()) return;

  const auto state = state_;
  auto schedule = [state, bounded, callback = std::move(callback)]() mutable {
    if (state->completed.load(std::memory_order_acquire) ||
        !state->core->accepting()) {
      return;
    }
    const std::weak_ptr<State> weak_state = state;
    state->core->schedule_timeout(
        state->response_id, std::chrono::milliseconds(bounded),
        [weak_state, callback = std::move(callback)]() mutable {
          const auto timed_out = weak_state.lock();
          if (!timed_out ||
              timed_out->completed.load(std::memory_order_acquire)) {
            return;
          }
          callback(DeferredHttpResponse(timed_out));
        });
  };
  loop->runInLoop(std::move(schedule));
}

DeferredHttpServer::DeferredHttpServer() : impl_(std::make_unique<Impl>()) {}

DeferredHttpServer::~DeferredHttpServer() { stop(); }

bool DeferredHttpServer::start(std::int32_t port, Handler handler) {
  std::lock_guard<std::mutex> lock(impl_->lifecycle_mutex);
  if (impl_->running.load(std::memory_order_acquire) || !handler || port <= 0) {
    return false;
  }

  impl_->handler = std::move(handler);
  impl_->core = std::make_shared<DeferredHttpServerCore>();
  const auto core = impl_->core;
  impl_->service.enable_access_log = 0;
  impl_->service.keepalive_timeout = 30000;
  impl_->service.processor = http_ctx_handler([this, core](const HttpContextPtr& context) {
    const auto handler = impl_->handler;
    if (!handler || !core->accepting()) {
      context->setStatus(HTTP_STATUS_SERVICE_UNAVAILABLE);
      context->send("{\"error\":\"listener unavailable\"}");
      return HTTP_STATUS_UNFINISHED;
    }

    DeferredHttpRequest request;
    request.method = context->request->Method();
    request.path = context->request->Path();
    request.body = context->request->body;
    request.header_json = build_header_json(context->request);

    const auto loop = impl_->server.loop();
    if (!loop) {
      context->setStatus(HTTP_STATUS_INTERNAL_SERVER_ERROR);
      context->send("{\"error\":\"listener event loop unavailable\"}");
      return HTTP_STATUS_UNFINISHED;
    }

    auto state = std::make_shared<DeferredHttpResponse::State>(
        context, loop, core);
    if (context->writer) {
      std::weak_ptr<DeferredHttpResponse::State> weak_state = state;
      context->writer->onclose = [weak_state] {
        if (const auto state = weak_state.lock()) {
          state->connected.store(false, std::memory_order_release);
          if (!state->completed.exchange(true, std::memory_order_acq_rel)) {
            DeferredHttpResponse::retire_in_loop(state);
          }
        }
      };
    }
    DeferredHttpResponse response(std::move(state));
    try {
      handler(request, response);
    } catch (...) {
      response.send(500, "{\"error\":\"listener handler failure\"}");
    }
    return HTTP_STATUS_UNFINISHED;
  });

  impl_->server.setHost("0.0.0.0");
  impl_->server.setPort(port);
  impl_->server.setThreadNum(1);
  impl_->server.setMaxWorkerConnectionNum(65536);
  const int result = impl_->server.start();
  if (result != 0) {
    impl_->handler = {};
    return false;
  }
  impl_->running.store(true, std::memory_order_release);
  return true;
}

void DeferredHttpServer::stop() {
  std::lock_guard<std::mutex> lock(impl_->lifecycle_mutex);
  if (!impl_->running.exchange(false, std::memory_order_acq_rel)) return;
  const auto core = impl_->core;
  core->begin_shutdown();
  impl_->server.stop();
  core->shutdown_after_loop();
  impl_->handler = {};
}

bool DeferredHttpServer::running() const {
  return impl_->running.load(std::memory_order_acquire);
}

std::size_t DeferredHttpServer::connection_count() const {
  if (!running()) return 0;
  return impl_->server.connectionNum();
}

DeferredHttpServerDiagnostics DeferredHttpServer::diagnostics() const {
  const auto core = impl_->core;
  DeferredHttpServerDiagnostics result =
      core ? core->diagnostics() : DeferredHttpServerDiagnostics{};
  result.connection_count = connection_count();
  return result;
}

}  // namespace hybrisim::runtime
