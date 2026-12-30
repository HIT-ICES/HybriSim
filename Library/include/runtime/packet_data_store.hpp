#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "mworks/mo_type.h"
#include "runtime/packet_payload.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

/// 注册已构造好的 PacketPayload（热路径：零序列化、零解析）。
/// uuid 由调用方分配（通常来自 next_packet_uuid()）。
MWORKS_EXPORT void register_packet_payload_or_panic(
    double uuid, std::shared_ptr<const PacketPayload> payload);

/// 按 uuid 读取 PacketPayload（共享所有权，零拷贝）。
/// 读取后条目标记为 used（可被后台落盘）。
MWORKS_EXPORT std::shared_ptr<const PacketPayload> get_packet_payload_or_panic(
    double uuid);

/// 以 JSON 文本形式注册（兼容路径：C API）。注册时解析一次。
MWORKS_EXPORT void register_packet_json_or_panic(
    double uuid, const std::string& json_text);
/// 以 JSON 文本形式读取（兼容路径：读取时临时序列化）。
MWORKS_EXPORT std::string get_packet_json_or_panic(double uuid);
MWORKS_EXPORT void mark_packet_json_used(double uuid);
MWORKS_EXPORT bool remove_packet_json(double uuid);
MWORKS_EXPORT std::size_t packet_json_count();
MWORKS_EXPORT std::size_t packet_data_dirty_count();
MWORKS_EXPORT void clear_all_packet_json();
MWORKS_EXPORT bool packet_data_flush_worker_running();

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT MoBoolean packet_data_register(MoReal uuid, MoString json_text);
MWORKS_EXPORT MoBoolean packet_data_remove(MoReal uuid);
MWORKS_EXPORT MoInteger packet_data_size();
MWORKS_EXPORT void packet_data_clear_all();
MWORKS_EXPORT void packet_data_flush_used();
MWORKS_EXPORT void packet_data_flush_all();
MWORKS_EXPORT MoBoolean packet_data_flush_worker_is_running();

}  // extern "C"
