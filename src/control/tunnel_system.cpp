#include "control/tunnel_system.hpp"

#include "control/tcp_socket.hpp"
#include "core/log.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <random>

namespace nvj {

namespace {

constexpr double kExitWaitSeconds = 1.0;

int freeLocalPort() {
    std::random_device device;
    std::mt19937 random(device());
    std::uniform_int_distribution<int> pick(tunnel::kMinLocalPort, tunnel::kMaxLocalPort);
    for (int attempt = 0; attempt < 40; ++attempt) {
        const int port = pick(random);
        TcpListener probe;
        std::string error;
        if (probe.open(port, false, error)) {
            probe.close();
            return port;
        }
    }
    return 0;
}

}

TunnelSystem::TunnelSystem() = default;

TunnelSystem::~TunnelSystem() {
    close();
}

bool TunnelSystem::packReady(std::string& source) const {
    return !tunnel::locate(source).empty();
}

bool TunnelSystem::packAvailableForThisSystem() const {
    tunnel::Package package;
    std::string reason;
    return tunnel::choosePackage(tunnel::platformKey(), package, reason);
}

bool TunnelSystem::startDownload() {
    return setup_.start();
}

void TunnelSystem::cancelDownload() {
    setup_.cancel();
}

tunnel::SetupState TunnelSystem::downloadState() const {
    return setup_.state();
}

bool TunnelSystem::downloading() const {
    return setup_.running();
}

bool TunnelSystem::launch(const std::vector<std::string>& arguments, std::string& error) {
    std::string source;
    const std::filesystem::path program = tunnel::locate(source);
    if (program.empty()) {
        error = "cloudflared is not on this computer yet. Download it first.";
        return false;
    }
    std::unique_ptr<ChildProcess> child = startChildProcess(program, arguments, error);
    if (!child) {
        error = "cloudflared could not be started: " + error;
        return false;
    }
    shared_ = std::make_shared<Shared>();
    ChildProcess* raw = child.get();
    process_ = std::move(child);
    reader_.start([keep = shared_, raw]() {
        char buffer[4096];
        while (true) {
            const long got = raw->read(buffer, sizeof(buffer));
            if (got <= 0) {
                break;
            }
            std::lock_guard<std::mutex> lock(keep->mutex);
            keep->partial.append(buffer, static_cast<size_t>(got));
            size_t newline;
            while ((newline = keep->partial.find('\n')) != std::string::npos) {
                std::string line = keep->partial.substr(0, newline);
                keep->partial.erase(0, newline + 1);
                while (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.size() > 400) {
                    line.resize(400);
                }
                if (!line.empty()) {
                    keep->lines.push_back(line);
                    if (keep->lines.size() > 200) {
                        keep->lines.pop_front();
                    }
                }
            }
            if (keep->partial.size() > 8192) {
                keep->partial.clear();
            }
        }
        std::lock_guard<std::mutex> lock(keep->mutex);
        keep->ended = true;
    });
    return true;
}

void TunnelSystem::stopProcess() {
    if (process_) {
        process_->terminate();
    }
    if (!reader_.stop(5.0)) {
        process_.release();
    }
    process_.reset();
    shared_.reset();
}

bool TunnelSystem::openHost(int collabPort, double now, std::string& error) {
    close();
    if (setup_.running()) {
        error = "Wait until the download has finished.";
        return false;
    }
    if (!bridge_.start(0, collabPort, error)) {
        return false;
    }
    if (!launch(tunnel::hostArguments(bridge_.port()), error)) {
        bridge_.stop();
        return false;
    }
    role_ = TunnelRole::Host;
    state_ = TunnelState::Starting;
    startedAt_ = now;
    localPort_ = bridge_.port();
    address_.clear();
    problem_.clear();
    log_.clear();
    output_.clear();
    return true;
}

bool TunnelSystem::openGuest(const std::string& hostText, double now, int& localPort, std::string& error) {
    close();
    if (setup_.running()) {
        error = "Wait until the download has finished.";
        return false;
    }
    std::string host;
    if (!tunnel::normalizeHost(hostText, host)) {
        error = "Type the address that the host gives you, for example https://some-words.trycloudflare.com";
        return false;
    }
    const int port = freeLocalPort();
    if (port == 0) {
        error = "No free port was found on this computer.";
        return false;
    }
    if (!launch(tunnel::guestArguments(host, port), error)) {
        return false;
    }
    role_ = TunnelRole::Guest;
    state_ = TunnelState::Running;
    startedAt_ = now;
    localPort_ = port;
    localPort = port;
    address_ = host;
    problem_.clear();
    log_.clear();
    output_.clear();
    return true;
}

void TunnelSystem::close() {
    stopProcess();
    bridge_.stop();
    role_ = TunnelRole::None;
    state_ = TunnelState::Off;
    address_.clear();
    localPort_ = 0;
}

void TunnelSystem::fail(const std::string& text) {
    problem_ = text;
    state_ = TunnelState::Failed;
    logLine("tunnel: " + text);
    stopProcess();
    bridge_.stop();
}

void TunnelSystem::update(double now) {
    if (role_ == TunnelRole::None || state_ == TunnelState::Failed) {
        return;
    }
    bool ended = false;
    if (shared_) {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        while (!shared_->lines.empty()) {
            const std::string line = shared_->lines.front();
            shared_->lines.pop_front();
            log_.push_back(line);
            output_ += line + "\n";
            std::string url;
            if (role_ == TunnelRole::Host && state_ == TunnelState::Starting && address_.empty() && tunnel::parseQuickTunnelUrl(line, url)) {
                address_ = url;
                state_ = TunnelState::Running;
            }
        }
        ended = shared_->ended;
    }
    while (log_.size() > kTunnelLogLines) {
        log_.pop_front();
    }
    if (output_.size() > 16384) {
        output_.erase(0, output_.size() - 8192);
    }
    if (ended) {
        std::string exitText = "ended";
        if (process_) {
            process_->waitExit(kExitWaitSeconds, exitText);
        }
        fail("cloudflared " + tunnel::describeExit(output_, exitText));
        return;
    }
    if (role_ == TunnelRole::Host && state_ == TunnelState::Starting && now - startedAt_ > kTunnelAddressSeconds) {
        fail("cloudflared gave no public address within " + std::to_string(static_cast<int>(kTunnelAddressSeconds)) + " seconds. Check the internet connection.");
    }
}

std::deque<std::string> TunnelSystem::recentLines() const {
    return log_;
}

}
