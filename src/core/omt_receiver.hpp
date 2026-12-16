#pragma once

#include "core/live_source.hpp"

#include <memory>
#include <string>

namespace nvj {

class OmtReceiver : public LiveSource {
public:
    OmtReceiver();
    ~OmtReceiver() override;
    OmtReceiver(const OmtReceiver&) = delete;
    OmtReceiver& operator=(const OmtReceiver&) = delete;

    bool start(const std::string& source, const ReconnectPolicy& policy = ReconnectPolicy());
    void stop() override;
    bool running() const override;
    bool take(LiveFrame& out) override;
    LiveStatus status() const override;
    const std::string& error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

bool omtFrameToLive(int codec, int width, int height, int stride, const void* data, int dataLength, LiveFrame& out, double now);

}
