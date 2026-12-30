#include <algorithm>
#include <cstdint>
#include <mutex>

#include <string>
#include <string_view>
#include <unordered_map>

#include "tools/array_tool.hpp"
#include "tools/pod_group_lb.hpp"
#include "tools/random_distributions.hpp"
#include "utils/logger.hpp"

namespace {
using hybrisim::util::LoggerFactory;
LoggerFactory logger("PodGroupLb");

constexpr std::uint64_t kPodSelectionPurpose = 0x504F445F53454C45ULL;

std::uint64_t stable_group_hash(std::string_view group_name) {
  // FNV-1a is deliberately used instead of std::hash so replica selection is
  // reproducible across processes, standard-library versions, and platforms.
  std::uint64_t hash = 14695981039346656037ULL;
  for (const char character : group_name) {
    hash ^= static_cast<unsigned char>(character);
    hash *= 1099511628211ULL;
  }
  return hash;
}

struct PodGroupState {
  std::int32_t pod_count = 0;
  std::int32_t rr_index = 0;
  std::string selection_policy = "round_robin";
  bool invalid_policy_warned = false;
};

std::unordered_map<std::string, PodGroupState> g_groups;
std::mutex g_groups_mutex;

PodGroupState& get_or_create_locked(const std::string& name) {
  auto it = g_groups.find(name);
  if (it != g_groups.end()) return it->second;
  auto [inserted, _] = g_groups.emplace(name, PodGroupState{});
  (void)_;
  return inserted->second;
}
}  // namespace

namespace hybrisim::tools {

std::int32_t pod_group_select_pod_for_key(
    const char* group_name_ptr, std::uint64_t logical_key) {
  const std::string group_name =
      group_name_ptr ? std::string(group_name_ptr) : std::string();
  std::lock_guard<std::mutex> lock(g_groups_mutex);
  auto it = g_groups.find(group_name);
  if (it == g_groups.end() || it->second.pod_count <= 0) return 0;
  PodGroupState& state = it->second;
  if (state.selection_policy == "random") {
    return static_cast<std::int32_t>(random_index_for_key(
               static_cast<std::size_t>(state.pod_count), logical_key,
               kPodSelectionPurpose ^ stable_group_hash(group_name))) +
        1;
  }
  if (state.selection_policy != "round_robin" && !state.invalid_policy_warned) {
    HYBRISIM_WARN_LOG(logger, "未知Pod选择策略: {}，降级为round_robin",
                      state.selection_policy);
    state.invalid_policy_warned = true;
  }
  const std::int32_t idx = state.rr_index % state.pod_count;
  state.rr_index = (state.rr_index + 1) % state.pod_count;
  return idx + 1;
}

}  // namespace hybrisim::tools

extern "C" {

MWORKS_EXPORT void pod_group_reset_state() {
  std::lock_guard<std::mutex> lock(g_groups_mutex);
  g_groups.clear();
}

MWORKS_EXPORT void pod_group_update_state(const char* group_name_ptr, std::int32_t pod_count,
                                          double pod_ips_cred) {
  const std::string group_name = group_name_ptr ? std::string(group_name_ptr) : std::string();

  const double* data = nullptr;
  std::int32_t array_size = 0;
  const bool ok = real_array_get_data(pod_ips_cred, &data, &array_size);
  std::lock_guard<std::mutex> lock(g_groups_mutex);
  PodGroupState& state = get_or_create_locked(group_name);
  if (!ok || data == nullptr) {
    state.pod_count = 0;
    HYBRISIM_DEBUG_LOG(logger, "更新Pod分组状态(空): group={}", group_name);
    return;
  }
  const std::int32_t clamped = std::clamp(pod_count, std::int32_t{0}, array_size);
  state.pod_count = clamped;
  if (state.rr_index >= state.pod_count) {
    state.rr_index = 0;
  }
  HYBRISIM_DEBUG_LOG(logger, "更新Pod分组状态: group={} pod_count={}", group_name,
                     state.pod_count);
}

MWORKS_EXPORT std::int32_t pod_group_select_pod(const char* group_name_ptr) {
  const std::string group_name = group_name_ptr ? std::string(group_name_ptr) : std::string();
  std::lock_guard<std::mutex> lock(g_groups_mutex);
  auto it = g_groups.find(group_name);
  if (it == g_groups.end() || it->second.pod_count <= 0) {
    HYBRISIM_DEBUG_LOG(logger, "选择Pod失败: group={} 无可用Pod", group_name);
    return 0;
  }
  PodGroupState& state = it->second;

  std::int32_t idx = 0;
  if (state.selection_policy == "round_robin") {
    idx = state.rr_index % state.pod_count;
    state.rr_index = (state.rr_index + 1) % state.pod_count;
  } else if (state.selection_policy == "random") {
    idx = static_cast<std::int32_t>(
        hybrisim::tools::random_index(static_cast<std::size_t>(state.pod_count)));
  } else {
    // 未知策略，降级为 round_robin
    if (!state.invalid_policy_warned) {
      HYBRISIM_WARN_LOG(logger, "未知Pod选择策略: {}，降级为round_robin",
                        state.selection_policy);
      state.invalid_policy_warned = true;
    }
    idx = state.rr_index % state.pod_count;
    state.rr_index = (state.rr_index + 1) % state.pod_count;
  }

  const std::int32_t out = idx + 1;
  HYBRISIM_DEBUG_LOG(logger, "选择Pod完成: group={} index={} policy={}", group_name, out,
                     state.selection_policy);
  return out;
}

MWORKS_EXPORT void pod_group_set_selection_policy(const char* group_name_ptr,
                                                   const char* policy_ptr) {
  const std::string group_name = group_name_ptr ? std::string(group_name_ptr) : std::string();
  const std::string policy = policy_ptr ? std::string(policy_ptr) : "round_robin";
  std::lock_guard<std::mutex> lock(g_groups_mutex);
  PodGroupState& state = get_or_create_locked(group_name);
  state.selection_policy = policy;
  state.invalid_policy_warned = false;
  HYBRISIM_DEBUG_LOG(logger, "设置Pod选择策略: group={} policy={}", group_name, policy);
}

}  // extern "C"
