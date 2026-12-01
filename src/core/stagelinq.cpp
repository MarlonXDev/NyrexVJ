#include "core/stagelinq.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr char kMagic[4] = {'a', 'i', 'r', 'D'};
constexpr const char* kReady = "DISCOVERER_HOWDY_";
constexpr const char* kLeaving = "DISCOVERER_EXIT_";

void appendUtf8(std::string& out, unsigned int code) {
    if (code < 0x80) {
        out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

unsigned int readBe32(const unsigned char* data) {
    return (static_cast<unsigned int>(data[0]) << 24) | (static_cast<unsigned int>(data[1]) << 16) | (static_cast<unsigned int>(data[2]) << 8) | static_cast<unsigned int>(data[3]);
}

bool readString(const unsigned char* data, size_t size, size_t& position, std::string& out) {
    if (position + 4 > size) {
        return false;
    }
    const unsigned int length = readBe32(data + position);
    if (length > kStageLinqMaxString || (length & 1u) != 0 || position + 4 + length > size) {
        return false;
    }
    if (!utf16BeToUtf8(data + position + 4, length, out)) {
        return false;
    }
    position += 4 + length;
    return true;
}

}

bool utf16BeToUtf8(const unsigned char* data, size_t bytes, std::string& out) {
    out.clear();
    if ((bytes & 1u) != 0 || bytes > kStageLinqMaxString) {
        return false;
    }
    const size_t units = bytes / 2;
    size_t end = units;
    while (end > 0 && data[(end - 1) * 2] == 0 && data[(end - 1) * 2 + 1] == 0) {
        --end;
    }
    for (size_t i = 0; i < end; ++i) {
        unsigned int code = (static_cast<unsigned int>(data[i * 2]) << 8) | data[i * 2 + 1];
        if (code >= 0xD800 && code <= 0xDBFF) {
            if (i + 1 >= end) {
                out.clear();
                return false;
            }
            const unsigned int low = (static_cast<unsigned int>(data[(i + 1) * 2]) << 8) | data[(i + 1) * 2 + 1];
            if (low < 0xDC00 || low > 0xDFFF) {
                out.clear();
                return false;
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            ++i;
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
            out.clear();
            return false;
        }
        if (code < 0x20 || code == 0x7F || (code >= 0x80 && code < 0xA0)) {
            code = '?';
        }
        appendUtf8(out, code);
    }
    return true;
}

StageLinqParse parseStageLinqFrame(const unsigned char* data, size_t size, StageLinqFrame& out) {
    if (!data || size < sizeof(kMagic) || std::memcmp(data, kMagic, sizeof(kMagic)) != 0) {
        return StageLinqParse::NotStageLinq;
    }
    if (size > kStageLinqMaxFrame || size < sizeof(kMagic) + kStageLinqTokenSize) {
        return StageLinqParse::Malformed;
    }
    StageLinqFrame frame;
    size_t position = sizeof(kMagic);
    std::copy(data + position, data + position + kStageLinqTokenSize, frame.token.begin());
    position += kStageLinqTokenSize;
    if (!readString(data, size, position, frame.deviceName) || !readString(data, size, position, frame.connectionType) || !readString(data, size, position, frame.softwareName) || !readString(data, size, position, frame.softwareVersion)) {
        return StageLinqParse::Malformed;
    }
    if (position + 2 > size) {
        return StageLinqParse::Malformed;
    }
    frame.servicePort = (static_cast<int>(data[position]) << 8) | data[position + 1];
    if (frame.connectionType == kReady) {
        frame.announcement = StageLinqAnnouncement::Ready;
    } else if (frame.connectionType == kLeaving) {
        frame.announcement = StageLinqAnnouncement::Leaving;
    } else {
        return StageLinqParse::Other;
    }
    out = std::move(frame);
    return StageLinqParse::Frame;
}

std::string stageLinqTokenText(const std::array<unsigned char, kStageLinqTokenSize>& token) {
    static const char digits[] = "0123456789abcdef";
    std::string text;
    text.reserve(token.size() * 2);
    for (unsigned char value : token) {
        text.push_back(digits[value >> 4]);
        text.push_back(digits[value & 15]);
    }
    return text;
}

void StageLinqTracker::reset() {
    *this = StageLinqTracker();
}

void StageLinqTracker::advance(double dt) {
    if (std::isfinite(dt) && dt > 0.0) {
        time_ += std::min(dt, 3600.0);
    }
    const double limit = kStageLinqDeviceTimeout;
    const size_t before = devices_.size();
    devices_.erase(std::remove_if(devices_.begin(), devices_.end(), [&](const StageLinqDevice& device) {
        return time_ - device.lastSeen > limit;
    }), devices_.end());
    expired_ += before - devices_.size();
}

bool StageLinqTracker::takeBudget() {
    if (time_ - budgetStart_ >= 1.0) {
        budgetStart_ = time_;
        budgetUsed_ = 0;
    }
    if (budgetUsed_ >= kStageLinqMaxFramesPerSecond) {
        ++limited_;
        return false;
    }
    ++budgetUsed_;
    return true;
}

void StageLinqTracker::onFrame(const StageLinqFrame& frame, std::uint32_t address) {
    if (!takeBudget()) {
        return;
    }
    ++frames_;
    auto found = std::find_if(devices_.begin(), devices_.end(), [&](const StageLinqDevice& device) {
        return device.token == frame.token;
    });
    if (frame.announcement == StageLinqAnnouncement::Leaving) {
        if (found != devices_.end()) {
            devices_.erase(found);
            ++left_;
        }
        return;
    }
    if (found == devices_.end()) {
        if (devices_.size() >= kStageLinqMaxDevices) {
            ++dropped_;
            return;
        }
        StageLinqDevice device;
        device.token = frame.token;
        device.firstSeen = time_;
        devices_.push_back(std::move(device));
        found = devices_.end() - 1;
    }
    found->deviceName = frame.deviceName;
    found->softwareName = frame.softwareName;
    found->softwareVersion = frame.softwareVersion;
    found->servicePort = frame.servicePort;
    found->address = address;
    found->lastSeen = time_;
    ++found->frames;
}

void StageLinqTracker::onMalformed() {
    ++malformed_;
}

void StageLinqTracker::onOther() {
    ++other_;
}

double StageLinqTracker::secondsSince(const StageLinqDevice& device) const {
    return std::max(0.0, time_ - device.lastSeen);
}

}
