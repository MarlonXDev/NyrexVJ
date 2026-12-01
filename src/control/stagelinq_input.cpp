#include "control/stagelinq_input.hpp"

namespace nvj {

namespace {

constexpr int kMaxPerPoll = 256;
constexpr size_t kReceiveBuffer = 65536;

}

bool StageLinqInput::start(int port, std::string& error) {
    stop();
    if (!socket_.openShared(port, error)) {
        return false;
    }
    port_ = port;
    buffer_.assign(kReceiveBuffer, 0);
    return true;
}

void StageLinqInput::stop() {
    socket_.close();
    std::vector<unsigned char>().swap(buffer_);
}

void StageLinqInput::poll(StageLinqTracker& tracker) {
    if (!socket_.isOpen()) {
        return;
    }
    for (int i = 0; i < kMaxPerPoll; ++i) {
        std::uint32_t address = 0;
        std::uint16_t from = 0;
        const int count = socket_.receiveFrom(buffer_.data(), static_cast<int>(buffer_.size()), address, from);
        if (count <= 0) {
            break;
        }
        ++datagrams_;
        StageLinqFrame frame;
        switch (parseStageLinqFrame(buffer_.data(), static_cast<size_t>(count), frame)) {
        case StageLinqParse::Frame:
            tracker.onFrame(frame, address);
            break;
        case StageLinqParse::Other:
            tracker.onOther();
            break;
        case StageLinqParse::NotStageLinq:
        case StageLinqParse::Malformed:
            tracker.onMalformed();
            break;
        }
    }
}

}
