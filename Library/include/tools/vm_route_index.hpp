#pragma once

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::tools {

MWORKS_EXPORT void reset_all_vm_route_indexes();

}  // namespace hybrisim::tools

extern "C" {

MWORKS_EXPORT MoReal vm_route_index_create();
MWORKS_EXPORT MoBoolean vm_route_index_rebuild(
    MoReal cred, MoInteger pod_count, const MoReal* pod_ip_creds,
    const MoInteger* map_ports);
MWORKS_EXPORT MoInteger vm_route_index_find_pod_by_ip(MoReal cred,
                                                       MoReal pod_ip);
MWORKS_EXPORT MoInteger vm_route_index_find_pod_by_map_port(
    MoReal cred, MoInteger map_port);
MWORKS_EXPORT void vm_route_index_destroy(MoReal cred);

}
