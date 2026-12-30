#include "runtime/request_trace.hpp"
#include "runtime/packet_data_store.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace hybrisim::runtime {
namespace {
bool enabled() noexcept {
  static const bool value = [] {
    const char* path = std::getenv("HYBRISIM_REQUEST_TRACE_FILE");
    return path != nullptr && *path != '\0';
  }();
  return value;
}
struct TraceWriter {
  std::mutex mutex;
  std::ofstream stream;
  std::uint64_t sequence = 0;
  bool enabled = false;
  TraceWriter() {
    const char* path = std::getenv("HYBRISIM_REQUEST_TRACE_FILE");
    if (path == nullptr || *path == '\0') return;
    const std::filesystem::path target(path);
    if (target.has_parent_path()) std::filesystem::create_directories(target.parent_path());
    // Every formal run uses a fresh path. Append avoids erasing evidence if the
    // process is restarted; the verifier rejects duplicate request lifecycles.
    stream.open(target, std::ios::app);
    if (!stream) throw std::runtime_error("cannot open request trace file");
    enabled = true;
  }
};
}  // namespace

void trace_request(std::string_view event, std::string_view component, double request_id,
                   const PacketPayload* payload, double related_request_id,
                   std::uint64_t correlation_id, double model_time) noexcept {
  try {
    if (!enabled()) return;
    static TraceWriter writer;
    if (!writer.enabled) return;
    std::lock_guard<std::mutex> lock(writer.mutex);
    nlohmann::json record{
        {"event", event}, {"component", component}, {"request_id", request_id},
        {"related_request_id", related_request_id}, {"correlation_id", correlation_id},
        {"sequence", ++writer.sequence},
        {"steady_ns", std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch()).count()}};
    record["model_time_s"] = std::isfinite(model_time) ? nlohmann::json(model_time) : nlohmann::json(nullptr);
    if (payload != nullptr) {
      record["status"] = payload->status_code;
      const auto body = nlohmann::json::parse(payload->body, nullptr, false);
      if (body.is_object() && body.contains("case_id") && body["case_id"].is_string()) {
        record["case_id"] = body["case_id"].get<std::string>().substr(0, 128);
      }
    }
    writer.stream << record.dump() << '\n';
    writer.stream.flush();
    if (!writer.stream) throw std::runtime_error("request trace write failed");
  } catch (const std::exception& e) {
    // Observation must not change request completion semantics. Missing audit
    // events fail the offline verifier instead of being treated as a pass.
    std::fprintf(stderr, "HybriSim request trace error: %s\n", e.what());
  }
}

void trace_packet(std::string_view event, std::string_view component, double request_id,
                  double payload_id, double related_request_id, double model_time) noexcept {
  if (!enabled()) return;
  const auto payload = get_packet_payload_or_panic(payload_id);
  trace_request(event, component, request_id, payload.get(), related_request_id, 0, model_time);
}
}  // namespace hybrisim::runtime
