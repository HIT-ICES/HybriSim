#include "runtime/packet_data_store.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "runtime/packet_payload.hpp"
#include "utils/file.hpp"
#include "utils/safe_check.hpp"
#include "utils/logger.hpp"
#include "utils/uuid.hpp"

namespace {

using hybrisim::util::FileHelper;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("PacketDataStore");

// --------------- 数据结构 ---------------

struct PacketKey {
  double uuid;

  bool operator==(const PacketKey& other) const {
    return uuid == other.uuid;
  }
};

struct PacketKeyHash {
  std::size_t operator()(const PacketKey& k) const {
    std::uint64_t bits;
    std::memcpy(&bits, &k.uuid, sizeof(bits));
    return std::hash<std::uint64_t>{}(bits);
  }
};

struct PacketEntry {
  // 存储解析后的结构体而非 JSON 文本：热路径注册/读取均为零序列化。
  // 文本形式仅在后台落盘（dump）或兼容 C API（parse）时才产生。
  std::shared_ptr<const hybrisim::runtime::PacketPayload> payload;
  bool used = false;     // Payload has been read and is eligible for persistence.
  bool flushed = false;  // The current entry has already been persisted once.
  bool queued_for_flush = false;
};

// --------------- 全局状态 ---------------

std::unordered_map<PacketKey, PacketEntry, PacketKeyHash> g_packet_json;
std::vector<PacketKey> g_dirty_packet_keys;
std::mutex g_packet_json_mutex;
std::mutex g_flush_io_mutex;

// --------------- 配置 ---------------

constexpr const char* kDefaultConfigFile = "policy/packet_data_policy.json";

struct FlushConfig {
  double flush_interval_s = 0.0;    // 0 = 不自动落盘
  std::string flush_directory = "logs/";
};

FlushConfig load_flush_config() {
  FlushConfig cfg;
  try {
    const nlohmann::json root = FileHelper::ReadResourceJson(kDefaultConfigFile);
    cfg.flush_interval_s = root.value("flush_interval_s", 0.0);
    cfg.flush_directory = root.value("flush_directory", "logs/");
  } catch (...) {
    // 配置文件读取失败时使用默认值，不中断仿真
    HYBRISIM_WARN_LOG(logger, "读取落盘配置失败，使用默认值（不自动落盘）");
  }
  return cfg;
}

const FlushConfig& get_flush_config() {
  static std::mutex cache_mutex;
  static std::uint64_t cached_generation =
      std::numeric_limits<std::uint64_t>::max();
  static FlushConfig config;
  const std::uint64_t generation = FileHelper::GetScenarioGeneration();
  std::lock_guard<std::mutex> lock(cache_mutex);
  if (cached_generation != generation) {
    config = load_flush_config();
    cached_generation = generation;
  }
  return config;
}

// --------------- 辅助函数 ---------------

std::string generate_timestamp_filename() {
  const auto now = std::chrono::system_clock::now();
  const auto time_t_now = std::chrono::system_clock::to_time_t(now);
  struct tm tm_buf;
#ifdef _WIN32
  localtime_s(&tm_buf, &time_t_now);
#else
  localtime_r(&time_t_now, &tm_buf);
#endif
  char buf[64];
  std::strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", &tm_buf);

  // 添加毫秒部分
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now.time_since_epoch()) %
                  1000;
  std::ostringstream oss;
  oss << buf << "_" << std::setfill('0') << std::setw(3) << ms.count();
  return oss.str();
}

void mark_entry_used_locked(const PacketKey& key, PacketEntry& entry) {
  entry.used = true;
  if (!entry.flushed && !entry.queued_for_flush) {
    entry.queued_for_flush = true;
    g_dirty_packet_keys.push_back(key);
  }
}

using FlushEntry =
    std::pair<PacketKey,
              std::shared_ptr<const hybrisim::runtime::PacketPayload>>;

void requeue_flush_entries(const std::vector<FlushEntry>& entries) {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  for (const auto& [key, payload] : entries) {
    const auto it = g_packet_json.find(key);
    if (it != g_packet_json.end() && it->second.payload == payload &&
        it->second.used && !it->second.flushed &&
        !it->second.queued_for_flush) {
      it->second.queued_for_flush = true;
      g_dirty_packet_keys.push_back(key);
    }
  }
}

void do_flush_impl() {
  std::lock_guard<std::mutex> flush_lock(g_flush_io_mutex);
  std::vector<FlushEntry> entries_to_flush;

  {
    std::lock_guard<std::mutex> lock(g_packet_json_mutex);
    std::vector<PacketKey> dirty_keys;
    dirty_keys.swap(g_dirty_packet_keys);
    entries_to_flush.reserve(dirty_keys.size());
    for (const PacketKey& key : dirty_keys) {
      const auto it = g_packet_json.find(key);
      if (it == g_packet_json.end()) continue;
      PacketEntry& entry = it->second;
      entry.queued_for_flush = false;
      if (entry.used && !entry.flushed) {
        entries_to_flush.emplace_back(key, entry.payload);
      }
    }
  }

  if (entries_to_flush.empty()) {
    HYBRISIM_DEBUG_LOG(logger, "落盘：没有已使用的条目需要写入");
    return;
  }

  // 确保输出目录存在
  const auto& cfg = get_flush_config();
  namespace fs = std::filesystem;
  fs::path flush_dir(cfg.flush_directory);
  if (!flush_dir.empty() && !fs::exists(flush_dir)) {
    std::error_code ec;
    fs::create_directories(flush_dir, ec);
    if (ec) {
      logger.error("落盘：无法创建输出目录 '{}'", cfg.flush_directory);
      requeue_flush_entries(entries_to_flush);
      return;
    }
  }

  // 写入 JSONL 文件
  const fs::path output_path = flush_dir / ("packet_data_" + generate_timestamp_filename() + ".jsonl");
  std::ofstream out(output_path, std::ios::app);
  if (!out.good()) {
    logger.error("落盘：无法打开输出文件 '{}'", output_path.string());
    requeue_flush_entries(entries_to_flush);
    return;
  }

  for (const auto& [key, payload] : entries_to_flush) {
    // 每行一个 JSON 对象：{ "uuid": ..., "data": ... }
    // 序列化仅在落盘时发生，不在包处理热路径上
    out << "{\"uuid\":" << key.uuid << ",\"data\":" << payload->dump() << "}\n";
  }

  out.close();
  if (!out.good()) {
    logger.error("落盘：写入文件失败 '{}'", output_path.string());
    requeue_flush_entries(entries_to_flush);
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_packet_json_mutex);
    for (const auto& [key, payload] : entries_to_flush) {
      const auto it = g_packet_json.find(key);
      if (it != g_packet_json.end() && it->second.payload == payload) {
        it->second.flushed = true;
      }
    }
  }
  HYBRISIM_INFO_LOG(logger, "落盘完成：写入 {} 条记录到 {}", entries_to_flush.size(), output_path.string());
}

class PacketFlushWorker {
 public:
  ~PacketFlushWorker() { stop(); }

  void start_if_needed(double interval_s) {
    if (interval_s <= 0.0) return;
    std::thread completed;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (running_) return;
      if (thread_.joinable()) completed = std::move(thread_);
    }
    if (completed.joinable()) completed.join();
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (running_) return;
      stop_requested_ = false;
      try {
        thread_ = std::thread([this, interval_s]() { run(interval_s); });
        running_ = true;
      } catch (...) {
        running_ = false;
        throw;
      }
    }
  }

  void stop() {
    std::thread worker;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_requested_ = true;
      cv_.notify_all();
      if (thread_.joinable()) worker = std::move(thread_);
    }
    if (worker.joinable()) worker.join();
  }

  bool running() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
  }

 private:
  void run(double interval_s) {
    const auto interval = std::chrono::duration<double>(interval_s);
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_requested_) {
      if (cv_.wait_for(lock, interval,
                       [this]() { return stop_requested_; })) {
        break;
      }
      lock.unlock();
      do_flush_impl();
      lock.lock();
    }
    lock.unlock();
    do_flush_impl();
    lock.lock();
    running_ = false;
  }

  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::thread thread_;
  bool running_ = false;
  bool stop_requested_ = false;
};

PacketFlushWorker& packet_flush_worker() {
  // Deliberately avoid a function-static std::thread destructor: on Windows a
  // DLL static destructor runs under the loader lock, where joining a worker
  // deadlocks.  ScenarioConfig/PacketData.FlushAll owns the explicit stop/join
  // lifecycle; the process may reclaim this tiny control object at final exit.
  static PacketFlushWorker* worker = new PacketFlushWorker();
  return *worker;
}

void start_flush_thread_if_needed() {
  packet_flush_worker().start_if_needed(get_flush_config().flush_interval_s);
}

void do_flush_all_impl() {
  // Wake and join the owned worker before flushing/clearing scenario data.
  packet_flush_worker().stop();

  // 提取所有已使用条目并落盘
  do_flush_impl();

  // 清空所有剩余数据
  {
    std::lock_guard<std::mutex> lock(g_packet_json_mutex);
    const std::size_t remaining = g_packet_json.size();
    g_packet_json.clear();
    g_dirty_packet_keys.clear();
    if (remaining > 0) {
      HYBRISIM_INFO_LOG(logger, "全量落盘完成：清理了 {} 条未使用的残留记录", remaining);
    }
  }
}

}  // namespace

namespace hybrisim::runtime {

void register_packet_payload_or_panic(double uuid,
                                      std::shared_ptr<const PacketPayload> payload) {
  HYBRISIM_SAFE_CHECK_INVARIANT(payload != nullptr,
                                 "PacketDataStore: cannot register a null payload");
  {
    std::lock_guard<std::mutex> lock(g_packet_json_mutex);
    const PacketKey key{uuid};
    const auto [it, inserted] =
        g_packet_json.emplace(
            key, PacketEntry{std::move(payload), false, false, false});
    if (!inserted) {
      logger.critical("PacketDataStore duplicate payload id: uuid={}", uuid);
      panic("PacketDataStore: duplicate payload id");
    }
    HYBRISIM_DEBUG_LOG(logger, "登记包payload完成: uuid={} body_bytes={}", uuid,
                       it->second.payload->body.size());
  }
  start_flush_thread_if_needed();
}

void register_packet_json_or_panic(double uuid, const std::string& json_text) {
  register_packet_payload_or_panic(
      uuid, std::make_shared<const PacketPayload>(PacketPayload::from_string(json_text)));
}

std::shared_ptr<const PacketPayload> get_packet_payload_or_panic(double uuid) {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  const PacketKey key{uuid};
  const auto it = g_packet_json.find(key);
  HYBRISIM_SAFE_CHECK_INVARIANT(it != g_packet_json.end(), "PacketDataStore: packet payload not found");
  mark_entry_used_locked(key, it->second);
  return it->second.payload;
}

std::string get_packet_json_or_panic(double uuid) {
  return get_packet_payload_or_panic(uuid)->dump();
}

void mark_packet_json_used(double uuid) {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  const PacketKey key{uuid};
  const auto it = g_packet_json.find(key);
  HYBRISIM_SAFE_CHECK_INVARIANT(it != g_packet_json.end(),
                                 "PacketDataStore: packet json not found in mark_used");
  mark_entry_used_locked(key, it->second);
}

bool remove_packet_json(double uuid) {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  const PacketKey key{uuid};
  const auto it = g_packet_json.find(key);
  if (it == g_packet_json.end()) {
    HYBRISIM_DEBUG_LOG(logger, "移除包JSON失败，键不存在: uuid={}", uuid);
    return false;
  }
  g_packet_json.erase(it);
  HYBRISIM_DEBUG_LOG(logger, "移除包JSON完成: uuid={}", uuid);
  return true;
}

std::size_t packet_json_count() {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  return g_packet_json.size();
}

std::size_t packet_data_dirty_count() {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  return g_dirty_packet_keys.size();
}

void clear_all_packet_json() {
  std::lock_guard<std::mutex> lock(g_packet_json_mutex);
  const std::size_t count = g_packet_json.size();
  g_packet_json.clear();
  g_dirty_packet_keys.clear();
  HYBRISIM_DEBUG_LOG(logger, "清空所有包JSON数据: 共移除{}条记录", count);
  (void)count;  // 变量在调试日志禁用时未被使用
}

bool packet_data_flush_worker_running() {
  return packet_flush_worker().running();
}

// ── PacketPayload 帮助函数实现 ──

PacketPayload PacketPayload::from_store(double uuid) {
  return *get_packet_payload_or_panic(uuid);
}

double register_packet_payload(const PacketPayload& payload) {
  const double uuid = hybrisim::next_packet_uuid();
  register_packet_payload_or_panic(uuid,
                                   std::make_shared<const PacketPayload>(payload));
  return uuid;
}

double register_packet_payload_json(const std::string& payload_json_text) {
  const double uuid = hybrisim::next_packet_uuid();
  register_packet_json_or_panic(uuid, payload_json_text);
  return uuid;
}

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT int packet_data_register(double uuid, const char* json_text) {
  HYBRISIM_SAFE_CHECK_API(json_text != nullptr, "PacketDataStore: json_text is null");
  hybrisim::runtime::register_packet_json_or_panic(uuid, std::string(json_text));
  return 1;
}

MWORKS_EXPORT int packet_data_remove(double uuid) {
  return hybrisim::runtime::remove_packet_json(uuid) ? 1 : 0;
}

MWORKS_EXPORT std::int32_t packet_data_size() {
  return static_cast<std::int32_t>(hybrisim::runtime::packet_json_count());
}

MWORKS_EXPORT void packet_data_clear_all() {
  hybrisim::runtime::clear_all_packet_json();
}

MWORKS_EXPORT void packet_data_flush_used() {
  do_flush_impl();
}

MWORKS_EXPORT void packet_data_flush_all() {
  do_flush_all_impl();
}

MWORKS_EXPORT int packet_data_flush_worker_is_running() {
  return hybrisim::runtime::packet_data_flush_worker_running() ? 1 : 0;
}

}  // extern "C"
