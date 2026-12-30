#include "utils/export.hpp"
#include "utils/c_api_guard.hpp"
#include "utils/file.hpp"
#include "tools/request_pool.hpp"
#include "runtime/packet_record_store.hpp"
#include "runtime/global_thread_pool.hpp"
#include "runtime/hybrid_pod_runtime.hpp"
#include "runtime/scenario_bridge.hpp"
#include "runtime/packet_data_store.hpp"
#include "runtime/sim_runtime_config.hpp"
#include "runtime/user_runtime.hpp"
#include "network/nat_table.hpp"
#include "network/net_queue.hpp"
#include "network/virtual_net_queue.hpp"
#include "tools/random_distributions.hpp"
#include "tools/statistics.hpp"
#include "tools/vm_route_index.hpp"
#include "policy/sidecar_dispatch_policy.hpp"
#include "policy/policy_validation.hpp"
#include "tools/pod_group_lb.hpp"
#include "utils/uuid.hpp"
#include "utils/panic.hpp"

#include <string>

extern "C" {

MWORKS_EXPORT void config_set_scenario_dir(const char* dir) {
  return hybrisim::util::guard_c_api("config_set_scenario_dir failed", [&] {
    // Recover the previous scenario even after an aborted Modelica run.  Stop
    // producers first, drain workers, release queue/record ownership, then flush
    // old-scenario stores before changing the resource generation.
    hybrisim::runtime::reset_all_user_runtimes();
    hybrisim::runtime::reset_scenario_bridge();
    hybrisim::runtime::begin_all_hybrid_pod_runtime_shutdown();
    hybrisim::runtime::reset_all_hybrid_pod_runtimes();
    hybrisim::runtime::reset_global_thread_pools();
    hybrisim::network::reset_all_nat_tables();
    hybrisim::network::reset_all_net_queues();
    hybrisim::network::reset_all_virtual_net_queues();
    hybrisim::runtime::reset_packet_record_store();
    if (!stats_flush_all()) {
      panic("Scenario reset aborted: statistics persistence failed; retained data must be retried");
    }
    packet_data_flush_all();
    hybrisim::tools::RequestPoolStore::instance().clear();
    sidecar_reset_state();
    pod_group_reset_state();
    hybrisim::tools::reset_all_vm_route_indexes();
    hybrisim::reset_packet_uuids();

    hybrisim::util::FileHelper::SetScenarioDir(std::string(dir ? dir : "default"));
    hybrisim::policy::validate_scenario_policy_ports();
    sim_random_set_seed(hybrisim::runtime::sim_runtime_config().random_seed);
  });
}

}  // extern "C"
