#pragma once

#include <mutex>

namespace nvj {

inline std::recursive_mutex& libraryGate() {
    static std::recursive_mutex gate;
    return gate;
}

using LibraryHold = std::lock_guard<std::recursive_mutex>;

}
