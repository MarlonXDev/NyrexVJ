#pragma once

#include <string>

namespace nvj::clipclock {

struct Reading {
    bool known = false;
    double elapsed = 0.0;
    double remaining = 0.0;
    double length = 0.0;
    double progress = 0.0;
};

std::string formatTime(double seconds, bool tenths);
Reading fromPlayhead(double position, double in, double out, bool reverse, double speed);

}
