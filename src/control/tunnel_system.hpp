#pragma once

#include "control/tunnel_logic.hpp"
#include "control/tunnel_setup.hpp"
#include "control/ws_bridge.hpp"
#include "core/child_process.hpp"
#include "core/stoppable_thread.hpp"

#include <deque>
#include <memory>
#include <mutex>
#include <string>

namespace nvj {

enum class TunnelRole { None, Host, Guest };
enum class TunnelState { Off, Starting, Running, Failed };

constexpr double kTunnelAddressSeconds = 60.0;
constexpr size_t kTunnelLogLines = 40;

class TunnelSystem {
public:
    TunnelSystem();
    ~TunnelSystem();
    TunnelSystem(const TunnelSystem&) = delete;
    TunnelSystem& operator=(const TunnelSystem&) = delete;

    bool packReady(std::string& source) const;
    bool packAvailableForThisSystem() const;
    bool startDownload();
    void cancelDownload();
    tunnel::SetupState downloadState() const;
    bool downloading() const;

    bool openHost(int collabPort, double now, std::string& error);
    bool openGuest(const std::string& hostText, double now, int& localPort, std::string& error);
    void close();
    void update(double now);

    TunnelRole role() const { return role_; }
    TunnelState state() const { return state_; }
    bool active() const { return role_ != TunnelRole::None; }
    const std::string& address() const { return address_; }
    const std::string& problem() const { return problem_; }
    int localPort() const { return localPort_; }
    tunnel::BridgeStats bridgeStats() const { return bridge_.stats(); }
    std::deque<std::string> recentLines() const;

private:
    struct Shared {
        std::mutex mutex;
        std::deque<std::string> lines;
        std::string partial;
        bool ended = false;
    };

    bool launch(const std::vector<std::string>& arguments, std::string& error);
    void stopProcess();
    void fail(const std::string& text);

    tunnel::Setup setup_;
    tunnel::WsBridge bridge_;
    std::unique_ptr<ChildProcess> process_;
    StoppableThread reader_;
    std::shared_ptr<Shared> shared_;
    TunnelRole role_ = TunnelRole::None;
    TunnelState state_ = TunnelState::Off;
    std::string address_;
    std::string problem_;
    std::deque<std::string> log_;
    std::string output_;
    double startedAt_ = 0.0;
    int localPort_ = 0;
};

}
