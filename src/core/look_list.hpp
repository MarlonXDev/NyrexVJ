#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct LookData;

constexpr size_t kMaxLooks = 64;
constexpr size_t kMaxLookName = 64;
constexpr float kMaxLookSeconds = 120.0f;
constexpr float kMaxLookBeats = 128.0f;

enum LookShare : std::uint32_t {
    LookFaders = 1u << 0,
    LookColors = 1u << 1,
    LookPlace = 1u << 2,
    LookEffects = 1u << 3,
    LookGroups = 1u << 4,
    LookMaster = 1u << 5,
    LookEverything = LookFaders | LookColors | LookPlace | LookEffects | LookGroups | LookMaster
};

struct Look {
    std::uint32_t id = 0;
    std::string name;
    std::uint8_t color = 0;
    float time = 2.0f;
    bool beats = false;
    bool even = false;
    std::uint32_t shares = LookEverything;
    std::shared_ptr<const LookData> data;
    bool operator==(const Look&) const = default;
};

struct LookBook {
    std::vector<Look> list;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    bool empty() const { return list.empty(); }
    bool operator==(const LookBook&) const = default;
};

int lookIndex(const LookBook& book, std::uint32_t id);

}
