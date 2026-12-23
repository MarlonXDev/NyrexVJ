#pragma once

#include <utility>

namespace nvj {

template <typename Run>
class AtExit {
public:
    explicit AtExit(Run run) : run_(std::move(run)) {}
    ~AtExit() { run_(); }
    AtExit(const AtExit&) = delete;
    AtExit& operator=(const AtExit&) = delete;

private:
    Run run_;
};

}
