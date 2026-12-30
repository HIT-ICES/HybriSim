#pragma once

#include <cstdint>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::tools {
/**
 * @brief Select a 1-based Pod index for a logical request key.
 *
 * In random mode the result is deterministic for the configured seed, group
 * name, logical key, and replica count. Different PodGroups use independent
 * deterministic streams.
 */
MWORKS_EXPORT MoInteger pod_group_select_pod_for_key(
    MoString group_name_ptr, std::uint64_t logical_key);
}

extern "C" {

MWORKS_EXPORT void pod_group_reset_state();

/**
 * @brief 更新 Pod 分组状态与可选 Pod 列表。
 *
 * @param group_name_ptr 分组名称。
 * @param pod_count 当前 Pod 数量。
 * @param pod_ips_cred Pod IP 列表的 RealArray 凭证。
 */
MWORKS_EXPORT void pod_group_update_state(MoString group_name_ptr, MoInteger pod_count,
                                          MoReal pod_ips_cred);

/**
 * @brief 根据设定的策略选择一个 Pod 序号（从 1 开始）。
 *
 * 支持的策略：
 * - "round_robin"：轮询选择（默认）
 * - "random"：随机选择
 *
 * @param group_name_ptr 分组名称。
 * @return 选中的 Pod 序号；无可选 Pod 时返回 0。
 */
MWORKS_EXPORT MoInteger pod_group_select_pod(MoString group_name_ptr);

/**
 * @brief 设置 Pod 分组的选择策略。
 *
 * @param group_name_ptr 分组名称。
 * @param policy_ptr 策略名称（"round_robin" 或 "random"）。
 */
MWORKS_EXPORT void pod_group_set_selection_policy(MoString group_name_ptr, MoString policy_ptr);

}  // extern "C"
