#include "tools/request_pool.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "tools/random_distributions.hpp"
#include "utils/file.hpp"
#include "utils/json_utils.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {
using hybrisim::util::LoggerFactory;
LoggerFactory logger("RequestPool");
}  // namespace

namespace hybrisim::tools {

SelectionMode parse_selection_mode(const std::string& mode_str) {
  if (mode_str == "round_robin") {
    return SelectionMode::RoundRobin;
  }
  if (mode_str == "random") {
    return SelectionMode::Random;
  }
  const std::string err = "RequestPool: unknown selection mode: " + mode_str;
  panic(err.c_str());
}

/// 从文本内容中逐行解析 JSONL（跳过空行和注释行）。
std::vector<hybrisim::tools::RequestPoolEntry> parse_jsonl(const std::string& text) {
  std::vector<hybrisim::tools::RequestPoolEntry> entries;
  std::istringstream stream(text);
  std::string line;
  while (std::getline(stream, line)) {
    // 去除首尾空白
    auto start = line.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) continue;  // 空行
    auto end = line.find_last_not_of(" \t\r\n");
    line = line.substr(start, end - start + 1);
    if (line.empty() || line[0] == '#') continue;  // 注释行
    try {
      const auto parsed = hybrisim::util::parse_json_strict(line);
      auto payload = std::make_shared<const hybrisim::runtime::PacketPayload>(
          hybrisim::runtime::PacketPayload::from_json(parsed));
      const std::size_t wire_size = payload->wire_size_bytes();
      entries.push_back(hybrisim::tools::RequestPoolEntry{std::move(payload), wire_size});
    } catch (const std::exception& ex) {
      const std::string err = "RequestPool: invalid JSONL entry: " + std::string(ex.what());
      panic(err.c_str());
    }
  }
  return entries;
}

// ============================================================
// RequestPool
// ============================================================

RequestPool::RequestPool(const std::string& pool_id, const PoolConfig& config)
    : pool_id_(pool_id), mode_(config.mode) {
  const std::string text = util::FileHelper::ReadResourceFile(config.jsonl_path);
  entries_ = parse_jsonl(text);
  const std::string load_err = "RequestPool: no valid entries loaded from " + config.jsonl_path;
  HYBRISIM_SAFE_CHECK_CONFIG(!entries_.empty(), load_err.c_str());
  HYBRISIM_INFO_LOG(logger, "RequestPool loaded: id={} path={} entries={} mode={}", pool_id_,
                    config.jsonl_path, entries_.size(),
                    config.mode == SelectionMode::RoundRobin ? "round_robin" : "random");
}

const RequestPoolEntry& RequestPool::entry_for_key(std::uint64_t logical_key,
                                                   std::uint64_t purpose) const {
  HYBRISIM_SAFE_CHECK_INVARIANT(!entries_.empty(),
                                "RequestPool: deterministic selection from an empty pool");
  if (mode_ == SelectionMode::Random) {
    return entries_[hybrisim::tools::random_index_for_key(entries_.size(), logical_key, purpose)];
  }
  const std::uint64_t zero_based_key = logical_key == 0 ? 0 : logical_key - 1;
  return entries_[static_cast<std::size_t>((zero_based_key + purpose) % entries_.size())];
}

std::size_t RequestPool::size() const { return entries_.size(); }

// ============================================================
// RequestPoolStore
// ============================================================

RequestPoolStore& RequestPoolStore::instance() {
  static RequestPoolStore store;
  return store;
}

std::int32_t RequestPoolStore::get_or_create(const PoolConfig& config) {
  std::lock_guard<std::mutex> lock(mutex_);

  // 查找已有池：以 jsonl_path + mode 组合作为唯一键
  const std::string key =
      config.jsonl_path + "|" + (config.mode == SelectionMode::RoundRobin ? "rr" : "rnd");

  auto it = pool_index_.find(key);
  if (it != pool_index_.end()) {
    return it->second;
  }

  // 创建新池
  const std::int32_t handle = static_cast<std::int32_t>(pools_.size());
  pools_.push_back(std::make_unique<RequestPool>(key, config));
  pool_index_[key] = handle;
  HYBRISIM_DEBUG_LOG(logger, "RequestPoolStore: created pool handle={} id={}", handle, key);
  return handle;
}

const RequestPoolEntry& RequestPoolStore::entry_for_key(std::int32_t handle,
                                                        std::uint64_t logical_key,
                                                        std::uint64_t purpose) {
  RequestPool* pool = get(handle);
  const std::string handle_err = "RequestPoolStore: invalid handle " + std::to_string(handle);
  HYBRISIM_SAFE_CHECK_INVARIANT(pool != nullptr, handle_err.c_str());
  return pool->entry_for_key(logical_key, purpose);
}

RequestPool* RequestPoolStore::get(std::int32_t handle) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (handle < 0 || handle >= static_cast<std::int32_t>(pools_.size())) {
    return nullptr;
  }
  return pools_[handle].get();
}

void RequestPoolStore::clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  pools_.clear();
  pool_index_.clear();
}

}  // namespace hybrisim::tools
