#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace nvj {

class JobPool {
public:
    using Job = std::function<void()>;

    JobPool(std::string name, int threads, std::size_t waitingLimit, double stuckSeconds = 5.0);
    ~JobPool();
    JobPool(const JobPool&) = delete;
    JobPool& operator=(const JobPool&) = delete;

    bool tryPost(Job job, bool urgent = false);
    void post(Job job);
    void relieve();
    std::size_t waiting() const;
    int running() const;
    int threads() const;
    bool waitIdle(double timeoutSeconds) const;
    bool stop(double timeoutSeconds);

private:
    struct State;
    static void run(const std::shared_ptr<State>& state, std::size_t index);
    static bool grow(const std::shared_ptr<State>& state, std::size_t incoming);
    bool add(Job& job, bool urgent, bool limited);
    std::shared_ptr<State> state_;
};

}
