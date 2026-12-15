#include "check.hpp"

#include "core/i18n.hpp"
#include "core/stream_output.hpp"
#include "media/sdi_probe.hpp"
#include "core/sdi_format.hpp"
#include "media/sdi_output.hpp"

#include <vector>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <thread>
#include <set>
#include <string>

namespace {

using namespace nvj;
using namespace nvj::streamout;

bool hasOption(const Target& target, const std::string& key, const std::string& value) {
    for (const auto& option : target.headerOptions) {
        if (option.first == key && option.second == value) {
            return true;
        }
    }
    return false;
}

bool hasSecretOption(const Target& target, const std::string& key, const std::string& value) {
    for (const auto& option : target.secretOptions) {
        if (option.first == key && option.second == value) {
            return true;
        }
    }
    return false;
}

void testRefusals() {
    CHECK(!checkTarget("", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("   ", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("udp://239.1.1.1:5000", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("http://example.com/live", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("file:///tmp/x.ts", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtmp://example.com/live", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("srt://example.com", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("srt://:9000", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtsp://server:8554", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtsp://server:8554/", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtsp://server:8554/live?x=1", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtsp:///live", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("rtsp://server/../etc", stream::Profile::Balanced).ok);
    CHECK(!checkTarget("srt://host:9000?foo=bar", stream::Profile::Balanced).ok);
    const Check udp = checkTarget("udp://239.1.1.1:5000", stream::Profile::Balanced);
    CHECK(udp.error == "The address of a network output must start with srt:// or rtsp://");
    const Check bare = checkTarget("rtsp://server:8554/", stream::Profile::Balanced);
    CHECK(bare.error.find("needs a path") != std::string::npos);
    const Check options = checkTarget("rtsp://server:8554/live?x=1", stream::Profile::Balanced);
    CHECK(options.error.find("no options") != std::string::npos);
    CHECK(!checkTarget(std::string("srt://host:9000?passphrase=") + std::string(2000, 'a'), stream::Profile::Balanced).ok);
}

void testSrtCaller() {
    const Check check = checkTarget("srt://receiver.example:9000", stream::Profile::Balanced);
    CHECK(check.ok);
    CHECK(check.target.role == Role::SrtCaller);
    CHECK(check.target.muxer == "mpegts");
    CHECK(check.target.protocolWhitelist == "srt");
    CHECK(!check.target.opensPort);
    CHECK(check.target.port == 9000);
    CHECK(check.target.url.rfind("srt://receiver.example:9000?", 0) == 0);
    CHECK(check.target.url.find("latency=250000") != std::string::npos);
    CHECK(check.target.url.find("connect_timeout=") != std::string::npos);
    CHECK(check.target.writeTimeoutMicros == 3000000);
    CHECK(check.target.queueFrames == 6);
    CHECK(std::string(roleName(check.target.role)) == "srt-caller");
}

void testSrtListener() {
    const Check check = checkTarget("srt://:9000?mode=listener", stream::Profile::LowLatency);
    CHECK(check.ok);
    CHECK(check.target.role == Role::SrtListener);
    CHECK(check.target.opensPort);
    CHECK(check.target.port == 9000);
    CHECK(check.target.url.find("mode=listener") != std::string::npos);
    CHECK(check.target.url.find("latency=120000") != std::string::npos);
    CHECK(check.target.writeTimeoutMicros == 1500000);
    CHECK(check.target.queueFrames == 3);
    const Check named = checkTarget("srt://0.0.0.0:9100?mode=listener&passphrase=0123456789", stream::Profile::Smooth);
    CHECK(named.ok);
    CHECK(named.target.opensPort);
    CHECK(named.target.url.find("latency=800000") != std::string::npos);
    CHECK(named.target.writeTimeoutMicros == 6000000);
    CHECK(named.target.queueFrames == 10);
    CHECK(named.target.display.find("0123456789") == std::string::npos);
    CHECK(named.target.url.find("passphrase") == std::string::npos);
    CHECK(named.target.url.find("0123456789") == std::string::npos);
    CHECK(hasSecretOption(named.target, "passphrase", "0123456789"));
}

void testSrtSecretOptions() {
    const Check caller = checkTarget("srt://receiver.example:9000?mode=caller&passphrase=OutPassphrase-9&streamid=publish%2Fmain", stream::Profile::Balanced);
    CHECK(caller.ok);
    CHECK(caller.target.url.find("passphrase") == std::string::npos);
    CHECK(caller.target.url.find("streamid") == std::string::npos);
    CHECK(caller.target.url.find("OutPassphrase-9") == std::string::npos);
    CHECK(caller.target.url.find("publish") == std::string::npos);
    CHECK(caller.target.url.find("mode=caller") != std::string::npos);
    CHECK(hasSecretOption(caller.target, "passphrase", "OutPassphrase-9"));
    CHECK(hasSecretOption(caller.target, "streamid", "publish/main"));
    CHECK(caller.target.secretOptions.size() == 2);
    CHECK(caller.target.display.find("OutPassphrase-9") == std::string::npos);
    CHECK(caller.target.display.find("publish") == std::string::npos);

    const Check plain = checkTarget("srt://receiver.example:9000", stream::Profile::Balanced);
    CHECK(plain.ok);
    CHECK(plain.target.secretOptions.empty());
    const Check rtsp = checkTarget("rtsp://user:secret@media.example:8554/live", stream::Profile::Balanced);
    CHECK(rtsp.ok);
    CHECK(rtsp.target.secretOptions.empty());
}

void testRtsp() {
    const Check check = checkTarget("rtsp://media.example:8554/live/main", stream::Profile::Balanced);
    CHECK(check.ok);
    CHECK(check.target.role == Role::RtspPublisher);
    CHECK(check.target.muxer == "rtsp");
    CHECK(!check.target.opensPort);
    CHECK(hasOption(check.target, "rtsp_transport", "tcp"));
    CHECK(check.target.url == "rtsp://media.example:8554/live/main");
    CHECK(check.target.protocolWhitelist.find("tcp") != std::string::npos);
    CHECK(check.target.protocolWhitelist.find("file") == std::string::npos);
    const Check secret = checkTarget("rtsp://user:secret@media.example:8554/live", stream::Profile::Balanced);
    CHECK(secret.ok);
    CHECK(secret.target.url.find("secret") != std::string::npos);
    CHECK(secret.target.display.find("secret") == std::string::npos);
    CHECK(secret.target.display.find("media.example") != std::string::npos);
}

void testProfiles() {
    CHECK(outputSpec(stream::Profile::LowLatency).queueFrames < outputSpec(stream::Profile::Balanced).queueFrames);
    CHECK(outputSpec(stream::Profile::Balanced).queueFrames < outputSpec(stream::Profile::Smooth).queueFrames);
    CHECK(outputSpec(stream::Profile::LowLatency).writeTimeoutMicros < outputSpec(stream::Profile::Smooth).writeTimeoutMicros);
    CHECK(outputSpec(stream::Profile::LowLatency).keyframeSeconds < outputSpec(stream::Profile::Smooth).keyframeSeconds);
    for (int i = 0; i < 3; ++i) {
        const ProfileSpec& spec = outputSpec(static_cast<stream::Profile>(i));
        CHECK(spec.queueFrames >= kMinQueueFrames && spec.queueFrames <= kMaxQueueFrames);
        CHECK(spec.srtLatencyMicros == stream::profileSpec(static_cast<stream::Profile>(i)).srtLatencyMicros);
        CHECK(spec.keyframeSeconds > 0.0);
    }
}

void testNormalize() {
    Settings broken;
    broken.url = "  srt://host:9000  ";
    broken.profile = 9;
    broken.codec = "prores";
    broken.width = 99999;
    broken.height = -4;
    broken.fps = 33;
    broken.quality = 500;
    const Settings clean = normalize(broken);
    CHECK(clean.url == "srt://host:9000");
    CHECK(clean.profile == 2);
    CHECK(clean.codec == "h264");
    CHECK(clean.width == 1280 && clean.height == 720);
    CHECK(clean.fps == 30);
    CHECK(clean.quality == 100);
    Settings large;
    large.width = 7680;
    large.height = 4320;
    const Settings reduced = normalize(large);
    CHECK(static_cast<long long>(reduced.width) * reduced.height <= kMaxRecordPixels);
    CHECK(reduced.width % 2 == 0 && reduced.height % 2 == 0);
    Settings odd;
    odd.width = 1281;
    odd.height = 721;
    const Settings even = normalize(odd);
    CHECK(even.width == 1280 && even.height == 720);
    Settings longText;
    longText.url = std::string(5000, 'x');
    CHECK(normalize(longText).url.empty());
    CHECK(normalize(normalize(broken)) == normalize(broken));
}

void testCodecs() {
    RecordProfile profile = RecordProfile::MotionJpeg;
    CHECK(codecProfile("h264", profile) && profile == RecordProfile::H264Software);
    CHECK(codecProfile("h264-gpu", profile) && profile == RecordProfile::H264Hardware);
    CHECK(codecProfile("hevc-gpu", profile) && profile == RecordProfile::HevcHardware);
    CHECK(!codecProfile("prores", profile));
    CHECK(!codecProfile("", profile));
    CHECK(std::string(codecId(RecordProfile::H264Hardware)) == "h264-gpu");
    CHECK(std::string(codecId(RecordProfile::MotionJpeg)) == "h264");
    CHECK(std::string(codecLabel("hevc-gpu")).find("HEVC") != std::string::npos);
    for (int i = 0; i < kMaxCodecs; ++i) {
        const char* ids[kMaxCodecs] = {"h264", "h264-gpu", "hevc-gpu"};
        RecordProfile mapped = RecordProfile::MotionJpeg;
        CHECK(codecProfile(ids[i], mapped));
        CHECK(std::string(codecId(mapped)) == ids[i]);
    }
}

void testRecordSettings() {
    Settings settings;
    settings.fps = 60;
    settings.codec = "h264-gpu";
    const Check check = checkTarget("srt://host:9000", stream::Profile::LowLatency);
    CHECK(check.ok);
    const RecordSettings record = toRecordSettings(settings, check.target);
    CHECK(record.profile == RecordProfile::H264Hardware);
    CHECK(!record.audio);
    CHECK(!record.alpha);
    CHECK(!record.crashSafe);
    CHECK(record.fps == 60);
    CHECK(record.keyframeInterval == 30);
    const Check smooth = checkTarget("srt://host:9000", stream::Profile::Smooth);
    CHECK(toRecordSettings(settings, smooth.target).keyframeInterval == 120);
    Settings slow;
    slow.fps = 24;
    CHECK(toRecordSettings(slow, check.target).keyframeInterval == 12);
    const RecordCheck planned = checkRecordSettings(record, 1920, 1080);
    CHECK(planned.valid);
    CHECK(planned.settings.keyframeInterval == 30);
    RecordSettings huge = record;
    huge.keyframeInterval = 100000;
    CHECK(checkRecordSettings(huge, 1920, 1080).settings.keyframeInterval <= 1200);
}

void testBitrate() {
    Settings low;
    low.quality = 10;
    Settings high;
    high.quality = 90;
    CHECK(estimatedBitrate(low) < estimatedBitrate(high));
    CHECK(estimatedBitrate(low) >= 1000000);
    CHECK(estimatedBitrate(high) <= 400000000);
    Settings small = low;
    small.width = 640;
    small.height = 360;
    CHECK(estimatedBitrate(small) < estimatedBitrate(low));
    Settings hevc = high;
    hevc.codec = "hevc-gpu";
    CHECK(estimatedBitrate(hevc) < estimatedBitrate(high));
}

void testRecordTargetBitrate() {
    RecordSettings plain;
    plain.width = 1920;
    plain.height = 1080;
    plain.fps = 30;
    plain.quality = 60;
    const int64_t full = recordTargetBitrate(plain, 1.0);
    CHECK(full > 1000000);
    CHECK(recordTargetBitrate(plain, 0.5) < full);
    plain.quality = 0;
    CHECK(recordTargetBitrate(plain, 1.0) >= 1000000);
}

void testSettingsKeys() {
    Settings defaults;
    CHECK(defaults.url.empty());
    CHECK(defaults.profile == 1);
    CHECK(defaults.codec == "h264");
    CHECK(defaults.fps == 30);
}

}

void testSdiStatusIsHonest() {
    for (const bool loaded : {false, true}) {
        for (const bool decklink : {false, true}) {
            SdiProbe probe;
            probe.ffmpegLoaded = loaded;
            probe.decklinkFormat = loaded && decklink;
            const SdiStatus status = describeSdi(probe);
            CHECK(status.outputAvailable == (loaded && decklink));
            CHECK(std::string(status.headline).rfind(loaded && decklink ? "SDI output through DeckLink" : "No SDI output", 0) == 0);
            CHECK(std::string(status.detail).size() > 10);
            CHECK(std::string(status.detail).find("connected") == std::string::npos);
        }
    }
    SdiProbe missing;
    CHECK(std::string(describeSdi(missing).detail) == "FFmpeg not found");
    SdiProbe plain;
    plain.ffmpegLoaded = true;
    CHECK(std::string(describeSdi(plain).detail).find("no DeckLink support") != std::string::npos);
    SdiProbe withDecklink;
    withDecklink.ffmpegLoaded = true;
    withDecklink.decklinkFormat = true;
    CHECK(std::string(describeSdi(withDecklink).detail).find("not been tested") != std::string::npos);
    CHECK(std::string(describeSdi(withDecklink).detail).find("sound is not sent") != std::string::npos);
    for (const nvj::Language language : {nvj::Language::German, nvj::Language::Spanish, nvj::Language::French, nvj::Language::Italian, nvj::Language::Portuguese, nvj::Language::Dutch, nvj::Language::Japanese, nvj::Language::Polish, nvj::Language::Russian, nvj::Language::Turkish, nvj::Language::Swedish, nvj::Language::Czech, nvj::Language::Danish, nvj::Language::Korean, nvj::Language::Chinese}) {
        nvj::setLanguage(language);
        for (const SdiProbe* probe : {&missing, &plain, &withDecklink}) {
            const SdiStatus status = describeSdi(*probe);
            CHECK(std::string(nvj::tr(status.headline)) != status.headline);
            CHECK(std::string(nvj::tr(status.detail)) != status.detail);
        }
    }
    nvj::setLanguage(nvj::Language::English);
}

void testSdiModesAndPixels() {
    CHECK(nvj::sdi::kModeCount == 14);
    std::set<std::string> ids;
    for (int i = 0; i < nvj::sdi::kModeCount; ++i) {
        const nvj::sdi::Mode& mode = nvj::sdi::modeAt(i);
        CHECK(ids.insert(mode.id).second);
        CHECK(nvj::sdi::modeIndex(mode.id) == i);
        CHECK(mode.width % 2 == 0 && mode.height > 0 && mode.rateNum > 0 && mode.rateDen > 0);
    }
    CHECK(nvj::sdi::modeIndex("nonsense") == -1);
    CHECK(std::fabs(nvj::sdi::modeFps(nvj::sdi::modeAt(nvj::sdi::modeIndex("1080i50"))) - 50.0) < 1e-9);
    CHECK(std::fabs(nvj::sdi::modeFps(nvj::sdi::modeAt(nvj::sdi::modeIndex("1080p5994"))) - 59.94) < 0.001);
    const std::uint8_t rgba[16] = {255, 255, 255, 255, 0, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255};
    std::uint8_t uyvy[8] = {};
    nvj::sdi::rgbaToUyvy(rgba, 4, 1, 16, false, uyvy, 8);
    CHECK(uyvy[1] == 235 && uyvy[3] == 16);
    CHECK(std::abs(uyvy[0] - 128) <= 1 && std::abs(uyvy[2] - 128) <= 1);
    CHECK(std::abs(uyvy[5] - 63) <= 1 && std::abs(uyvy[7] - 63) <= 1);
    CHECK(std::abs(uyvy[4] - 102) <= 1 && std::abs(uyvy[6] - 240) <= 1);
    const std::uint8_t column[16] = {255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 255, 0, 0, 0, 255};
    std::uint8_t flipped[8] = {};
    nvj::sdi::rgbaToUyvy(column, 2, 2, 8, true, flipped, 4);
    CHECK(flipped[1] == 16 && flipped[5] == 235);
}

void testSdiSenderWithoutACard() {
    nvj::SdiOutputSender sender;
    std::string error;
    {
        nvj::SdiOutputSender probe;
        if (!probe.start("probe", 0, error, "null") && (error.find("FFmpeg") != std::string::npos || error.find("without video support") != std::string::npos)) {
            std::printf("SDI sender test skipped: %s\n", error.c_str());
            return;
        }
        probe.stop();
        error.clear();
    }
    CHECK(!sender.start("", 0, error) && !error.empty());
    CHECK(!sender.start("test", 99, error));
    const int mode = nvj::sdi::modeIndex("720p50");
    CHECK(sender.start("test", mode, error, "null"));
    const std::vector<std::uint8_t> frame(1280u * 720u * 4u, 128);
    const std::vector<std::uint8_t> small(320u * 180u * 4u, 200);
    for (int i = 0; i < 20; ++i) {
        sender.submitRgbaBottomUp(i < 10 ? frame.data() : small.data(), i < 10 ? 1280 : 320, i < 10 ? 720 : 180);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const nvj::SdiOutputStatus running = sender.status();
    std::printf("SDI sender on the null muxer: %s, %llu written, %llu repeated, %llu skipped, scaled %d, error '%s'\n", nvj::sdiStateName(running.state), running.framesWritten, running.framesRepeated, running.framesDropped, running.scaled ? 1 : 0, running.error.c_str());
    CHECK(running.state == nvj::SdiState::Running);
    CHECK(running.framesWritten >= 10);
    CHECK(running.scaled);
    CHECK(running.mode == std::string("720p 50"));
    sender.stop();
    CHECK(sender.status().state == nvj::SdiState::Off);
    CHECK(!sender.running());
    nvj::SdiOutputSender missing;
    CHECK(missing.start("test", mode, error, "no-such-muxer"));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const nvj::SdiOutputStatus lost = missing.status();
    CHECK(lost.state == nvj::SdiState::Lost && lost.error.find("no-such-muxer") != std::string::npos);
    missing.stop();
    {
        const std::filesystem::path file = std::filesystem::temp_directory_path() / "nvj_webcam_test.uyvy";
        std::error_code ec;
        std::filesystem::remove(file, ec);
        nvj::SdiOutputSender webcam;
        const int webcamMode = nvj::sdi::modeIndex("720p50");
        CHECK(webcam.start(file.string(), webcamMode, error, "rawvideo"));
        for (int i = 0; i < 8; ++i) {
            webcam.submitRgbaBottomUp(frame.data(), 1280, 720);
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const nvj::SdiOutputStatus raw = webcam.status();
        webcam.stop();
        const auto size = std::filesystem::file_size(file, ec);
        const unsigned long long picture = 1280ull * 720ull * 2ull;
        std::printf("webcam path on the rawvideo muxer: %s, %llu written, %llu bytes\n", nvj::sdiStateName(raw.state), raw.framesWritten, static_cast<unsigned long long>(size));
        CHECK(raw.framesWritten >= 4 && !ec && size >= picture * 4ull && size % picture == 0ull);
        std::filesystem::remove(file, ec);
    }
    const nvj::SdiDevices devices = nvj::listSdiDevices();
    std::printf("SDI devices: available %d, %zu devices, '%s'\n", devices.available ? 1 : 0, devices.devices.size(), devices.problem.c_str());
    CHECK(devices.available || !devices.problem.empty());
}

int main() {
    testRefusals();
    testSdiStatusIsHonest();
    testSdiModesAndPixels();
    testSdiSenderWithoutACard();
    testSrtCaller();
    testSrtListener();
    testSrtSecretOptions();
    testRtsp();
    testProfiles();
    testNormalize();
    testCodecs();
    testRecordSettings();
    testBitrate();
    testRecordTargetBitrate();
    testSettingsKeys();
    return testing::finish();
}
