#include "policy/distribution.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_set>

#include "tools/random_distributions.hpp"
#include "utils/safe_check.hpp"

namespace {

void require_only_keys(const nlohmann::json& value, std::initializer_list<const char*> allowed,
                       const char* context) {
  HYBRISIM_SAFE_CHECK_CONFIG(value.is_object(), context);
  std::unordered_set<std::string> keys;
  keys.reserve(allowed.size());
  for (const char* key : allowed) keys.emplace(key);
  for (const auto& [key, ignored] : value.items()) {
    (void)ignored;
    if (!keys.contains(key)) {
      const std::string message = std::string(context) + ": unknown field '" + key + "'";
      HYBRISIM_SAFE_CHECK_CONFIG(false, message.c_str());
    }
  }
}

}  // namespace

namespace hybrisim::policy {

double ValueDistributionConfig::sample_for_key(std::uint64_t logical_key,
                                               std::uint64_t purpose) const {
  switch (distribution) {
    case DistributionKind::Empirical:
      HYBRISIM_SAFE_CHECK_CONFIG(!samples.empty(),
                                 "ValueDistributionConfig: empirical samples must not be empty");
      return samples[hybrisim::tools::random_index_for_key(samples.size(), logical_key, purpose)];
    case DistributionKind::Normal:
      return hybrisim::tools::random_normal_for_key(mean, min, max, stddev, logical_key, purpose);
    case DistributionKind::Uniform:
      return hybrisim::tools::random_uniform_for_key(min, max, logical_key, purpose);
    case DistributionKind::Fixed:
    default:
      return min;
  }
}

ValueDistributionConfig ValueDistributionConfig::from_json(const nlohmann::json& value,
                                                           const char* context,
                                                           double minimum_value) {
  HYBRISIM_SAFE_CHECK_CONFIG(value.is_object(), context);
  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(minimum_value),
                             "ValueDistributionConfig: minimum value must be finite");

  ValueDistributionConfig result;
  const std::string distribution = value.at("distribution").get<std::string>();
  if (distribution == "fixed") {
    require_only_keys(value, {"distribution", "value"}, context);
    result.distribution = DistributionKind::Fixed;
    result.min = result.max = value.at("value").get<double>();
  } else if (distribution == "uniform") {
    require_only_keys(value, {"distribution", "min", "max"}, context);
    result.distribution = DistributionKind::Uniform;
    result.min = value.at("min").get<double>();
    result.max = value.at("max").get<double>();
  } else if (distribution == "normal") {
    require_only_keys(value, {"distribution", "mean", "stddev", "min", "max"}, context);
    result.distribution = DistributionKind::Normal;
    result.mean = value.at("mean").get<double>();
    result.stddev = value.at("stddev").get<double>();
    result.min = value.at("min").get<double>();
    result.max = value.at("max").get<double>();
  } else if (distribution == "empirical") {
    require_only_keys(value, {"distribution", "samples"}, context);
    result.distribution = DistributionKind::Empirical;
    HYBRISIM_SAFE_CHECK_CONFIG(value.at("samples").is_array() && !value.at("samples").empty(),
                               "ValueDistributionConfig: empirical samples must not be empty");
    result.samples = value.at("samples").get<std::vector<double>>();
    const auto [lo, hi] = std::minmax_element(result.samples.begin(), result.samples.end());
    result.min = *lo;
    result.max = *hi;
  } else {
    HYBRISIM_SAFE_CHECK_CONFIG(
        false,
        "ValueDistributionConfig: distribution must be fixed, uniform, normal, or empirical");
  }

  HYBRISIM_SAFE_CHECK_CONFIG(std::isfinite(result.min) && std::isfinite(result.max) &&
                                 result.min >= minimum_value && result.max >= result.min,
                             "ValueDistributionConfig: distribution bounds are invalid");
  if (result.distribution == DistributionKind::Normal) {
    HYBRISIM_SAFE_CHECK_CONFIG(
        std::isfinite(result.mean) && std::isfinite(result.stddev) && result.stddev > 0.0 &&
            result.mean >= result.min && result.mean <= result.max,
        "ValueDistributionConfig: normal distribution parameters are invalid");
  }
  if (result.distribution == DistributionKind::Empirical) {
    HYBRISIM_SAFE_CHECK_CONFIG(std::all_of(result.samples.begin(), result.samples.end(),
                                           [minimum_value](double sample) {
                                             return std::isfinite(sample) &&
                                                    sample >= minimum_value;
                                           }),
                               "ValueDistributionConfig: empirical samples are invalid");
  }
  return result;
}

}  // namespace hybrisim::policy
