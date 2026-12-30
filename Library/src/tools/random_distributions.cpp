#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "tools/random_distributions.hpp"

namespace {

std::atomic<std::uint64_t> base_seed{5489ULL};
std::atomic<std::uint64_t> seed_generation{1};

struct ThreadRandomState {
  std::uint64_t stream_id = 0;
  std::uint64_t counter = 0;
  std::uint64_t generation = 0;
};

thread_local ThreadRandomState thread_random_state;

std::uint64_t mix64(std::uint64_t value) {
  value += 0x9E3779B97F4A7C15ULL;
  value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
  return value ^ (value >> 31U);
}

std::uint64_t next_random_bits() {
  const std::uint64_t generation =
      seed_generation.load(std::memory_order_acquire);
  if (thread_random_state.generation != generation) {
    thread_random_state.counter = 0;
    thread_random_state.generation = generation;
  }
  const std::uint64_t sequence = thread_random_state.counter++;
  const std::uint64_t stream_seed =
      base_seed.load(std::memory_order_relaxed) ^
      mix64(thread_random_state.stream_id);
  return mix64(stream_seed + sequence);
}

std::uint64_t random_bits_for_key(std::uint64_t logical_key,
                                  std::uint64_t purpose,
                                  std::uint64_t attempt = 0) {
  const std::uint64_t seed = base_seed.load(std::memory_order_relaxed);
  return mix64(seed ^ mix64(logical_key) ^ mix64(purpose) ^ mix64(attempt));
}

double uniform_open_01() {
  constexpr double kScale = 1.0 / 9007199254740992.0;
  const std::uint64_t mantissa = next_random_bits() >> 11U;
  return (static_cast<double>(mantissa) + 0.5) * kScale;
}

double uniform_open_01_for_key(std::uint64_t logical_key,
                               std::uint64_t purpose) {
  constexpr double kScale = 1.0 / 9007199254740992.0;
  const std::uint64_t mantissa =
      random_bits_for_key(logical_key, purpose) >> 11U;
  return (static_cast<double>(mantissa) + 0.5) * kScale;
}

void order_bounds(double& first, double& second) {
  if (first > second) std::swap(first, second);
}

double normal_cdf(double value) {
  constexpr double kInvSqrt2 = 0.707106781186547524400844362104849039;
  return 0.5 * std::erfc(-value * kInvSqrt2);
}

// Peter J. Acklam's inverse-normal approximation.
double inverse_normal_cdf(double probability) {
  constexpr double a1 = -3.969683028665376e+01;
  constexpr double a2 = 2.209460984245205e+02;
  constexpr double a3 = -2.759285104469687e+02;
  constexpr double a4 = 1.383577518672690e+02;
  constexpr double a5 = -3.066479806614716e+01;
  constexpr double a6 = 2.506628277459239e+00;
  constexpr double b1 = -5.447609879822406e+01;
  constexpr double b2 = 1.615858368580409e+02;
  constexpr double b3 = -1.556989798598866e+02;
  constexpr double b4 = 6.680131188771972e+01;
  constexpr double b5 = -1.328068155288572e+01;
  constexpr double c1 = -7.784894002430293e-03;
  constexpr double c2 = -3.223964580411365e-01;
  constexpr double c3 = -2.400758277161838e+00;
  constexpr double c4 = -2.549732539343734e+00;
  constexpr double c5 = 4.374664141464968e+00;
  constexpr double c6 = 2.938163982698783e+00;
  constexpr double d1 = 7.784695709041462e-03;
  constexpr double d2 = 3.224671290700398e-01;
  constexpr double d3 = 2.445134137142996e+00;
  constexpr double d4 = 3.754408661907416e+00;
  constexpr double kLow = 0.02425;
  constexpr double kHigh = 1.0 - kLow;

  const double p = std::clamp(
      probability, std::numeric_limits<double>::min(),
      std::nextafter(1.0, 0.0));
  if (p < kLow) {
    const double q = std::sqrt(-2.0 * std::log(p));
    return (((((c1 * q + c2) * q + c3) * q + c4) * q + c5) * q + c6) /
           ((((d1 * q + d2) * q + d3) * q + d4) * q + 1.0);
  }
  if (p <= kHigh) {
    const double q = p - 0.5;
    const double r = q * q;
    return (((((a1 * r + a2) * r + a3) * r + a4) * r + a5) * r + a6) * q /
           (((((b1 * r + b2) * r + b3) * r + b4) * r + b5) * r + 1.0);
  }
  const double q = std::sqrt(-2.0 * std::log(1.0 - p));
  return -(((((c1 * q + c2) * q + c3) * q + c4) * q + c5) * q + c6) /
         ((((d1 * q + d2) * q + d3) * q + d4) * q + 1.0);
}

struct TruncationCache {
  double mean = std::numeric_limits<double>::quiet_NaN();
  double lo = 0.0;
  double hi = 0.0;
  double sigma = 0.0;
  double alpha = 0.0;
  double beta = 0.0;
};

std::pair<double, double> truncation_bounds(
    double mean, double lo, double hi, double sigma) {
  static thread_local TruncationCache cache;
  if (cache.mean != mean || cache.lo != lo || cache.hi != hi ||
      cache.sigma != sigma) {
    cache.mean = mean;
    cache.lo = lo;
    cache.hi = hi;
    cache.sigma = sigma;
    cache.alpha = normal_cdf((lo - mean) / sigma);
    cache.beta = normal_cdf((hi - mean) / sigma);
  }
  return {cache.alpha, cache.beta};
}

}  // namespace

namespace hybrisim::tools {

void set_random_seed(std::uint64_t seed) {
  base_seed.store(seed, std::memory_order_relaxed);
  seed_generation.fetch_add(1, std::memory_order_release);
}

void set_random_thread_stream(std::uint64_t stream_id) {
  thread_random_state.stream_id = stream_id;
  thread_random_state.counter = 0;
  thread_random_state.generation =
      seed_generation.load(std::memory_order_acquire);
}

std::size_t random_index(std::size_t count) {
  if (count <= 1) return 0;
  const auto bound = static_cast<std::uint64_t>(count);
  const std::uint64_t threshold = (std::uint64_t{0} - bound) % bound;
  std::uint64_t value = next_random_bits();
  while (value < threshold) value = next_random_bits();
  return static_cast<std::size_t>(value % bound);
}

std::size_t random_index_for_key(std::size_t count,
                                 std::uint64_t logical_key,
                                 std::uint64_t purpose) {
  if (count <= 1) return 0;
  const auto bound = static_cast<std::uint64_t>(count);
  const std::uint64_t threshold = (std::uint64_t{0} - bound) % bound;
  std::uint64_t attempt = 0;
  std::uint64_t value =
      random_bits_for_key(logical_key, purpose, attempt);
  while (value < threshold) {
    value = random_bits_for_key(logical_key, purpose, ++attempt);
  }
  return static_cast<std::size_t>(value % bound);
}

double random_uniform_for_key(double lo, double hi,
                              std::uint64_t logical_key,
                              std::uint64_t purpose) {
  order_bounds(lo, hi);
  if (lo == hi) return lo;
  return lo + (hi - lo) * uniform_open_01_for_key(logical_key, purpose);
}

double random_normal_for_key(double mean, double lo, double hi, double sigma,
                             std::uint64_t logical_key,
                             std::uint64_t purpose) {
  order_bounds(lo, hi);
  if (lo == hi) return lo;
  if (!(sigma > 0.0)) {
    return random_uniform_for_key(lo, hi, logical_key, purpose);
  }
  const auto [alpha, beta] = truncation_bounds(mean, lo, hi, sigma);
  if (!(beta > alpha)) return std::clamp(mean, lo, hi);
  const double probability = alpha + (beta - alpha) *
      uniform_open_01_for_key(logical_key, purpose);
  return std::clamp(
      mean + sigma * inverse_normal_cdf(probability), lo, hi);
}

}  // namespace hybrisim::tools

extern "C" {

MWORKS_EXPORT void sim_random_set_seed(std::uint64_t seed) {
  hybrisim::tools::set_random_seed(seed);
}

MWORKS_EXPORT double sim_rand_uniform(double lo, double hi) {
  order_bounds(lo, hi);
  if (lo == hi) return lo;
  return lo + (hi - lo) * uniform_open_01();
}

MWORKS_EXPORT double sim_rand_normal(double mean, double lo, double hi, double sigma) {
  order_bounds(lo, hi);
  if (lo == hi) return lo;
  if (!(sigma > 0.0)) return sim_rand_uniform(lo, hi);

  const auto [alpha, beta] = truncation_bounds(mean, lo, hi, sigma);
  if (!(beta > alpha)) return std::clamp(mean, lo, hi);

  const double probability = alpha + (beta - alpha) * uniform_open_01();
  return std::clamp(
      mean + sigma * inverse_normal_cdf(probability), lo, hi);
}

MWORKS_EXPORT double sim_jitter(double value, double lo, double hi, double amp_ratio) {
  order_bounds(lo, hi);
  if (lo == hi) return lo;
  const double amplitude = (hi - lo) * std::abs(amp_ratio);
  const double delta = (uniform_open_01() * 2.0 - 1.0) * amplitude;
  return std::clamp(value + delta, lo, hi);
}

}  // extern "C"
