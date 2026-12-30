#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <vector>

#include "utils/export.hpp"

namespace hybrisim::policy {

enum class DistributionKind {
  Uniform,
  Normal,
  Fixed,
  Empirical,
};

// A non-negative scalar distribution. The containing field defines the unit.
// JSON uses value, min/max, mean/stddev, or samples by distribution kind.
struct MWORKS_EXPORT ValueDistributionConfig {
  DistributionKind distribution = DistributionKind::Fixed;
  double mean = 0.0;
  double stddev = 0.0;
  double min = 0.0;
  double max = 0.0;
  std::vector<double> samples;

  double sample_for_key(std::uint64_t logical_key, std::uint64_t purpose) const;
  static ValueDistributionConfig from_json(const nlohmann::json& value, const char* context,
                                           double minimum_value = 0.0);
};

}  // namespace hybrisim::policy
