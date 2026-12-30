#pragma once

#include <cstdint>

namespace hybrisim::runtime {

struct SimRuntimeConfig {
  std::uint64_t random_seed = 5489ULL;
  std::int32_t runtime_worker_count = 256;
  std::int32_t runtime_max_queued_tasks = 65536;
  std::int32_t packet_fixed_overhead_bytes = 40;
};

SimRuntimeConfig sim_runtime_config();

}  // namespace hybrisim::runtime
