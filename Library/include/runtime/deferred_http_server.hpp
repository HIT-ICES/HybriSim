#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "utils/export.hpp"

namespace hybrisim::runtime {

struct DeferredHttpRequest {
  std::string method;
  std::string path;
  std::string body;
  std::string header_json;
};

struct DeferredHttpServerDiagnostics {
  std::size_t connection_count = 0;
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

class MWORKS_EXPORT DeferredHttpResponse {
 public:
  DeferredHttpResponse() = default;

  bool send(int status_code, std::string body,
            std::string content_type = "application/json",
            std::string header_json = "") const;
  bool close() const;
  bool connected() const;
  bool completed() const;

  void on_timeout(
      std::chrono::milliseconds timeout,
      std::function<void(const DeferredHttpResponse&)> callback) const;

 private:
  struct State;
  explicit DeferredHttpResponse(std::shared_ptr<State> state);
  static void retire_in_loop(const std::shared_ptr<State>& state);
  static void note_dispatch_wait(
      const std::shared_ptr<State>& state,
      std::chrono::steady_clock::time_point queued_at);

  std::shared_ptr<State> state_;

  friend class DeferredHttpServer;
};

class MWORKS_EXPORT DeferredHttpServer {
 public:
  using Handler =
      std::function<void(const DeferredHttpRequest&, const DeferredHttpResponse&)>;

  DeferredHttpServer();
  ~DeferredHttpServer();

  DeferredHttpServer(const DeferredHttpServer&) = delete;
  DeferredHttpServer& operator=(const DeferredHttpServer&) = delete;

  bool start(std::int32_t port, Handler handler);
  void stop();
  bool running() const;
  std::size_t connection_count() const;
  DeferredHttpServerDiagnostics diagnostics() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace hybrisim::runtime
