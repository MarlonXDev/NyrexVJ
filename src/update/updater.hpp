#pragma once

#include "platform/platform.hpp"
#include "update/update_logic.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace nvj {

enum class UpdateState {
    Idle,
    Checking,
    UpToDate,
    Available,
    Downloading,
    ReadyToRestart,
    Failed,
    Unsupported
};

struct UpdateStatus {
    UpdateState state = UpdateState::Idle;
    std::string message;
    ReleaseInfo release;
    float progress = 0.0f;
};

enum class VersionListState {
    Idle,
    Loading,
    Ready,
    Failed
};

struct VersionList {
    VersionListState state = VersionListState::Idle;
    std::string message;
    std::vector<ReleaseInfo> releases;
};

struct UpdaterBackend {
    std::function<bool(const std::string&, platform::HttpResult&, const platform::ProgressFn&)> get;
    std::function<bool(const std::vector<unsigned char>&, std::string&)> replace;
    bool supported = true;
};

UpdaterBackend platformBackend();

class Updater {
public:
    Updater();
    Updater(const Updater&) = delete;
    Updater& operator=(const Updater&) = delete;
    ~Updater();

    void setBackend(UpdaterBackend backend);
    void setChannel(UpdateChannel channel);
    UpdateChannel channel() const;
    void checkAsync();
    void installAsync();
    void listVersionsAsync();
    void installVersionAsync(const std::string& tag);
    UpdateStatus status() const;
    VersionList versions() const;
    bool busy() const { return busy_.load(); }
    void debugSetStatus(const UpdateStatus& status);
    void debugSetVersions(const VersionList& versions);

private:
    void joinWorker();
    void set(UpdateState state, const std::string& message);
    void runCheck(UpdateChannel channel, UpdaterBackend backend);
    void runInstall(ReleaseInfo release, UpdaterBackend backend, std::string doneMessage);
    void runListVersions(UpdaterBackend backend);

    mutable std::mutex mutex_;
    UpdateStatus status_;
    VersionList versions_;
    UpdateChannel channel_ = UpdateChannel::Nightly;
    UpdaterBackend backend_;
    std::thread worker_;
    std::atomic<bool> busy_{false};
};

}
