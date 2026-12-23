#pragma once

#include <string>
#include <vector>

namespace nvj {

class Engine;

struct TransitionVerdict {
    std::string name;
    std::string error;
    float startOff = 0.0f;
    float endOff = 0.0f;
    float startJump = 0.0f;
    float endJump = 0.0f;
    double drawMs = 0.0;

    bool startsRight() const;
    bool endsRight() const;
    bool passed() const { return error.empty() && startsRight() && endsRight(); }
};

std::vector<TransitionVerdict> checkTransitions(Engine& engine);
int reportTransitions(Engine& engine, std::string& report);
bool writeTransitionStills(Engine& engine, const std::string& folder);

}
