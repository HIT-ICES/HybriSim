#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "bridge/bridge_protocol.hpp"

namespace hybrisim::bridge {

[[nodiscard]] std::array<std::byte, 32> secure_random_nonce();
[[nodiscard]] std::array<std::byte, 32> client_auth_tag(
    std::span<const std::byte> token, const ClientHello& hello);
[[nodiscard]] std::array<std::byte, 32> agent_auth_tag(
    std::span<const std::byte> token, const std::array<std::byte, 32>& client_nonce,
    const std::array<std::byte, 32>& agent_nonce, std::uint64_t session_id,
    std::string_view agent_instance);
[[nodiscard]] bool constant_time_equal(std::span<const std::byte> left,
                                       std::span<const std::byte> right) noexcept;

}  // namespace hybrisim::bridge
