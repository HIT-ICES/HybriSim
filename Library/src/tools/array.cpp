#include <algorithm>
#include <cstdlib>
#include <functional>

#include "mworks/mo_type.h"
#include "tools/array_tool.hpp"

namespace {

template <typename T>
struct BasicArray {
  T* data;
  std::size_t size;
  std::size_t capacity;
};

BasicArray<MoInteger> g_int_arrays[kMaxArrays];
BasicArray<MoReal> g_real_arrays[kMaxArrays];
bool g_int_initialized = false;
bool g_real_initialized = false;

template <typename T>
void ensure_init(BasicArray<T>* arrays, bool& initialized) {
  if (initialized) {
    return;
  }
  for (std::size_t i = 0; i < kMaxArrays; ++i) {
    arrays[i].data = nullptr;
    arrays[i].size = 0;
    arrays[i].capacity = 0;
  }
  initialized = true;
}

template <typename Cred>
bool try_get_slot(Cred cred, std::size_t& slot) {
  if (cred < 0) {
    return false;
  }
  slot = static_cast<std::size_t>(cred);
  return slot < kMaxArrays;
}

template <typename T>
std::size_t find_free_slot(const BasicArray<T>* arrays) {
  for (std::size_t i = 0; i < kMaxArrays; ++i) {
    if (arrays[i].data == nullptr) {
      return i;
    }
  }
  return static_cast<std::size_t>(-1);
}

template <typename T>
bool reserve_array(BasicArray<T>* array, std::size_t new_capacity) {
  if (new_capacity <= array->capacity) {
    return true;
  }

  T* new_data = static_cast<T*>(std::realloc(array->data, new_capacity * sizeof(T)));
  if (new_data == nullptr) {
    return false;
  }

  array->data = new_data;
  array->capacity = new_capacity;
  return true;
}

template <typename T>
void destroy_array(BasicArray<T>* array) {
  if (array->data != nullptr) {
    std::free(array->data);
    array->data = nullptr;
  }
  array->size = 0;
  array->capacity = 0;
}

template <typename Cred, typename T>
BasicArray<T>* get_existing_array(BasicArray<T>* arrays, bool& initialized, Cred cred) {
  ensure_init(arrays, initialized);

  std::size_t slot = 0;
  if (!try_get_slot(cred, slot)) {
    return nullptr;
  }

  BasicArray<T>* array = &arrays[slot];
  if (array->data == nullptr) {
    return nullptr;
  }
  return array;
}

template <typename T>
bool append_value(BasicArray<T>* array, T value) {
  if (array->size >= array->capacity) {
    const std::size_t next_capacity =
        array->capacity == 0 ? kDefaultCapacity : array->capacity * 2;
    if (!reserve_array(array, next_capacity)) {
      return false;
    }
  }

  array->data[array->size] = value;
  array->size += 1;
  return true;
}

template <typename T>
bool get_value(BasicArray<T>* array, MoInteger index, T* out_value) {
  if (out_value == nullptr || index < 0 || static_cast<std::size_t>(index) >= array->size) {
    return false;
  }

  *out_value = array->data[static_cast<std::size_t>(index)];
  return true;
}

template <typename T>
bool set_value(BasicArray<T>* array, MoInteger index, T value) {
  if (index < 0 || static_cast<std::size_t>(index) >= array->size) {
    return false;
  }

  array->data[static_cast<std::size_t>(index)] = value;
  return true;
}

template <typename T>
T sum_values(const BasicArray<T>* array) {
  T sum = 0;
  for (std::size_t i = 0; i < array->size; ++i) {
    sum += array->data[i];
  }
  return sum;
}

template <typename T>
MoInteger find_value(const BasicArray<T>* array, T value) {
  for (std::size_t i = 0; i < array->size; ++i) {
    if (array->data[i] == value) {
      return static_cast<MoInteger>(i);
    }
  }
  return -1;
}

template <typename T>
bool remove_at(BasicArray<T>* array, MoInteger index) {
  if (index < 0 || static_cast<std::size_t>(index) >= array->size) {
    return false;
  }

  const std::size_t idx = static_cast<std::size_t>(index);
  for (std::size_t i = idx; i + 1 < array->size; ++i) {
    array->data[i] = array->data[i + 1];
  }
  array->size -= 1;
  return true;
}

template <typename T>
bool min_value(const BasicArray<T>* array, T* out_value) {
  if (out_value == nullptr || array->size == 0) {
    return false;
  }

  T current = array->data[0];
  for (std::size_t i = 1; i < array->size; ++i) {
    if (array->data[i] < current) {
      current = array->data[i];
    }
  }

  *out_value = current;
  return true;
}

template <typename T>
bool max_value(const BasicArray<T>* array, T* out_value) {
  if (out_value == nullptr || array->size == 0) {
    return false;
  }

  T current = array->data[0];
  for (std::size_t i = 1; i < array->size; ++i) {
    if (array->data[i] > current) {
      current = array->data[i];
    }
  }

  *out_value = current;
  return true;
}

template <typename T>
bool average_value(const BasicArray<T>* array, T* out_value) {
  if (out_value == nullptr || array->size == 0) {
    return false;
  }

  *out_value = sum_values(array) / static_cast<T>(array->size);
  return true;
}

template <typename T>
bool create_array(BasicArray<T>* arrays, bool& initialized, MoInteger initial_capacity,
                  std::size_t& slot) {
  ensure_init(arrays, initialized);

  slot = find_free_slot(arrays);
  if (slot == static_cast<std::size_t>(-1)) {
    return false;
  }

  const std::size_t capacity =
      initial_capacity <= 0 ? kDefaultCapacity : static_cast<std::size_t>(initial_capacity);
  arrays[slot].data = static_cast<T*>(std::malloc(capacity * sizeof(T)));
  if (arrays[slot].data == nullptr) {
    return false;
  }

  arrays[slot].size = 0;
  arrays[slot].capacity = capacity;
  return true;
}

}  // namespace

// clang-format off
#define DEFINE_ARRAY_FUNCTIONS(PREFIX, CRED_TYPE, VALUE_TYPE, ARRAYS, INIT_FLAG)  \
                                                                                   \
  MWORKS_EXPORT CRED_TYPE PREFIX##_create(MoInteger initial_capacity) {            \
    std::size_t slot = 0;                                                          \
    if (!create_array(ARRAYS, INIT_FLAG, initial_capacity, slot)) {                \
      return -1;                                                                   \
    }                                                                              \
    return static_cast<CRED_TYPE>(slot);                                           \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT void PREFIX##_destroy(CRED_TYPE cred) {                            \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return;                                                                      \
    }                                                                              \
    destroy_array(array);                                                          \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_append(CRED_TYPE cred, VALUE_TYPE value) {      \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return append_value(array, value) ? moTrue : moFalse;                         \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_get(CRED_TYPE cred, MoInteger index,            \
                                       VALUE_TYPE* out_value) {                    \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return get_value(array, index, out_value) ? moTrue : moFalse;                 \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_set(CRED_TYPE cred, MoInteger index,            \
                                       VALUE_TYPE value) {                         \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return set_value(array, index, value) ? moTrue : moFalse;                     \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoInteger PREFIX##_size(CRED_TYPE cred) {                          \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return 0;                                                                    \
    }                                                                              \
    return static_cast<MoInteger>(array->size);                                    \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT void PREFIX##_clear(CRED_TYPE cred) {                              \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return;                                                                      \
    }                                                                              \
    array->size = 0;                                                               \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_sum(CRED_TYPE cred, VALUE_TYPE* out_sum) {      \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr || out_sum == nullptr) {                                  \
      return moFalse;                                                              \
    }                                                                              \
    *out_sum = sum_values(array);                                                  \
    return moTrue;                                                                 \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_sort(CRED_TYPE cred) {                          \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    std::sort(array->data, array->data + array->size);                             \
    return moTrue;                                                                 \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_sort_desc(CRED_TYPE cred) {                     \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    std::sort(array->data, array->data + array->size,                              \
              std::greater<VALUE_TYPE>{});                                         \
    return moTrue;                                                                 \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoInteger PREFIX##_find(CRED_TYPE cred, VALUE_TYPE value) {        \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return -1;                                                                   \
    }                                                                              \
    return find_value(array, value);                                               \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_remove_at(CRED_TYPE cred, MoInteger index) {    \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return remove_at(array, index) ? moTrue : moFalse;                            \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_min(CRED_TYPE cred, VALUE_TYPE* out_min) {      \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return min_value(array, out_min) ? moTrue : moFalse;                          \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_max(CRED_TYPE cred, VALUE_TYPE* out_max) {      \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return max_value(array, out_max) ? moTrue : moFalse;                          \
  }                                                                                \
                                                                                   \
  MWORKS_EXPORT MoBoolean PREFIX##_average(CRED_TYPE cred, VALUE_TYPE* out_avg) {  \
    BasicArray<VALUE_TYPE>* array = get_existing_array(ARRAYS, INIT_FLAG, cred);   \
    if (array == nullptr) {                                                        \
      return moFalse;                                                              \
    }                                                                              \
    return average_value(array, out_avg) ? moTrue : moFalse;                      \
  }
// clang-format on

extern "C" {

DEFINE_ARRAY_FUNCTIONS(int_array, MoInteger, MoInteger, g_int_arrays, g_int_initialized)
DEFINE_ARRAY_FUNCTIONS(real_array, MoReal, MoReal, g_real_arrays, g_real_initialized)

MWORKS_EXPORT MoBoolean real_array_get_data(MoReal cred, const MoReal** out_data,
                                            MoInteger* out_size) {
  if (out_data == nullptr || out_size == nullptr) {
    return moFalse;
  }
  BasicArray<MoReal>* array = get_existing_array(g_real_arrays, g_real_initialized, cred);
  if (array == nullptr || array->data == nullptr) {
    *out_data = nullptr;
    *out_size = 0;
    return moFalse;
  }
  *out_data = array->data;
  *out_size = static_cast<MoInteger>(array->size);
  return moTrue;
}

}  // extern "C"
