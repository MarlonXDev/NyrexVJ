#pragma once

#include <cstddef>
#include <string>

namespace nvj {

constexpr int kNamedTransitionBase = 1000;
constexpr size_t kMaxNamedTransitions = 4096;
constexpr size_t kMaxTransitionName = 96;
constexpr const char* kTransitionPrefix = "Transition: ";

bool isTransitionLibraryName(const std::string& name);
int namedTransition(const std::string& name);
bool isNamedTransition(int type);
const std::string& namedTransitionName(int type);
bool knownTransition(int type);

}
