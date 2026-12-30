#include "network/nat_table.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "utils/env.hpp"
#include "utils/file.hpp"
#include "utils/logger.hpp"
#include "utils/safe_check.hpp"

namespace {

using hybrisim::util::FileHelper;
using hybrisim::util::LoggerFactory;

LoggerFactory logger("NatTable");

constexpr std::size_t kMaxNatTables = 16;
constexpr std::size_t kCredentialSlotBits = 4;
constexpr std::uint64_t kCredentialSlotMask =
    (std::uint64_t{1} << kCredentialSlotBits) - 1;
// Integer-valued doubles are exact through 2^53. Keep the encoded credential
// at or below 2^53 - 1 so Modelica Real round-trips without aliasing a slot.
constexpr std::uint64_t kMaxCredentialGeneration =
    ((std::uint64_t{1} << 53) - 1) >> kCredentialSlotBits;

double load_nat_timeout_s() {
  constexpr double kDefaultTimeoutS = 30.0;
  double timeout_s = kDefaultTimeoutS;
  try {
    const std::string path =
        get_env_or_default("CNS_NAT_POLICY_FILE", "policy/nat_policy.json");
    const nlohmann::json root = FileHelper::ReadResourceJson(path);
    timeout_s = root.value("nat_timeout_s", kDefaultTimeoutS);
    if (!std::isfinite(timeout_s) || timeout_s <= 0.0) {
      timeout_s = kDefaultTimeoutS;
    }
  } catch (...) {
    HYBRISIM_WARN_LOG(
        logger,
        "NAT超时配置加载失败，使用默认模型时间超时: timeout=30s");
  }
  HYBRISIM_INFO_LOG(logger, "NAT模型时间超时配置: timeout={}s", timeout_s);
  return timeout_s;
}

class NatTable {
 public:
  explicit NatTable(double timeout_s) : timeout_s_(timeout_s) {
    free_ports_.reserve(kMaxPort - kMinPort + 1);
    for (std::int32_t port = kMaxPort; port >= kMinPort; --port) {
      free_ports_.push_back(port);
    }
  }

  std::int32_t allocate(double internal_ip) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (free_ports_.empty()) {
      ++ports_exhausted_count_;
      if (hybrisim::util::should_log_sample(ports_exhausted_count_)) {
        HYBRISIM_WARN_LOG(logger, "allocate: ports exhausted count={} ip={}",
                          ports_exhausted_count_, internal_ip);
      }
      return -1;
    }

    const std::int32_t port = free_ports_.back();
    free_ports_.pop_back();
    entries_[port] = Entry{internal_ip, current_model_time_};
    HYBRISIM_DEBUG_LOG(logger, "allocate: port={} -> ip={} model_time={}",
                       port, internal_ip, current_model_time_);
    return port;
  }

  double lookup(std::int32_t ephemeral_port) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = entries_.find(ephemeral_port);
    return it == entries_.end() ? 0.0 : it->second.internal_ip;
  }

  void release(std::int32_t ephemeral_port) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = entries_.find(ephemeral_port);
    if (it == entries_.end()) return;

    HYBRISIM_DEBUG_LOG(logger, "release: port={} -> ip={}", ephemeral_port,
                       it->second.internal_ip);
    entries_.erase(it);
    free_ports_.push_back(ephemeral_port);
  }

  void tick(double current_model_time) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!std::isfinite(current_model_time) ||
        current_model_time < current_model_time_) {
      HYBRISIM_SAFE_CHECK_API(
          false, "NatTable: model time must be finite and monotonic");
      return;
    }

    current_model_time_ = current_model_time;
    std::size_t released = 0;
    for (auto it = entries_.begin(); it != entries_.end();) {
      const double age = current_model_time_ - it->second.allocated_at;
      if (age > timeout_s_) {
        HYBRISIM_DEBUG_LOG(
            logger,
            "模型时间超时释放NAT端口: port={} ip={} age={:.6f}s",
            it->first, it->second.internal_ip, age);
        free_ports_.push_back(it->first);
        it = entries_.erase(it);
        ++released;
      } else {
        ++it;
      }
    }
    if (released > 0) {
      HYBRISIM_INFO_LOG(logger, "NAT模型时间推进释放了{}个超时端口",
                        released);
    }
  }

  std::int32_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<std::int32_t>(entries_.size());
  }

 private:
  struct Entry {
    double internal_ip = 0.0;
    double allocated_at = 0.0;
  };

  mutable std::mutex mutex_;
  std::unordered_map<std::int32_t, Entry> entries_;
  std::vector<std::int32_t> free_ports_;
  double timeout_s_ = 30.0;
  double current_model_time_ = 0.0;
  std::uint64_t ports_exhausted_count_ = 0;

  static constexpr std::int32_t kMinPort = 49152;
  static constexpr std::int32_t kMaxPort = 65535;
};

struct NatTableSlot {
  std::uint64_t generation = 0;
  std::shared_ptr<NatTable> table;
};

class NatTableRegistry {
 public:
  double create() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!timeout_s_.has_value()) timeout_s_ = load_nat_timeout_s();

    for (std::size_t slot_index = 0; slot_index < slots_.size(); ++slot_index) {
      NatTableSlot& slot = slots_[slot_index];
      if (slot.table) continue;

      slot.generation = next_generation(slot.generation);
      slot.table = std::make_shared<NatTable>(*timeout_s_);
      ++active_count_;
      const std::uint64_t credential =
          (slot.generation << kCredentialSlotBits) | slot_index;
      HYBRISIM_DEBUG_LOG(logger, "create: credential={} slot={} generation={}",
                         credential, slot_index, slot.generation);
      return static_cast<double>(credential);
    }

    HYBRISIM_SAFE_CHECK_API(false, "NatTable: store full");
    return -1.0;
  }

  std::shared_ptr<NatTable> get(double credential) const {
    const auto decoded = decode(credential);
    if (!decoded.has_value()) return {};

    std::lock_guard<std::mutex> lock(mutex_);
    const NatTableSlot& slot = slots_[decoded->slot];
    if (!slot.table || slot.generation != decoded->generation) return {};
    return slot.table;
  }

  void destroy(double credential) {
    const auto decoded = decode(credential);
    if (!decoded.has_value()) return;

    std::lock_guard<std::mutex> lock(mutex_);
    NatTableSlot& slot = slots_[decoded->slot];
    if (!slot.table || slot.generation != decoded->generation) return;
    slot.table.reset();
    --active_count_;
  }

  void reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (NatTableSlot& slot : slots_) slot.table.reset();
    active_count_ = 0;
    timeout_s_.reset();
  }

  std::size_t active_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_count_;
  }

 private:
  struct DecodedCredential {
    std::size_t slot = 0;
    std::uint64_t generation = 0;
  };

  static std::optional<DecodedCredential> decode(double credential) {
    if (!std::isfinite(credential) || credential < 0.0 ||
        credential != std::trunc(credential) ||
        credential > static_cast<double>((std::uint64_t{1} << 53) - 1)) {
      return std::nullopt;
    }
    const auto encoded = static_cast<std::uint64_t>(credential);
    const std::size_t slot =
        static_cast<std::size_t>(encoded & kCredentialSlotMask);
    const std::uint64_t generation = encoded >> kCredentialSlotBits;
    if (slot >= kMaxNatTables || generation == 0) return std::nullopt;
    return DecodedCredential{slot, generation};
  }

  static std::uint64_t next_generation(std::uint64_t generation) {
    return generation >= kMaxCredentialGeneration ? 1 : generation + 1;
  }

  mutable std::mutex mutex_;
  std::array<NatTableSlot, kMaxNatTables> slots_{};
  std::optional<double> timeout_s_;
  std::size_t active_count_ = 0;
};

NatTableRegistry& registry() {
  // Process-lifetime ownership avoids DLL static-destruction order coupling.
  static auto* value = new NatTableRegistry();
  return *value;
}

std::shared_ptr<NatTable> get_or_panic(double credential) {
  auto table = registry().get(credential);
  HYBRISIM_SAFE_CHECK_API(table != nullptr,
                          "NatTable: invalid or stale credential");
  return table;
}

}  // namespace

namespace hybrisim::network {

void reset_all_nat_tables() { registry().reset(); }

std::size_t active_nat_table_count() { return registry().active_count(); }

}  // namespace hybrisim::network

extern "C" {

MWORKS_EXPORT MoReal nat_table_create() { return registry().create(); }

MWORKS_EXPORT void nat_table_destroy(MoReal cred) {
  HYBRISIM_DEBUG_LOG(logger, "destroy: cred={}", cred);
  registry().destroy(cred);
}

MWORKS_EXPORT MoInteger nat_table_allocate(MoReal cred, MoReal internal_ip) {
  const auto table = get_or_panic(cred);
  return table ? table->allocate(internal_ip) : -1;
}

MWORKS_EXPORT MoReal nat_table_lookup(MoReal cred, MoInteger ephemeral_port) {
  const auto table = get_or_panic(cred);
  return table ? table->lookup(ephemeral_port) : 0.0;
}

MWORKS_EXPORT void nat_table_release(MoReal cred, MoInteger ephemeral_port) {
  const auto table = get_or_panic(cred);
  if (table) table->release(ephemeral_port);
}

MWORKS_EXPORT void nat_table_tick(MoReal cred, MoReal current_model_time) {
  const auto table = get_or_panic(cred);
  if (table) table->tick(current_model_time);
}

MWORKS_EXPORT MoInteger nat_table_size(MoReal cred) {
  const auto table = get_or_panic(cred);
  return table ? table->size() : 0;
}

}  // extern "C"
