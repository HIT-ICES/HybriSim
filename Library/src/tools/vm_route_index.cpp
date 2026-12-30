#include "tools/vm_route_index.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

#include "tools/array_tool.hpp"
#include "utils/common.hpp"
#include "utils/instance_store.hpp"
#include "utils/safe_check.hpp"

namespace {

constexpr std::size_t kMaxVmRouteIndexes = 256;

struct VmRouteIndex {
  std::unordered_map<double, std::int32_t> pod_by_ip;
  std::unordered_map<std::int32_t, std::int32_t> pod_by_map_port;
};

hybrisim::PtrInstanceStore<VmRouteIndex, kMaxVmRouteIndexes> g_store;

VmRouteIndex* get_index(double cred) {
  return g_store.get(static_cast<std::size_t>(cred));
}

}  // namespace

namespace hybrisim::tools {

void reset_all_vm_route_indexes() {
  for (std::size_t slot = 0; slot < kMaxVmRouteIndexes; ++slot) {
    g_store.free(slot);
  }
}

}  // namespace hybrisim::tools

extern "C" {

MWORKS_EXPORT double vm_route_index_create() {
  const std::size_t slot = g_store.alloc();
  if (slot == hybrisim::kInvalidSlot) return -1.0;
  g_store.set(slot, std::make_unique<VmRouteIndex>());
  return static_cast<double>(slot);
}

MWORKS_EXPORT std::int32_t vm_route_index_rebuild(
    double cred, std::int32_t pod_count, const double* pod_ip_creds,
    const std::int32_t* map_ports) {
  VmRouteIndex* index = get_index(cred);
  HYBRISIM_SAFE_CHECK_API(index != nullptr,
                          "VmRouteIndex: invalid index credential");
  HYBRISIM_SAFE_CHECK_API(
      pod_count >= 0 &&
          (pod_count == 0 ||
           (pod_ip_creds != nullptr && map_ports != nullptr)),
      "VmRouteIndex: invalid rebuild input");

  VmRouteIndex rebuilt;
  rebuilt.pod_by_map_port.reserve(static_cast<std::size_t>(pod_count));
  for (std::int32_t pod = 0; pod < pod_count; ++pod) {
    const std::int32_t one_based_pod = pod + 1;
    if (map_ports[pod] <= 0 || map_ports[pod] >= 49152 ||
        !rebuilt.pod_by_map_port.emplace(map_ports[pod], one_based_pod)
             .second) {
      return 0;
    }

    const double* ips = nullptr;
    std::int32_t ip_count = 0;
    if (!real_array_get_data(pod_ip_creds[pod], &ips, &ip_count)) return 0;
    for (std::int32_t i = 0; i < ip_count; ++i) {
      if (ips[i] <= 0.0 ||
          !rebuilt.pod_by_ip.emplace(ips[i], one_based_pod).second) {
        return 0;
      }
    }
  }

  *index = std::move(rebuilt);
  return 1;
}

MWORKS_EXPORT std::int32_t vm_route_index_find_pod_by_ip(double cred,
                                                          double pod_ip) {
  const VmRouteIndex* index = get_index(cred);
  if (!index) return 0;
  const auto it = index->pod_by_ip.find(pod_ip);
  return it == index->pod_by_ip.end() ? 0 : it->second;
}

MWORKS_EXPORT std::int32_t vm_route_index_find_pod_by_map_port(
    double cred, std::int32_t map_port) {
  const VmRouteIndex* index = get_index(cred);
  if (!index) return 0;
  const auto it = index->pod_by_map_port.find(map_port);
  return it == index->pod_by_map_port.end() ? 0 : it->second;
}

MWORKS_EXPORT void vm_route_index_destroy(double cred) {
  g_store.free(static_cast<std::size_t>(cred));
}

}  // extern "C"
