#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "bridge/bridge_client.hpp"
#include "mworks/mo_type.h"
#include "policy/pod_policy.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

class HybridPodRuntime;

void register_scenario_bridge_runtime(const std::string& pod_group_name,
                                      const policy::PodRuntimeConfig& config,
                                      HybridPodRuntime* runtime);
void unregister_scenario_bridge_runtime(const std::string& pod_group_name,
                                        HybridPodRuntime* runtime) noexcept;

[[nodiscard]] bool submit_scenario_bridge_execute(
    const std::string& pod_group_name, std::uint32_t local_replica, bridge::ExecuteRequest request,
    bridge::BridgeClient::ExecuteCompletion completion, std::uint64_t* correlation_id);
[[nodiscard]] bool cancel_scenario_bridge_execute(std::uint64_t correlation_id,
                                                  bridge::Cancel reason) noexcept;
[[nodiscard]] bool complete_scenario_bridge_intercept(std::uint64_t correlation_id,
                                                      bridge::CompleteIntercept result) noexcept;

[[nodiscard]] bridge::ClientDiagnostics scenario_bridge_diagnostics() noexcept;
void reset_scenario_bridge() noexcept;

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT void scenario_bridge_get_diagnostics(
    MoInteger* state, MoReal* session_id, MoInteger* execute_active, MoReal* execute_submitted,
    MoReal* execute_completed, MoReal* intercept_received, MoReal* intercept_completed,
    MoReal* protocol_failures, MoInteger* completion_pending, MoReal* execute_rtt_ms_total,
    MoReal* execute_rtt_ms_max, MoReal* agent_queue_ms_total, MoReal* agent_queue_ms_max,
    MoReal* agent_connect_ms_total, MoReal* agent_connect_ms_max, MoReal* agent_transfer_ms_total,
    MoReal* agent_transfer_ms_max, MoReal* intercept_turnaround_ms_total,
    MoReal* intercept_turnaround_ms_max, MoReal* bytes_sent, MoReal* bytes_received,
    MoReal* frames_sent, MoReal* frames_received, MoReal* iocp_wakeups,
    MoReal* send_queue_rejections);
}
