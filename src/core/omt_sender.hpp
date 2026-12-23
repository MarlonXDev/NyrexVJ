#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace nvj {

class OmtSender {
public:
    OmtSender();
    ~OmtSender();
    OmtSender(const OmtSender&) = delete;
    OmtSender& operator=(const OmtSender&) = delete;

    static bool available();
    static std::string loadError();

    bool start(const std::string& name, int quality = 0);
    void stop();
    bool active() const;
    int connections() const;
    std::string address() const;
    bool sendRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha = false);
    bool loadRgbaBottomUp(const uint8_t* rgba, int width, int height, bool alpha = false);
    bool loadRgba16BottomUp(const uint16_t* rgba, int width, int height, bool alpha = false);
    void sendLoaded();
    unsigned long long framesSent() const;
    const std::string& name() const;
    const std::string& error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
