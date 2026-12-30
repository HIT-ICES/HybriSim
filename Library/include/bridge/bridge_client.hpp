#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bridge/bridge_protocol.hpp"
#include "bridge/bridge_transport.hpp"

namespace hybrisim::bridge {

enum class ClientState : std::uint8_t {
  Closed,
  Connecting,
  Registering,
  Active,
  Draining,
  Failed,
};

struct ClientConfig {
  TransportConfig transport;
  std::string client_instance;
  std::vector<std::byte> token;
  std::chrono::milliseconds handshake_timeout{10000};
  std::chrono::milliseconds drain_timeout{2000};
  std::size_t max_body_bytes = 16U << 20U;
  std::size_t completion_threads = 4;
  std::size_t completion_queue_capacity = 32768;
};

struct ClientDiagnostics {
  ClientState state = ClientState::Closed;
  std::uint64_t session_id = 0;
  std::size_t execute_active = 0;
  std::uint64_t execute_submitted = 0;
  std::uint64_t execute_completed = 0;
  std::uint64_t intercept_received = 0;
  std::uint64_t intercept_completed = 0;
  std::uint64_t protocol_failures = 0;
  std::size_t completion_pending = 0;
  double execute_rtt_ms_total = 0.0;
  double execute_rtt_ms_max = 0.0;
  double agent_queue_ms_total = 0.0;
  double agent_queue_ms_max = 0.0;
  double agent_connect_ms_total = 0.0;
  double agent_connect_ms_max = 0.0;
  double agent_transfer_ms_total = 0.0;
  double agent_transfer_ms_max = 0.0;
  double intercept_turnaround_ms_total = 0.0;
  double intercept_turnaround_ms_max = 0.0;
  std::string failure_reason;
  TransportDiagnostics transport;
};

class BridgeClient {
 public:
  using ExecuteCompletion = std::function<void(ExecuteResult)>;
  using InterceptHandler = std::function<void(std::uint64_t, InterceptRequest)>;
  using InterceptCancelHandler = std::function<void(std::uint64_t, Cancel)>;

  BridgeClient();
  explicit BridgeClient(std::function<std::unique_ptr<BridgeTransport>()> transport_factory);
  ~BridgeClient();
  BridgeClient(const BridgeClient&) = delete;
  BridgeClient& operator=(const BridgeClient&) = delete;

  void start(ClientConfig config, RegisterManifest manifest, std::uint64_t scenario_generation,
             InterceptHandler intercept_handler,
             InterceptCancelHandler intercept_cancel_handler = {});
  [[nodiscard]] bool submit(ExecuteRequest request, ExecuteCompletion completion,
                            std::uint64_t* correlation_id = nullptr);
  [[nodiscard]] bool cancel_execute(std::uint64_t correlation_id, Cancel reason);
  [[nodiscard]] bool complete_intercept(std::uint64_t correlation_id, CompleteIntercept result);
  void shutdown() noexcept;
  [[nodiscard]] ClientDiagnostics diagnostics() const;
  [[nodiscard]] TargetSnapshot target_snapshot(std::uint32_t target_id) const;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace hybrisim::bridge
