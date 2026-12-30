#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace hybrisim::bridge {

inline constexpr std::uint32_t kMagic = 0x48425247U;
inline constexpr std::uint16_t kMajorVersion = 1;
inline constexpr std::size_t kFrameHeaderSize = 48;

enum class MessageType : std::uint16_t {
  ClientHello = 1,
  AgentHello = 2,
  RegisterManifest = 3,
  TargetSnapshot = 4,
  ActivateSession = 5,
  SessionReady = 6,
  Heartbeat = 7,
  HeartbeatAck = 8,
  CreditUpdate = 9,
  CancelSession = 10,
  SessionDrained = 11,
  ProtocolError = 12,
  TopologyInvalidated = 13,
  ExecuteRequest = 20,
  ExecuteResult = 21,
  CancelExecute = 22,
  ExecuteCancelled = 23,
  InterceptRequest = 24,
  CompleteIntercept = 25,
  CancelIntercept = 26,
  InterceptCancelled = 27,
  DiagnosticsSnapshot = 28,
};

enum class ErrorCode : std::uint16_t {
  None = 0,
  Timeout = 1,
  Rejected = 2,
  Cancelled = 3,
  Connect = 4,
  Protocol = 5,
  BodyTooLarge = 6,
  Topology = 7,
  Internal = 8,
};

struct FrameHeader {
  MessageType type{};
  std::uint32_t flags = 0;
  std::uint32_t metadata_bytes = 0;
  std::uint32_t body_bytes = 0;
  std::uint64_t session_id = 0;
  std::uint64_t message_id = 0;
  std::uint64_t correlation_id = 0;
};

struct Frame {
  FrameHeader header;
  std::vector<std::byte> metadata;
  std::vector<std::byte> body;
};

struct HttpHeader {
  std::string name;
  std::string value;
};

struct TargetDefinition {
  std::uint32_t id = 0;
  std::string name_space;
  std::string service;
  std::string port_name;
  std::uint32_t expected_replicas = 0;
};

struct RouteDefinition {
  std::string service;
  std::uint32_t target_id = 0;
};

struct Endpoint {
  std::string pod_uid;
  std::string pod_name;
  std::string pod_ip;
  std::uint32_t port = 0;
  std::string node;
};

struct ClientHello {
  std::string client_instance;
  std::uint64_t scenario_generation = 0;
  std::uint32_t lane_index = 0;
  std::uint32_t lane_count = 0;
  std::array<std::byte, 32> client_nonce{};
  std::array<std::byte, 32> auth_tag{};
};

struct AgentHello {
  std::string agent_instance;
  std::array<std::byte, 32> agent_nonce{};
  std::array<std::byte, 32> auth_tag{};
};

struct RegisterManifest {
  std::string scenario_name;
  std::vector<TargetDefinition> targets;
  std::vector<RouteDefinition> routes;
};

struct TargetSnapshot {
  std::uint32_t target_id = 0;
  std::uint64_t binding_generation = 0;
  std::vector<Endpoint> endpoints;
};

struct SessionReady {
  std::string binding_digest;
};

struct ExecuteRequest {
  std::uint32_t target_id = 0;
  std::uint32_t logical_replica = 0;
  std::uint64_t binding_generation = 0;
  std::uint64_t simulation_request = 0;
  std::chrono::nanoseconds timeout{};
  std::string method;
  std::string path;
  std::vector<HttpHeader> headers;
  std::vector<std::byte> body;
};

struct ExecuteResult {
  std::uint32_t status_code = 0;
  ErrorCode error_code = ErrorCode::None;
  std::string error_message;
  std::vector<HttpHeader> headers;
  std::chrono::nanoseconds queue_duration{};
  std::chrono::nanoseconds connect_duration{};
  std::chrono::nanoseconds transfer_duration{};
  std::vector<std::byte> body;
};

struct InterceptRequest {
  std::string caller_service;
  std::string caller_pod_uid;
  std::string caller_pod_ip;
  std::string target_service;
  std::uint32_t logical_replica = 0;
  std::chrono::nanoseconds timeout{};
  std::string method;
  std::string path;
  std::vector<HttpHeader> headers;
  std::vector<std::byte> body;
  // Local receive time assigned by BridgeClient after wire decoding. It is not
  // serialized: the runtime uses only relative intervals between requests
  // received by this process.
  std::chrono::steady_clock::time_point received_at{};
  // Local routing decision assigned by ScenarioBridge. Real-to-real Multi
  // traffic stays immediate; only a simulated target needs arrival pacing.
  bool preserve_arrival_spacing = false;
};

struct CompleteIntercept {
  std::uint32_t status_code = 0;
  ErrorCode error_code = ErrorCode::None;
  std::vector<HttpHeader> headers;
  std::vector<std::byte> body;
};

struct Cancel {
  std::uint16_t reason_code = 0;
  std::string reason;
};

struct ProtocolError {
  std::uint16_t code = 0;
  std::string message;
};

[[nodiscard]] bool valid_message_type(MessageType type) noexcept;
[[nodiscard]] std::array<std::byte, kFrameHeaderSize> encode_frame_header(
    const FrameHeader& header, std::size_t metadata_bytes, std::size_t body_bytes,
    std::uint32_t max_frame_bytes);
[[nodiscard]] FrameHeader decode_frame_header(
    std::span<const std::byte, kFrameHeaderSize> bytes, std::uint32_t max_frame_bytes);
[[nodiscard]] std::vector<std::byte> serialize_frame(const Frame& frame,
                                                     std::uint32_t max_frame_bytes);
[[nodiscard]] Frame parse_frame(std::span<const std::byte> bytes,
                                std::uint32_t max_frame_bytes);

[[nodiscard]] Frame empty_frame(MessageType type, std::uint64_t session_id,
                                std::uint64_t message_id, std::uint64_t correlation_id = 0);
[[nodiscard]] Frame encode_message(const ClientHello& value, std::uint64_t session_id,
                                   std::uint64_t message_id);
[[nodiscard]] Frame encode_message(const RegisterManifest& value, std::uint64_t session_id,
                                   std::uint64_t message_id);
[[nodiscard]] Frame encode_message(const ExecuteRequest& value, std::uint64_t session_id,
                                   std::uint64_t message_id, std::uint64_t correlation_id);
[[nodiscard]] Frame encode_message(const CompleteIntercept& value, std::uint64_t session_id,
                                   std::uint64_t message_id, std::uint64_t correlation_id);
[[nodiscard]] Frame encode_cancel(MessageType type, const Cancel& value,
                                  std::uint64_t session_id, std::uint64_t message_id,
                                  std::uint64_t correlation_id);

[[nodiscard]] AgentHello decode_agent_hello(const Frame& frame);
[[nodiscard]] TargetSnapshot decode_target_snapshot(const Frame& frame);
[[nodiscard]] SessionReady decode_session_ready(const Frame& frame);
[[nodiscard]] ExecuteResult decode_execute_result(const Frame& frame,
                                                  std::size_t max_body_bytes);
[[nodiscard]] InterceptRequest decode_intercept_request(const Frame& frame,
                                                        std::size_t max_body_bytes);
[[nodiscard]] Cancel decode_cancel(const Frame& frame);
[[nodiscard]] ProtocolError decode_protocol_error(const Frame& frame);

}  // namespace hybrisim::bridge
