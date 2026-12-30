#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "runtime/deferred_http_server.hpp"
#include "utils/common.hpp"

namespace hybrisim::runtime {

class UserRuntime;

struct PendingUserListenerContext {
  double request_id;
  std::string target_service;
  DeferredHttpResponse response;
  std::chrono::steady_clock::time_point created_at;
};

/**
 * @brief Asynchronous HTTP listener for external user requests.
 *
 * The callback enqueues a simulated packet and returns immediately. The
 * response is completed later by the Modelica response path or timeout timer.
 */
class MWORKS_EXPORT HybridUserListener {
 public:
  HybridUserListener(std::int32_t port, std::string user_name,
                     std::int32_t user_count,
                     UserRuntime& runtime, double request_timeout_s);
  ~HybridUserListener();

  HybridUserListener(const HybridUserListener&) = delete;
  HybridUserListener& operator=(const HybridUserListener&) = delete;

  void start();
  void stop();

  bool try_match_response(double request_id, double payload_id);
  std::size_t pending_count() const;
  DeferredHttpServerDiagnostics server_diagnostics() const;

  void note_handler_enter();
  void note_handler_exit();

 private:
  void update_pending_max(std::size_t pending);
  void log_diagnostics(const char* reason,
                       const std::string& target_service = "");

  bool parse_request_path(const std::string& url_path,
                          std::int32_t& user_index,
                          std::string& target_service,
                          std::string& url_path_remainder);

  void handle_user_request(std::int32_t user_index,
                           const std::string& target_service,
                           const std::string& method,
                           const std::string& url_path,
                           const std::string& request_body,
                           const std::string& request_header_json,
                           const DeferredHttpResponse& response);
  void handle_timeout(double request_id,
                      const DeferredHttpResponse& response);

  std::int32_t port_;
  std::string user_name_;
  std::int32_t user_count_;
  UserRuntime& runtime_;
  double request_timeout_s_;
  std::unique_ptr<DeferredHttpServer> server_;
  std::atomic<bool> stopping_{false};
  std::atomic<std::int32_t> active_handlers_{0};

  mutable std::mutex mutex_;
  std::unordered_map<double, PendingUserListenerContext> pending_;

  std::atomic<std::uint64_t> accepted_count_{0};
  std::atomic<std::uint64_t> invalid_path_count_{0};
  std::atomic<std::uint64_t> enqueued_count_{0};
  std::atomic<std::uint64_t> enqueue_failed_count_{0};
  std::atomic<std::uint64_t> timeout_count_{0};
  std::atomic<std::uint64_t> matched_count_{0};
  std::atomic<std::size_t> pending_max_{0};
  std::atomic<std::int32_t> active_handlers_max_{0};
};

}  // namespace hybrisim::runtime
