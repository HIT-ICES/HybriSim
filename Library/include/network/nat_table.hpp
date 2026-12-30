#pragma once

#include <cstdint>
#include <cstddef>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::network {

/**
 * @brief Clear all NAT tables owned by the current scenario.
 *
 * Existing credentials are invalidated. The next table creation reloads the
 * NAT policy from the newly selected scenario directory.
 */
MWORKS_EXPORT void reset_all_nat_tables();

/** @brief Number of NAT tables currently owned by the scenario. */
MWORKS_EXPORT std::size_t active_nat_table_count();

}  // namespace hybrisim::network

extern "C" {

/**
 * @brief 创建 NAT 端口映射表实例。
 * @return 凭证值；失败返回 -1。
 */
MWORKS_EXPORT MoReal nat_table_create();

/**
 * @brief 销毁 NAT 端口映射表实例。
 * @param cred 凭证值。
 */
MWORKS_EXPORT void nat_table_destroy(MoReal cred);

/**
 * @brief 为内部 IP 分配一个临时端口。
 * @param cred 凭证值。
 * @param internal_ip 内部 IP（Real 形式）。
 * @return 分配的临时端口号；失败返回 -1。
 */
MWORKS_EXPORT MoInteger nat_table_allocate(MoReal cred, MoReal internal_ip);

/**
 * @brief 按临时端口查找对应的内部 IP。
 * @param cred 凭证值。
 * @param ephemeral_port 临时端口号。
 * @return 对应的内部 IP；未找到返回 0。
 */
MWORKS_EXPORT MoReal nat_table_lookup(MoReal cred, MoInteger ephemeral_port);

/**
 * @brief 释放临时端口映射。
 * @param cred 凭证值。
 * @param ephemeral_port 临时端口号。
 */
MWORKS_EXPORT void nat_table_release(MoReal cred, MoInteger ephemeral_port);

/**
 * @brief Advance NAT expiration using deterministic Modelica model time.
 * @param cred Credential returned by nat_table_create().
 * @param current_model_time Current Modelica time in seconds. Calls must be
 *        monotonic for a table instance.
 */
MWORKS_EXPORT void nat_table_tick(MoReal cred, MoReal current_model_time);

/**
 * @brief 获取当前映射表大小。
 * @param cred 凭证值。
 * @return 映射条目数量。
 */
MWORKS_EXPORT MoInteger nat_table_size(MoReal cred);

}  // extern "C"
