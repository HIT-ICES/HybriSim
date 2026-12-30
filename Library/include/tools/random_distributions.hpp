#pragma once

#include <cstdint>
#include <cstddef>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::tools {
MWORKS_EXPORT void set_random_seed(std::uint64_t seed);
MWORKS_EXPORT void set_random_thread_stream(std::uint64_t stream_id);
MWORKS_EXPORT std::size_t random_index(std::size_t count);
MWORKS_EXPORT std::size_t random_index_for_key(
    std::size_t count, std::uint64_t logical_key, std::uint64_t purpose);
MWORKS_EXPORT double random_uniform_for_key(
    double lo, double hi, std::uint64_t logical_key, std::uint64_t purpose);
MWORKS_EXPORT double random_normal_for_key(
    double mean, double lo, double hi, double sigma,
    std::uint64_t logical_key, std::uint64_t purpose);
}

extern "C" {

MWORKS_EXPORT void sim_random_set_seed(std::uint64_t seed);

/**
 * @brief 生成指定区间的均匀分布随机数。
 *
 * @param lo 下界。
 * @param hi 上界。
 * @return 生成结果。
 */
MWORKS_EXPORT MoReal sim_rand_uniform(MoReal lo, MoReal hi);

/**
 * @brief 生成指定区间内的正态分布随机数（超界会被截断）。
 *
 * @param mean 均值。
 * @param lo 下界。
 * @param hi 上界。
 * @param sigma 标准差。
 * @return 生成结果。
 */
MWORKS_EXPORT MoReal sim_rand_normal(MoReal mean, MoReal lo, MoReal hi, MoReal sigma);

/**
 * @brief 在给定幅度比例下对值进行随机抖动。
 *
 * @param value 原始值。
 * @param lo 下界。
 * @param hi 上界。
 * @param amp_ratio 抖动幅度比例。
 * @return 抖动后的结果。
 */
MWORKS_EXPORT MoReal sim_jitter(MoReal value, MoReal lo, MoReal hi, MoReal amp_ratio);

}  // extern "C"
