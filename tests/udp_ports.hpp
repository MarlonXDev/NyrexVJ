#pragma once

#include <string>

template <typename Input>
int firstFreeUdpPort(int first, int last) {
    for (int candidate = first; candidate <= last; ++candidate) {
        Input probe;
        std::string error;
        if (probe.start(candidate, error)) {
            return candidate;
        }
    }
    return 0;
}
