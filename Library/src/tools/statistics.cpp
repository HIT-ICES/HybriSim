#include "tools/statistics.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <future>
#include <iomanip>
#include <limits>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <duckdb.h>
#include <nlohmann/json.hpp>

#include "utils/c_api_guard.hpp"
#include "utils/file.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace hybrisim {
namespace {

namespace fs = std::filesystem;

constexpr char kStatsTypeSeparator = '|';
constexpr char kDefaultConfigFile[] = "policy/stats_policy.json";
constexpr char kDefaultFlushDirectory[] = "logs/stats/";
constexpr std::size_t kMaximumQueuedValues = 1U << 20;
constexpr std::size_t kAppenderFlushRows = 64U * 1024U;
constexpr double kSlotEpsilon = 1e-9;

util::LoggerFactory logger("Statistics");
std::atomic<std::uint64_t> g_run_counter{1};

bool is_nan_bits(double value) noexcept {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(value));
  return (bits & 0x7FF0000000000000ULL) == 0x7FF0000000000000ULL &&
         (bits & 0x000FFFFFFFFFFFFFULL) != 0;
}

bool is_finite_bits(double value) noexcept {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(value));
  return (bits & 0x7FF0000000000000ULL) != 0x7FF0000000000000ULL;
}

std::string path_utf8(const fs::path& path) {
  const std::u8string encoded = path.generic_u8string();
  return std::string(encoded.begin(), encoded.end());
}

std::string sql_string(std::string_view value) {
  std::string quoted;
  quoted.reserve(value.size() + 2);
  quoted.push_back('\'');
  for (const char character : value) {
    quoted.push_back(character);
    if (character == '\'') quoted.push_back('\'');
  }
  quoted.push_back('\'');
  return quoted;
}

std::string sanitize_filename_component(std::string_view value) {
  std::string result;
  result.reserve(std::min<std::size_t>(value.size(), 48));
  for (const unsigned char character : value) {
    if (result.size() >= 48) break;
    if ((character >= 'a' && character <= 'z') ||
        (character >= 'A' && character <= 'Z') ||
        (character >= '0' && character <= '9') || character == '-' ||
        character == '_') {
      result.push_back(static_cast<char>(character));
    } else {
      result.push_back('_');
    }
  }
  return result.empty() ? "default" : result;
}

std::uint64_t process_id() noexcept {
#ifdef _WIN32
  return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
  return static_cast<std::uint64_t>(getpid());
#endif
}

std::string utc_timestamp() {
  const auto now = std::chrono::system_clock::now();
  const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
      now.time_since_epoch());
  const std::time_t time = std::chrono::system_clock::to_time_t(now);
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &time);
#else
  gmtime_r(&time, &utc);
#endif
  std::ostringstream stream;
  stream << std::put_time(&utc, "%Y%m%dT%H%M%S") << std::setw(3)
         << std::setfill('0') << (milliseconds.count() % 1000) << 'Z';
  return stream.str();
}

bool ensure_directory(const fs::path& directory, std::string& error) {
  if (directory.empty()) {
    error = "statistics output directory is empty";
    return false;
  }
  std::error_code status_error;
  const bool exists = fs::exists(directory, status_error);
  if (status_error) {
    error = "cannot inspect statistics output directory: " +
            path_utf8(directory) + ": " + status_error.message();
    return false;
  }
  if (exists) {
    if (!fs::is_directory(directory, status_error) || status_error) {
      error = "statistics output path is not a directory: " +
              path_utf8(directory);
      return false;
    }
    return true;
  }
  fs::create_directories(directory, status_error);
  if (status_error) {
    error = "cannot create statistics output directory: " +
            path_utf8(directory) + ": " + status_error.message();
    return false;
  }
  return true;
}

bool publish_without_replace(const fs::path& temporary_path,
                             const fs::path& output_path,
                             std::string& error) {
#ifdef _WIN32
  if (MoveFileExW(temporary_path.c_str(), output_path.c_str(),
                  MOVEFILE_WRITE_THROUGH) == 0) {
    error = "cannot atomically publish statistics archive without replacing "
            "an existing path: " +
            path_utf8(output_path) + " (Windows error " +
            std::to_string(GetLastError()) + ")";
    return false;
  }
  return true;
#else
  std::error_code link_error;
  fs::create_hard_link(temporary_path, output_path, link_error);
  if (link_error) {
    error = "cannot atomically publish statistics archive without replacing "
            "an existing path: " +
            path_utf8(output_path) + ": " + link_error.message();
    return false;
  }
  std::error_code remove_error;
  fs::remove(temporary_path, remove_error);
  if (remove_error) {
    HYBRISIM_WARN_LOG(logger,
                      "Parquet 已发布，但无法删除临时硬链接 '{}': {}",
                      path_utf8(temporary_path), remove_error.message());
  }
  return true;
#endif
}

struct StatsConfig {
  double save_interval_s = 0.0;
  fs::path flush_directory = kDefaultFlushDirectory;
};

StatsConfig load_stats_config() {
  StatsConfig config;
  try {
    const nlohmann::json root =
        util::FileHelper::ReadResourceJson(kDefaultConfigFile);
    StatsConfig loaded;
    loaded.save_interval_s = root.value("save_interval_s", 0.0);
    loaded.flush_directory =
        root.value("flush_directory", std::string{kDefaultFlushDirectory});
    if (!is_finite_bits(loaded.save_interval_s) ||
        loaded.save_interval_s < 0.0) {
      HYBRISIM_WARN_LOG(
          logger,
          "stats.save_interval_s 必须是有限非负数，已回退为 0（保留全部槽）");
      loaded.save_interval_s = 0.0;
    }
    if (loaded.flush_directory.empty()) {
      HYBRISIM_WARN_LOG(logger,
                        "stats.flush_directory 为空，已回退为 '{}'",
                        kDefaultFlushDirectory);
      loaded.flush_directory = kDefaultFlushDirectory;
    }
    config = std::move(loaded);
  } catch (const std::exception& exception) {
    HYBRISIM_WARN_LOG(logger,
                      "读取统计存储配置失败，使用默认值: {}",
                      exception.what());
  }
  return config;
}

bool execute_sql(duckdb_connection connection, const std::string& sql,
                 std::string& error) {
  duckdb_result result{};
  const duckdb_state state = duckdb_query(connection, sql.c_str(), &result);
  if (state == DuckDBError) {
    const char* detail = duckdb_result_error(&result);
    error = detail == nullptr ? "unknown DuckDB query error" : detail;
    duckdb_destroy_result(&result);
    return false;
  }
  duckdb_destroy_result(&result);
  return true;
}

std::string appender_error(duckdb_appender appender,
                           std::string_view fallback) {
  duckdb_error_data data = duckdb_appender_error_data(appender);
  const char* detail = duckdb_error_data_message(data);
  std::string result = detail == nullptr ? std::string{fallback}
                                         : std::string{detail};
  duckdb_destroy_error_data(&data);
  return result;
}

struct StatsSchema {
  std::uint64_t id = 0;
  std::string tag;
  std::vector<std::string> metrics;
};

using StatsSchemaPtr = std::shared_ptr<const StatsSchema>;

struct StatsEntry {
  // Run-local order assigned once per accepted report; every value in a batch
  // shares it so runtime reads can reproduce FIFO report order.
  std::uint64_t sequence = 0;
  StatsSchemaPtr schema;
  double simulation_time_s = 0.0;
  std::vector<double> values;
};

struct CommitBarrier {
  std::mutex mutex;
  std::condition_variable condition;
  bool done = false;
  bool success = false;
  std::string error;
};

struct WriterCommand {
  enum class Kind { Schema, Values, Barrier, Stop };

  Kind kind = Kind::Stop;
  StatsSchemaPtr schema;
  StatsEntry entry;
  std::shared_ptr<CommitBarrier> barrier;
};

struct QueryRequest {
  enum class Kind { Slot, Stop };

  Kind kind = Kind::Stop;
  double slot_selector = 0.0;
  std::promise<std::string> result;
};

std::vector<std::string> split_stat_types(
    const std::string& stat_types_spec) {
  std::vector<std::string> stat_types;
  std::size_t begin = 0;
  while (begin <= stat_types_spec.size()) {
    const std::size_t end =
        stat_types_spec.find(kStatsTypeSeparator, begin);
    const std::string item =
        end == std::string::npos
            ? stat_types_spec.substr(begin)
            : stat_types_spec.substr(begin, end - begin);
    if (item.empty()) {
      throw std::invalid_argument("empty stat type in schema");
    }
    stat_types.push_back(item);
    if (end == std::string::npos) break;
    begin = end + 1;
  }
  if (stat_types.empty()) {
    throw std::invalid_argument(
        "stats schema must contain at least one stat type");
  }
  return stat_types;
}

class StatisticsRuntime final {
 public:
  StatisticsRuntime() = default;
  StatisticsRuntime(const StatisticsRuntime&) = delete;
  StatisticsRuntime& operator=(const StatisticsRuntime&) = delete;

  bool begin() {
    if (active_.load(std::memory_order_acquire)) return true;
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (active_.load(std::memory_order_acquire)) return true;
    return begin_locked();
  }

  double register_schema(const char* tag, const char* stat_types_spec) {
    if (!begin()) return 0.0;

    auto schema = std::make_shared<StatsSchema>();
    schema->tag = tag;
    schema->metrics = split_stat_types(stat_types_spec);
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      schema->id = next_schema_id_++;
    }
    if (!enqueue_schema(schema)) return 0.0;

    const double credential = static_cast<double>(schema->id);
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      registered_schemas_.emplace(credential, schema);
    }
    HYBRISIM_DEBUG_LOG(logger,
                       "注册统计 schema: cred={} tag={} metric_count={}",
                       credential, schema->tag, schema->metrics.size());
    return credential;
  }

  void report_batch(double schema_credential, double simulation_time_s,
                    const double* values, int value_count) {
    if (!active_.load(std::memory_order_acquire)) {
      logger.error("拒绝统计批次: 当前运行没有已注册 schema");
      return;
    }
    if (!is_finite_bits(simulation_time_s)) {
      logger.error("拒绝非有限统计时间槽: {}", simulation_time_s);
      return;
    }

    StatsSchemaPtr schema;
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      const auto found = registered_schemas_.find(schema_credential);
      if (found != registered_schemas_.end()) schema = found->second;
    }
    if (!schema || value_count < 1 ||
        static_cast<std::size_t>(value_count) != schema->metrics.size()) {
      logger.error("拒绝统计批次: cred={} count={} expected={}",
                   schema_credential, value_count,
                   schema ? schema->metrics.size() : 0);
      return;
    }

    StatsEntry entry;
    entry.schema = std::move(schema);
    entry.simulation_time_s = simulation_time_s;
    entry.values.assign(values, values + value_count);
    enqueue_values(std::move(entry));
  }

  void report_single(const char* tag, const char* metric,
                     double simulation_time_s, double value) {
    if (!begin()) return;
    if (!is_finite_bits(simulation_time_s)) {
      logger.error("拒绝非有限统计时间槽: {}", simulation_time_s);
      return;
    }

    StatsSchemaPtr schema;
    const std::string key = std::string{tag} + '\0' + metric;
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      const auto found = single_schemas_.find(key);
      if (found != single_schemas_.end()) {
        schema = found->second;
      } else {
        auto created = std::make_shared<StatsSchema>();
        created->id = next_schema_id_++;
        created->tag = tag;
        created->metrics.emplace_back(metric);
        if (!enqueue_schema(created)) return;
        single_schemas_.emplace(key, created);
        schema = std::move(created);
      }
    }

    StatsEntry entry;
    entry.schema = std::move(schema);
    entry.simulation_time_s = simulation_time_s;
    entry.values.push_back(value);
    enqueue_values(std::move(entry));
  }

  std::string query_slot(double slot_selector) {
    if (!active_.load(std::memory_order_acquire)) return {};

    auto request = std::make_shared<QueryRequest>();
    request->kind = QueryRequest::Kind::Slot;
    request->slot_selector = slot_selector;
    std::future<std::string> future = request->result.get_future();
    {
      std::lock_guard<std::mutex> query_lock(query_mutex_);
      if (!query_accepting_ || !active_.load(std::memory_order_acquire)) {
        return {};
      }
      query_queue_.push_back(request);
    }
    query_condition_.notify_one();
    return future.get();
  }

  bool flush() {
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (!active_.load(std::memory_order_acquire)) return true;
    std::string error;
    if (request_commit_barrier(error)) return true;
    logger.error("统计提交屏障失败: {}", error);
    return false;
  }

  bool finish() {
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (!active_.load(std::memory_order_acquire)) return true;

    accepting_reports_.store(false, std::memory_order_release);
    writer_space_condition_.notify_all();
    stop_query_thread_locked();

    std::string error;
    if (!request_commit_barrier(error)) {
      logger.error("统计归档前提交失败，运行期数据库保留在 '{}': {}",
                   path_utf8(database_path_), error);
      restore_after_failed_finish_locked();
      return false;
    }

    // Close the writer-owned appenders after the commit barrier so the admin
    // connection exports a fully finalized table state.
    stop_writer_thread_locked();

    if (!export_parquet_locked(error)) {
      logger.error("统计 Parquet 归档失败，运行期数据库保留在 '{}': {}",
                   path_utf8(database_path_), error);
      restore_after_failed_finish_locked();
      return false;
    }

    close_database_locked();
    cleanup_runtime_files_locked();

    last_archive_path_ = archive_path_;
    const std::string published = path_utf8(archive_path_);
    reset_run_state_locked();
    HYBRISIM_INFO_LOG(logger, "统计归档已发布: {}", published);
    return true;
  }

  std::size_t pending_report_count() const {
    std::lock_guard<std::mutex> writer_lock(writer_mutex_);
    return pending_report_count_;
  }

  std::string archive_path() const {
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (active_.load(std::memory_order_acquire)) {
      return path_utf8(archive_path_);
    }
    return path_utf8(last_archive_path_);
  }

 private:
  bool begin_locked() {
    config_ = load_stats_config();
    scenario_ = util::FileHelper::GetScenarioDir();

    std::error_code absolute_error;
    fs::path output_directory = fs::absolute(config_.flush_directory,
                                             absolute_error);
    if (absolute_error) output_directory = config_.flush_directory;
    output_directory = output_directory.lexically_normal();

    std::string error;
    if (!ensure_directory(output_directory, error)) {
      logger.error("无法启动统计运行: {}", error);
      return false;
    }
    config_.flush_directory = output_directory;
    if (!choose_run_paths_locked(error)) {
      logger.error("无法为统计运行分配唯一文件名: {}", error);
      return false;
    }

    duckdb_config duckdb_config_handle = nullptr;
    if (duckdb_create_config(&duckdb_config_handle) == DuckDBError) {
      logger.error("无法创建 DuckDB 配置");
      return false;
    }
    const std::string temp_directory = path_utf8(database_path_) + ".tmp";
    const bool config_ok =
        duckdb_set_config(duckdb_config_handle, "threads", "1") ==
            DuckDBSuccess &&
        duckdb_set_config(duckdb_config_handle, "temp_directory",
                          temp_directory.c_str()) == DuckDBSuccess;
    if (!config_ok) {
      duckdb_destroy_config(&duckdb_config_handle);
      logger.error("无法设置 DuckDB 线程/临时目录配置");
      return false;
    }

    char* open_error = nullptr;
    const std::string database_path_text = path_utf8(database_path_);
    const duckdb_state open_state = duckdb_open_ext(
        database_path_text.c_str(), &database_, duckdb_config_handle,
        &open_error);
    duckdb_destroy_config(&duckdb_config_handle);
    if (open_state == DuckDBError) {
      const std::string detail =
          open_error == nullptr ? "unknown DuckDB open error" : open_error;
      if (open_error != nullptr) duckdb_free(open_error);
      logger.error("无法创建运行期统计数据库 '{}': {}",
                   database_path_text, detail);
      close_database_locked();
      return false;
    }
    if (open_error != nullptr) duckdb_free(open_error);

    if (duckdb_connect(database_, &admin_connection_) == DuckDBError ||
        duckdb_connect(database_, &writer_connection_) == DuckDBError ||
        duckdb_connect(database_, &query_connection_) == DuckDBError) {
      logger.error("无法为统计数据库创建独立 writer/query connection");
      close_database_locked();
      return false;
    }

    // metric_index is the zero-based position in StatsSchema::metrics. Keeping
    // it internal avoids repeating tag/metric strings on the writer hot path.
    static const std::string create_schema =
        "LOAD parquet;"
        "CREATE TABLE stat_schema ("
        "schema_id UBIGINT NOT NULL, metric_index UINTEGER NOT NULL, "
        "tag VARCHAR NOT NULL, metric VARCHAR NOT NULL, "
        "PRIMARY KEY(schema_id, metric_index));"
        "CREATE TABLE stat_value ("
        "simulation_time_s DOUBLE NOT NULL, "
        "report_sequence UBIGINT NOT NULL, schema_id UBIGINT NOT NULL, "
        "metric_index UINTEGER NOT NULL, value DOUBLE);";
    if (!execute_sql(admin_connection_, create_schema, error)) {
      logger.error("无法初始化统计数据库表: {}", error);
      close_database_locked();
      return false;
    }

    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      writer_queue_.clear();
      queued_value_count_ = 0;
      pending_report_count_ = 0;
      next_report_sequence_ = 1;
      writer_failed_ = false;
      writer_error_.clear();
    }
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      registered_schemas_.clear();
      single_schemas_.clear();
      next_schema_id_ = 1;
    }
    slot_initialized_.store(false, std::memory_order_release);
    has_finished_slot_.store(false, std::memory_order_release);
    current_slot_.store(0.0, std::memory_order_release);
    last_finished_slot_.store(0.0, std::memory_order_release);

    if (!start_writer_thread_locked(error)) {
      logger.error("无法启动统计写入线程: {}", error);
      close_database_locked();
      return false;
    }

    try {
      start_query_thread_locked();
    } catch (const std::exception& exception) {
      const std::string retained_path = path_utf8(database_path_);
      stop_writer_thread_locked();
      close_database_locked();
      reset_run_state_locked();
      logger.error("无法启动统计查询线程，运行期数据库保留在 '{}': {}",
                   retained_path, exception.what());
      return false;
    }
    active_.store(true, std::memory_order_release);
    accepting_reports_.store(true, std::memory_order_release);
    HYBRISIM_INFO_LOG(
        logger,
        "统计运行已启动: scenario={} duckdb={} parquet={} DuckDB={}",
        scenario_, database_path_text, path_utf8(archive_path_),
        duckdb_library_version());
    return true;
  }

  bool choose_run_paths_locked(std::string& error) {
    const std::string scenario_component =
        sanitize_filename_component(scenario_);
    const std::string timestamp = utc_timestamp();
    const std::uint64_t pid = process_id();
    for (int attempt = 0; attempt < 1000; ++attempt) {
      const std::uint64_t counter =
          g_run_counter.fetch_add(1, std::memory_order_relaxed);
      std::ostringstream stem;
      stem << "statistics_" << scenario_component << '_' << timestamp << "_p"
           << pid << "_r" << counter;
      run_id_ = stem.str();
      archive_path_ = config_.flush_directory / (run_id_ + ".parquet");
      archive_temporary_path_ = archive_path_;
      archive_temporary_path_ += ".inprogress";
      database_path_ =
          config_.flush_directory / ("." + run_id_ + ".duckdb.inprogress");
      std::error_code existence_error;
      const bool collision = fs::exists(archive_path_, existence_error) ||
                             fs::exists(archive_temporary_path_, existence_error) ||
                             fs::exists(database_path_, existence_error);
      if (!existence_error && !collision) return true;
      if (existence_error) {
        error = "cannot inspect candidate paths: " +
                existence_error.message();
        return false;
      }
    }
    error = "1000 unique filename attempts were exhausted";
    return false;
  }

  bool start_writer_thread_locked(std::string& error) {
    {
      std::lock_guard<std::mutex> ready_lock(writer_ready_mutex_);
      writer_ready_ = false;
      writer_start_success_ = false;
      writer_start_error_.clear();
    }
    writer_running_.store(true, std::memory_order_release);
    try {
      writer_thread_ = std::thread(&StatisticsRuntime::writer_loop, this);
    } catch (const std::exception& exception) {
      writer_running_.store(false, std::memory_order_release);
      error = exception.what();
      return false;
    }
    std::unique_lock<std::mutex> ready_lock(writer_ready_mutex_);
    writer_ready_condition_.wait(ready_lock,
                                 [this] { return writer_ready_; });
    if (!writer_start_success_) {
      error = writer_start_error_;
      ready_lock.unlock();
      if (writer_thread_.joinable()) writer_thread_.join();
      return false;
    }
    return true;
  }

  void start_query_thread_locked() {
    {
      std::lock_guard<std::mutex> query_lock(query_mutex_);
      query_queue_.clear();
      query_accepting_ = true;
    }
    query_thread_ = std::thread(&StatisticsRuntime::query_loop, this);
  }

  bool enqueue_schema(StatsSchemaPtr schema) {
    WriterCommand command;
    command.kind = WriterCommand::Kind::Schema;
    command.schema = std::move(schema);
    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      if (!accepting_reports_.load(std::memory_order_acquire) ||
          writer_failed_) {
        logger.error("统计 schema 入队失败: {}",
                     writer_error_.empty() ? "run is not accepting reports"
                                           : writer_error_);
        return false;
      }
      writer_queue_.push_back(std::move(command));
    }
    writer_condition_.notify_one();
    return true;
  }

  bool enqueue_values(StatsEntry entry) {
    const std::size_t value_count = entry.values.size();
    WriterCommand command;
    command.kind = WriterCommand::Kind::Values;
    command.entry = std::move(entry);
    {
      std::unique_lock<std::mutex> writer_lock(writer_mutex_);
      writer_space_condition_.wait(writer_lock, [this, value_count] {
        return !accepting_reports_.load(std::memory_order_acquire) ||
               writer_failed_ || queued_value_count_ == 0 ||
               value_count <= kMaximumQueuedValues -
                                  std::min(queued_value_count_,
                                           kMaximumQueuedValues);
      });
      if (!accepting_reports_.load(std::memory_order_acquire) ||
          writer_failed_) {
        logger.error("统计数据入队失败: {}",
                     writer_error_.empty() ? "run is not accepting reports"
                                           : writer_error_);
        return false;
      }
      command.entry.sequence = next_report_sequence_++;
      queued_value_count_ += value_count;
      ++pending_report_count_;
      writer_queue_.push_back(std::move(command));
    }
    writer_condition_.notify_one();
    return true;
  }

  bool request_commit_barrier(std::string& error) {
    auto barrier = std::make_shared<CommitBarrier>();
    WriterCommand command;
    command.kind = WriterCommand::Kind::Barrier;
    command.barrier = barrier;
    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      if (writer_failed_) {
        error = writer_error_;
        return false;
      }
      if (!writer_running_.load(std::memory_order_acquire)) {
        error = "statistics writer is not running";
        return false;
      }
      writer_queue_.push_back(std::move(command));
    }
    writer_condition_.notify_one();

    std::unique_lock<std::mutex> barrier_lock(barrier->mutex);
    barrier->condition.wait(barrier_lock, [&barrier] { return barrier->done; });
    error = barrier->error;
    return barrier->success;
  }

  static void complete_barrier(const std::shared_ptr<CommitBarrier>& barrier,
                               bool success, const std::string& error = {}) {
    if (!barrier) return;
    {
      std::lock_guard<std::mutex> barrier_lock(barrier->mutex);
      barrier->success = success;
      barrier->error = error;
      barrier->done = true;
    }
    barrier->condition.notify_all();
  }

  void signal_writer_ready(bool success, std::string error = {}) {
    {
      std::lock_guard<std::mutex> ready_lock(writer_ready_mutex_);
      writer_start_success_ = success;
      writer_start_error_ = std::move(error);
      writer_ready_ = true;
    }
    writer_ready_condition_.notify_all();
  }

  void set_writer_failure(const std::string& error) {
    std::vector<std::shared_ptr<CommitBarrier>> barriers;
    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      writer_failed_ = true;
      writer_error_ = error;
      accepting_reports_.store(false, std::memory_order_release);
      for (const WriterCommand& command : writer_queue_) {
        if (command.kind == WriterCommand::Kind::Barrier && command.barrier) {
          barriers.push_back(command.barrier);
        }
      }
      writer_queue_.erase(
          std::remove_if(writer_queue_.begin(), writer_queue_.end(),
                         [](const WriterCommand& command) {
                           return command.kind == WriterCommand::Kind::Barrier;
                         }),
          writer_queue_.end());
    }
    for (const auto& barrier : barriers) {
      complete_barrier(barrier, false, error);
    }
    writer_space_condition_.notify_all();
    logger.error("统计写入线程失败: {}", error);
  }

  bool append_schema_rows(duckdb_appender appender,
                          const StatsSchema& schema, std::string& error) {
    for (std::size_t index = 0; index < schema.metrics.size(); ++index) {
      if (duckdb_append_uint64(appender, schema.id) == DuckDBError ||
          duckdb_append_uint32(appender, static_cast<std::uint32_t>(index)) ==
              DuckDBError ||
          duckdb_append_varchar_length(appender, schema.tag.data(),
                                       schema.tag.size()) == DuckDBError ||
          duckdb_append_varchar_length(appender, schema.metrics[index].data(),
                                       schema.metrics[index].size()) ==
              DuckDBError ||
          duckdb_appender_end_row(appender) == DuckDBError) {
        error = appender_error(appender, "failed to append stats schema");
        return false;
      }
    }
    return true;
  }

  bool append_value_rows(duckdb_appender appender, const StatsEntry& entry,
                         std::string& error) {
    for (std::size_t index = 0; index < entry.values.size(); ++index) {
      if (duckdb_append_double(appender, entry.simulation_time_s) ==
              DuckDBError ||
          duckdb_append_uint64(appender, entry.sequence) == DuckDBError ||
          duckdb_append_uint64(appender, entry.schema->id) == DuckDBError ||
          duckdb_append_uint32(appender, static_cast<std::uint32_t>(index)) ==
              DuckDBError ||
          duckdb_append_double(appender, entry.values[index]) == DuckDBError ||
          duckdb_appender_end_row(appender) == DuckDBError) {
        error = appender_error(appender, "failed to append stats values");
        return false;
      }
    }
    return true;
  }

  static bool flush_appenders(duckdb_appender schema_appender,
                              duckdb_appender value_appender,
                              bool& schema_dirty, bool& values_dirty,
                              std::string& error) {
    if (schema_dirty && duckdb_appender_flush(schema_appender) == DuckDBError) {
      error = appender_error(schema_appender,
                             "failed to flush stats schema appender");
      return false;
    }
    schema_dirty = false;
    if (values_dirty && duckdb_appender_flush(value_appender) == DuckDBError) {
      error = appender_error(value_appender,
                             "failed to flush stats value appender");
      return false;
    }
    values_dirty = false;
    return true;
  }

  bool advance_slot(const StatsEntry& entry) {
    if (!slot_initialized_.load(std::memory_order_acquire)) {
      current_slot_.store(entry.simulation_time_s, std::memory_order_release);
      slot_initialized_.store(true, std::memory_order_release);
      return true;
    }
    const double current = current_slot_.load(std::memory_order_acquire);
    if (entry.simulation_time_s < current) {
      logger.error("拒绝乱序统计条目: t={} current_slot={} sequence={}",
                   entry.simulation_time_s, current, entry.sequence);
      return false;
    }
    if (entry.simulation_time_s > current) {
      last_finished_slot_.store(current, std::memory_order_release);
      has_finished_slot_.store(true, std::memory_order_release);
      current_slot_.store(entry.simulation_time_s, std::memory_order_release);
    }
    return true;
  }

  void writer_loop() {
    duckdb_appender schema_appender = nullptr;
    duckdb_appender value_appender = nullptr;
    if (duckdb_appender_create(writer_connection_, nullptr, "stat_schema",
                               &schema_appender) == DuckDBError) {
      signal_writer_ready(false, "cannot create stat_schema appender");
      writer_running_.store(false, std::memory_order_release);
      return;
    }
    if (duckdb_appender_create(writer_connection_, nullptr, "stat_value",
                               &value_appender) == DuckDBError) {
      const std::string error =
          "cannot create stat_value appender: " +
          appender_error(schema_appender, "unknown appender error");
      duckdb_appender_destroy(&schema_appender);
      signal_writer_ready(false, error);
      writer_running_.store(false, std::memory_order_release);
      return;
    }
    signal_writer_ready(true);

    bool schema_dirty = false;
    bool values_dirty = false;
    std::size_t rows_since_flush = 0;
    bool failed = false;

    while (true) {
      WriterCommand command;
      {
        std::unique_lock<std::mutex> writer_lock(writer_mutex_);
        writer_condition_.wait(writer_lock, [this] {
          return !writer_queue_.empty() ||
                 !writer_running_.load(std::memory_order_acquire);
        });
        if (writer_queue_.empty() &&
            !writer_running_.load(std::memory_order_acquire)) {
          break;
        }
        command = std::move(writer_queue_.front());
        writer_queue_.pop_front();
        if (command.kind == WriterCommand::Kind::Values) {
          queued_value_count_ -= command.entry.values.size();
          --pending_report_count_;
          writer_space_condition_.notify_all();
        }
      }

      if (command.kind == WriterCommand::Kind::Stop) break;
      std::string error;
      if (command.kind == WriterCommand::Kind::Schema) {
        if (!append_schema_rows(schema_appender, *command.schema, error)) {
          failed = true;
        } else {
          schema_dirty = true;
        }
      } else if (command.kind == WriterCommand::Kind::Values) {
        if (advance_slot(command.entry)) {
          if (!append_value_rows(value_appender, command.entry, error)) {
            failed = true;
          } else {
            values_dirty = true;
            rows_since_flush += command.entry.values.size();
          }
        }
      } else if (command.kind == WriterCommand::Kind::Barrier) {
        const bool success = flush_appenders(
            schema_appender, value_appender, schema_dirty, values_dirty, error);
        rows_since_flush = 0;
        complete_barrier(command.barrier, success, error);
        if (!success) failed = true;
      }

      if (!failed && rows_since_flush >= kAppenderFlushRows) {
        if (!flush_appenders(schema_appender, value_appender, schema_dirty,
                             values_dirty, error)) {
          failed = true;
        }
        rows_since_flush = 0;
      }
      if (failed) {
        set_writer_failure(error.empty() ? "unknown DuckDB appender error"
                                         : error);
        break;
      }
    }

    if (!failed) {
      std::string close_error;
      if (!flush_appenders(schema_appender, value_appender, schema_dirty,
                           values_dirty, close_error)) {
        set_writer_failure(close_error);
      }
    }
    if (duckdb_appender_close(schema_appender) == DuckDBError) {
      logger.error("关闭统计 schema appender 失败: {}",
                   appender_error(schema_appender, "unknown close error"));
    }
    if (duckdb_appender_close(value_appender) == DuckDBError) {
      logger.error("关闭统计 value appender 失败: {}",
                   appender_error(value_appender, "unknown close error"));
    }
    duckdb_appender_destroy(&schema_appender);
    duckdb_appender_destroy(&value_appender);
    writer_running_.store(false, std::memory_order_release);
  }

  void query_loop() {
    while (true) {
      std::shared_ptr<QueryRequest> request;
      {
        std::unique_lock<std::mutex> query_lock(query_mutex_);
        query_condition_.wait(query_lock,
                              [this] { return !query_queue_.empty(); });
        request = std::move(query_queue_.front());
        query_queue_.pop_front();
      }
      if (request->kind == QueryRequest::Kind::Stop) break;

      try {
        std::string error;
        if (!request_commit_barrier(error)) {
          logger.error("统计查询提交屏障失败: {}", error);
          request->result.set_value({});
          continue;
        }

        double target_slot = request->slot_selector;
        if (is_nan_bits(target_slot)) {
          if (!has_finished_slot_.load(std::memory_order_acquire)) {
            request->result.set_value({});
            continue;
          }
          target_slot =
              last_finished_slot_.load(std::memory_order_acquire);
        }
        request->result.set_value(query_slot_from_duckdb(target_slot));
      } catch (const std::exception& exception) {
        logger.error("统计查询线程异常: {}", exception.what());
        request->result.set_value({});
      } catch (...) {
        logger.error("统计查询线程发生未知异常");
        request->result.set_value({});
      }
    }
  }

  std::string query_slot_from_duckdb(double target_slot) {
    static constexpr char query_sql[] =
        "SELECT s.tag, s.metric, v.value "
        "FROM stat_value v JOIN stat_schema s "
        "ON s.schema_id = v.schema_id "
        "AND s.metric_index = v.metric_index "
        "WHERE v.simulation_time_s = ? "
        "ORDER BY v.report_sequence, v.metric_index";

    duckdb_prepared_statement statement = nullptr;
    if (duckdb_prepare(query_connection_, query_sql, &statement) ==
        DuckDBError) {
      const char* detail = duckdb_prepare_error(statement);
      logger.error("准备统计查询失败: {}",
                   detail == nullptr ? "unknown error" : detail);
      duckdb_destroy_prepare(&statement);
      return {};
    }
    if (duckdb_bind_double(statement, 1, target_slot) == DuckDBError) {
      logger.error("绑定统计查询时间槽失败: {}", target_slot);
      duckdb_destroy_prepare(&statement);
      return {};
    }

    duckdb_result result{};
    if (duckdb_execute_prepared(statement, &result) == DuckDBError) {
      const char* detail = duckdb_result_error(&result);
      logger.error("执行统计查询失败: {}",
                   detail == nullptr ? "unknown error" : detail);
      duckdb_destroy_result(&result);
      duckdb_destroy_prepare(&statement);
      return {};
    }
    duckdb_destroy_prepare(&statement);

    nlohmann::json root;
    root["slot"] = target_slot;
    root["tags"] = nlohmann::json::object();

    const idx_t chunk_count = duckdb_result_chunk_count(result);
    idx_t total_rows = 0;
    for (idx_t chunk_index = 0; chunk_index < chunk_count; ++chunk_index) {
      duckdb_data_chunk chunk = duckdb_result_get_chunk(result, chunk_index);
      if (chunk == nullptr) continue;
      const idx_t row_count = duckdb_data_chunk_get_size(chunk);
      total_rows += row_count;
      duckdb_vector tag_vector = duckdb_data_chunk_get_vector(chunk, 0);
      duckdb_vector metric_vector = duckdb_data_chunk_get_vector(chunk, 1);
      duckdb_vector value_vector = duckdb_data_chunk_get_vector(chunk, 2);
      auto* tags = static_cast<duckdb_string_t*>(
          duckdb_vector_get_data(tag_vector));
      auto* metrics = static_cast<duckdb_string_t*>(
          duckdb_vector_get_data(metric_vector));
      auto* values =
          static_cast<double*>(duckdb_vector_get_data(value_vector));
      std::uint64_t* tag_validity = duckdb_vector_get_validity(tag_vector);
      std::uint64_t* metric_validity =
          duckdb_vector_get_validity(metric_vector);
      std::uint64_t* value_validity =
          duckdb_vector_get_validity(value_vector);

      for (idx_t row = 0; row < row_count; ++row) {
        const bool tag_valid =
            tag_validity == nullptr ||
            duckdb_validity_row_is_valid(tag_validity, row);
        const bool metric_valid =
            metric_validity == nullptr ||
            duckdb_validity_row_is_valid(metric_validity, row);
        const bool value_valid =
            value_validity == nullptr ||
            duckdb_validity_row_is_valid(value_validity, row);
        if (!tag_valid || !metric_valid || !value_valid) continue;
        const std::string tag(duckdb_string_t_data(&tags[row]),
                              duckdb_string_t_length(tags[row]));
        const std::string metric(duckdb_string_t_data(&metrics[row]),
                                 duckdb_string_t_length(metrics[row]));
        root["tags"][tag][metric].push_back(
            nlohmann::json{{"timestamp", target_slot},
                           {"value", values[row]}});
      }
      duckdb_destroy_data_chunk(&chunk);
    }
    duckdb_destroy_result(&result);
    if (total_rows == 0) return {};
    return root.dump();
  }

  void stop_query_thread_locked() {
    std::shared_ptr<QueryRequest> stop = std::make_shared<QueryRequest>();
    stop->kind = QueryRequest::Kind::Stop;
    {
      std::lock_guard<std::mutex> query_lock(query_mutex_);
      query_accepting_ = false;
      if (query_thread_.joinable()) query_queue_.push_back(stop);
    }
    query_condition_.notify_all();
    if (query_thread_.joinable()) query_thread_.join();
  }

  void stop_writer_thread_locked() {
    if (writer_thread_.joinable() &&
        writer_running_.load(std::memory_order_acquire)) {
      WriterCommand command;
      command.kind = WriterCommand::Kind::Stop;
      {
        std::lock_guard<std::mutex> writer_lock(writer_mutex_);
        writer_queue_.push_back(std::move(command));
      }
      writer_condition_.notify_one();
    }
    if (writer_thread_.joinable()) writer_thread_.join();
    writer_running_.store(false, std::memory_order_release);
  }

  bool export_parquet_locked(std::string& error) {
    std::error_code remove_error;
    fs::remove(archive_temporary_path_, remove_error);
    if (remove_error) {
      error = "cannot remove stale Parquet temporary file: " +
              remove_error.message();
      return false;
    }

    std::ostringstream select;
    select << "SELECT v.simulation_time_s, s.tag, s.metric, v.value "
              "FROM stat_value v JOIN stat_schema s "
              "ON s.schema_id = v.schema_id "
              "AND s.metric_index = v.metric_index ";
    if (config_.save_interval_s > 0.0) {
      select << std::setprecision(17)
             << "WHERE abs(v.simulation_time_s - round(v.simulation_time_s / "
             << config_.save_interval_s << ") * " << config_.save_interval_s
             << ") < " << kSlotEpsilon << ' ';
    }
    select << "ORDER BY v.report_sequence, v.metric_index";

    const std::string copy_sql =
        "COPY (" + select.str() + ") TO " +
        sql_string(path_utf8(archive_temporary_path_)) +
        " (FORMAT PARQUET, COMPRESSION ZSTD, ROW_GROUP_SIZE 122880)";
    if (!execute_sql(admin_connection_, copy_sql, error)) {
      std::error_code cleanup_error;
      fs::remove(archive_temporary_path_, cleanup_error);
      return false;
    }
    if (!publish_without_replace(archive_temporary_path_, archive_path_,
                                 error)) {
      std::error_code cleanup_error;
      fs::remove(archive_temporary_path_, cleanup_error);
      return false;
    }
    return true;
  }

  void restore_after_failed_finish_locked() {
    bool writer_failed = false;
    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      writer_failed = writer_failed_;
    }
    if (!writer_failed && !writer_running_.load(std::memory_order_acquire)) {
      std::string restart_error;
      if (!start_writer_thread_locked(restart_error)) {
        logger.error("归档失败后无法恢复统计写入线程: {}", restart_error);
        writer_failed = true;
      }
    }
    if (!writer_failed && writer_running_.load(std::memory_order_acquire)) {
      accepting_reports_.store(true, std::memory_order_release);
    }
    if (!writer_failed && query_connection_ != nullptr &&
        !query_thread_.joinable()) {
      try {
        start_query_thread_locked();
      } catch (const std::exception& exception) {
        logger.error("归档失败后无法恢复统计查询线程: {}", exception.what());
      }
    }
  }

  void close_database_locked() {
    if (query_connection_ != nullptr) duckdb_disconnect(&query_connection_);
    if (writer_connection_ != nullptr) duckdb_disconnect(&writer_connection_);
    if (admin_connection_ != nullptr) duckdb_disconnect(&admin_connection_);
    if (database_ != nullptr) duckdb_close(&database_);
  }

  void cleanup_runtime_files_locked() {
    std::error_code remove_error;
    fs::remove(database_path_, remove_error);
    if (remove_error) {
      HYBRISIM_WARN_LOG(logger,
                        "Parquet 已发布，但无法删除运行期数据库 '{}': {}",
                        path_utf8(database_path_), remove_error.message());
    }
    fs::path wal_path = database_path_;
    wal_path += ".wal";
    remove_error.clear();
    fs::remove(wal_path, remove_error);
    fs::path temp_directory = database_path_;
    temp_directory += ".tmp";
    remove_error.clear();
    fs::remove_all(temp_directory, remove_error);
    if (remove_error) {
      HYBRISIM_WARN_LOG(logger,
                        "无法清理 DuckDB 临时目录 '{}': {}",
                        path_utf8(temp_directory), remove_error.message());
    }
  }

  void reset_run_state_locked() {
    active_.store(false, std::memory_order_release);
    accepting_reports_.store(false, std::memory_order_release);
    {
      std::lock_guard<std::mutex> writer_lock(writer_mutex_);
      writer_queue_.clear();
      queued_value_count_ = 0;
      pending_report_count_ = 0;
      writer_failed_ = false;
      writer_error_.clear();
    }
    {
      std::lock_guard<std::mutex> query_lock(query_mutex_);
      query_queue_.clear();
      query_accepting_ = false;
    }
    {
      std::lock_guard<std::mutex> schema_lock(schema_mutex_);
      registered_schemas_.clear();
      single_schemas_.clear();
      next_schema_id_ = 1;
    }
    slot_initialized_.store(false, std::memory_order_release);
    has_finished_slot_.store(false, std::memory_order_release);
    run_id_.clear();
    scenario_.clear();
    database_path_.clear();
    archive_path_.clear();
    archive_temporary_path_.clear();
  }

  mutable std::mutex lifecycle_mutex_;
  std::atomic<bool> active_{false};
  std::atomic<bool> accepting_reports_{false};

  StatsConfig config_;
  std::string scenario_;
  std::string run_id_;
  fs::path database_path_;
  fs::path archive_path_;
  fs::path archive_temporary_path_;
  fs::path last_archive_path_;

  duckdb_database database_ = nullptr;
  duckdb_connection admin_connection_ = nullptr;
  duckdb_connection writer_connection_ = nullptr;
  duckdb_connection query_connection_ = nullptr;

  mutable std::mutex schema_mutex_;
  std::uint64_t next_schema_id_ = 1;
  std::unordered_map<double, StatsSchemaPtr> registered_schemas_;
  std::unordered_map<std::string, StatsSchemaPtr> single_schemas_;

  mutable std::mutex writer_mutex_;
  std::condition_variable writer_condition_;
  std::condition_variable writer_space_condition_;
  std::deque<WriterCommand> writer_queue_;
  std::size_t queued_value_count_ = 0;
  std::size_t pending_report_count_ = 0;
  std::uint64_t next_report_sequence_ = 1;
  bool writer_failed_ = false;
  std::string writer_error_;
  std::atomic<bool> writer_running_{false};
  std::thread writer_thread_;

  std::mutex writer_ready_mutex_;
  std::condition_variable writer_ready_condition_;
  bool writer_ready_ = false;
  bool writer_start_success_ = false;
  std::string writer_start_error_;

  std::mutex query_mutex_;
  std::condition_variable query_condition_;
  std::deque<std::shared_ptr<QueryRequest>> query_queue_;
  bool query_accepting_ = false;
  std::thread query_thread_;

  std::atomic<bool> slot_initialized_{false};
  std::atomic<bool> has_finished_slot_{false};
  std::atomic<double> current_slot_{0.0};
  std::atomic<double> last_finished_slot_{0.0};
};

StatisticsRuntime& statistics_runtime() {
  // Joining worker threads from a function-static destructor can deadlock
  // under the Windows DLL loader lock. Normal simulations call
  // stats_flush_all explicitly. On abnormal shutdown the runtime object is
  // intentionally retained, leaving its DuckDB file recoverable while the
  // operating system reclaims process threads.
  static StatisticsRuntime* runtime = new StatisticsRuntime();
  return *runtime;
}

}  // namespace

namespace tools {

std::size_t pending_stats_entry_count() {
  return statistics_runtime().pending_report_count();
}

}  // namespace tools
}  // namespace hybrisim

extern "C" {

MWORKS_EXPORT void report_stats(const char* tag, const char* stat_type,
                                double current_time, double data_point) {
  hybrisim::util::guard_c_api("report_stats failed", [&] {
    HYBRISIM_SAFE_CHECK_API(tag != nullptr && stat_type != nullptr,
                            "report_stats: tag or stat_type is null");
    if (tag == nullptr || stat_type == nullptr) {
      hybrisim::logger.error("report_stats 拒绝空 tag/stat_type");
      return;
    }
    hybrisim::statistics_runtime().report_single(
        tag, stat_type, current_time, data_point);
  });
}

MWORKS_EXPORT double register_stats_schema(const char* tag,
                                           const char* stat_types_spec) {
  return hybrisim::util::guard_c_api("register_stats_schema failed", [&] {
    HYBRISIM_SAFE_CHECK_API(tag != nullptr && stat_types_spec != nullptr,
                            "register_stats_schema: null input");
    if (tag == nullptr || stat_types_spec == nullptr) return 0.0;
    try {
      return hybrisim::statistics_runtime().register_schema(tag,
                                                            stat_types_spec);
    } catch (const std::exception& exception) {
      hybrisim::logger.error("注册统计 schema 失败: tag={} error={}", tag,
                             exception.what());
      return 0.0;
    }
  });
}

MWORKS_EXPORT void report_stats_batch(double schema_cred,
                                      double current_time,
                                      const double* data_points,
                                      int data_point_count) {
  hybrisim::util::guard_c_api("report_stats_batch failed", [&] {
    HYBRISIM_SAFE_CHECK_API(data_points != nullptr && data_point_count > 0,
                            "report_stats_batch: invalid values/count");
    if (!hybrisim::is_finite_bits(schema_cred) || schema_cred <= 0.0 ||
        data_points == nullptr ||
        data_point_count <= 0) {
      hybrisim::logger.error("拒绝无效统计批次: cred={} count={}",
                             schema_cred, data_point_count);
      return;
    }
    hybrisim::statistics_runtime().report_batch(
        schema_cred, current_time, data_points, data_point_count);
  });
}

MWORKS_EXPORT const char* get_slot_stats(double slot_selector) {
  thread_local std::string serialized_slot_stats;
  return hybrisim::util::guard_c_api("get_slot_stats failed", [&]() {
    serialized_slot_stats =
        hybrisim::statistics_runtime().query_slot(slot_selector);
    return serialized_slot_stats.c_str();
  });
}

MWORKS_EXPORT const char* get_stats_archive_path() {
  thread_local std::string archive_path;
  return hybrisim::util::guard_c_api("get_stats_archive_path failed", [&]() {
    archive_path = hybrisim::statistics_runtime().archive_path();
    return archive_path.c_str();
  });
}

MWORKS_EXPORT void stats_flush() {
  hybrisim::util::guard_c_api("stats_flush failed", [] {
    hybrisim::statistics_runtime().flush();
  });
}

MWORKS_EXPORT MoBoolean stats_flush_all() {
  return hybrisim::util::guard_c_api("stats_flush_all failed", [] {
    return hybrisim::statistics_runtime().finish() ? MoBoolean{1}
                                                   : MoBoolean{0};
  });
}

}  // extern "C"
