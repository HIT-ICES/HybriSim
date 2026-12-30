#pragma once

// PacketPayload：仿真包有效载荷的统一封装对象。
//
// PacketDataStore 以结构体形式持有每个 PayloadID（double UUID）对应的 payload，
// 热路径注册/读取不涉及任何 JSON 序列化或解析。文本形式仅出现在两处：
//   1. 后台落盘持久化时由结构体临时 dump；
//   2. 兼容 C API / 池文件加载边界时按以下 schema parse：
//   {
//     "body":   <业务 payload 原始字符串，缺失或 null 视为空字符串>,
//     "header": <HTTP Header JSON 对象的字符串，缺失视为无 header>,
//     "status": <整数 HTTP 状态码，缺失视为 200>,
//     "method": <HTTP 方法字符串，缺失视为使用 RealConfig 默认>,
//     "path":   <HTTP path 字符串，缺失视为使用 RealConfig 默认>
//   }
//
// body 作为不透明字符串存储，避免业务 JSON 的重复 parse/dump，并逐字节保留
// 空白、键顺序和非 JSON 内容。读取时仍兼容旧版 object/array/number body。
// 所有字段均可选；最简形式 {} 等价于 200 + 空 body + 默认 method/path。
// 这取代了原本分散的 PayloadID/HeaderID/RequestMetaID 三个 UUID 设计。

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <utility>

#include "utils/common.hpp"
#include "utils/export.hpp"

namespace hybrisim::runtime {

struct MWORKS_EXPORT PacketPayload {
  PacketPayload() = default;

  PacketPayload(const PacketPayload& other)
      : body(other.body),
        header(other.header),
        status_code(other.status_code),
        method(other.method),
        path(other.path) {}

  PacketPayload(PacketPayload&& other) noexcept
      : body(std::move(other.body)),
        header(std::move(other.header)),
        status_code(other.status_code),
        method(std::move(other.method)),
        path(std::move(other.path)) {}

  PacketPayload& operator=(const PacketPayload& other) {
    if (this == &other) return *this;
    body = other.body;
    header = other.header;
    status_code = other.status_code;
    method = other.method;
    path = other.path;
    invalidate_header_wire_size_cache();
    return *this;
  }

  PacketPayload& operator=(PacketPayload&& other) noexcept {
    if (this == &other) return *this;
    body = std::move(other.body);
    header = std::move(other.header);
    status_code = other.status_code;
    method = std::move(other.method);
    path = std::move(other.path);
    invalidate_header_wire_size_cache();
    return *this;
  }

  std::string body;       // 业务 payload（原始 JSON 字符串）
  std::string header;     // 协议层 header JSON 字符串（空 = 无 header）
  int status_code = 200;  // HTTP 状态码（请求方向恒为 200）
  std::string method;     // HTTP 方法（空 = 使用 RealConfig 默认）
  std::string path;       // HTTP path（空 = 使用 RealConfig 默认）

  /// 序列化为 JSON 字符串（用于注册到 PacketDataStore 或写入资源池）。
  nlohmann::json to_json() const {
    nlohmann::json j;
    if (!body.empty())
      j["body"] = body;
    else
      j["body"] = nullptr;
    if (!header.empty()) j["header"] = header;
    if (status_code != 200) j["status"] = status_code;
    if (!method.empty()) j["method"] = method;
    if (!path.empty()) j["path"] = path;
    return j;
  }

  std::string dump() const { return to_json().dump(); }

  /// Return the encoded HTTP header section size represented by `header`.
  ///
  /// A valid JSON object is measured as HTTP/1.1 field lines:
  /// `name + ": " + value + "\r\n"`, plus the final empty line. Arrays are
  /// measured as repeated field lines. Non-object values encode no headers.
  std::size_t header_wire_size_bytes() const noexcept {
    if (header.empty()) return 0;

    while (header_wire_size_cache_lock_.test_and_set(std::memory_order_acquire)) {
      std::this_thread::yield();
    }
    if (header_wire_size_cache_valid_ && cached_header_ == header) {
      const std::size_t cached = cached_header_wire_size_bytes_;
      header_wire_size_cache_lock_.clear(std::memory_order_release);
      return cached;
    }

    const std::size_t computed = compute_header_wire_size_bytes();
    cached_header_ = header;
    cached_header_wire_size_bytes_ = computed;
    header_wire_size_cache_valid_ = true;
    header_wire_size_cache_lock_.clear(std::memory_order_release);
    return computed;
  }

  /// Complete simulated wire size.  `fixed_protocol_overhead_bytes` covers
  /// transport/network framing selected by the scenario (for example TCP/IP).
  std::size_t wire_size_bytes(std::size_t fixed_protocol_overhead_bytes = 0) const noexcept {
    return body.size() + header_wire_size_bytes() + fixed_protocol_overhead_bytes;
  }

  /// 从 JSON 对象解析。所有字段缺失时使用默认值；格式异常字段使用默认值。
  static PacketPayload from_json(const nlohmann::json& j) {
    PacketPayload p;
    if (j.is_object()) {
      // 新格式 body 是不透明字符串；旧格式的 JSON 值继续通过 dump() 兼容读取。
      if (j.contains("body") && !j["body"].is_null()) {
        const auto& b = j["body"];
        if (b.is_string())
          p.body = b.get<std::string>();
        else
          p.body = b.dump();
      }
      // header：只接受 JSON 对象或内容为 JSON 对象的字符串。
      if (j.contains("header") && !j["header"].is_null()) {
        const auto& h = j["header"];
        std::string encoded_header;
        if (h.is_string())
          encoded_header = h.get<std::string>();
        else if (h.is_object())
          encoded_header = h.dump();
        const auto parsed_header =
            nlohmann::json::parse(encoded_header, nullptr, false);
        if (parsed_header.is_object()) p.header = std::move(encoded_header);
      }
      // status：必须是整数，否则忽略。
      if (j.contains("status") && j["status"].is_number_integer()) {
        p.status_code = j["status"].get<int>();
      }
      // method / path：必须是字符串。
      if (j.contains("method") && j["method"].is_string()) {
        p.method = j["method"].get<std::string>();
      }
      if (j.contains("path") && j["path"].is_string()) {
        p.path = j["path"].get<std::string>();
      }
    }
    return p;
  }

  /// 从 JSON 字符串解析（仅支持新封装格式）。
  ///
  /// 期望的封装格式（JSONL 每行或兼容 C API 文本）：
  ///   {"body":"原始 payload 字符串","header":..,"status":..,"method":..,"path":..}
  /// 所有字段均可选；{} 表示空 body、状态 200 和默认 method/path。
  ///
  /// 解析失败时会打印 ERROR 日志并把原文本回退到 body 字段，
  /// 以避免数据丢失。旧版裸 body JSON 不属于封装格式。
  /// 非字符串 body 会被序列化为字符串。header 只接受 JSON 对象或内容为 JSON 对象的字符串。
  static PacketPayload from_string(const std::string& json_text) {
    try {
      const auto j = nlohmann::json::parse(json_text);
      return from_json(j);
    } catch (const std::exception& ex) {
      // header-only 工具不应依赖 LoggerFactory；这里直接 stderr 告警。
      std::fprintf(stderr, "[PacketPayload] from_string 解析失败: %s | raw=%.*s\n", ex.what(),
                   static_cast<int>(json_text.size() > 256 ? 256 : json_text.size()),
                   json_text.c_str());
      PacketPayload p;
      p.body = json_text;
      return p;
    }
  }

  /// 从 PacketDataStore 中按 UUID 取出（返回结构体副本，读取后条目标记为 used）。
  static PacketPayload from_store(double uuid);

 private:
  std::size_t compute_header_wire_size_bytes() const noexcept {
    const auto parsed = nlohmann::json::parse(header, nullptr, false);
    if (!parsed.is_object()) return 0;

    std::size_t bytes = 2;  // final CRLF terminating the header section
    for (auto it = parsed.begin(); it != parsed.end(); ++it) {
      if (it.value().is_null()) continue;
      const auto add_value = [&](const nlohmann::json& value) {
        if (value.is_null() || value.is_structured()) return;
        const std::size_t value_size =
            value.is_string() ? value.get_ref<const std::string&>().size()
                              : value.dump().size();
        bytes += it.key().size() + value_size + 4;  // ": " + "\r\n"
      };
      if (it.value().is_array()) {
        for (const auto& value : it.value()) add_value(value);
      } else {
        add_value(it.value());
      }
    }
    return bytes;
  }

  void invalidate_header_wire_size_cache() noexcept {
    header_wire_size_cache_valid_ = false;
    cached_header_.clear();
    cached_header_wire_size_bytes_ = 0;
  }

  mutable std::atomic_flag header_wire_size_cache_lock_ = ATOMIC_FLAG_INIT;
  mutable bool header_wire_size_cache_valid_ = false;
  mutable std::string cached_header_;
  mutable std::size_t cached_header_wire_size_bytes_ = 0;
};

/// 注册 PacketPayload 到 PacketDataStore，返回新分配的 UUID（结构体存储，无序列化）。
MWORKS_EXPORT double register_packet_payload(const PacketPayload& payload);

/// 注册 PacketPayload（以 JSON 文本形式，注册时解析一次），返回新分配的 UUID。
MWORKS_EXPORT double register_packet_payload_json(const std::string& payload_json_text);

}  // namespace hybrisim::runtime
