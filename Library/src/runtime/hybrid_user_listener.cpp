#include "runtime/hybrid_user_listener.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "runtime/user_runtime.hpp"
#include "runtime/packet_data_store.hpp"
#include "runtime/packet_payload.hpp"
#include "runtime/request_trace.hpp"
#include "runtime/sim_runtime_config.hpp"
#include "policy/sidecar_dispatch_policy.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"
#include "utils/uuid.hpp"

namespace hybrisim::runtime {

namespace {

using hybrisim::util::LoggerFactory;
LoggerFactory logger("HybridUserListener");

class UserHandlerGuard {
 public:
  explicit UserHandlerGuard(HybridUserListener& owner) : owner_(owner) {
    owner_.note_handler_enter();
  }
  ~UserHandlerGuard() {
    owner_.note_handler_exit();
  }

 private:
  HybridUserListener& owner_;
};

}  // namespace

HybridUserListener::HybridUserListener(std::int32_t port, std::string user_name,
                                       std::int32_t user_count,
                                       UserRuntime& runtime, double request_timeout_s)
    : port_(port),
      user_name_(std::move(user_name)),
      user_count_(user_count),
      runtime_(runtime),
      request_timeout_s_(request_timeout_s) {
  HYBRISIM_SAFE_CHECK_CONFIG(user_count_ > 0, "HybridUserListener: user_count must be positive");

  HYBRISIM_DEBUG_LOG(logger, "HybridUserListener构造: user={} port={} user_count={} request_timeout_s={}",
                    user_name_, port_, user_count_, request_timeout_s_);
}

HybridUserListener::~HybridUserListener() { stop(); }

void HybridUserListener::start() {
  stopping_.store(false, std::memory_order_release);
  server_ = std::make_unique<DeferredHttpServer>();
  HYBRISIM_DEBUG_LOG(logger,
                    "HybridUserListener异步连接参数: user={} port={} io_threads=1 keep_alive_timeout_s=30 deferred_response=enabled",
                    user_name_, port_);

  const bool started = server_->start(
      port_, [this](const DeferredHttpRequest& request,
                    const DeferredHttpResponse& response) {
    UserHandlerGuard guard(*this);
    if (stopping_.load(std::memory_order_acquire)) {
      response.send(503, "{\"error\": \"listener shutting down\"}");
      return;
    }

    if (request.path == "/health") {
      response.send(200, "OK", "text/plain");
      return;
    }

    std::int32_t user_index = 0;
    std::string target_service;
    std::string url_path_remainder;
    if (!parse_request_path(request.path, user_index, target_service,
                            url_path_remainder)) {
      const auto invalid_count =
          invalid_path_count_.fetch_add(1, std::memory_order_relaxed) + 1;
      if (hybrisim::util::should_log_sample(invalid_count)) {
        HYBRISIM_WARN_LOG(
            logger, "Listener请求路径解析失败: count={} user={} path={}",
            invalid_count, user_name_, request.path);
      }
      response.send(
          404,
          "{\"error\": \"invalid path, expected /{user_index}/{target_service}/\"}");
      return;
    }

    const auto accepted = accepted_count_.fetch_add(1, std::memory_order_relaxed) + 1;
    if (accepted % 100 == 0) {
      log_diagnostics("accepted_100", target_service);
    }

    HYBRISIM_DEBUG_LOG(logger,
        "UserListener收到HTTP请求: user={} method={} path={} user_index={} target={} remainder={} body_size={}",
        user_name_, request.method, request.path, user_index, target_service,
        url_path_remainder, request.body.size());

    handle_user_request(user_index, target_service, request.method,
                        url_path_remainder, request.body,
                        request.header_json, response);
  });

  if (!started) {
    server_.reset();
    panic("HybridUserListener: failed to bind port");
  }

  HYBRISIM_INFO_LOG(logger, "HybridUserListener启动: user={} port={}", user_name_, port_);
}

void HybridUserListener::stop() {
  if (stopping_.exchange(true)) {
    return;
  }

  HYBRISIM_INFO_LOG(logger,
                    "HybridUserListener停止开始: user={} pending={} active_handlers={}",
                    user_name_, pending_count(),
                    active_handlers_.load(std::memory_order_relaxed));
  log_diagnostics("stop_start");

  std::vector<PendingUserListenerContext> pending_contexts;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_contexts.reserve(pending_.size());
    for (auto& [request_id, context] : pending_) {
      (void)request_id;
      pending_contexts.push_back(std::move(context));
    }
    pending_.clear();
  }

  for (const auto& context : pending_contexts) {
    (void)runtime_.cancel_ready_request(context.request_id);
    hybrisim::policy::discard_request_target_service(context.request_id);
    context.response.send(503, "{\"error\": \"listener shutting down\"}");
  }

  if (server_) {
    server_->stop();
    server_.reset();
  }

  HYBRISIM_INFO_LOG(logger,
                    "HybridUserListener停止完成: user={} pending={} active_handlers={}",
                    user_name_, pending_count(),
                    active_handlers_.load(std::memory_order_relaxed));
}

bool HybridUserListener::parse_request_path(const std::string& url_path,
                                             std::int32_t& user_index,
                                             std::string& target_service,
                                             std::string& url_path_remainder) {
  // URL 格式: /{user_index}/{target_service}{arbitrary_path}
  // 例如: /2/svc-a/orders/123 → user_index=2, target_service="svc-a", url_path_remainder="/orders/123"

  // 跳过前导斜杠
  std::size_t pos = 0;
  while (pos < url_path.size() && url_path[pos] == '/') ++pos;

  // 解析 user_index
  std::size_t start = pos;
  while (pos < url_path.size() && url_path[pos] != '/') ++pos;
  if (pos == start) return false;  // 缺少 user_index

  const std::string index_str = url_path.substr(start, pos - start);
  try {
    const long idx = std::stol(index_str);
    if (idx < 1 || idx > user_count_) return false;
    user_index = static_cast<std::int32_t>(idx);
  } catch (...) {
    return false;
  }

  // 跳过斜杠
  while (pos < url_path.size() && url_path[pos] == '/') ++pos;

  // 解析 target_service
  start = pos;
  while (pos < url_path.size() && url_path[pos] != '/') ++pos;
  if (pos == start) return false;  // 缺少 target_service

  target_service = url_path.substr(start, pos - start);

  // 剩余部分即为 url_path_remainder（含前导 '/' 或为空）
  if (pos < url_path.size()) {
    url_path_remainder = url_path.substr(pos);
    // 若仅为 "/"，规范化为空
    if (url_path_remainder == "/") {
      url_path_remainder.clear();
    }
  } else {
    url_path_remainder.clear();
  }

  return true;
}

void HybridUserListener::handle_user_request(
    std::int32_t user_index, const std::string& target_service,
    const std::string& method, const std::string& url_path,
    const std::string& request_body, const std::string& request_header_json,
    const DeferredHttpResponse& response) {
  const double request_id = hybrisim::next_request_uuid();

  PacketPayload req_payload;
  req_payload.body = request_body;
  req_payload.header = request_header_json;
  req_payload.method = method;
  req_payload.path = url_path;
  const double payload_id = hybrisim::runtime::register_packet_payload(req_payload);

  const std::int32_t source_port = runtime_.get_sub_user_port(user_index);
  const double user_ip = runtime_.ip();
  const auto packet = hybrisim::NetPackageRecord::init(
      user_ip, 0.0, source_port, 0, 0,
      static_cast<double>(req_payload.wire_size_bytes(
          static_cast<std::size_t>(hybrisim::runtime::sim_runtime_config()
                                       .packet_fixed_overhead_bytes))),
      0.0, request_id, payload_id);

  hybrisim::policy::store_request_target_service(request_id, target_service);
  trace_request("listener_received", user_name_, request_id, &req_payload);
  HYBRISIM_DEBUG_LOG(logger,
      "UserListener仿真包入队前: user={} user_index={} req_id={} payload_id={} target={} source_port={} method={} path={} body_size={}",
      user_name_, user_index, request_id, payload_id, target_service, source_port,
      method, url_path, request_body.size());

  PendingUserListenerContext context;
  context.request_id = request_id;
  context.target_service = target_service;
  context.response = response;
  context.created_at = std::chrono::steady_clock::now();

  {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto [it, inserted] = pending_.emplace(request_id, std::move(context));
    if (!inserted) {
      logger.critical("HybridUserListener: duplicate request_id={}", request_id);
      panic("HybridUserListener: duplicate request_id in pending_");
    }
    update_pending_max(pending_.size());
  }

  HYBRISIM_DEBUG_LOG(logger,
      "Listener拦截用户请求: user={} user_index={} target={} req_id={} payload_id={}",
      user_name_, user_index, target_service, request_id, payload_id);

  if (!runtime_.enqueue_ready_or_drop(packet, target_service)) {
    enqueue_failed_count_.fetch_add(1, std::memory_order_relaxed);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      pending_.erase(request_id);
    }
    hybrisim::policy::discard_request_target_service(request_id);
    log_diagnostics("enqueue_failed", target_service);
    response.send(504, "{\"error\": \"request timeout\"}");
    return;
  }
  enqueued_count_.fetch_add(1, std::memory_order_relaxed);

  auto timeout = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::duration<double>(request_timeout_s_));
  if (timeout.count() < 1) timeout = std::chrono::milliseconds(1);
  response.on_timeout(timeout, [this, request_id](const DeferredHttpResponse& timed_out) {
    handle_timeout(request_id, timed_out);
  });
}

void HybridUserListener::handle_timeout(
    double request_id, const DeferredHttpResponse& response) {
  std::string target_service;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = pending_.find(request_id);
    if (it == pending_.end()) return;
    target_service = it->second.target_service;
    pending_.erase(it);
  }

  timeout_count_.fetch_add(1, std::memory_order_relaxed);
  (void)runtime_.cancel_ready_request(request_id);
  hybrisim::policy::discard_request_target_service(request_id);
  log_diagnostics("timeout", target_service);
  response.send(504, "{\"error\": \"request timeout\"}");
}

bool HybridUserListener::try_match_response(double request_id, double payload_id) {
  DeferredHttpResponse response;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = pending_.find(request_id);
    if (it == pending_.end()) return false;
    response = it->second.response;
    pending_.erase(it);
  }

  const auto resp_payload = get_packet_payload_or_panic(payload_id);
  trace_request("listener_completed", user_name_, request_id, resp_payload.get());
  hybrisim::runtime::remove_packet_json(payload_id);
  hybrisim::policy::discard_request_target_service(request_id);
  response.send(resp_payload->status_code, resp_payload->body,
                "application/json", resp_payload->header);
  matched_count_.fetch_add(1, std::memory_order_relaxed);

  HYBRISIM_DEBUG_LOG(logger,
                    "Listener响应匹配成功: user={} req_id={} status={}",
                    user_name_, request_id, resp_payload->status_code);
  return true;
}

std::size_t HybridUserListener::pending_count() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return pending_.size();
}

DeferredHttpServerDiagnostics HybridUserListener::server_diagnostics() const {
  return server_ ? server_->diagnostics() : DeferredHttpServerDiagnostics{};
}

void HybridUserListener::update_pending_max(std::size_t pending) {
  auto observed = pending_max_.load(std::memory_order_relaxed);
  while (pending > observed &&
         !pending_max_.compare_exchange_weak(observed, pending,
                                             std::memory_order_relaxed)) {}
}

void HybridUserListener::log_diagnostics(const char* reason, const std::string& target_service) {
  const auto listener_connections = server_ ? server_->connection_count() : 0;
  const std::string_view reason_view(reason == nullptr ? "" : reason);
  const bool is_failure =
      reason_view == "timeout" || reason_view == "enqueue_failed";
  if (is_failure) {
    const auto failure_count =
        reason_view == "timeout"
            ? timeout_count_.load(std::memory_order_relaxed)
            : enqueue_failed_count_.load(std::memory_order_relaxed);
    if (!hybrisim::util::should_log_sample(
            static_cast<std::uint64_t>(failure_count))) {
      return;
    }
    HYBRISIM_WARN_LOG(logger,
        "UserListener诊断: reason={} user={} target={} accepted={} enqueued={} enqueue_failed={} timeout={} matched={} pending={} pending_max={} active_handlers={} active_handlers_max={} listener_active={} listener_queued={}",
        reason_view, user_name_, target_service,
        accepted_count_.load(std::memory_order_relaxed),
        enqueued_count_.load(std::memory_order_relaxed),
        enqueue_failed_count_.load(std::memory_order_relaxed),
        timeout_count_.load(std::memory_order_relaxed),
        matched_count_.load(std::memory_order_relaxed),
        pending_count(), pending_max_.load(std::memory_order_relaxed),
        active_handlers_.load(std::memory_order_relaxed),
        active_handlers_max_.load(std::memory_order_relaxed),
        listener_connections, 0);
    return;
  }
  HYBRISIM_DEBUG_LOG(logger,
      "UserListener诊断: reason={} user={} target={} accepted={} enqueued={} enqueue_failed={} timeout={} matched={} pending={} pending_max={} active_handlers={} active_handlers_max={} listener_active={} listener_queued={}",
      reason_view, user_name_, target_service,
      accepted_count_.load(std::memory_order_relaxed),
      enqueued_count_.load(std::memory_order_relaxed),
      enqueue_failed_count_.load(std::memory_order_relaxed),
      timeout_count_.load(std::memory_order_relaxed),
      matched_count_.load(std::memory_order_relaxed),
      pending_count(), pending_max_.load(std::memory_order_relaxed),
      active_handlers_.load(std::memory_order_relaxed),
      active_handlers_max_.load(std::memory_order_relaxed),
      listener_connections, 0);
}

void HybridUserListener::note_handler_enter() {
  const auto current = active_handlers_.fetch_add(1, std::memory_order_relaxed) + 1;
  auto observed = active_handlers_max_.load(std::memory_order_relaxed);
  while (current > observed &&
         !active_handlers_max_.compare_exchange_weak(observed, current,
                                                     std::memory_order_relaxed)) {}
}

void HybridUserListener::note_handler_exit() {
  active_handlers_.fetch_sub(1, std::memory_order_acq_rel);
}

}  // namespace hybrisim::runtime
