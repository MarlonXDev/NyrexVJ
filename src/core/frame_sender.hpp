#pragma once

#include "core/frame_lease.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

class FrameSink {
public:
    virtual ~FrameSink() = default;
    virtual bool open(std::string& error) = 0;
    virtual void close() = 0;
    virtual int receivers() = 0;
    virtual std::string address() { return std::string(); }
    virtual bool load(const FrameView& view) = 0;
    virtual void transmit() = 0;
};

enum class FrameSenderState { Off, Opening, Running, Failed };

struct FrameSenderStatus {
    FrameSenderState state = FrameSenderState::Off;
    int receivers = 0;
    std::string address;
    std::string error;
    unsigned long long sent = 0;
    unsigned long long replaced = 0;
    double transmitMs = 0.0;
};

class FrameSender {
public:
    FrameSender();
    ~FrameSender();
    FrameSender(const FrameSender&) = delete;
    FrameSender& operator=(const FrameSender&) = delete;

    bool start(std::shared_ptr<FrameSink> sink);
    void stop();
    bool active() const;
    int receivers() const;
    bool offer(const std::shared_ptr<FrameLease>& lease);
    FrameSenderStatus status() const;

    static bool finishStopped(double timeoutSeconds);

private:
    struct State;
    static void run(const std::shared_ptr<State>& state);
    static void waitForOlder(State& state);
    static std::vector<std::shared_ptr<State>>& stoppedSenders();
    static void joinFinished();
    std::shared_ptr<State> state_;
};

}
