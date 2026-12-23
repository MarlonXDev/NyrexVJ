#pragma once

#include "core/job_pool.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <utility>

namespace nvj {

JobPool& diskJobs();

template <typename Value>
class BackgroundValue {
public:
    bool refresh(double now, double maxAgeSeconds, std::function<Value()> compute) {
        bool wanted = false;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            wanted = !state_->running && (state_->startedAt < 0.0 || now - state_->startedAt >= maxAgeSeconds);
            if (wanted) {
                state_->running = true;
            }
        }
        if (!wanted) {
            return false;
        }
        const bool posted = diskJobs().tryPost([state = state_, compute = std::move(compute)]() {
            struct Release {
                State& state;
                ~Release() {
                    std::lock_guard<std::mutex> lock(state.mutex);
                    state.running = false;
                }
            } release{*state};
            Value value = compute();
            std::lock_guard<std::mutex> lock(state->mutex);
            state->value = std::move(value);
            state->known = true;
        });
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (posted) {
            state_->startedAt = now;
        } else {
            state_->running = false;
        }
        return posted;
    }

    bool busy() const {
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->running;
    }

    bool known() const {
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->known;
    }

    Value value() const {
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->value;
    }

private:
    struct State {
        std::mutex mutex;
        Value value{};
        bool known = false;
        bool running = false;
        double startedAt = -1.0;
    };

    std::shared_ptr<State> state_ = std::make_shared<State>();
};

}
