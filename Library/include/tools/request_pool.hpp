#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "runtime/packet_payload.hpp"
#include "utils/export.hpp"

namespace hybrisim::tools {

/// 请求池条目选取策略
enum class SelectionMode {
  RoundRobin,
  Random,
};

/**
 * @brief 将字符串解析为 SelectionMode。
 *
 * 规范值为 "round_robin"、"random"。旧别名 "RoundRobin"、"Random"
 * 仍可读取，但会输出弃用告警。
 * 未知值将作为配置错误触发 panic。
 *
 * @param mode_str 模式字符串
 * @return 对应的 SelectionMode 枚举值
 */
SelectionMode parse_selection_mode(const std::string& mode_str);

/// 请求池配置
struct PoolConfig {
  std::string jsonl_path;  ///< JSONL 文件路径（相对于 resources 目录）
  SelectionMode mode = SelectionMode::RoundRobin;
};

struct RequestPoolEntry {
  /// 池加载时预构造的 payload 模板（不可变，发射时可零拷贝共享注册）。
  std::shared_ptr<const hybrisim::runtime::PacketPayload> payload;
  /// 不含场景固定协议开销的 wire size；避免热路径重复解析 header JSON。
  std::size_t payload_wire_size_bytes = 0;
};

/**
 * @brief 通用请求池 —— 启动时解析 JSONL，并按稳定逻辑键选择条目。
 */
class RequestPool {
 public:
  /**
   * @brief 构造并加载 JSONL 数据。
   * @param pool_id  池标识（用于日志）。
   * @param config   池配置。
   */
  RequestPool(const std::string& pool_id, const PoolConfig& config);

  const RequestPoolEntry& entry_for_key(std::uint64_t logical_key,
                                        std::uint64_t purpose) const;

  /// 池中条目总数。
  std::size_t size() const;

  /// 池标识。
  const std::string& pool_id() const { return pool_id_; }

 private:
  std::string pool_id_;
  std::vector<RequestPoolEntry> entries_;
  SelectionMode mode_;
};

/**
 * @brief 全局请求池仓库 —— 按 integer handle 管理多个 RequestPool 实例。
 *
 * 运行时策略只保存 integer handle，实际选择由逻辑请求键驱动。
 */
class MWORKS_EXPORT RequestPoolStore {
 public:
  static RequestPoolStore& instance();

  /**
   * @brief 获取或创建一个请求池。
   * @param config 池配置。
   * @return 池 handle（≥0），可用于后续 entry_for_key() / get() 调用。
   */
  std::int32_t get_or_create(const PoolConfig& config);

  const RequestPoolEntry& entry_for_key(std::int32_t handle,
                                        std::uint64_t logical_key,
                                        std::uint64_t purpose);

  /**
   * @brief 按 handle 获取池指针。
   * @return 池指针，handle 无效时返回 nullptr。
   */
  RequestPool* get(std::int32_t handle);

  /// Release all scenario-owned pools and restart handle allocation at zero.
  void clear();

 private:
  std::vector<std::unique_ptr<RequestPool>> pools_;
  std::unordered_map<std::string, std::int32_t> pool_index_;
  std::mutex mutex_;
};

}  // namespace hybrisim::tools
