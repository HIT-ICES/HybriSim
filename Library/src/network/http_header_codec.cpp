#include "network/http_header_codec.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hybrisim::network {

namespace {

constexpr std::size_t kMaxHeaderFields = 256;
constexpr std::size_t kMaxHeaderNameBytes = 256;
constexpr std::size_t kMaxHeaderValueBytes = 64 * 1024;
constexpr std::size_t kMaxHeaderTotalBytes = 256 * 1024;

struct HeaderGroup {
  std::string name;
  std::vector<std::string> values;
};

std::string lower_ascii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return value;
}

std::string trim_ascii(std::string value) {
  const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
  value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
  return value;
}

bool valid_header_name(const std::string& name) {
  if (name.empty() || name.size() > kMaxHeaderNameBytes) return false;
  for (unsigned char ch : name) {
    const bool alpha_numeric = std::isalnum(ch) != 0;
    const bool token = ch == '!' || ch == '#' || ch == '$' || ch == '%' || ch == '&' ||
                       ch == '\'' || ch == '*' || ch == '+' || ch == '-' || ch == '.' ||
                       ch == '^' || ch == '_' || ch == '`' || ch == '|' || ch == '~';
    if (!alpha_numeric && !token) return false;
  }
  return true;
}

bool valid_header_value(const std::string& value) {
  return value.size() <= kMaxHeaderValueBytes && value.find('\r') == std::string::npos &&
         value.find('\n') == std::string::npos && value.find('\0') == std::string::npos;
}

std::unordered_set<std::string> connection_tokens(const HttpHeaderFields& fields) {
  std::unordered_set<std::string> tokens;
  for (const auto& [name, value] : fields) {
    if (lower_ascii(name) != "connection") continue;
    std::istringstream stream(value);
    std::string token;
    while (std::getline(stream, token, ',')) {
      token = lower_ascii(trim_ascii(std::move(token)));
      if (!token.empty()) tokens.insert(std::move(token));
    }
  }
  return tokens;
}

bool blocked_header(HttpHeaderDirection direction, const std::string& name,
                    const std::unordered_set<std::string>& connection_fields) {
  const std::string lower = lower_ascii(name);
  if (lower.empty() || lower.front() == ':' || connection_fields.count(lower) != 0) {
    return true;
  }
  if (lower == "connection" || lower == "content-length" || lower == "keep-alive" ||
      lower == "proxy-authenticate" || lower == "proxy-authorization" ||
      lower == "proxy-connection" || lower == "te" || lower == "trailer" ||
      lower == "transfer-encoding" || lower == "upgrade" || lower == "x-sim-header") {
    return true;
  }
  if (direction == HttpHeaderDirection::Request &&
      (lower == "host" || lower == "set-cookie" || lower == "x-request-id")) {
    return true;
  }
  return false;
}

HttpHeaderFields json_fields(const nlohmann::json& object) {
  HttpHeaderFields fields;
  if (!object.is_object()) return fields;
  for (auto it = object.begin(); it != object.end(); ++it) {
    const std::string name = it.key();
    if (it.value().is_string()) {
      fields.emplace_back(name, it.value().get<std::string>());
      continue;
    }
    if (it.value().is_array()) {
      for (const auto& item : it.value()) {
        if (item.is_string()) {
          fields.emplace_back(name, item.get<std::string>());
        } else if (!item.is_null() && !item.is_structured()) {
          fields.emplace_back(name, item.dump());
        }
      }
      continue;
    }
    if (!it.value().is_null() && !it.value().is_structured()) {
      fields.emplace_back(name, it.value().dump());
    }
  }
  return fields;
}

HttpHeaderFields safe_fields(HttpHeaderDirection direction, const HttpHeaderFields& fields,
                             const std::unordered_set<std::string>& connection_fields) {
  HttpHeaderFields result;
  result.reserve(std::min(fields.size(), kMaxHeaderFields));
  std::size_t total_bytes = 0;
  for (const auto& [name, value] : fields) {
    if (result.size() >= kMaxHeaderFields || !valid_header_name(name) ||
        !valid_header_value(value) || blocked_header(direction, name, connection_fields)) {
      continue;
    }
    const std::size_t field_bytes = name.size() + value.size();
    if (field_bytes > kMaxHeaderTotalBytes - total_bytes) continue;
    result.emplace_back(name, value);
    total_bytes += field_bytes;
  }
  return result;
}

bool add_group(std::vector<HeaderGroup>& groups, const std::pair<std::string, std::string>& field,
               std::size_t& field_count, std::size_t& total_bytes) {
  if (field_count >= kMaxHeaderFields) return false;
  const std::size_t field_bytes = field.first.size() + field.second.size();
  if (field_bytes > kMaxHeaderTotalBytes - total_bytes) return false;

  const std::string expected = lower_ascii(field.first);
  auto group = std::find_if(groups.begin(), groups.end(),
                            [&](const auto& item) { return lower_ascii(item.name) == expected; });
  if (group == groups.end()) {
    groups.push_back(HeaderGroup{field.first, {field.second}});
  } else {
    group->values.push_back(field.second);
  }
  ++field_count;
  total_bytes += field_bytes;
  return true;
}

}  // namespace

std::string encode_safe_http_headers(HttpHeaderDirection direction,
                                     const HttpHeaderFields& fields) {
  const auto connection_fields = connection_tokens(fields);
  const HttpHeaderFields safe = safe_fields(direction, fields, connection_fields);

  std::vector<HeaderGroup> groups;
  std::size_t field_count = 0;
  std::size_t total_bytes = 0;
  for (const auto& field : safe) {
    add_group(groups, field, field_count, total_bytes);
  }

  nlohmann::json encoded = nlohmann::json::object();
  for (const auto& group : groups) {
    if (group.values.size() == 1) {
      encoded[group.name] = group.values.front();
    } else {
      encoded[group.name] = group.values;
    }
  }
  return encoded.empty() ? std::string{} : encoded.dump();
}

HttpHeaderFields decode_safe_http_headers(HttpHeaderDirection direction,
                                          const std::string& header_json) {
  if (header_json.empty()) return {};
  const auto parsed = nlohmann::json::parse(header_json, nullptr, false);
  if (!parsed.is_object()) return {};
  const auto fields = json_fields(parsed);
  return safe_fields(direction, fields, connection_tokens(fields));
}

}  // namespace hybrisim::network
