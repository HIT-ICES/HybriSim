#pragma once

#include <cstdint>

#include "mworks/mo_type.h"
#include "utils/common.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

constexpr double kInvalidPacketRecordCred = 0.0;

double register_packet_record(const hybrisim::NetPackageRecord& record);
/**
 * Register a record while transferring payload ownership to the record store.
 * If the handle store is exhausted, the payload is dropped and false is
 * returned so queue/runtime pop boundaries cannot leak an already-popped item.
 */
bool register_packet_record_or_drop(const hybrisim::NetPackageRecord& record,
                                    double* out_cred);
bool get_packet_record(double cred, hybrisim::NetPackageRecord* out_record);
bool take_packet_record(double cred, hybrisim::NetPackageRecord* out_record);
hybrisim::NetPackageRecord get_packet_record_or_empty(double cred);
void drop_packet_payload(const hybrisim::NetPackageRecord& record);
bool drop_packet_record(double cred);
void reset_packet_record_store();
std::uint64_t packet_record_active_count();
double rewrite_packet_record_fields_in_place(
    double cred, double ip_from, double ip_to, std::int32_t port_from,
    std::int32_t port_to, double timestamp);

}  // namespace hybrisim::runtime

extern "C" {

MWORKS_EXPORT MoReal packet_record_create(MoReal ip_from, MoReal ip_to,
                                          MoInteger port_from, MoInteger port_to,
                                          MoInteger pkg_id, MoReal payload_size,
                                          MoReal timestamp, MoReal request_id,
                                          MoReal payload_id);
MWORKS_EXPORT MoReal packet_record_rewrite_fields_in_place(
    MoReal pkg_cred, MoReal ip_from, MoReal ip_to, MoInteger port_from,
    MoInteger port_to, MoReal timestamp);
MWORKS_EXPORT void packet_record_destroy(MoReal pkg_cred);
MWORKS_EXPORT MoBoolean packet_record_is_valid(MoReal pkg_cred);
MWORKS_EXPORT std::uint64_t packet_record_active_count();
MWORKS_EXPORT void packet_record_reset();

MWORKS_EXPORT MoReal packet_record_get_ip_from(MoReal pkg_cred);
MWORKS_EXPORT MoReal packet_record_get_ip_to(MoReal pkg_cred);
MWORKS_EXPORT MoInteger packet_record_get_port_from(MoReal pkg_cred);
MWORKS_EXPORT MoInteger packet_record_get_port_to(MoReal pkg_cred);
MWORKS_EXPORT MoInteger packet_record_get_pkg_id(MoReal pkg_cred);
MWORKS_EXPORT MoReal packet_record_get_payload_size(MoReal pkg_cred);
MWORKS_EXPORT MoReal packet_record_get_timestamp(MoReal pkg_cred);
MWORKS_EXPORT MoReal packet_record_get_request_id(MoReal pkg_cred);
MWORKS_EXPORT MoReal packet_record_get_payload_id(MoReal pkg_cred);
MWORKS_EXPORT MoBoolean packet_record_get_fields(
    MoReal pkg_cred, MoReal* ip_from, MoReal* ip_to,
    MoInteger* port_from, MoInteger* port_to, MoInteger* pkg_id,
    MoReal* payload_size, MoReal* timestamp,
    MoReal* request_id, MoReal* payload_id);

}  // extern "C"
