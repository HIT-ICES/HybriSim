#include "bridge/bridge_auth.hpp"

#include <algorithm>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

namespace hybrisim::bridge {
namespace {

#ifdef _WIN32
void require_nt(NTSTATUS status, const char* action) {
  if (status < 0) throw std::runtime_error(std::string("bridge auth: ") + action + " failed");
}

std::array<std::byte, 32> hmac_sha256(std::span<const std::byte> token,
                                     const std::vector<std::byte>& input) {
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  require_nt(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                         BCRYPT_ALG_HANDLE_HMAC_FLAG),
             "open SHA-256 provider");
  DWORD object_size = 0;
  DWORD result_size = 0;
  NTSTATUS status = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
                                      reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size),
                                      &result_size, 0);
  if (status < 0) {
    BCryptCloseAlgorithmProvider(algorithm, 0);
    require_nt(status, "query hash object size");
  }
  std::vector<UCHAR> object(object_size);
  BCRYPT_HASH_HANDLE hash = nullptr;
  status = BCryptCreateHash(algorithm, &hash, object.data(), object_size,
                            reinterpret_cast<PUCHAR>(const_cast<std::byte*>(token.data())),
                            static_cast<ULONG>(token.size()), 0);
  if (status < 0) {
    BCryptCloseAlgorithmProvider(algorithm, 0);
    require_nt(status, "create HMAC");
  }
  status = BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<std::byte*>(input.data())),
                          static_cast<ULONG>(input.size()), 0);
  std::array<std::byte, 32> result{};
  if (status >= 0) {
    status = BCryptFinishHash(hash, reinterpret_cast<PUCHAR>(result.data()),
                              static_cast<ULONG>(result.size()), 0);
  }
  BCryptDestroyHash(hash);
  BCryptCloseAlgorithmProvider(algorithm, 0);
  require_nt(status, "finish HMAC");
  return result;
}
#endif

void append_u32(std::vector<std::byte>& output, std::uint32_t value) {
  for (int shift = 24; shift >= 0; shift -= 8) output.push_back(std::byte(value >> shift));
}

void append_u64(std::vector<std::byte>& output, std::uint64_t value) {
  for (int shift = 56; shift >= 0; shift -= 8) output.push_back(std::byte(value >> shift));
}

void append_string(std::vector<std::byte>& output, std::string_view value) {
  if (value.size() > UINT32_MAX) throw std::invalid_argument("bridge auth: string too large");
  append_u32(output, static_cast<std::uint32_t>(value.size()));
  const auto* bytes = reinterpret_cast<const std::byte*>(value.data());
  output.insert(output.end(), bytes, bytes + value.size());
}

void append_domain(std::vector<std::byte>& output, std::string_view value) {
  const auto* bytes = reinterpret_cast<const std::byte*>(value.data());
  output.insert(output.end(), bytes, bytes + value.size());
  output.push_back(std::byte{0});
}

}  // namespace

std::array<std::byte, 32> secure_random_nonce() {
#ifdef _WIN32
  std::array<std::byte, 32> result{};
  require_nt(BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(result.data()),
                            static_cast<ULONG>(result.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG),
             "generate nonce");
  return result;
#else
  throw std::runtime_error("bridge client is not implemented on this platform");
#endif
}

std::array<std::byte, 32> client_auth_tag(std::span<const std::byte> token,
                                         const ClientHello& hello) {
#ifdef _WIN32
  std::vector<std::byte> input;
  append_domain(input, "hybrisim-bridge-client-hello-v1");
  append_string(input, hello.client_instance);
  append_u64(input, hello.scenario_generation);
  append_u32(input, hello.lane_index);
  append_u32(input, hello.lane_count);
  input.insert(input.end(), hello.client_nonce.begin(), hello.client_nonce.end());
  return hmac_sha256(token, input);
#else
  (void)token;
  (void)hello;
  throw std::runtime_error("bridge client is not implemented on this platform");
#endif
}

std::array<std::byte, 32> agent_auth_tag(
    std::span<const std::byte> token, const std::array<std::byte, 32>& client_nonce,
    const std::array<std::byte, 32>& agent_nonce, std::uint64_t session_id,
    std::string_view agent_instance) {
#ifdef _WIN32
  std::vector<std::byte> input;
  append_domain(input, "hybrisim-bridge-agent-hello-v1");
  input.insert(input.end(), client_nonce.begin(), client_nonce.end());
  input.insert(input.end(), agent_nonce.begin(), agent_nonce.end());
  append_u64(input, session_id);
  append_string(input, agent_instance);
  return hmac_sha256(token, input);
#else
  (void)token;
  (void)client_nonce;
  (void)agent_nonce;
  (void)session_id;
  (void)agent_instance;
  throw std::runtime_error("bridge client is not implemented on this platform");
#endif
}

bool constant_time_equal(std::span<const std::byte> left,
                         std::span<const std::byte> right) noexcept {
  if (left.size() != right.size()) return false;
  unsigned difference = 0;
  for (std::size_t index = 0; index < left.size(); ++index) {
    difference |= std::to_integer<unsigned>(left[index] ^ right[index]);
  }
  return difference == 0;
}

}  // namespace hybrisim::bridge
