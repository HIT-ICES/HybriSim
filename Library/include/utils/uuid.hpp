#pragma once

#include <cstdint>
#include <string_view>

#include "utils/export.hpp"

namespace hybrisim {

/// 生成全局唯一的包 UUID（原子递增计数器，线程安全）。
MWORKS_EXPORT double next_packet_uuid();
MWORKS_EXPORT double next_request_uuid();
/// 在精确 double 整数的高半区分配场景内唯一、同键稳定的派生 ID。
/// 哈希碰撞会通过确定性探测分配其他槽位，不会传播到调用方的注册表。
MWORKS_EXPORT double derive_child_request_uuid(double parent_request_id, std::string_view scope,
                                               std::uint64_t ordinal);
MWORKS_EXPORT double derive_packet_uuid(double parent_request_id, std::string_view scope,
                                        std::uint64_t purpose);
MWORKS_EXPORT void reset_packet_uuids();

}  // namespace hybrisim
