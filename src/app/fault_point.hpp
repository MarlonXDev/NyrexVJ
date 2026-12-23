#pragma once

#include <stdexcept>

namespace nvj::faultpoint {

inline bool armed = false;

inline void arm() {
    armed = true;
}

inline void pass() {
    if (armed) {
        armed = false;
        throw std::runtime_error("an error on purpose inside a window");
    }
}

}
