#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hybrisim::detail {

// Reserves exact-integer IDs in [2^payload_bits, 2^(payload_bits + 1)).
// Preferred hashes retain the historical ID in the common case.  Collisions
// use an odd-step probe, which visits every slot in the selected shard.
class DeterministicIdAllocator {
 public:
  DeterministicIdAllocator(unsigned int payload_bits, unsigned int shard_bits) {
    if (payload_bits == 0U || payload_bits > 52U || shard_bits > 6U || shard_bits >= payload_bits) {
      throw std::invalid_argument(
          "DeterministicIdAllocator requires 1-52 payload bits and fewer "
          "shard bits");
    }
    namespace_base_ = std::uint64_t{1} << payload_bits;
    shard_bits_ = shard_bits;
    shard_count_ = std::uint64_t{1} << shard_bits_;
    shard_mask_ = shard_count_ - 1U;
    slots_per_shard_ = std::uint64_t{1} << (payload_bits - shard_bits_);
    slot_mask_ = slots_per_shard_ - 1U;
    shards_.reserve(static_cast<std::size_t>(shard_count_));
    for (std::uint64_t index = 0; index < shard_count_; ++index) {
      shards_.push_back(std::make_unique<Shard>());
    }
  }

  std::uint64_t reserve(std::uint64_t parent_bits, std::string_view scope,
                        std::uint64_t discriminator, std::uint64_t preferred_hash) {
    const std::uint64_t shard_index = preferred_hash & shard_mask_;
    Shard& shard = *shards_[static_cast<std::size_t>(shard_index)];
    std::lock_guard<std::mutex> lock(shard.mutex);
    const DerivationKey key{parent_bits, intern_scope_locked(shard, scope), discriminator};
    std::uint64_t slot = (preferred_hash >> shard_bits_) & slot_mask_;
    const std::uint64_t step = (mix64(preferred_hash ^ kProbeDomain) & slot_mask_) | 1U;

    for (std::uint64_t probes = 0; probes < slots_per_shard_; ++probes) {
      const std::uint64_t payload = (slot << shard_bits_) | shard_index;
      const std::uint64_t id = namespace_base_ | payload;
      const auto assigned = shard.assignments.find(id);
      if (assigned == shard.assignments.end()) {
        shard.assignments.emplace(id, key);
        return id;
      }
      if (assigned->second == key) {
        return id;
      }
      slot = (slot + step) & slot_mask_;
    }

    throw std::overflow_error("DeterministicIdAllocator exact-double namespace exhausted");
  }

  void clear() {
    std::vector<std::unique_lock<std::mutex>> locks;
    locks.reserve(shards_.size());
    for (const auto& shard : shards_) {
      locks.emplace_back(shard->mutex);
    }
    for (const auto& shard : shards_) {
      std::unordered_map<std::uint64_t, DerivationKey>().swap(shard->assignments);
      std::unordered_map<std::string, std::uint64_t>().swap(shard->scope_ids);
      shard->next_scope_id = 1;
    }
  }

  [[nodiscard]] std::size_t size() const {
    std::size_t total = 0;
    for (const auto& shard : shards_) {
      std::lock_guard<std::mutex> lock(shard->mutex);
      total += shard->assignments.size();
    }
    return total;
  }

 private:
  struct DerivationKey {
    std::uint64_t parent_bits;
    std::uint64_t scope_id;
    std::uint64_t discriminator;

    bool operator==(const DerivationKey&) const = default;
  };

  struct Shard {
    mutable std::mutex mutex;
    std::uint64_t next_scope_id = 1;
    std::unordered_map<std::uint64_t, DerivationKey> assignments;
    std::unordered_map<std::string, std::uint64_t> scope_ids;
  };

  static constexpr std::uint64_t kProbeDomain = 0x554E495155455F49ULL;

  static std::uint64_t mix64(std::uint64_t value) {
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
  }

  static std::uint64_t intern_scope_locked(Shard& shard, std::string_view scope) {
    std::string owned_scope(scope);
    const auto existing = shard.scope_ids.find(owned_scope);
    if (existing != shard.scope_ids.end()) {
      return existing->second;
    }
    if (shard.next_scope_id == std::numeric_limits<std::uint64_t>::max()) {
      throw std::overflow_error("DeterministicIdAllocator scope namespace exhausted");
    }
    const std::uint64_t id = shard.next_scope_id++;
    shard.scope_ids.emplace(std::move(owned_scope), id);
    return id;
  }

  std::uint64_t namespace_base_ = 0;
  unsigned int shard_bits_ = 0;
  std::uint64_t shard_count_ = 0;
  std::uint64_t shard_mask_ = 0;
  std::uint64_t slots_per_shard_ = 0;
  std::uint64_t slot_mask_ = 0;
  std::vector<std::unique_ptr<Shard>> shards_;
};

}  // namespace hybrisim::detail
