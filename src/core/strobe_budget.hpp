#pragma once

#include "core/strobe.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nvj::strobe {

class FlashBudget {
public:
    void follow(double seconds);
    bool take(double at, float limitPerSecond);
    std::uint64_t taken() const { return taken_; }

private:
    struct Flash {
        double at = 0.0;
        float limit = 0.0f;
    };

    std::array<Flash, 64> flashes_{};
    std::uint64_t taken_ = 0;
    double seconds_ = 0.0;
};

FlashBudget& sharedFlashBudget();
float step(State& state, FlashBudget& budget, const Settings& settings, const Input& input);

}
