#pragma once

#include <charconv>
#include <string_view>

namespace nvj {

constexpr int kLibraryKindCount = 13;
constexpr int kLibraryKindFavorites = 10;
constexpr int kLibraryKindRouting = 11;
constexpr int kLibraryKindRecent = 12;

constexpr bool validLibraryKind(int kind) {
    return kind >= 0 && kind < kLibraryKindCount;
}

inline bool parseLibraryKind(std::string_view text, int& kind) {
    int value = 0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(first, last, value);
    if (text.empty() || result.ec != std::errc() || result.ptr != last || !validLibraryKind(value)) {
        return false;
    }
    kind = value;
    return true;
}

}
