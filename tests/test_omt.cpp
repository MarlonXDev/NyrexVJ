#include "check.hpp"

#include "core/omt_receiver.hpp"
#include "core/omt_runtime.hpp"
#include "core/omt_sender.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

extern "C" {
void fake_omt_set_connections(int value);
void fake_omt_set_receive_codec(int codec);
int fake_omt_frames();
int fake_omt_senders_created();
int fake_omt_senders_destroyed();
int fake_omt_receivers_created();
int fake_omt_receivers_destroyed();
const char* fake_omt_sender_name();
const char* fake_omt_product();
const char* fake_omt_receive_address();
int fake_omt_last_field(int which);
int fake_omt_last_byte(int index);
}

using namespace nvj;

namespace {

void testAddresses() {
    CHECK(omt::isOmtSource("omt://192.168.1.4:6400"));
    CHECK(omt::isOmtSource("omt:STUDIO (Camera)"));
    CHECK(!omt::isOmtSource("srt://host:9000"));
    CHECK(!omt::isOmtSource(""));
    CHECK(omt::omtAddress("omt://192.168.1.4:6400") == "omt://192.168.1.4:6400");
    CHECK(omt::omtAddress("omt:STUDIO (Camera)") == "STUDIO (Camera)");
    CHECK(omt::omtSourceFromAddress("STUDIO (Camera)") == "omt:STUDIO (Camera)");
    CHECK(omt::omtSourceFromAddress("omt://h:1") == "omt://h:1");
}

void testConvert() {
    std::vector<uint8_t> bgra = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    LiveFrame frame;
    CHECK(omtFrameToLive(omt::kCodecBgra, 2, 2, 8, bgra.data(), 16, frame, 1.0));
    CHECK(frame.format == LiveFormat::Rgba && frame.width == 2 && frame.height == 2 && frame.stride == 8);
    CHECK(frame.data[0] == 3 && frame.data[1] == 2 && frame.data[2] == 1 && frame.data[3] == 4);
    CHECK(frame.data[12] == 15 && frame.data[14] == 13);
    std::vector<uint8_t> uyvy(2 * 6, 7);
    CHECK(omtFrameToLive(omt::kCodecUyvy, 2, 2, 6, uyvy.data(), 12, frame, 1.0));
    CHECK(frame.format == LiveFormat::Uyvy && frame.stride == 4 && frame.data.size() == 8);
    CHECK(!omtFrameToLive(omt::kCodecUyvy, 3, 2, 6, uyvy.data(), 12, frame, 1.0));
    CHECK(!omtFrameToLive(omt::kCodecBgra, 2, 2, 8, bgra.data(), 10, frame, 1.0));
    CHECK(!omtFrameToLive(0x31584D56, 2, 2, 8, bgra.data(), 16, frame, 1.0));
    CHECK(!omtFrameToLive(omt::kCodecBgra, 0, 2, 8, bgra.data(), 16, frame, 1.0));
    CHECK(!omtFrameToLive(omt::kCodecBgra, 2, 2, 8, nullptr, 16, frame, 1.0));
}

void testMissing() {
    omt::setLibraryOverride("/nonexistent/libomt_missing.so");
    OmtSender sender;
    CHECK(!OmtSender::available());
    CHECK(!sender.start("Nope"));
    CHECK(!sender.error().empty());
    CHECK(omt::discover().empty());
    OmtReceiver receiver;
    CHECK(!receiver.start("omt:STUDIO (Camera)"));
    CHECK(!receiver.error().empty());
}

void testSend() {
    omt::setLibraryOverride(NYREXVJ_FAKE_OMT_PATH);
    omt::recheck();
    CHECK(omt::available());
    CHECK(OmtSender::available());
    OmtSender sender;
    CHECK(sender.start("Nyrex Test", 50));
    CHECK(std::string(fake_omt_sender_name()) == "Nyrex Test");
    CHECK(std::string(fake_omt_product()) == "NyrexVJ");
    CHECK(sender.address() == "FAKEHOST (Nyrex Test)");
    fake_omt_set_connections(2);
    CHECK(sender.connections() == 2);
    std::vector<uint8_t> rgba = {
        10, 20, 30, 40, 11, 21, 31, 41,
        50, 60, 70, 80, 51, 61, 71, 81,
    };
    CHECK(sender.sendRgbaBottomUp(rgba.data(), 2, 2));
    CHECK(fake_omt_frames() == 1);
    CHECK(fake_omt_last_field(0) == omt::kCodecBgra);
    CHECK(fake_omt_last_field(1) == 2 && fake_omt_last_field(2) == 2 && fake_omt_last_field(3) == 8);
    CHECK(fake_omt_last_field(4) == omt::kFlagNone);
    CHECK(fake_omt_last_field(5) == 60);
    CHECK(fake_omt_last_field(6) == -1);
    CHECK(fake_omt_last_field(7) == 16);
    CHECK(fake_omt_last_byte(0) == 70 && fake_omt_last_byte(1) == 60 && fake_omt_last_byte(2) == 50 && fake_omt_last_byte(3) == 255);
    CHECK(fake_omt_last_byte(8) == 30 && fake_omt_last_byte(10) == 10);
    CHECK(sender.sendRgbaBottomUp(rgba.data(), 2, 2, true));
    CHECK(fake_omt_last_field(4) == omt::kFlagAlpha && fake_omt_last_byte(3) == 80);
    CHECK(!sender.sendRgbaBottomUp(nullptr, 2, 2));
    CHECK(!sender.sendRgbaBottomUp(rgba.data(), 0, 2));
    CHECK(sender.framesSent() == 2);
    const int destroyedBefore = fake_omt_senders_destroyed();
    sender.stop();
    CHECK(!sender.active());
    CHECK(fake_omt_senders_destroyed() == destroyedBefore + 1);
    CHECK(sender.connections() == 0);
    const std::vector<std::string> found = omt::discover();
    CHECK(found.size() == 2 && found[0] == "STUDIO (Camera)");
}

void testReceive() {
    fake_omt_set_receive_codec(omt::kCodecBgra);
    OmtReceiver receiver;
    ReconnectPolicy policy;
    policy.firstDelay = 0.01;
    CHECK(receiver.start("omt:STUDIO (Screen)", policy));
    LiveFrame frame;
    bool got = false;
    for (int i = 0; i < 200 && !got; ++i) {
        got = receiver.take(frame);
        if (!got) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    CHECK(got);
    CHECK(std::string(fake_omt_receive_address()) == "STUDIO (Screen)");
    CHECK(frame.format == LiveFormat::Rgba && frame.width == 4 && frame.height == 2);
    CHECK(frame.data.size() == 32 && frame.data[0] == 30 && frame.data[2] == 10);
    for (int i = 0; i < 100 && receiver.status().state != LiveState::Live; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const LiveStatus status = receiver.status();
    CHECK(status.state == LiveState::Live);
    CHECK(status.width == 4 && status.frames > 0 && status.detail == "OMT");
    const int destroyedBefore = fake_omt_receivers_destroyed();
    receiver.stop();
    CHECK(fake_omt_receivers_destroyed() == destroyedBefore + 1);

    fake_omt_set_receive_codec(omt::kCodecUyvy);
    OmtReceiver uyvy;
    CHECK(uyvy.start("omt://10.0.0.5:6400", policy));
    got = false;
    for (int i = 0; i < 200 && !got; ++i) {
        got = uyvy.take(frame);
        if (!got) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    CHECK(got);
    CHECK(std::string(fake_omt_receive_address()) == "omt://10.0.0.5:6400");
    CHECK(frame.format == LiveFormat::Uyvy && frame.stride == 8 && frame.data.size() == 16);
    CHECK(frame.data[0] == 16 && frame.data[8] == 26);
    uyvy.stop();
    OmtReceiver empty;
    CHECK(!empty.start("omt:"));
}

}

int main() {
    testAddresses();
    testConvert();
    testMissing();
    testSend();
    testReceive();
    return testing::finish();
}
