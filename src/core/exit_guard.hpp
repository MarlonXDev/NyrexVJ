#pragma once

#include <chrono>
#include <cstdlib>
#include <system_error>
#include <thread>

namespace nvj {

inline void endProcessAfter(double seconds, int exitCode) {
    try {
        std::thread([seconds, exitCode]() {
            std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
            std::_Exit(exitCode);
        }).detach();
    } catch (const std::system_error&) {
    }
}

}
