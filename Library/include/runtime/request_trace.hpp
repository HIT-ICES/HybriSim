#pragma once

#include <cstdint>
#include <limits>
#include <string_view>

#include "runtime/packet_payload.hpp"

namespace hybrisim::runtime {
// Opt-in JSONL audit, independent of compile-time debug logging. No payload body
// or general HTTP headers are written: only the experiment's case_id is retained.
void trace_request(std::string_view event, std::string_view component, double request_id,
                   const PacketPayload* payload = nullptr, double related_request_id = 0,
                   std::uint64_t correlation_id = 0,
                   double model_time = std::numeric_limits<double>::quiet_NaN()) noexcept;
void trace_packet(std::string_view event, std::string_view component, double request_id,
                  double payload_id, double related_request_id = 0,
                  double model_time = std::numeric_limits<double>::quiet_NaN()) noexcept;
}  // namespace hybrisim::runtime
