#include "utils/uuid.hpp"

#include <atomic>
#include <bit>

#include "utils/deterministic_id_allocator.hpp"

namespace {
std::atomic<std::uint64_t> packet_counter{0};
std::atomic<std::uint64_t> request_counter{0};
hybrisim::detail::DeterministicIdAllocator derived_packet_ids(52U, 6U);
hybrisim::detail::DeterministicIdAllocator derived_request_ids(52U, 6U);

std::uint64_t mix64(std::uint64_t value) {
  value += 0x9E3779B97F4A7C15ULL;
  value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
  return value ^ (value >> 31U);
}

std::uint64_t stable_string_hash(std::string_view value) {
  std::uint64_t hash = 1469598103934665603ULL;
  for (const unsigned char ch : value) {
    hash ^= ch;
    hash *= 1099511628211ULL;
  }
  return hash;
}
}  // namespace

namespace hybrisim {

double next_packet_uuid() {
  return static_cast<double>(packet_counter.fetch_add(1, std::memory_order_relaxed) + 1);
}

double next_request_uuid() {
  return static_cast<double>(request_counter.fetch_add(1, std::memory_order_relaxed) + 1);
}

double derive_child_request_uuid(double parent_request_id, std::string_view scope,
                                 std::uint64_t ordinal) {
  const std::uint64_t parent_bits = std::bit_cast<std::uint64_t>(parent_request_id);
  const std::uint64_t mixed = mix64(parent_bits ^ stable_string_hash(scope) ^ mix64(ordinal));
  return static_cast<double>(derived_request_ids.reserve(parent_bits, scope, ordinal, mixed));
}

double derive_packet_uuid(double parent_request_id, std::string_view scope, std::uint64_t purpose) {
  constexpr std::uint64_t kPacketDomain = 0x5041434B45545F49ULL;
  const std::uint64_t parent_bits = std::bit_cast<std::uint64_t>(parent_request_id);
  const std::uint64_t mixed =
      mix64(parent_bits ^ stable_string_hash(scope) ^ mix64(purpose) ^ kPacketDomain);
  return static_cast<double>(derived_packet_ids.reserve(parent_bits, scope, purpose, mixed));
}

void reset_packet_uuids() {
  packet_counter.store(0, std::memory_order_release);
  request_counter.store(0, std::memory_order_release);
  derived_packet_ids.clear();
  derived_request_ids.clear();
}

}  // namespace hybrisim
