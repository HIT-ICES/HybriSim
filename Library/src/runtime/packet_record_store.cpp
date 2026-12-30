#include "runtime/packet_record_store.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

#include "utils/logger.hpp"
#include "runtime/packet_data_store.hpp"

namespace {

using hybrisim::util::LoggerFactory;
LoggerFactory logger("PacketRecordStore");

constexpr std::uint64_t kSlotBits = 26;
constexpr std::uint64_t kSlotBase = std::uint64_t{1} << kSlotBits;
constexpr std::uint64_t kSlotMask = kSlotBase - 1;
constexpr std::uint64_t kMaxExactHandle = (std::uint64_t{1} << 53) - 1;
constexpr std::uint64_t kMaxGeneration = kMaxExactHandle >> kSlotBits;

struct PacketRecordSlot {
  hybrisim::NetPackageRecord record{};
  std::uint64_t generation = 1;
  bool occupied = false;
};

std::mutex& store_mutex() {
  static std::mutex mutex;
  return mutex;
}

std::vector<PacketRecordSlot>& records() {
  static std::vector<PacketRecordSlot> data(1);  // slot 0 is invalid
  return data;
}

std::vector<std::size_t>& free_slots() {
  static std::vector<std::size_t> slots;
  return slots;
}

std::size_t& active_record_count_storage() {
  static std::size_t count = 0;
  return count;
}

struct DecodedHandle {
  std::size_t slot = 0;
  std::uint64_t generation = 0;
};

bool decode_handle(double cred, DecodedHandle* out) {
  if (out == nullptr) return false;

  std::uint64_t bits = 0;
  static_assert(sizeof(bits) == sizeof(cred));
  std::memcpy(&bits, &cred, sizeof(bits));
  const bool non_finite = (bits & 0x7FF0000000000000ULL) == 0x7FF0000000000000ULL;
  const bool negative = (bits & 0x8000000000000000ULL) != 0;
  if (non_finite || negative || cred < 1.0 || cred > static_cast<double>(kMaxExactHandle)) {
    return false;
  }

  const auto raw = static_cast<std::uint64_t>(cred);
  if (static_cast<double>(raw) != cred) return false;

  const auto slot = static_cast<std::size_t>(raw & kSlotMask);
  const auto generation = raw >> kSlotBits;
  if (slot == 0 || generation == 0) return false;

  *out = DecodedHandle{slot, generation};
  return true;
}

double encode_handle(std::size_t slot, std::uint64_t generation) {
  const auto raw = (generation << kSlotBits) | static_cast<std::uint64_t>(slot);
  return static_cast<double>(raw);
}

PacketRecordSlot* find_live_slot(const DecodedHandle& handle) {
  if (handle.slot >= records().size()) return nullptr;
  auto& slot = records()[handle.slot];
  if (!slot.occupied || slot.generation != handle.generation) return nullptr;
  return &slot;
}

hybrisim::NetPackageRecord empty_record() {
  return hybrisim::NetPackageRecord::init(0.0, 0.0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0);
}

}  // namespace

namespace hybrisim::runtime {

double register_packet_record(const hybrisim::NetPackageRecord& record) {
  std::lock_guard<std::mutex> lock(store_mutex());
  std::size_t slot = 0;

  while (!free_slots().empty()) {
    slot = free_slots().back();
    free_slots().pop_back();
    auto& candidate = records()[slot];
    if (candidate.generation < kMaxGeneration) {
      ++candidate.generation;
      candidate.record = record;
      candidate.occupied = true;
      ++active_record_count_storage();
      return encode_handle(slot, candidate.generation);
    }
    slot = 0;  // Retire an exhausted slot permanently so stale handles never alias.
  }

  if (records().size() >= kSlotBase) {
    logger.critical("PacketRecordStore exhausted all representable slots");
    return kInvalidPacketRecordCred;
  }

  records().push_back(PacketRecordSlot{record, 1, true});
  slot = records().size() - 1;
  ++active_record_count_storage();
  return encode_handle(slot, 1);
}

bool register_packet_record_or_drop(
    const hybrisim::NetPackageRecord& record, double* out_cred) {
  if (out_cred == nullptr) {
    drop_packet_payload(record);
    return false;
  }
  *out_cred = register_packet_record(record);
  if (*out_cred != kInvalidPacketRecordCred) return true;
  drop_packet_payload(record);
  return false;
}

bool get_packet_record(double cred, hybrisim::NetPackageRecord* out_record) {
  if (out_record == nullptr) return false;
  DecodedHandle handle;
  if (!decode_handle(cred, &handle)) return false;
  std::lock_guard<std::mutex> lock(store_mutex());
  const auto* slot = find_live_slot(handle);
  if (slot == nullptr) return false;
  *out_record = slot->record;
  return true;
}

bool take_packet_record(double cred, hybrisim::NetPackageRecord* out_record) {
  if (out_record == nullptr) return false;
  DecodedHandle handle;
  if (!decode_handle(cred, &handle)) return false;

  std::lock_guard<std::mutex> lock(store_mutex());
  auto* slot = find_live_slot(handle);
  if (slot == nullptr) return false;
  *out_record = slot->record;
  slot->record = empty_record();
  slot->occupied = false;
  --active_record_count_storage();
  if (slot->generation < kMaxGeneration) {
    free_slots().push_back(handle.slot);
  }
  return true;
}

hybrisim::NetPackageRecord get_packet_record_or_empty(double cred) {
  hybrisim::NetPackageRecord record = empty_record();
  (void)get_packet_record(cred, &record);
  return record;
}

void drop_packet_payload(const hybrisim::NetPackageRecord& record) {
  if (record.payload_id != 0.0) {
    (void)remove_packet_json(record.payload_id);
  }
}

bool drop_packet_record(double cred) {
  hybrisim::NetPackageRecord record;
  if (!take_packet_record(cred, &record)) return false;
  drop_packet_payload(record);
  return true;
}

void reset_packet_record_store() {
  std::vector<double> payload_ids;
  {
    std::lock_guard<std::mutex> lock(store_mutex());
    free_slots().clear();
    for (std::size_t slot_index = 1; slot_index < records().size(); ++slot_index) {
      auto& slot = records()[slot_index];
      if (slot.occupied && slot.record.payload_id != 0.0) {
        payload_ids.push_back(slot.record.payload_id);
      }
      slot.record = empty_record();
      slot.occupied = false;
      if (slot.generation < kMaxGeneration) {
        ++slot.generation;
        free_slots().push_back(slot_index);
      }
    }
    active_record_count_storage() = 0;
  }
  for (const double payload_id : payload_ids) {
    (void)remove_packet_json(payload_id);
  }
}

std::uint64_t packet_record_active_count() {
  std::lock_guard<std::mutex> lock(store_mutex());
  return static_cast<std::uint64_t>(active_record_count_storage());
}

double rewrite_packet_record_fields_in_place(
    double cred, double ip_from, double ip_to, std::int32_t port_from,
    std::int32_t port_to, double timestamp) {
  DecodedHandle handle;
  if (!decode_handle(cred, &handle)) return kInvalidPacketRecordCred;

  std::lock_guard<std::mutex> lock(store_mutex());
  auto* slot = find_live_slot(handle);
  if (slot == nullptr) return kInvalidPacketRecordCred;
  slot->record.ip_from = ip_from;
  slot->record.ip_to = ip_to;
  slot->record.port_from = port_from;
  slot->record.port_to = port_to;
  slot->record.timestamp = timestamp;
  return cred;
}

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT double packet_record_create(double ip_from, double ip_to,
                                          std::int32_t port_from, std::int32_t port_to,
                                          std::int32_t pkg_id, double payload_size,
                                          double timestamp, double request_id,
                                          double payload_id) {
  return hybrisim::runtime::register_packet_record(hybrisim::NetPackageRecord::init(
      ip_from, ip_to, port_from, port_to, pkg_id, payload_size, timestamp, request_id,
      payload_id));
}

MWORKS_EXPORT double packet_record_rewrite_fields_in_place(
    double pkg_cred, double ip_from, double ip_to,
    std::int32_t port_from, std::int32_t port_to, double timestamp) {
  return hybrisim::runtime::rewrite_packet_record_fields_in_place(
      pkg_cred, ip_from, ip_to, port_from, port_to, timestamp);
}

MWORKS_EXPORT void packet_record_destroy(double pkg_cred) {
  (void)hybrisim::runtime::drop_packet_record(pkg_cred);
}

MWORKS_EXPORT int packet_record_is_valid(double pkg_cred) {
  hybrisim::NetPackageRecord rec;
  return hybrisim::runtime::get_packet_record(pkg_cred, &rec) ? 1 : 0;
}

MWORKS_EXPORT std::uint64_t packet_record_active_count() {
  return hybrisim::runtime::packet_record_active_count();
}

MWORKS_EXPORT void packet_record_reset() {
  hybrisim::runtime::reset_packet_record_store();
}

MWORKS_EXPORT double packet_record_get_ip_from(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).ip_from;
}

MWORKS_EXPORT double packet_record_get_ip_to(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).ip_to;
}

MWORKS_EXPORT std::int32_t packet_record_get_port_from(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).port_from;
}

MWORKS_EXPORT std::int32_t packet_record_get_port_to(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).port_to;
}

MWORKS_EXPORT std::int32_t packet_record_get_pkg_id(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).pkg_id;
}

MWORKS_EXPORT double packet_record_get_payload_size(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).payload_size;
}

MWORKS_EXPORT double packet_record_get_timestamp(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).timestamp;
}

MWORKS_EXPORT double packet_record_get_request_id(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).request_id;
}

MWORKS_EXPORT double packet_record_get_payload_id(double pkg_cred) {
  return hybrisim::runtime::get_packet_record_or_empty(pkg_cred).payload_id;
}

MWORKS_EXPORT int packet_record_get_fields(
    double pkg_cred, double* ip_from, double* ip_to,
    std::int32_t* port_from, std::int32_t* port_to, std::int32_t* pkg_id,
    double* payload_size, double* timestamp,
    double* request_id, double* payload_id) {
  if (ip_from == nullptr || ip_to == nullptr || port_from == nullptr ||
      port_to == nullptr || pkg_id == nullptr || payload_size == nullptr ||
      timestamp == nullptr || request_id == nullptr || payload_id == nullptr) {
    return 0;
  }

  *ip_from = 0.0;
  *ip_to = 0.0;
  *port_from = 0;
  *port_to = 0;
  *pkg_id = 0;
  *payload_size = 0.0;
  *timestamp = 0.0;
  *request_id = 0.0;
  *payload_id = 0.0;

  DecodedHandle handle;
  if (!decode_handle(pkg_cred, &handle)) return 0;
  std::lock_guard<std::mutex> lock(store_mutex());
  const auto* slot = find_live_slot(handle);
  if (slot == nullptr) return 0;
  const auto& record = slot->record;
  *ip_from = record.ip_from;
  *ip_to = record.ip_to;
  *port_from = record.port_from;
  *port_to = record.port_to;
  *pkg_id = record.pkg_id;
  *payload_size = record.payload_size;
  *timestamp = record.timestamp;
  *request_id = record.request_id;
  *payload_id = record.payload_id;
  return 1;
}

}  // extern "C"
