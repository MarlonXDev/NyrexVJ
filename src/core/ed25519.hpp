#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nvj::ed25519 {

std::array<std::uint8_t, 64> sha512(const std::uint8_t* data, std::size_t size);
bool verify(const std::uint8_t* signature, const std::uint8_t* message, std::size_t size, const std::uint8_t* publicKey);
bool verifyHex(const std::string& signature, const std::string& message, const std::string& publicKeyHex);

}
