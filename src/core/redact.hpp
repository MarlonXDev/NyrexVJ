#pragma once

#include <cstddef>
#include <string>

namespace nvj {
namespace redact {

constexpr const char* kMask = "[hidden]";
constexpr size_t kMinRegisteredBytes = 8;
constexpr size_t kMaxRegistered = 64;

std::string redactSecrets(const std::string& text);

void registerSecret(const std::string& value);
void forgetSecret(const std::string& value);
void forgetAllSecrets();
size_t registeredSecretCount();

}
}
