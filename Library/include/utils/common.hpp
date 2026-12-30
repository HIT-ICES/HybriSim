#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace hybrisim {

constexpr std::size_t kInvalidSlot = static_cast<std::size_t>(-1);

// header / status_code / method / path 全部合并到 PacketPayload 封装对象中，
// 由 PayloadID 单一索引指向（参见 runtime/packet_payload.hpp）。
struct NetPackageRecord {
  double ip_from;
  double ip_to;
  std::int32_t port_from;
  std::int32_t port_to;
  std::int32_t pkg_id;
  double payload_size;
  double timestamp;
  double request_id;
  double payload_id;     // 指向 PacketDataStore 中的 PacketPayload JSON 封装对象

  static NetPackageRecord init(double ip_from_in, double ip_to_in, std::int32_t port_from_in,
                               std::int32_t port_to_in, std::int32_t pkg_id_in,
                               double payload_size_in, double timestamp_in, double request_id_in,
                               double payload_id_in) {
    NetPackageRecord rec{};
    rec.ip_from = ip_from_in;
    rec.ip_to = ip_to_in;
    rec.port_from = port_from_in;
    rec.port_to = port_to_in;
    rec.pkg_id = pkg_id_in;
    rec.payload_size = payload_size_in;
    rec.timestamp = timestamp_in;
    rec.request_id = request_id_in;
    rec.payload_id = payload_id_in;
    return rec;
  }
};

}  // namespace hybrisim
