#pragma once

#include "core/stoppable_thread.hpp"
#include "platform/platform.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace nvj {

enum class ModelSetupStage { Idle = 0, Downloading = 1, Verifying = 2, Done = 3, Failed = 4, Cancelled = 5 };

struct ModelSetupState {
    ModelSetupStage stage = ModelSetupStage::Idle;
    unsigned long long received = 0;
    unsigned long long total = 0;
    std::string message;
    std::string detail;
};

using ModelFetcher = std::function<bool(const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result)>;

class PersonModelSetup {
public:
    explicit PersonModelSetup(ModelFetcher fetcher = ModelFetcher(), std::filesystem::path target = std::filesystem::path());
    ~PersonModelSetup();
    PersonModelSetup(const PersonModelSetup&) = delete;
    PersonModelSetup& operator=(const PersonModelSetup&) = delete;

    bool start();
    void cancel();
    bool running() const;
    ModelSetupState state() const;
    bool waitUntilFinished(int milliseconds) const;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    StoppableThread thread_;
};

}
