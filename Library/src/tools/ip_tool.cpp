#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "tools/array_tool.hpp"
#include "tools/ip_tool.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {
using hybrisim::util::LoggerFactory;
LoggerFactory logger("IpTool");

static inline double ipv4_to_real(std::uint32_t a, std::uint32_t b, std::uint32_t c,
                                  std::uint32_t d) {
  const std::uint32_t ip_value = (a << 24) | (b << 16) | (c << 8) | d;
  return static_cast<double>(ip_value);
}

static inline MoBoolean in_subnet_impl(double ip, double subnet_ip, std::int32_t prefix_length) {
  if (prefix_length < 0 || prefix_length > 32) return moFalse;
  if (prefix_length == 0) return moTrue;

  const std::uint64_t ip_long = static_cast<std::uint64_t>(ip);
  const std::uint64_t subnet_ip_long = static_cast<std::uint64_t>(subnet_ip);
  const std::uint64_t mask = (prefix_length == 32)
      ? 0xFFFF'FFFFULL
      : ~(0xFFFF'FFFFULL >> static_cast<unsigned>(prefix_length));
  return (ip_long & mask) == (subnet_ip_long & mask) ? moTrue : moFalse;
}

static inline MoInteger filter_cred_impl(MoReal src_cred, MoReal subnet_ip,
                                         std::int32_t prefix_length, MoReal out_cred,
                                         bool append_unique) {
  const MoInteger src_size = real_array_size(src_cred);
  if (!append_unique) {
    real_array_clear(out_cred);
  }

  for (MoInteger index = 0; index < src_size; ++index) {
    MoReal value = 0;
    if (!real_array_get(src_cred, index, &value)) {
      return -1;
    }

    if (value <= 0.0 || !in_subnet_impl(value, subnet_ip, prefix_length)) {
      continue;
    }

    if (append_unique && real_array_find(out_cred, value) >= 0) {
      continue;
    }

    if (!real_array_append(out_cred, value)) {
      return -1;
    }
  }

  return real_array_size(out_cred);
}
}  // namespace

extern "C" {

MWORKS_EXPORT double ipv4_to_float(const std::int32_t* ips) {
  HYBRISIM_SAFE_CHECK_API(ips != nullptr, "ipv4_to_float: ips is null");
  const double out =
      ipv4_to_real(static_cast<std::uint32_t>(ips[0]), static_cast<std::uint32_t>(ips[1]),
                   static_cast<std::uint32_t>(ips[2]), static_cast<std::uint32_t>(ips[3]));
  HYBRISIM_DEBUG_LOG(logger, "IPv4转换完成: {}.{}.{}.{} -> {}", ips[0], ips[1], ips[2], ips[3],
                     out);
  return out;
}

MWORKS_EXPORT MoBoolean in_subnet(double ip, double subnet_ip, std::int32_t prefix_length) {
  const MoBoolean result = in_subnet_impl(ip, subnet_ip, prefix_length);
  HYBRISIM_DEBUG_LOG(logger, "子网判断完成: ip={} subnet_ip={} prefix_length={} result={}", ip,
                     subnet_ip, prefix_length, result);
  return result;
}

MWORKS_EXPORT MoInteger filter_real_array_cred_in_subnet(MoReal src_cred, MoReal subnet_ip,
                                                         std::int32_t prefix_length,
                                                         MoReal out_cred) {
  HYBRISIM_TRACE_LOG(logger,
                     "cred 子网过滤开始: src_cred={} subnet_ip={} prefix_length={} out_cred={}",
                     src_cred, subnet_ip, prefix_length, out_cred);
  const MoInteger written =
      filter_cred_impl(src_cred, subnet_ip, prefix_length, out_cred, false);
  HYBRISIM_DEBUG_LOG(logger, "cred 子网过滤完成: written={}", written);
  return written;
}

MWORKS_EXPORT MoInteger merge_real_array_cred_in_subnet(MoReal src_cred, MoReal subnet_ip,
                                                        std::int32_t prefix_length,
                                                        MoReal out_cred) {
  HYBRISIM_TRACE_LOG(logger,
                     "cred 子网合并开始: src_cred={} subnet_ip={} prefix_length={} out_cred={}",
                     src_cred, subnet_ip, prefix_length, out_cred);
  const MoInteger written =
      filter_cred_impl(src_cred, subnet_ip, prefix_length, out_cred, true);
  HYBRISIM_DEBUG_LOG(logger, "cred 子网合并完成: written={}", written);
  return written;
}

MWORKS_EXPORT MoBoolean is_ip_in_cred_set(MoReal value, MoReal cred) {
  HYBRISIM_TRACE_LOG(logger, "cred 集合查找开始: value={} cred={}", value, cred);
  const MoBoolean present = real_array_find(cred, value) >= 0 ? moTrue : moFalse;
  HYBRISIM_DEBUG_LOG(logger, "cred 集合查找完成: result={}", present);
  return present;
}

MWORKS_EXPORT MoBoolean validate_cred_in_subnet(MoReal cred, MoReal subnet_ip,
                                                 std::int32_t prefix_length) {
  HYBRISIM_TRACE_LOG(logger, "cred 子网验证开始: cred={} subnet_ip={} prefix_length={}",
                      cred, subnet_ip, prefix_length);
  const MoInteger src_size = real_array_size(cred);
  for (MoInteger index = 0; index < src_size; ++index) {
    MoReal value = 0;
    if (!real_array_get(cred, index, &value)) {
      HYBRISIM_WARN_LOG(logger, "cred 子网验证失败: 无法读取 index={}", index);
      return moFalse;
    }
    if (value <= 0.0 || !in_subnet_impl(value, subnet_ip, prefix_length)) {
      HYBRISIM_DEBUG_LOG(logger, "cred 子网验证: ip={} 不在子网内", value);
      return moFalse;
    }
  }
  HYBRISIM_DEBUG_LOG(logger, "cred 子网验证通过: {} 个IP全部在子网内", src_size);
  return moTrue;
}

MWORKS_EXPORT MoBoolean creds_have_overlap(MoReal cred1, MoReal cred2) {
  HYBRISIM_TRACE_LOG(logger, "cred 重叠检查开始: cred1={} cred2={}", cred1, cred2);
  const MoInteger size1 = real_array_size(cred1);
  const MoInteger size2 = real_array_size(cred2);
  for (MoInteger i = 0; i < size1; ++i) {
    MoReal v1 = 0;
    if (!real_array_get(cred1, i, &v1)) continue;
    for (MoInteger j = 0; j < size2; ++j) {
      MoReal v2 = 0;
      if (!real_array_get(cred2, j, &v2)) continue;
      if (v1 == v2) {
        HYBRISIM_DEBUG_LOG(logger, "cred 重叠检查: 发现重叠 ip={}", v1);
        return moTrue;
      }
    }
  }
  HYBRISIM_DEBUG_LOG(logger, "cred 重叠检查: 无重叠");
  return moFalse;
}

}  // extern "C"
