#pragma once

#include "core/log.hpp"

#include <exception>
#include <string>
#include <type_traits>
#include <utility>

namespace nvj {

template <typename Body>
bool runGuarded(const char* name, Body&& body) {
    try {
        std::forward<Body>(body)();
        return true;
    } catch (const std::exception& problem) {
        logLine(std::string(name) + " stopped after an error: " + problem.what());
    } catch (...) {
        logLine(std::string(name) + " stopped after an unknown error");
    }
    return false;
}

template <typename Body>
auto guarded(const char* name, Body&& body) {
    return [name, body = std::forward<Body>(body)]() mutable { runGuarded(name, body); };
}

}
