#pragma once

#include "core/settings.hpp"

#include <functional>
#include <memory>
#include <mutex>

namespace nvj {

class SettingsSaver {
public:
    using Write = std::function<bool(const Settings&)>;

    explicit SettingsSaver(Write write);
    ~SettingsSaver();
    SettingsSaver(const SettingsSaver&) = delete;
    SettingsSaver& operator=(const SettingsSaver&) = delete;

    void start();
    bool accept(const Settings& settings);
    std::unique_lock<std::mutex> beginDirectWrite();
    bool flush();
    bool finish(double timeoutSeconds);

private:
    struct State;

    static bool writeWaiting(State& state);
    static void run(const std::shared_ptr<State>& state);

    std::shared_ptr<State> state_;
};

SettingsSaver& settingsSaver();

}
