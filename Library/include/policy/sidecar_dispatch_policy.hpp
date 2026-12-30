#pragma once

#include <string>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::policy {

/// 存储 per-request 目标服务名（供 HybridUserListener 调用）
MWORKS_EXPORT void store_request_target_service(double request_id, const std::string& service_name);

/// 取出并移除 per-request 目标服务名（供 IngressGateway 调用）
MWORKS_EXPORT std::string pop_request_target_service(double request_id);

/// 静默丢弃 per-request 目标服务名（供请求失败/清理路径使用）
MWORKS_EXPORT void discard_request_target_service(double request_id);

}  // namespace hybrisim::policy

extern "C" {

MWORKS_EXPORT void sidecar_reset_state();

MWORKS_EXPORT void sidecar_register_pod(MoString pod_group_name_ptr, MoString service_name_ptr,
                                        MoReal vm_ip, MoInteger map_port);

MWORKS_EXPORT void sidecar_decide_destination(MoString pod_name_ptr, MoString service_name_ptr,
                                              MoReal ip_from, MoInteger port_from,
                                              MoInteger pkg_id, MoReal payload_size,
                                              MoReal timestamp, MoReal* ip_to,
                                              MoInteger* port_to);

/// 获取用户的目标服务名（从 user_policy 加载）
MWORKS_EXPORT MoString ingress_get_target_service(MoString user_name_ptr);

/// 获取 per-packet 的目标服务名（先查 per-request 映射，再回退到 per-user 配置）
MWORKS_EXPORT MoString ingress_get_target_service_for_request(
    MoString user_name_ptr, MoReal request_id);

/// 根据目标服务名决定入口目的地址（负载均衡）
MWORKS_EXPORT void ingress_decide_destination(
    MoString target_service_name_ptr,
    MoReal ip_from, MoInteger port_from, MoInteger pkg_id,
    MoReal payload_size, MoReal timestamp,
    MoReal* ip_to, MoInteger* port_to);

}  // extern "C"
