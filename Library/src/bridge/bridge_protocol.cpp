#include "bridge/bridge_protocol.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace hybrisim::bridge {
namespace {

constexpr std::size_t kMaxStringBytes = 1U << 20U;
constexpr std::size_t kMaxListItems = 1U << 16U;

class Encoder {
 public:
  void u16(std::uint16_t value) {
    data_.push_back(std::byte(value >> 8U));
    data_.push_back(std::byte(value));
  }
  void u32(std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) data_.push_back(std::byte(value >> shift));
  }
  void u64(std::uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8) data_.push_back(std::byte(value >> shift));
  }
  void fixed(const std::array<std::byte, 32>& value) {
    data_.insert(data_.end(), value.begin(), value.end());
  }
  void string(const std::string& value) {
    if (value.size() > kMaxStringBytes || !valid_utf8(value)) {
      throw std::invalid_argument("bridge protocol: invalid or oversized UTF-8 string");
    }
    u32(static_cast<std::uint32_t>(value.size()));
    const auto* first = reinterpret_cast<const std::byte*>(value.data());
    data_.insert(data_.end(), first, first + value.size());
  }
  void duration(std::chrono::nanoseconds value) {
    if (value.count() < 0) throw std::invalid_argument("bridge protocol: negative duration");
    u64(static_cast<std::uint64_t>(value.count()));
  }
  void headers(const std::vector<HttpHeader>& values) {
    if (values.size() > kMaxListItems) throw std::invalid_argument("bridge protocol: too many headers");
    u32(static_cast<std::uint32_t>(values.size()));
    for (const auto& value : values) {
      string(value.name);
      string(value.value);
    }
  }
  [[nodiscard]] std::vector<std::byte> take() { return std::move(data_); }

 private:
  static bool valid_utf8(std::string_view value) {
    const auto* p = reinterpret_cast<const unsigned char*>(value.data());
    std::size_t remaining = value.size();
    while (remaining != 0) {
      unsigned count = 0;
      std::uint32_t code = 0;
      if (*p <= 0x7f) {
        count = 1;
        code = *p;
      } else if ((*p & 0xe0) == 0xc0) {
        count = 2;
        code = *p & 0x1f;
      } else if ((*p & 0xf0) == 0xe0) {
        count = 3;
        code = *p & 0x0f;
      } else if ((*p & 0xf8) == 0xf0) {
        count = 4;
        code = *p & 0x07;
      } else {
        return false;
      }
      if (remaining < count) return false;
      for (unsigned index = 1; index < count; ++index) {
        if ((p[index] & 0xc0) != 0x80) return false;
        code = (code << 6U) | (p[index] & 0x3fU);
      }
      if ((count == 2 && code < 0x80) || (count == 3 && code < 0x800) ||
          (count == 4 && code < 0x10000) || code > 0x10ffff ||
          (code >= 0xd800 && code <= 0xdfff)) return false;
      p += count;
      remaining -= count;
    }
    return true;
  }

  std::vector<std::byte> data_;
};

class Decoder {
 public:
  explicit Decoder(std::span<const std::byte> data) : data_(data) {}
  std::uint16_t u16() {
    const auto value = take(2);
    return (u8(value[0]) << 8U) | u8(value[1]);
  }
  std::uint32_t u32() {
    const auto value = take(4);
    std::uint32_t result = 0;
    for (const auto byte : value) result = (result << 8U) | u8(byte);
    return result;
  }
  std::uint64_t u64() {
    const auto value = take(8);
    std::uint64_t result = 0;
    for (const auto byte : value) result = (result << 8U) | u8(byte);
    return result;
  }
  std::array<std::byte, 32> fixed() {
    std::array<std::byte, 32> result{};
    const auto value = take(result.size());
    std::copy(value.begin(), value.end(), result.begin());
    return result;
  }
  std::string string() {
    const auto size = u32();
    if (size > kMaxStringBytes) throw std::runtime_error("bridge protocol: string exceeds limit");
    const auto value = take(size);
    std::string result(reinterpret_cast<const char*>(value.data()), value.size());
    Encoder validator;
    validator.string(result);
    return result;
  }
  std::chrono::nanoseconds duration() {
    const auto value = u64();
    if (value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
      throw std::runtime_error("bridge protocol: duration overflow");
    }
    return std::chrono::nanoseconds(static_cast<std::int64_t>(value));
  }
  std::vector<HttpHeader> headers() {
    const auto count = u32();
    if (count > kMaxListItems) throw std::runtime_error("bridge protocol: too many headers");
    std::vector<HttpHeader> result;
    result.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
      result.push_back(HttpHeader{string(), string()});
    }
    return result;
  }
  void done() const {
    if (position_ != data_.size()) throw std::runtime_error("bridge protocol: trailing metadata bytes");
  }

 private:
  static std::uint8_t u8(std::byte value) { return std::to_integer<std::uint8_t>(value); }
  std::span<const std::byte> take(std::size_t count) {
    if (count > data_.size() - position_) throw std::runtime_error("bridge protocol: truncated metadata");
    const auto value = data_.subspan(position_, count);
    position_ += count;
    return value;
  }
  std::span<const std::byte> data_;
  std::size_t position_ = 0;
};

void require_type(const Frame& frame, MessageType expected) {
  if (frame.header.type != expected) throw std::runtime_error("bridge protocol: unexpected message type");
}

Frame finish(MessageType type, Encoder encoder, std::vector<std::byte> body,
             std::uint64_t session_id, std::uint64_t message_id, std::uint64_t correlation_id) {
  return Frame{FrameHeader{type, 0, 0, 0, session_id, message_id, correlation_id},
               encoder.take(), std::move(body)};
}

}  // namespace

bool valid_message_type(MessageType type) noexcept {
  const auto value = static_cast<std::uint16_t>(type);
  return (value >= 1 && value <= 13) || (value >= 20 && value <= 28);
}

std::array<std::byte, kFrameHeaderSize> encode_frame_header(
    const FrameHeader& header, std::size_t metadata_bytes, std::size_t body_bytes,
    std::uint32_t max_frame_bytes) {
  if (!valid_message_type(header.type) || metadata_bytes > std::numeric_limits<std::uint32_t>::max() ||
      body_bytes > std::numeric_limits<std::uint32_t>::max() || max_frame_bytes < kFrameHeaderSize ||
      kFrameHeaderSize + metadata_bytes + body_bytes > max_frame_bytes) {
    throw std::invalid_argument("bridge protocol: invalid frame");
  }
  Encoder value;
  value.u32(kMagic);
  value.u16(kMajorVersion);
  value.u16(static_cast<std::uint16_t>(header.type));
  value.u32(header.flags);
  value.u32(static_cast<std::uint32_t>(metadata_bytes));
  value.u32(static_cast<std::uint32_t>(body_bytes));
  value.u32(0);
  value.u64(header.session_id);
  value.u64(header.message_id);
  value.u64(header.correlation_id);
  auto bytes = value.take();
  std::array<std::byte, kFrameHeaderSize> result{};
  std::copy(bytes.begin(), bytes.end(), result.begin());
  return result;
}

FrameHeader decode_frame_header(std::span<const std::byte, kFrameHeaderSize> bytes,
                                std::uint32_t max_frame_bytes) {
  Decoder value(bytes);
  if (value.u32() != kMagic) throw std::runtime_error("bridge protocol: invalid magic");
  if (value.u16() != kMajorVersion) throw std::runtime_error("bridge protocol: unsupported major version");
  FrameHeader result;
  result.type = static_cast<MessageType>(value.u16());
  result.flags = value.u32();
  result.metadata_bytes = value.u32();
  result.body_bytes = value.u32();
  if (value.u32() != 0) throw std::runtime_error("bridge protocol: reserved field is non-zero");
  result.session_id = value.u64();
  result.message_id = value.u64();
  result.correlation_id = value.u64();
  value.done();
  const auto total = std::uint64_t{kFrameHeaderSize} + result.metadata_bytes + result.body_bytes;
  if (!valid_message_type(result.type) || max_frame_bytes < kFrameHeaderSize || total > max_frame_bytes) {
    throw std::runtime_error("bridge protocol: invalid frame header");
  }
  return result;
}

std::vector<std::byte> serialize_frame(const Frame& frame, std::uint32_t max_frame_bytes) {
  const auto header = encode_frame_header(frame.header, frame.metadata.size(), frame.body.size(),
                                          max_frame_bytes);
  std::vector<std::byte> result;
  result.reserve(header.size() + frame.metadata.size() + frame.body.size());
  result.insert(result.end(), header.begin(), header.end());
  result.insert(result.end(), frame.metadata.begin(), frame.metadata.end());
  result.insert(result.end(), frame.body.begin(), frame.body.end());
  return result;
}

Frame parse_frame(std::span<const std::byte> bytes, std::uint32_t max_frame_bytes) {
  if (bytes.size() < kFrameHeaderSize) throw std::runtime_error("bridge protocol: truncated frame header");
  std::array<std::byte, kFrameHeaderSize> raw{};
  std::copy_n(bytes.begin(), raw.size(), raw.begin());
  auto header = decode_frame_header(raw, max_frame_bytes);
  const auto expected = kFrameHeaderSize + header.metadata_bytes + header.body_bytes;
  if (bytes.size() != expected) throw std::runtime_error("bridge protocol: incomplete or trailing frame bytes");
  Frame result;
  result.header = header;
  result.metadata.assign(bytes.begin() + kFrameHeaderSize,
                         bytes.begin() + kFrameHeaderSize + header.metadata_bytes);
  result.body.assign(bytes.begin() + kFrameHeaderSize + header.metadata_bytes, bytes.end());
  return result;
}

Frame empty_frame(MessageType type, std::uint64_t session_id, std::uint64_t message_id,
                  std::uint64_t correlation_id) {
  return Frame{FrameHeader{type, 0, 0, 0, session_id, message_id, correlation_id}, {}, {}};
}

Frame encode_message(const ClientHello& value, std::uint64_t session_id, std::uint64_t message_id) {
  Encoder out;
  out.string(value.client_instance);
  out.u64(value.scenario_generation);
  out.u32(value.lane_index);
  out.u32(value.lane_count);
  out.fixed(value.client_nonce);
  out.fixed(value.auth_tag);
  return finish(MessageType::ClientHello, std::move(out), {}, session_id, message_id, 0);
}

Frame encode_message(const RegisterManifest& value, std::uint64_t session_id, std::uint64_t message_id) {
  if (value.targets.size() > kMaxListItems || value.routes.size() > kMaxListItems) {
    throw std::invalid_argument("bridge protocol: manifest list too large");
  }
  Encoder out;
  out.string(value.scenario_name);
  out.u32(static_cast<std::uint32_t>(value.targets.size()));
  for (const auto& target : value.targets) {
    out.u32(target.id);
    out.string(target.name_space);
    out.string(target.service);
    out.string(target.port_name);
    out.u32(target.expected_replicas);
  }
  out.u32(static_cast<std::uint32_t>(value.routes.size()));
  for (const auto& route : value.routes) {
    out.string(route.service);
    out.u32(route.target_id);
  }
  return finish(MessageType::RegisterManifest, std::move(out), {}, session_id, message_id, 0);
}

Frame encode_message(const ExecuteRequest& value, std::uint64_t session_id,
                     std::uint64_t message_id, std::uint64_t correlation_id) {
  Encoder out;
  out.u32(value.target_id);
  out.u32(value.logical_replica);
  out.u64(value.binding_generation);
  out.u64(value.simulation_request);
  out.duration(value.timeout);
  out.string(value.method);
  out.string(value.path);
  out.headers(value.headers);
  return finish(MessageType::ExecuteRequest, std::move(out), value.body, session_id, message_id,
                correlation_id);
}

Frame encode_message(const CompleteIntercept& value, std::uint64_t session_id,
                     std::uint64_t message_id, std::uint64_t correlation_id) {
  Encoder out;
  out.u32(value.status_code);
  out.u16(static_cast<std::uint16_t>(value.error_code));
  out.headers(value.headers);
  return finish(MessageType::CompleteIntercept, std::move(out), value.body, session_id, message_id,
                correlation_id);
}

Frame encode_cancel(MessageType type, const Cancel& value, std::uint64_t session_id,
                    std::uint64_t message_id, std::uint64_t correlation_id) {
  if (type != MessageType::CancelExecute && type != MessageType::CancelIntercept) {
    throw std::invalid_argument("bridge protocol: invalid cancel type");
  }
  Encoder out;
  out.u16(value.reason_code);
  out.string(value.reason);
  return finish(type, std::move(out), {}, session_id, message_id, correlation_id);
}

AgentHello decode_agent_hello(const Frame& frame) {
  require_type(frame, MessageType::AgentHello);
  Decoder in(frame.metadata);
  AgentHello result{in.string(), in.fixed(), in.fixed()};
  in.done();
  return result;
}

TargetSnapshot decode_target_snapshot(const Frame& frame) {
  require_type(frame, MessageType::TargetSnapshot);
  Decoder in(frame.metadata);
  TargetSnapshot result;
  result.target_id = in.u32();
  result.binding_generation = in.u64();
  const auto count = in.u32();
  if (count > kMaxListItems) throw std::runtime_error("bridge protocol: too many endpoints");
  result.endpoints.reserve(count);
  for (std::uint32_t index = 0; index < count; ++index) {
    result.endpoints.push_back(Endpoint{in.string(), in.string(), in.string(), in.u32(), in.string()});
  }
  in.done();
  return result;
}

SessionReady decode_session_ready(const Frame& frame) {
  require_type(frame, MessageType::SessionReady);
  Decoder in(frame.metadata);
  SessionReady result{in.string()};
  in.done();
  return result;
}

ExecuteResult decode_execute_result(const Frame& frame, std::size_t max_body_bytes) {
  require_type(frame, MessageType::ExecuteResult);
  if (frame.body.size() > max_body_bytes) throw std::runtime_error("bridge protocol: body exceeds limit");
  Decoder in(frame.metadata);
  ExecuteResult result;
  result.status_code = in.u32();
  result.error_code = static_cast<ErrorCode>(in.u16());
  result.error_message = in.string();
  result.headers = in.headers();
  result.queue_duration = in.duration();
  result.connect_duration = in.duration();
  result.transfer_duration = in.duration();
  result.body = frame.body;
  in.done();
  return result;
}

InterceptRequest decode_intercept_request(const Frame& frame, std::size_t max_body_bytes) {
  require_type(frame, MessageType::InterceptRequest);
  if (frame.body.size() > max_body_bytes) throw std::runtime_error("bridge protocol: body exceeds limit");
  Decoder in(frame.metadata);
  InterceptRequest result;
  result.caller_service = in.string();
  result.caller_pod_uid = in.string();
  result.caller_pod_ip = in.string();
  result.target_service = in.string();
  result.logical_replica = in.u32();
  result.timeout = in.duration();
  result.method = in.string();
  result.path = in.string();
  result.headers = in.headers();
  result.body = frame.body;
  in.done();
  return result;
}

Cancel decode_cancel(const Frame& frame) {
  if (frame.header.type != MessageType::ExecuteCancelled &&
      frame.header.type != MessageType::InterceptCancelled) {
    throw std::runtime_error("bridge protocol: unexpected cancel confirmation type");
  }
  Decoder in(frame.metadata);
  Cancel result{in.u16(), in.string()};
  in.done();
  return result;
}

ProtocolError decode_protocol_error(const Frame& frame) {
  require_type(frame, MessageType::ProtocolError);
  Decoder in(frame.metadata);
  ProtocolError result{in.u16(), in.string()};
  in.done();
  return result;
}

}  // namespace hybrisim::bridge
