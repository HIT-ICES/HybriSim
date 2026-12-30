#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

#include "bridge/bridge_protocol.hpp"

namespace hybrisim::bridge {

struct TransportConfig {
  std::string host;
  std::uint16_t port = 0;
  std::uint32_t lane_count = 4;
  std::uint32_t max_frame_bytes = 16U << 20U;
  std::size_t send_queue_frames_per_lane = 8192;
  std::uint32_t connect_timeout_ms = 5000;
};

struct TransportDiagnostics {
  std::uint64_t bytes_sent = 0;
  std::uint64_t bytes_received = 0;
  std::uint64_t frames_sent = 0;
  std::uint64_t frames_received = 0;
  std::uint64_t iocp_wakeups = 0;
  std::uint64_t send_queue_rejections = 0;
};

class BridgeTransport {
 public:
  using FrameHandler = std::function<void(std::uint32_t, Frame)>;
  using FailureHandler = std::function<void(std::string)>;

  virtual ~BridgeTransport() = default;
  virtual void start(TransportConfig config, FrameHandler frame_handler,
                     FailureHandler failure_handler) = 0;
  [[nodiscard]] virtual bool send(std::uint32_t lane_index, Frame frame) = 0;
  virtual void shutdown() noexcept = 0;
  [[nodiscard]] virtual TransportDiagnostics diagnostics() const noexcept = 0;
};

[[nodiscard]] std::unique_ptr<BridgeTransport> make_bridge_transport();

}  // namespace hybrisim::bridge
