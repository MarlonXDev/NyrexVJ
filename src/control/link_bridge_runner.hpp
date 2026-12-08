#pragma once

#include "core/child_process.hpp"
#include "core/stoppable_thread.hpp"

#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj::linkbridge {

class Runner {
public:
    Runner();
    ~Runner();
    Runner(const Runner&) = delete;
    Runner& operator=(const Runner&) = delete;

    bool start(const std::filesystem::path& program, const std::vector<std::string>& arguments, std::string& error);
    void stop();
    bool started() const;
    bool ended() const;
    std::string lastLine() const;
    unsigned long pid() const;

private:
    struct Shared {
        std::mutex mutex;
        std::string partial;
        std::deque<std::string> lines;
        bool ended = false;
    };
    std::unique_ptr<ChildProcess> process_;
    std::shared_ptr<Shared> shared_;
    StoppableThread reader_;
};

}
