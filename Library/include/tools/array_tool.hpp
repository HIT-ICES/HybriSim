#pragma once

#include <cstddef>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

// 数组配置常量（原 array_config.hpp，仅内部使用）
constexpr std::size_t kMaxArrays = 256;
constexpr std::size_t kDefaultCapacity = 32;


extern "C" {

MWORKS_EXPORT MoInteger int_array_create(MoInteger initial_capacity);
MWORKS_EXPORT void int_array_destroy(MoInteger cred);
MWORKS_EXPORT MoBoolean int_array_append(MoInteger cred, MoInteger value);
MWORKS_EXPORT MoBoolean int_array_get(MoInteger cred, MoInteger index, MoInteger* out_value);
MWORKS_EXPORT MoBoolean int_array_set(MoInteger cred, MoInteger index, MoInteger value);
MWORKS_EXPORT MoInteger int_array_size(MoInteger cred);
MWORKS_EXPORT void int_array_clear(MoInteger cred);
MWORKS_EXPORT MoBoolean int_array_sum(MoInteger cred, MoInteger* out_sum);
MWORKS_EXPORT MoBoolean int_array_sort(MoInteger cred);
MWORKS_EXPORT MoBoolean int_array_sort_desc(MoInteger cred);
MWORKS_EXPORT MoInteger int_array_find(MoInteger cred, MoInteger value);
MWORKS_EXPORT MoBoolean int_array_remove_at(MoInteger cred, MoInteger index);
MWORKS_EXPORT MoBoolean int_array_min(MoInteger cred, MoInteger* out_min);
MWORKS_EXPORT MoBoolean int_array_max(MoInteger cred, MoInteger* out_max);
MWORKS_EXPORT MoBoolean int_array_average(MoInteger cred, MoInteger* out_avg);

MWORKS_EXPORT MoReal real_array_create(MoInteger initial_capacity);
MWORKS_EXPORT void real_array_destroy(MoReal cred);
MWORKS_EXPORT MoBoolean real_array_append(MoReal cred, MoReal value);
MWORKS_EXPORT MoBoolean real_array_get(MoReal cred, MoInteger index, MoReal* out_value);
MWORKS_EXPORT MoBoolean real_array_set(MoReal cred, MoInteger index, MoReal value);
MWORKS_EXPORT MoInteger real_array_size(MoReal cred);
MWORKS_EXPORT void real_array_clear(MoReal cred);
MWORKS_EXPORT MoBoolean real_array_sum(MoReal cred, MoReal* out_sum);
MWORKS_EXPORT MoBoolean real_array_sort(MoReal cred);
MWORKS_EXPORT MoBoolean real_array_sort_desc(MoReal cred);
MWORKS_EXPORT MoInteger real_array_find(MoReal cred, MoReal value);
MWORKS_EXPORT MoBoolean real_array_remove_at(MoReal cred, MoInteger index);
MWORKS_EXPORT MoBoolean real_array_min(MoReal cred, MoReal* out_min);
MWORKS_EXPORT MoBoolean real_array_max(MoReal cred, MoReal* out_max);
MWORKS_EXPORT MoBoolean real_array_average(MoReal cred, MoReal* out_avg);
MWORKS_EXPORT MoBoolean real_array_get_data(MoReal cred, const MoReal** out_data,
                                            MoInteger* out_size);

}
