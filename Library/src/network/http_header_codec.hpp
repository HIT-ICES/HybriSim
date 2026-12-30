#pragma once

#include <string>
#include <utility>
#include <vector>

namespace hybrisim::network {

enum class HttpHeaderDirection {
  Request,
  Response,
};

using HttpHeaderFields = std::vector<std::pair<std::string, std::string>>;

/// Encode safe end-to-end fields as a JSON object. Repeated field names are
/// represented as arrays.
std::string encode_safe_http_headers(HttpHeaderDirection direction,
                                     const HttpHeaderFields& fields);

/// Decode and validate a PacketPayload.header JSON object. Connection-level,
/// framing, internal, malformed, and oversized fields are omitted.
HttpHeaderFields decode_safe_http_headers(HttpHeaderDirection direction,
                                          const std::string& header_json);

}  // namespace hybrisim::network
