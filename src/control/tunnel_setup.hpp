#pragma once

#include "control/tunnel_logic.hpp"
#include "core/stoppable_thread.hpp"
#include "platform/platform.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace nvj::tunnel {

enum class SetupStage { Idle = 0, Downloading = 1, Verifying = 2, Done = 3, Failed = 4, Cancelled = 5 };

struct SetupState {
    SetupStage stage = SetupStage::Idle;
    unsigned long long received = 0;
    unsigned long long total = 0;
    std::string message;
    std::string detail;
};

using Fetcher = std::function<bool(const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result)>;

class Setup {
public:
    explicit Setup(Fetcher fetcher = Fetcher(), Package package = Package(), std::filesystem::path target = std::filesystem::path());
    ~Setup();
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;

    bool start();
    void cancel();
    bool running() const;
    SetupState state() const;
    bool waitUntilFinished(int milliseconds) const;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    StoppableThread thread_;
};

}
