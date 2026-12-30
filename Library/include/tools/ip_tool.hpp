#pragma once

#include "mworks/mo_type.h"
#include "utils/export.hpp"

extern "C" {

/**
 * @brief 将 IPv4 四段整数转换为 MoReal 形式的地址值。
 *
 * @param ips IPv4 四段数组，长度为 4。
 * @return 转换后的地址值。
 */
MWORKS_EXPORT MoReal ipv4_to_float(const MoInteger* ips);

/**
 * @brief 判断 IP 是否在指定子网内。
 *
 * @param ip 待判断 IP。
 * @param subnet_ip 子网 IP。
 * @param prefix_length 子网前缀长度。
 * @return 在子网内返回 moTrue，否则返回 moFalse。
 */
MWORKS_EXPORT MoBoolean in_subnet(MoReal ip, MoReal subnet_ip, MoInteger prefix_length);

/**
 * @brief 过滤 cred 指向数组中位于指定子网内的 IP，写入输出 cred。
 *
 * @param src_cred 输入数组 cred。
 * @param subnet_ip 子网 IP。
 * @param prefix_length 子网前缀长度。
 * @param out_cred 输出数组 cred，会先被清空。
 * @return 过滤后的元素数量，失败返回 -1。
 */
MWORKS_EXPORT MoInteger filter_real_array_cred_in_subnet(MoReal src_cred, MoReal subnet_ip,
                                                         MoInteger prefix_length, MoReal out_cred);

/**
 * @brief 将 cred 指向数组中位于指定子网内的 IP 合并到目标 cred。
 *
 * @param src_cred 输入数组 cred。
 * @param subnet_ip 子网 IP。
 * @param prefix_length 子网前缀长度。
 * @param out_cred 输出数组 cred，不会清空，按集合语义追加。
 * @return 合并后的元素数量，失败返回 -1。
 */
MWORKS_EXPORT MoInteger merge_real_array_cred_in_subnet(MoReal src_cred, MoReal subnet_ip,
                                                        MoInteger prefix_length, MoReal out_cred);

/**
 * @brief 判断给定 IP 是否存在于 cred 指向的数组中。
 *
 * @param value 待查找 IP。
 * @param cred 输入数组 cred。
 * @return 存在返回 moTrue，不存在返回 moFalse。
 */
MWORKS_EXPORT MoBoolean is_ip_in_cred_set(MoReal value, MoReal cred);

/**
 * @brief 验证 cred 指向数组中的所有 IP 都在指定子网内。
 *
 * @param cred 输入数组 cred。
 * @param subnet_ip 子网 IP。
 * @param prefix_length 子网前缀长度。
 * @return 全部在子网内返回 moTrue，否则返回 moFalse。
 */
MWORKS_EXPORT MoBoolean validate_cred_in_subnet(MoReal cred, MoReal subnet_ip,
                                                 MoInteger prefix_length);

/**
 * @brief 检查两个 cred 指向的数组是否有重叠 IP。
 *
 * @param cred1 第一个数组 cred。
 * @param cred2 第二个数组 cred。
 * @return 有重叠返回 moTrue，无重叠返回 moFalse。
 */
MWORKS_EXPORT MoBoolean creds_have_overlap(MoReal cred1, MoReal cred2);

}  // extern "C"
