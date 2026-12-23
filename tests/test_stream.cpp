#include "check.hpp"

#include "core/i18n.hpp"
#include "core/settings.hpp"
#include "core/stoppable_thread.hpp"
#include "core/stream_clock.hpp"
#include "core/stream_secrets.hpp"
#include "core/stream_url.hpp"

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <memory>
#include <string>
#include <thread>

namespace {

using namespace nvj::stream;

bool accepted(const std::string& text) {
    return parseUrl(text).ok;
}

bool refused(const std::string& text) {
    const ParseResult result = parseUrl(text);
    return !result.ok && !result.error.empty();
}

std::string optionValue(const OpenPlan& plan, const std::string& key) {
    for (const auto& option : plan.options) {
        if (option.first == key) {
            return option.second;
        }
    }
    return "<none>";
}

std::string secretOption(const OpenPlan& plan, const std::string& key) {
    for (const auto& option : plan.secretOptions) {
        if (option.first == key) {
            return option.second;
        }
    }
    return "<none>";
}

void testAllowedAddresses() {
    CHECK(accepted("rtsp://192.168.1.20/stream1"));
    CHECK(accepted("rtsp://192.168.1.20:8554/live/main"));
    CHECK(accepted("RTSP://camera.local/stream"));
    CHECK(accepted("rtsp://admin:secret@192.168.1.20/cam/realmonitor?channel=1&subtype=0"));
    CHECK(accepted("rtsp://[fe80::1]:554/s"));
    CHECK(accepted("srt://203.0.113.5:9000"));
    CHECK(accepted("srt://encoder.example.org:9000?mode=caller&latency=200000"));
    CHECK(accepted("srt://:9000?mode=listener"));
    CHECK(accepted("srt://0.0.0.0:9000?mode=listener&passphrase=0123456789ab"));
    CHECK(accepted("srt://host:9000?streamid=live%2Fmain"));
    CHECK(accepted("udp://239.1.1.1:5000"));
    CHECK(accepted("udp://@:5000"));
    CHECK(accepted("udp://:5000?fifo_size=7168&overrun_nonfatal=1"));
    CHECK(accepted("  udp://127.0.0.1:5000  "));
    CHECK(accepted("udp://239.1.1.1:5000?localaddr=192.168.1.5"));
    CHECK(accepted("udp://239.1.1.1:5000?localaddr=fe80::1"));
}

void testRefusedAddresses() {
    CHECK(refused(""));
    CHECK(refused("   "));
    CHECK(refused("rtsp"));
    CHECK(refused("file:///etc/passwd"));
    CHECK(refused("concat:a.ts|b.ts"));
    CHECK(refused("subfile,,start,0,end,0,,:/etc/passwd"));
    CHECK(refused("pipe:0"));
    CHECK(accepted("http://example.org/live.m3u8"));
    CHECK(accepted("https://stream.example.org/live/name.live.ts?token=abc"));
    CHECK(accepted("https://user:pw@example.org:8443/a.m3u8"));
    CHECK(refused("https:///a.m3u8"));
    CHECK(refused("https://host/../a.m3u8"));
    CHECK(refused("ftp://example.org/live.ts"));
    CHECK(refused("rtmp://example.org/live/key"));
    CHECK(accepted("rtspt://stream.example.org/live/name"));
    CHECK(refused("tcp://127.0.0.1:5000"));
    CHECK(refused("rtmp://example.org/live/stream"));
    CHECK(refused("rtsps://example.org/stream"));
    CHECK(refused("unix:///tmp/socket"));
    CHECK(refused("data:text/plain;base64,AAAA"));
    CHECK(refused("rtsp://"));
    CHECK(refused("rtsp:///stream"));
    CHECK(refused("rtsp://host/stream with space"));
    CHECK(refused("rtsp://host/stream\nrtsp://other"));
    CHECK(refused(std::string("rtsp://host/stream") + '\0' + "x"));
    CHECK(refused("rtsp://host/stream\x01"));
    CHECK(refused("rtsp://h\xc3\xb6st/stream"));
    CHECK(refused("rtsp://host/..//etc"));
    CHECK(refused("rtsp://host/a#frag"));
    CHECK(refused("rtsp://host:0/s"));
    CHECK(refused("rtsp://host:65536/s"));
    CHECK(refused("rtsp://host:abc/s"));
    CHECK(refused("rtsp://user:p@ss@host/s"));
    CHECK(refused("rtsp://ho st/s"));
    CHECK(refused("rtsp://host;rm/s"));
    CHECK(refused("srt://user:pass@host:9000"));
    CHECK(refused("srt://host"));
    CHECK(refused("srt://host:9000/path"));
    CHECK(refused("srt://:9000"));
    CHECK(refused("srt://host:9000?mode=rendezvous"));
    CHECK(parseUrl("srt://host:9000?mode=rendezvous").error.find("rendezvous is not supported") != std::string::npos);
    CHECK(parseUrl("srt://host:9000?mode=other").error.find("out of range: mode") != std::string::npos);
    CHECK(refused("srt://host:9000?passphrase=short"));
    CHECK(refused("srt://host:9000?passphrase=" + std::string(65, 'a')));
    CHECK(refused("srt://host:9000?latency=-5"));
    CHECK(refused("srt://host:9000?latency=abc"));
    CHECK(refused("srt://host:9000?latency=99999999999"));
    CHECK(refused("srt://host:9000?unknown=1"));
    CHECK(refused("srt://host:9000?mode=caller&mode=listener"));
    CHECK(refused("srt://host:9000?streamid="));
    CHECK(refused("srt://host:9000?streamid=" + std::string(513, 'a')));
    CHECK(refused("udp://user@host:5000"));
    CHECK(refused("udp://host"));
    CHECK(refused("udp://host:5000/path"));
    CHECK(refused("udp://host:5000?localaddr=a%20b"));
    CHECK(refused("udp://host:5000?localaddr=example"));
    CHECK(refused("udp://host:5000?localaddr="));
    CHECK(refused("udp://host:5000?fifo_size=1"));
    CHECK(refused("udp://host:5000?listen=1"));
    CHECK(refused("rtsp://host/" + std::string(1100, 'a')));
}

void testFields() {
    const ParseResult rtsp = parseUrl("rtsp://admin:s3cret@cam.local:8554/live?ch=1");
    CHECK(rtsp.ok);
    CHECK(rtsp.url.scheme == Scheme::Rtsp);
    CHECK(rtsp.url.host == "cam.local");
    CHECK(rtsp.url.port == 8554);
    CHECK(rtsp.url.user == "admin");
    CHECK(rtsp.url.password == "s3cret");
    CHECK(rtsp.url.hasCredentials);
    CHECK(rtsp.url.path == "/live?ch=1");
    CHECK(!rtsp.url.listener);

    const ParseResult plain = parseUrl("rtsp://cam.local");
    CHECK(plain.ok && plain.url.path == "/" && plain.url.port == 0 && !plain.url.hasCredentials);

    const ParseResult srtCaller = parseUrl("srt://host:9000");
    CHECK(srtCaller.ok && !srtCaller.url.listener && srtCaller.url.port == 9000);

    const ParseResult srtListener = parseUrl("srt://:9000?mode=listener");
    CHECK(srtListener.ok && srtListener.url.listener && srtListener.url.host.empty());

    const ParseResult udp = parseUrl("udp://@:5000");
    CHECK(udp.ok && udp.url.listener && udp.url.host.empty() && udp.url.port == 5000);

    const ParseResult v6 = parseUrl("rtsp://[fe80::1]:554/s");
    CHECK(v6.ok && v6.url.host == "[fe80::1]" && v6.url.port == 554);
}

void testMasking() {
    CHECK(maskUrl("rtsp://admin:s3cret@cam/live") == "rtsp://admin:****@cam/live");
    CHECK(maskUrl("rtsp://admin@cam/live") == "rtsp://admin@cam/live");
    CHECK(maskUrl("rtsp://cam/live?user=a&password=hunter2&ch=1") == "rtsp://cam/live?user=a&password=****&ch=1");
    CHECK(maskUrl("srt://host:9000?passphrase=0123456789ab&latency=120000") == "srt://host:9000?passphrase=****&latency=120000");
    CHECK(maskUrl("srt://host:9000?streamid=secretstream") == "srt://host:9000?streamid=****");
    CHECK(maskUrl("rtsp://cam/live?token=abc").find("abc") == std::string::npos);
    CHECK(maskUrl("rtsp://a:b:c@cam/").find("b:c") == std::string::npos);
    CHECK(maskUrl("rtsp://x:p@ss@cam/").find("ss") == std::string::npos);
    CHECK(maskUrl("udp://@:5000") == "udp://@:5000");
    CHECK(maskUrl("not a url") == "not a url");
    const std::string control = maskUrl("rtsp://cam/\x01\x1b[31m");
    for (char c : control) {
        CHECK(static_cast<unsigned char>(c) >= 0x20 && static_cast<unsigned char>(c) < 0x7f);
    }
    CHECK(maskUrl(std::string(2000, 'a')).size() <= 303u);
    const std::string leaked = maskUrl("rtsp://admin:topsecret@cam/live?passphrase=abcdefghijkl");
    CHECK(leaked.find("topsecret") == std::string::npos);
    CHECK(leaked.find("abcdefghijkl") == std::string::npos);
}

void testPlans() {
    const ParseResult rtsp = parseUrl("rtsp://admin:s3cret@cam.local/live");
    const OpenPlan rtspPlan = makeOpenPlan(rtsp.url, Profile::Balanced);
    CHECK(rtspPlan.url == "rtsp://admin:s3cret@cam.local/live");
    CHECK(!rtspPlan.listener);
    CHECK(optionValue(rtspPlan, "protocol_whitelist") == "rtsp,rtp,udp,tcp");
    CHECK(optionValue(rtspPlan, "rtsp_transport") == "tcp");
    CHECK(optionValue(rtspPlan, "allowed_media_types") == "video");
    CHECK(optionValue(rtspPlan, "max_streams") == std::to_string(kMaxStreams));
    CHECK(optionValue(rtspPlan, "timeout") == "5000000");

    const ParseResult srt = parseUrl("srt://:9000?mode=listener");
    const OpenPlan low = makeOpenPlan(srt.url, Profile::LowLatency);
    const OpenPlan balanced = makeOpenPlan(srt.url, Profile::Balanced);
    const OpenPlan smooth = makeOpenPlan(srt.url, Profile::Smooth);
    CHECK(low.listener && balanced.listener && smooth.listener);
    CHECK(low.waitsForPeer);
    CHECK(low.url == "srt://:9000?mode=listener&latency=120000&connect_timeout=4000&timeout=5000000");
    CHECK(balanced.url.find("latency=250000") != std::string::npos);
    CHECK(smooth.url.find("latency=800000") != std::string::npos);
    CHECK(optionValue(low, "protocol_whitelist") == "srt");
    CHECK(optionValue(low, "fflags") == "nobuffer");
    CHECK(optionValue(low, "flags") == "low_delay");
    CHECK(optionValue(smooth, "fflags") == "<none>");
    CHECK(optionValue(low, "rtsp_transport") == "<none>");
    CHECK(std::stoll(optionValue(low, "probesize")) < std::stoll(optionValue(smooth, "probesize")));
    CHECK(std::stoll(optionValue(low, "analyzeduration")) < std::stoll(optionValue(smooth, "analyzeduration")));
    CHECK(std::stoll(optionValue(low, "max_delay")) < std::stoll(optionValue(smooth, "max_delay")));

    const ParseResult rtspt = parseUrl("rtspt://stream.example.org/live/name");
    CHECK(rtspt.ok && rtspt.url.scheme == Scheme::Rtsp);
    CHECK(makeOpenPlan(rtspt.url, Profile::Balanced).url == "rtsp://stream.example.org/live/name");
    CHECK(optionValue(makeOpenPlan(rtspt.url, Profile::Balanced), "rtsp_transport") == "tcp");

    const ParseResult web = parseUrl("https://stream.example.org:8443/live/name.live.ts?token=abc");
    CHECK(web.ok && web.url.scheme == Scheme::Https);
    const OpenPlan webPlan = makeOpenPlan(web.url, Profile::LowLatency);
    CHECK(webPlan.url == "https://stream.example.org:8443/live/name.live.ts?token=abc");
    CHECK(webPlan.paced && webPlan.tls && !webPlan.listener);
    CHECK(webPlan.maxStreams == kMaxHttpStreams && optionValue(webPlan, "max_streams") == std::to_string(kMaxHttpStreams));
    CHECK(optionValue(webPlan, "protocol_whitelist") == "http,https,tls,tcp,crypto");
    CHECK(optionValue(webPlan, "format_whitelist").find("hls") != std::string::npos);
    CHECK(optionValue(webPlan, "tls_verify") == "1");
    CHECK(optionValue(webPlan, "fflags") == "<none>");
    CHECK(!rtspPlan.paced && !rtspPlan.tls && rtspPlan.maxStreams == kMaxStreams);
    CHECK(explainServerOpenFailure("Invalid data", true, false).find("HLS") != std::string::npos);
    CHECK(explainServerOpenFailure("Server returned 404 Not Found", false, false) == "Server returned 404 Not Found");
    CHECK(explainServerOpenFailure("Immediate exit requested", false, true).find("cannot be reached") != std::string::npos);

    const ParseResult own = parseUrl("srt://host:9000?latency=300000&passphrase=0123456789ab");
    const OpenPlan ownPlan = makeOpenPlan(own.url, Profile::LowLatency);
    CHECK(ownPlan.url.find("latency=300000") != std::string::npos);
    CHECK(ownPlan.url.find("latency=120000") == std::string::npos);
    CHECK(ownPlan.url.find("passphrase") == std::string::npos);
    CHECK(ownPlan.url.find("0123456789ab") == std::string::npos);
    CHECK(secretOption(ownPlan, "passphrase") == "0123456789ab");
    CHECK(secretOption(ownPlan, "streamid") == "<none>");
    CHECK(!ownPlan.listener);

    const ParseResult udp = parseUrl("udp://@:5000");
    const OpenPlan udpPlan = makeOpenPlan(udp.url, Profile::Smooth);
    CHECK(udpPlan.listener);
    CHECK(!udpPlan.waitsForPeer);
    CHECK(!rtspPlan.waitsForPeer);
    CHECK(udpPlan.url == "udp://0.0.0.0:5000?fifo_size=28672&overrun_nonfatal=1&timeout=5000000");
    CHECK(optionValue(udpPlan, "protocol_whitelist") == "udp");

    const ParseResult multicast = parseUrl("udp://239.1.1.1:5000?fifo_size=1000");
    const OpenPlan multicastPlan = makeOpenPlan(multicast.url, Profile::Balanced);
    CHECK(multicastPlan.url == "udp://239.1.1.1:5000?fifo_size=1000&overrun_nonfatal=1&timeout=5000000");
}

void testProfiles() {
    CHECK(profileFromInt(-4) == Profile::LowLatency);
    CHECK(profileFromInt(0) == Profile::LowLatency);
    CHECK(profileFromInt(1) == Profile::Balanced);
    CHECK(profileFromInt(2) == Profile::Smooth);
    CHECK(profileFromInt(99) == Profile::Smooth);
    CHECK(profileSpec(Profile::LowLatency).lagLimitSeconds < profileSpec(Profile::Balanced).lagLimitSeconds);
    CHECK(profileSpec(Profile::Balanced).lagLimitSeconds < profileSpec(Profile::Smooth).lagLimitSeconds);
    CHECK(profileSpec(Profile::LowLatency).srtLatencyMicros < profileSpec(Profile::Smooth).srtLatencyMicros);
}

void testLimits() {
    for (const char* name : {"h264", "hevc", "av1", "mjpeg", "mpeg2video", "vp8", "vp9"}) {
        CHECK(codecAllowed(name));
    }
    for (const char* name : {"", "mpeg4", "msmpeg4v3", "wmv3", "rawvideo", "png", "gif", "jpeg2000", "prores", "dvvideo", "cinepak", "H264", "h264 "}) {
        CHECK(!codecAllowed(name));
    }
    CHECK(pictureSizeAllowed(1920, 1080));
    CHECK(pictureSizeAllowed(3840, 2160));
    CHECK(pictureSizeAllowed(7680, 4320));
    CHECK(pictureSizeAllowed(16, 16));
    CHECK(pictureSizeAllowed(8192, 4608));
    CHECK(!pictureSizeAllowed(8192, 8192));
    CHECK(!pictureSizeAllowed(15, 1080));
    CHECK(!pictureSizeAllowed(1920, 15));
    CHECK(!pictureSizeAllowed(8193, 100));
    CHECK(!pictureSizeAllowed(0, 0));
    CHECK(!pictureSizeAllowed(-1, 1080));
    CHECK(!pictureSizeAllowed(65535, 65535));
}

void feed(LagTracker& tracker, double wallStart, double streamStart, double wallRate, double seconds, double step, bool& resynced) {
    for (double t = 0.0; t <= seconds + 1e-9; t += step) {
        if (tracker.observe(wallStart + t * wallRate, streamStart + t)) {
            resynced = true;
        }
    }
}

void testLagSteady() {
    LagTracker tracker(1.0, 0.5);
    bool resynced = false;
    feed(tracker, 100.0, 5.0, 1.0, 120.0, 1.0 / 30.0, resynced);
    CHECK(!resynced);
    CHECK(tracker.lagSeconds() < 0.01);
    CHECK(tracker.resyncs() == 0u);
}

void testLagBurstRecovers() {
    LagTracker tracker(1.0, 0.5);
    bool resynced = false;
    double wall = 100.0;
    double stream = 0.0;
    for (int i = 0; i < 90; ++i) {
        resynced = tracker.observe(wall, stream) || resynced;
        wall += 1.0 / 30.0;
        stream += 1.0 / 30.0;
    }
    wall += 0.8;
    for (int i = 0; i < 60; ++i) {
        resynced = tracker.observe(wall, stream) || resynced;
        stream += 1.0 / 30.0;
        wall += 1.0 / 120.0;
    }
    CHECK(!resynced);
    for (int i = 0; i < 90; ++i) {
        resynced = tracker.observe(wall, stream) || resynced;
        wall += 1.0 / 30.0;
        stream += 1.0 / 30.0;
    }
    CHECK(!resynced);
    CHECK(tracker.resyncs() == 0u);
}

void testLagSlowDecoderResyncs() {
    LagTracker tracker(1.0, 0.5);
    bool resynced = false;
    double firstResync = -1.0;
    const double wallRate = 1.25;
    for (double t = 0.0; t < 60.0; t += 1.0 / 30.0) {
        if (tracker.observe(100.0 + t * wallRate, t)) {
            resynced = true;
            if (firstResync < 0.0) {
                firstResync = t * wallRate;
            }
        }
    }
    CHECK(resynced);
    CHECK(firstResync > 4.0 && firstResync < 6.5);
    CHECK(tracker.resyncs() >= 10u);
    CHECK(tracker.resyncs() <= 15u);
}

void testLagDriftTolerated() {
    for (double drift : {0.0005, -0.0005, 0.0002, -0.0002}) {
        LagTracker tracker(1.0, 0.5);
        bool resynced = false;
        feed(tracker, 100.0, 0.0, 1.0 + drift, 3600.0, 1.0 / 25.0, resynced);
        CHECK(!resynced);
    }
}

void testLagJumpResets() {
    LagTracker tracker(1.0, 0.5);
    bool resynced = false;
    feed(tracker, 100.0, 0.0, 1.0, 10.0, 1.0 / 30.0, resynced);
    feed(tracker, 110.0, 5000.0, 1.0, 10.0, 1.0 / 30.0, resynced);
    feed(tracker, 120.0, 3.0, 1.0, 10.0, 1.0 / 30.0, resynced);
    CHECK(!resynced);
    CHECK(tracker.lagSeconds() < 0.05);
    tracker.observe(50.0, 3.0);
    CHECK(tracker.lagSeconds() < 0.05);
}

void testLagLimitScales() {
    LagTracker tight(0.4, 0.2);
    LagTracker loose(2.0, 0.2);
    bool tightResync = false;
    bool looseResync = false;
    for (double t = 0.0; t < 3.0; t += 1.0 / 30.0) {
        tightResync = tight.observe(100.0 + t * 1.3, t) || tightResync;
        looseResync = loose.observe(100.0 + t * 1.3, t) || looseResync;
    }
    CHECK(tightResync);
    CHECK(!looseResync);
}

void testJitter() {
    JitterMeter steady;
    for (int i = 0; i < 300; ++i) {
        steady.observe(10.0 + i / 30.0, i / 30.0);
    }
    CHECK(steady.jitterSeconds() < 1e-6);

    JitterMeter rough;
    unsigned seed = 7;
    double wall = 10.0;
    for (int i = 0; i < 600; ++i) {
        seed = seed * 1103515245u + 12345u;
        const double noise = ((seed >> 16) % 1000) / 1000.0 * 0.010;
        wall = 10.0 + i / 30.0 + noise;
        rough.observe(wall, i / 30.0);
    }
    CHECK(rough.jitterSeconds() > 0.002 && rough.jitterSeconds() < 0.012);

    JitterMeter jumpy;
    jumpy.observe(1.0, 0.0);
    jumpy.observe(1.03, 9999.0);
    CHECK(jumpy.jitterSeconds() == 0.0);
    jumpy.reset();
    CHECK(jumpy.jitterSeconds() == 0.0);
}

}

void setDataDirectory(const std::filesystem::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

std::string readText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

void testSettings() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_stream_settings";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir);
    setDataDirectory(dir);

    nvj::Settings defaults;
    CHECK(!defaults.streamInputEnabled);
    CHECK(defaults.streamProfile == 1);
    for (const std::string& address : defaults.streamInputs) {
        CHECK(address.empty());
    }
    CHECK(nvj::saveSettings(defaults));
    const nlohmann::json plain = nlohmann::json::parse(readText(dir / "settings.json"));
    for (const char* key : {"streamInputEnabled", "streamInputs", "streamProfile"}) {
        CHECK(!plain.contains(key));
    }

    nvj::Settings changed;
    changed.streamInputEnabled = true;
    changed.streamProfile = 2;
    changed.streamInputs[0] = "srt://host:9000?mode=caller";
    changed.streamInputs[2] = "rtsp://user:secret@192.168.1.20/live";
    CHECK(nvj::saveSettings(changed));
    const std::string file = readText(dir / "settings.json");
    CHECK(file.find("secret") == std::string::npos);
    CHECK(file.find("rtsp://user:@192.168.1.20/live") != std::string::npos);
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.streamInputEnabled);
    CHECK(loaded.streamProfile == 2);
    CHECK(loaded.streamInputs[0] == "srt://host:9000?mode=caller");
    CHECK(loaded.streamInputs[1].empty());
    CHECK(loaded.streamInputs[2] == "rtsp://user:secret@192.168.1.20/live");
    CHECK(loaded.streamInputs[3].empty());

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamProfile":7,"streamInputs":["udp://@:5000",5,null,"srt://h:1"]})");
    nvj::Settings repaired;
    CHECK(nvj::loadSettings(repaired));
    CHECK(repaired.streamInputEnabled);
    CHECK(repaired.streamProfile == 1);
    CHECK(repaired.streamInputs[0] == "udp://@:5000");
    CHECK(repaired.streamInputs[1].empty());
    CHECK(repaired.streamInputs[2].empty());
    CHECK(repaired.streamInputs[3] == "srt://h:1");

    writeText(dir / "settings.json", R"({"streamInputEnabled":"yes","streamProfile":"low","streamInputs":"udp://@:5000"})");
    nvj::Settings wrongTypes;
    CHECK(nvj::loadSettings(wrongTypes));
    CHECK(!wrongTypes.streamInputEnabled);
    CHECK(wrongTypes.streamProfile == 1);
    CHECK(wrongTypes.streamInputs[0].empty());

    const std::string longAddress = "udp://@:5000?" + std::string(1100, 'a');
    nlohmann::json tooLong;
    tooLong["streamInputs"] = nlohmann::json::array({longAddress, "udp://@:6000"});
    writeText(dir / "settings.json", tooLong.dump());
    nvj::Settings limited;
    CHECK(nvj::loadSettings(limited));
    CHECK(limited.streamInputs[0].empty());
    CHECK(limited.streamInputs[1] == "udp://@:6000");

    std::filesystem::remove_all(dir, ec);
}

void testStoredAddressIsChecked() {
    CHECK(refused("file:///etc/passwd"));
    CHECK(refused("srt://host:9000?mode=caller&unknown_option=1"));
    CHECK(accepted("udp://@192.168.1.5:5000"));
    const ParseResult named = parseUrl("udp://@192.168.1.5:5000");
    const OpenPlan plan = makeOpenPlan(named.url, Profile::Balanced);
    CHECK(plan.url.find("192.168.1.5:5000") != std::string::npos);
    CHECK(plan.url.find("0.0.0.0") == std::string::npos);
    const ParseResult open = parseUrl("udp://@:5000");
    CHECK(makeOpenPlan(open.url, Profile::Balanced).url.find("0.0.0.0:5000") != std::string::npos);
}

double secondsSince(const std::chrono::steady_clock::time_point& start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

struct Gate {
    std::atomic<bool> release{false};
    std::atomic<bool> started{false};
    std::atomic<bool> ended{false};
};

void waitFor(const std::atomic<bool>& flag, double seconds) {
    const auto begin = std::chrono::steady_clock::now();
    while (!flag.load() && secondsSince(begin) < seconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

void testStoppableThread() {
    nvj::StoppableThread idle;
    CHECK(!idle.running());
    CHECK(idle.stop(0.1));

    const std::shared_ptr<Gate> polite = std::make_shared<Gate>();
    nvj::StoppableThread worker;
    worker.start([polite]() {
        polite->started = true;
        while (!polite->release.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        polite->ended = true;
    });
    CHECK(worker.running());
    waitFor(polite->started, 2.0);
    polite->release = true;
    CHECK(worker.stop(2.0));
    CHECK(polite->ended.load());
    CHECK(!worker.running());

    const std::shared_ptr<Gate> stuck = std::make_shared<Gate>();
    worker.start([stuck]() {
        stuck->started = true;
        while (!stuck->release.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        stuck->ended = true;
    });
    waitFor(stuck->started, 2.0);
    const auto begin = std::chrono::steady_clock::now();
    CHECK(!worker.stop(0.3));
    const double waited = secondsSince(begin);
    CHECK(waited >= 0.25);
    CHECK(waited < 2.0);
    CHECK(!worker.running());
    CHECK(!stuck->ended.load());

    const std::shared_ptr<Gate> next = std::make_shared<Gate>();
    worker.start([next]() {
        next->started = true;
        next->ended = true;
    });
    CHECK(worker.stop(2.0));
    CHECK(next->ended.load());
    CHECK(!stuck->ended.load());

    stuck->release = true;
    waitFor(stuck->ended, 2.0);
    CHECK(stuck->ended.load());

    const std::shared_ptr<Gate> quick = std::make_shared<Gate>();
    worker.start([quick]() { quick->ended = true; });
    waitFor(quick->ended, 2.0);
    const auto instant = std::chrono::steady_clock::now();
    CHECK(worker.stop(5.0));
    CHECK(secondsSince(instant) < 1.0);
}


void testSecretKeys() {
    for (const char* key : {"passphrase", "Streamid", "PWD", "x-auth", "token", "api_key", "secret", "sig"}) {
        CHECK(isSecretKey(key));
    }
    for (const char* key : {"mode", "latency", "rcvlatency", "peerlatency", "connect_timeout", "timeout", "pkt_size", "fifo_size", "buffer_size", "overrun_nonfatal", "reuse", "localaddr", "channel", "subtype"}) {
        CHECK(!isSecretKey(key));
    }
}

void testSecretSplit() {
    using namespace nvj::streamsecrets;
    const std::string rtsp = "rtsp://user:secret@192.168.1.20/live";
    const Split rtspParts = split(rtsp);
    CHECK(rtspParts.clean == "rtsp://user:@192.168.1.20/live");
    CHECK(rtspParts.values.size() == 1 && rtspParts.values[0] == "secret");
    CHECK(join(rtspParts.clean, rtspParts.values) == rtsp);
    CHECK(hasSecret(rtsp));

    const std::string srt = "srt://host:9000?mode=caller&passphrase=0123456789ab&streamid=live%2Fmain&latency=120000";
    const Split srtParts = split(srt);
    CHECK(srtParts.clean == "srt://host:9000?mode=caller&passphrase=&streamid=&latency=120000");
    CHECK(srtParts.values.size() == 2 && srtParts.values[0] == "0123456789ab" && srtParts.values[1] == "live%2Fmain");
    CHECK(join(srtParts.clean, srtParts.values) == srt);

    const std::string both = "rtsp://admin:pw@cam/stream?channel=1&token=abc&subtype=0";
    const Split bothParts = split(both);
    CHECK(bothParts.clean == "rtsp://admin:@cam/stream?channel=1&token=&subtype=0");
    CHECK(bothParts.values.size() == 2 && bothParts.values[0] == "pw" && bothParts.values[1] == "abc");
    CHECK(join(bothParts.clean, bothParts.values) == both);

    const Split colon = split("rtsp://user:pa:ss@host/x");
    CHECK(colon.values.size() == 1 && colon.values[0] == "pa:ss");
    CHECK(colon.clean == "rtsp://user:@host/x");

    for (const char* plain : {"udp://@:5000", "srt://host:9000?mode=caller", "rtsp://user@host/x", "rtsp://cam.local", "srt://:9000?mode=listener&latency=1000", "", "not a url"}) {
        const Split parts = split(plain);
        CHECK(parts.clean == plain);
        CHECK(parts.values.empty());
        CHECK(!hasSecret(plain));
    }
    const Split emptyPassword = split("rtsp://user:@host/x");
    CHECK(emptyPassword.values.size() == 1 && emptyPassword.values[0].empty());
    CHECK(!hasSecret("rtsp://user:@host/x"));

    CHECK(join("rtsp://user:keep@host/x", {"other"}) == "rtsp://user:keep@host/x");
    CHECK(join("rtsp://user:@host/x?token=", {"pw"}) == "rtsp://user:pw@host/x?token=");
    CHECK(join("rtsp://user:@host/x", {}) == "rtsp://user:@host/x");

    CHECK(withoutPlaceholders("rtsp://user:@host/x?token=&channel=1") == "rtsp://user@host/x?channel=1");
    CHECK(withoutPlaceholders("srt://host:9000?passphrase=&streamid=") == "srt://host:9000");
    CHECK(withoutPlaceholders("srt://host:9000?mode=caller&passphrase=") == "srt://host:9000?mode=caller");
    CHECK(withoutPlaceholders("srt://host:9000?passphrase=&mode=caller") == "srt://host:9000?mode=caller");
    CHECK(withoutPlaceholders("rtsp://user:keep@host/x") == "rtsp://user:keep@host/x");
    CHECK(withoutPlaceholders("udp://@:5000") == "udp://@:5000");
    CHECK(accepted(withoutPlaceholders("srt://host:9000?mode=caller&passphrase=&streamid=")));
    CHECK(accepted(withoutPlaceholders("rtsp://user:@host/x")));
}

void testSecretText() {
    using namespace nvj::streamsecrets;
    std::map<std::string, Entry> entries;
    entries["in1"] = Entry{"srt://host:9000?passphrase=", {"0123456789ab"}};
    entries["out"] = Entry{"rtsp://u:@host/live", {"pw"}};
    const std::string text = toText(entries);
    std::map<std::string, Entry> back;
    CHECK(fromText(text, back));
    CHECK(back.size() == 2);
    CHECK(back["in1"].address == "srt://host:9000?passphrase=" && back["in1"].values.size() == 1 && back["in1"].values[0] == "0123456789ab");
    CHECK(back["out"].values[0] == "pw");

    std::map<std::string, Entry> untouched;
    untouched["keep"] = Entry{"a", {"b"}};
    CHECK(!fromText("", untouched));
    CHECK(!fromText("not json", untouched));
    CHECK(!fromText("[]", untouched));
    CHECK(!fromText("{\"format\":\"other\",\"version\":1,\"entries\":{}}", untouched));
    CHECK(!fromText("{\"format\":\"nyrexvj-stream-secrets\",\"version\":2,\"entries\":{}}", untouched));
    CHECK(!fromText("{\"format\":\"nyrexvj-stream-secrets\",\"version\":1}", untouched));
    CHECK(!fromText("{\"format\":\"nyrexvj-stream-secrets\",\"version\":1,\"entries\":{\"in0\":{\"address\":5,\"values\":[]}}}", untouched));
    CHECK(!fromText("{\"format\":\"nyrexvj-stream-secrets\",\"version\":1,\"entries\":{\"in0\":{\"address\":\"a\",\"values\":[1]}}}", untouched));
    CHECK(!fromText(std::string(70000, ' '), untouched));
    CHECK(untouched.size() == 1 && untouched["keep"].address == "a");
    std::string manyValues = "{\"format\":\"nyrexvj-stream-secrets\",\"version\":1,\"entries\":{\"in0\":{\"address\":\"a\",\"values\":[";
    for (int i = 0; i < 20; ++i) {
        manyValues += i == 0 ? "\"x\"" : ",\"x\"";
    }
    manyValues += "]}}}";
    CHECK(!fromText(manyValues, untouched));
}

nvj::Settings secretSettings() {
    nvj::Settings value;
    value.streamInputEnabled = true;
    value.streamInputs[0] = "srt://host:9000?mode=caller&passphrase=0123456789ab&streamid=live";
    value.streamInputs[1] = "udp://@192.168.1.5:5000";
    value.streamInputs[3] = "rtsp://user:secret@192.168.1.20/live?token=abcdef";
    value.streamOut.setFirstUrl("srt://192.168.1.9:9000?mode=caller&passphrase=OutPassphrase-9");
    value.streamOut.targets.push_back({"Service", "rtmp://live.example.tv/app", "OutStreamKey-77", true});
    return value;
}

bool leaksAny(const std::string& text) {
    for (const char* secret : {"0123456789ab", "streamid=live", "secret", "abcdef", "OutPassphrase-9", "OutStreamKey-77"}) {
        if (text.find(secret) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void testSecretsFile() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_stream_secrets";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);

    const nvj::Settings original = secretSettings();
    std::string problem;
    CHECK(nvj::saveSettings(original, &problem));
    CHECK(problem.empty());
    const std::string file = readText(dir / "settings.json");
    CHECK(!leaksAny(file));
    CHECK(file.find("srt://host:9000?mode=caller&passphrase=&streamid=") != std::string::npos);
    CHECK(file.find("rtsp://user:@192.168.1.20/live?token=") != std::string::npos);
    CHECK(file.find("srt://192.168.1.9:9000?mode=caller&passphrase=") != std::string::npos);
    CHECK(file.find("savedBy") != std::string::npos);
    const fs::path secretFile = dir / "stream_secrets.json";
    CHECK(fs::exists(secretFile));
    const std::string secretText = readText(secretFile);
    CHECK(secretText.find("0123456789ab") != std::string::npos);
    CHECK(secretText.find("OutPassphrase-9") != std::string::npos);
    CHECK(secretText.find("OutStreamKey-77") != std::string::npos);
    const nlohmann::json secretDoc = nlohmann::json::parse(secretText);
    CHECK(secretDoc["entries"].size() <= 5);
    CHECK(secretDoc["entries"].contains("out") && !secretDoc["entries"].contains("key2"));
    CHECK(secretDoc["output"].contains("key2"));
    CHECK(secretText.find("secret") != std::string::npos);
    CHECK(secretText.find("192.168.1.5") == std::string::npos);
#ifndef _WIN32
    const fs::perms rights = fs::status(secretFile).permissions();
    CHECK((rights & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
    CHECK((rights & fs::perms::owner_read) != fs::perms::none);
#endif
    CHECK(!fs::exists(dir / "stream_secrets.json.tmp"));
    CHECK(!fs::exists(dir / "settings.json.tmp"));

    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.streamInputs[0] == original.streamInputs[0]);
    CHECK(loaded.streamInputs[1] == original.streamInputs[1]);
    CHECK(loaded.streamInputs[2].empty());
    CHECK(loaded.streamInputs[3] == original.streamInputs[3]);
    CHECK(loaded.streamOut.firstUrl() == original.streamOut.firstUrl());
    CHECK(accepted(loaded.streamInputs[0]) && accepted(loaded.streamInputs[3]));
    CHECK(loaded.streamOut == original.streamOut);

    CHECK(nvj::saveSettings(loaded));
    CHECK(readText(secretFile) == secretText);
    CHECK(readText(dir / "settings.json") == file);

    nvj::Settings moved = original;
    moved.streamInputs[2] = moved.streamInputs[0];
    moved.streamInputs[0].clear();
    CHECK(nvj::saveSettings(moved));
    nvj::Settings movedBack;
    CHECK(nvj::loadSettings(movedBack));
    CHECK(movedBack.streamInputs[0].empty());
    CHECK(movedBack.streamInputs[2] == original.streamInputs[0]);

    nvj::Settings withoutSecrets = original;
    withoutSecrets.streamInputs[0] = "srt://host:9000?mode=caller";
    withoutSecrets.streamInputs[3] = "rtsp://user@192.168.1.20/live";
    withoutSecrets.streamOut.targets = {{"", "srt://192.168.1.9:9000?mode=caller", "", true}};
    CHECK(nvj::saveSettings(withoutSecrets));
    CHECK(!fs::exists(secretFile));
    nvj::Settings plainBack;
    CHECK(nvj::loadSettings(plainBack));
    CHECK(plainBack.streamInputs[0] == "srt://host:9000?mode=caller");
    CHECK(plainBack.streamInputs[3] == "rtsp://user@192.168.1.20/live");
    CHECK(plainBack.streamOut.firstUrl() == "srt://192.168.1.9:9000?mode=caller");

    std::filesystem::remove_all(dir, ec);
}

void testSecretsLegacyFile() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_stream_secrets_legacy";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);

    const nvj::Settings original = secretSettings();
    nlohmann::json legacy;
    legacy["streamInputEnabled"] = true;
    legacy["streamInputs"] = nlohmann::json(original.streamInputs);
    legacy["streamOut"] = {{"url", original.streamOut.firstUrl()}, {"profile", 1}};
    writeText(dir / "settings.json", legacy.dump(2));
    CHECK(!fs::exists(dir / "stream_secrets.json"));

    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.streamInputs[0] == original.streamInputs[0]);
    CHECK(loaded.streamInputs[3] == original.streamInputs[3]);
    CHECK(loaded.streamOut.firstUrl() == original.streamOut.firstUrl());
    CHECK(readText(dir / "settings.json").find("0123456789ab") != std::string::npos);

    CHECK(nvj::saveSettings(loaded));
    CHECK(!leaksAny(readText(dir / "settings.json")));
    CHECK(fs::exists(dir / "stream_secrets.json"));
    nvj::Settings migrated;
    CHECK(nvj::loadSettings(migrated));
    CHECK(migrated.streamInputs[0] == original.streamInputs[0]);
    CHECK(migrated.streamInputs[3] == original.streamInputs[3]);
    CHECK(migrated.streamOut.firstUrl() == original.streamOut.firstUrl());

    std::filesystem::remove_all(dir, ec);
}

void testSecretsMissingAndDamaged() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_stream_secrets_lost";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);

    const nvj::Settings original = secretSettings();
    CHECK(nvj::saveSettings(original));
    const fs::path secretFile = dir / "stream_secrets.json";
    const std::string kept = readText(secretFile);

    fs::remove(secretFile, ec);
    nvj::Settings missing;
    CHECK(nvj::loadSettings(missing));
    CHECK(missing.streamInputs[0] == "srt://host:9000?mode=caller");
    CHECK(missing.streamInputs[1] == original.streamInputs[1]);
    CHECK(missing.streamInputs[3] == "rtsp://user@192.168.1.20/live");
    CHECK(missing.streamOut.firstUrl() == "srt://192.168.1.9:9000?mode=caller");
    CHECK(accepted(missing.streamInputs[0]) && accepted(missing.streamInputs[3]));
    CHECK(!missing.streamOut.firstUrl().empty());

    writeText(secretFile, "{ this is not json");
    nvj::Settings damaged;
    CHECK(nvj::loadSettings(damaged));
    CHECK(damaged.streamInputs[0] == "srt://host:9000?mode=caller");
    CHECK(damaged.streamOut.firstUrl() == "srt://192.168.1.9:9000?mode=caller");
    CHECK(!fs::exists(secretFile));
    CHECK(fs::exists(dir / "stream_secrets.json.bad"));
    CHECK(readText(dir / "stream_secrets.json.bad") == "{ this is not json");

    writeText(secretFile, kept);
    nvj::Settings restored;
    CHECK(nvj::loadSettings(restored));
    CHECK(restored.streamInputs[0] == original.streamInputs[0]);

    std::string newer = kept;
    const size_t at = newer.find("\"version\": 1");
    CHECK(at != std::string::npos);
    if (at != std::string::npos) {
        newer.replace(at, 12, "\"version\": 2");
    }
    writeText(secretFile, newer);
    nvj::Settings tooNew;
    CHECK(nvj::loadSettings(tooNew));
    CHECK(tooNew.streamInputs[0] == "srt://host:9000?mode=caller");
    CHECK(fs::exists(dir / "stream_secrets.json.bad"));

    writeText(secretFile, kept);
    nlohmann::json edited = nlohmann::json::parse(readText(dir / "settings.json"));
    std::string first = edited["streamInputs"][0].get<std::string>();
    first.replace(first.find("host"), 4, "other");
    edited["streamInputs"][0] = first;
    writeText(dir / "settings.json", edited.dump(2));
    nvj::Settings mismatch;
    CHECK(nvj::loadSettings(mismatch));
    CHECK(mismatch.streamInputs[0] == "srt://other:9000?mode=caller");
    CHECK(mismatch.streamInputs[3] == original.streamInputs[3]);

    std::filesystem::remove_all(dir, ec);
}

void testSecretsWriteFailure() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_stream_secrets_fail";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);
    fs::create_directories(dir / "stream_secrets.json.tmp");

    const nvj::Settings original = secretSettings();
    std::string problem;
    CHECK(!nvj::saveSettings(original, &problem));
    CHECK(!problem.empty());
    CHECK(problem.find("could not be saved") != std::string::npos);
    CHECK(fs::exists(dir / "settings.json"));
    CHECK(!leaksAny(readText(dir / "settings.json")));
    CHECK(!fs::exists(dir / "stream_secrets.json"));
    CHECK(!nvj::saveSettings(original));

    fs::remove_all(dir / "stream_secrets.json.tmp", ec);
    problem.clear();
    CHECK(nvj::saveSettings(original, &problem));
    CHECK(problem.empty());
    CHECK(fs::exists(dir / "stream_secrets.json"));

    std::filesystem::remove_all(dir, ec);
}

void testListenerScope() {
    const auto scope = [](const std::string& text) {
        const ParseResult parsed = parseUrl(text);
        CHECK(parsed.ok);
        return listenerScope(parsed.url);
    };
    CHECK(scope("udp://@:5000") == ListenScope::Wildcard);
    CHECK(scope("udp://:5000") == ListenScope::Wildcard);
    CHECK(scope("udp://0.0.0.0:5000") == ListenScope::Wildcard);
    CHECK(scope("udp://0:5000") == ListenScope::Wildcard);
    CHECK(scope("udp://[::]:5000") == ListenScope::Wildcard);
    CHECK(scope("srt://:9000?mode=listener") == ListenScope::Wildcard);
    CHECK(scope("srt://0.0.0.0:9000?mode=listener") == ListenScope::Wildcard);
    CHECK(scope("udp://@127.0.0.1:5000") == ListenScope::Loopback);
    CHECK(scope("udp://127.9.9.9:5000") == ListenScope::Loopback);
    CHECK(scope("udp://localhost:5000") == ListenScope::Loopback);
    CHECK(scope("udp://[::1]:5000") == ListenScope::Loopback);
    CHECK(scope("srt://127.0.0.1:9000?mode=listener") == ListenScope::Loopback);
    CHECK(scope("udp://@192.168.1.5:5000") == ListenScope::Address);
    CHECK(scope("udp://239.1.1.1:5000") == ListenScope::Address);
    CHECK(scope("udp://1.2.3:5000") == ListenScope::Address);
    CHECK(scope("srt://192.168.1.5:9000?mode=listener") == ListenScope::Address);
    CHECK(scope("srt://receiver.local:9000?mode=listener") == ListenScope::Address);
    CHECK(scope("udp://[fe80::1]:5000") == ListenScope::Address);
    CHECK(scope("srt://host:9000") == ListenScope::None);
    CHECK(scope("srt://host:9000?mode=caller") == ListenScope::None);
    CHECK(scope("rtsp://cam.local/live") == ListenScope::None);
    CHECK(std::string(listenScopeName(ListenScope::Wildcard)) == "wildcard");
    CHECK(std::string(listenScopeName(ListenScope::None)) == "none");
}

void testListenPolicy() {
    const ParseResult wildcard = parseUrl("udp://@:5000");
    const ParseResult named = parseUrl("udp://@192.168.1.5:5000");
    const ParseResult loopback = parseUrl("srt://127.0.0.1:9000?mode=listener");
    const ParseResult caller = parseUrl("srt://host:9000");
    const ParseResult camera = parseUrl("rtsp://cam/live");
    const std::string refusal = listenRefusal(wildcard.url, false);
    CHECK(!refusal.empty());
    CHECK(refusal.find("udp://@192.168.1.5:5000") != std::string::npos);
    CHECK(listenRefusal(wildcard.url, true).empty());
    for (const ParseResult* parsed : {&named, &loopback, &caller, &camera}) {
        CHECK(listenRefusal(parsed->url, false).empty());
        CHECK(listenRefusal(parsed->url, true).empty());
    }

    CHECK(withLoopbackHost("udp://@:5000") == "udp://@127.0.0.1:5000");
    CHECK(withLoopbackHost("udp://0.0.0.0:5000?fifo_size=7168") == "udp://@127.0.0.1:5000?fifo_size=7168");
    CHECK(withLoopbackHost("srt://:9000?mode=listener&passphrase=0123456789ab") == "srt://127.0.0.1:9000?mode=listener&passphrase=0123456789ab");
    CHECK(withLoopbackHost("  srt://:9000?mode=listener ") == "srt://127.0.0.1:9000?mode=listener");
    CHECK(withLoopbackHost("udp://@192.168.1.5:5000") == "udp://@192.168.1.5:5000");
    CHECK(withLoopbackHost("srt://host:9000") == "srt://host:9000");
    CHECK(withLoopbackHost("nonsense") == "nonsense");
    for (const char* text : {"udp://@:5000", "srt://:9000?mode=listener"}) {
        const ParseResult changed = parseUrl(withLoopbackHost(text));
        CHECK(changed.ok);
        CHECK(listenerScope(changed.url) == ListenScope::Loopback);
        CHECK(listenRefusal(changed.url, false).empty());
    }
}

void testSecretOptionsInPlan() {
    const ParseResult own = parseUrl("srt://host:9000?mode=caller&passphrase=0123456789ab&streamid=live%2Fmain&latency=300000");
    const OpenPlan plan = makeOpenPlan(own.url, Profile::Balanced);
    CHECK(plan.url.find("passphrase") == std::string::npos);
    CHECK(plan.url.find("streamid") == std::string::npos);
    CHECK(plan.url.find("0123456789ab") == std::string::npos);
    CHECK(plan.url.find("live") == std::string::npos);
    CHECK(plan.url.find("mode=caller") != std::string::npos);
    CHECK(plan.url.find("latency=300000") != std::string::npos);
    CHECK(secretOption(plan, "passphrase") == "0123456789ab");
    CHECK(secretOption(plan, "streamid") == "live/main");
    CHECK(plan.secretOptions.size() == 2);

    const ParseResult encoded = parseUrl("srt://host:9000?passphrase=Ab%43d+Ef%2Bghij%zz&streamid=a+b%20c");
    CHECK(encoded.ok);
    const OpenPlan encodedPlan = makeOpenPlan(encoded.url, Profile::Balanced);
    CHECK(secretOption(encodedPlan, "passphrase") == "AbCd Ef+ghij%zz");
    CHECK(secretOption(encodedPlan, "streamid") == "a b c");

    const ParseResult none = parseUrl("srt://host:9000?mode=caller");
    CHECK(makeOpenPlan(none.url, Profile::Balanced).secretOptions.empty());
    const ParseResult rtsp = parseUrl("rtsp://admin:s3cret@cam.local/live?token=abc");
    const OpenPlan rtspPlan = makeOpenPlan(rtsp.url, Profile::Balanced);
    CHECK(rtspPlan.secretOptions.empty());
    CHECK(rtspPlan.url == "rtsp://admin:s3cret@cam.local/live?token=abc");
    const ParseResult udp = parseUrl("udp://@:5000");
    CHECK(makeOpenPlan(udp.url, Profile::Balanced).secretOptions.empty());
}

void testListenAnySetting() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_stream_listen_any";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);

    nvj::Settings fresh;
    CHECK(!fresh.streamListenAnyAddress);
    CHECK(nvj::saveSettings(fresh));
    CHECK(!nlohmann::json::parse(readText(dir / "settings.json")).contains("streamListenAnyAddress"));
    nvj::Settings freshBack;
    CHECK(nvj::loadSettings(freshBack));
    CHECK(!freshBack.streamListenAnyAddress);

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamInputs":["udp://@:5000","","",""]})");
    nvj::Settings legacyWildcard;
    CHECK(nvj::loadSettings(legacyWildcard));
    CHECK(legacyWildcard.streamListenAnyAddress);

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamInputs":["srt://:9000?mode=listener","","",""]})");
    nvj::Settings legacySrt;
    CHECK(nvj::loadSettings(legacySrt));
    CHECK(legacySrt.streamListenAnyAddress);

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamInputs":["udp://@192.168.1.5:5000","srt://host:9000","rtsp://cam/live",""]})");
    nvj::Settings legacyNamed;
    CHECK(nvj::loadSettings(legacyNamed));
    CHECK(!legacyNamed.streamListenAnyAddress);

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamInputs":["udp://@:5000","","",""],"streamListenAnyAddress":false})");
    nvj::Settings explicitOff;
    CHECK(nvj::loadSettings(explicitOff));
    CHECK(!explicitOff.streamListenAnyAddress);

    writeText(dir / "settings.json", R"({"streamInputEnabled":true,"streamListenAnyAddress":"yes","streamInputs":["udp://@:5000","","",""]})");
    nvj::Settings wrongType;
    CHECK(nvj::loadSettings(wrongType));
    CHECK(wrongType.streamListenAnyAddress);

    CHECK(nvj::saveSettings(legacyWildcard));
    CHECK(nlohmann::json::parse(readText(dir / "settings.json"))["streamListenAnyAddress"] == true);
    legacyWildcard.streamListenAnyAddress = false;
    CHECK(nvj::saveSettings(legacyWildcard));
    CHECK(nlohmann::json::parse(readText(dir / "settings.json"))["streamListenAnyAddress"] == false);
    nvj::Settings turnedOff;
    CHECK(nvj::loadSettings(turnedOff));
    CHECK(!turnedOff.streamListenAnyAddress);
    CHECK(turnedOff.streamInputs[0] == "udp://@:5000");

    nvj::Settings noWildcard = turnedOff;
    noWildcard.streamInputs[0] = "udp://@192.168.1.5:5000";
    CHECK(nvj::saveSettings(noWildcard));
    CHECK(!nlohmann::json::parse(readText(dir / "settings.json")).contains("streamListenAnyAddress"));

    nvj::Settings enabled = noWildcard;
    enabled.streamListenAnyAddress = true;
    CHECK(nvj::saveSettings(enabled));
    nvj::Settings enabledBack;
    CHECK(nvj::loadSettings(enabledBack));
    CHECK(enabledBack.streamListenAnyAddress);

    std::filesystem::remove_all(dir, ec);
}

bool startsWith(const std::string& text, const std::string& head) {
    return text.compare(0, head.size(), head) == 0;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

OpenPlan planOf(const std::string& address) {
    const ParseResult parsed = parseUrl(address);
    CHECK(parsed.ok);
    return makeOpenPlan(parsed.url, Profile::Balanced);
}

void testSrtOpenFailureHint() {
    const std::string raw = "Input/output error";

    const OpenPlan secured = planOf("srt://203.0.113.5:9000?passphrase=GoodPassphrase-1");
    CHECK(secured.srt.caller);
    CHECK(secured.srt.encrypted);
    CHECK(!secured.srt.hostIsName);
    CHECK(secured.srt.connectTimeoutMillis == 4000);

    const OpenPlan plain = planOf("srt://203.0.113.5:9000");
    CHECK(plain.srt.caller);
    CHECK(!plain.srt.encrypted);
    CHECK(plain.srt.connectTimeoutMillis == 4000);

    const OpenPlan named = planOf("srt://stage.example.org:9000?passphrase=GoodPassphrase-1&connect_timeout=2000");
    CHECK(named.srt.hostIsName);
    CHECK(named.srt.connectTimeoutMillis == 2000);

    const OpenPlan listening = planOf("srt://127.0.0.1:9000?mode=listener&passphrase=GoodPassphrase-1");
    CHECK(!listening.srt.caller);
    CHECK(listening.srt.encrypted);

    const OpenPlan bracketed = planOf("srt://[2001:db8::5]:9000");
    CHECK(!bracketed.srt.hostIsName);

    const OpenPlan udp = planOf("udp://@127.0.0.1:5000");
    CHECK(!udp.srt.caller);
    CHECK(udp.srt.connectTimeoutMillis == 0);

    const std::string refusedSecured = explainSrtOpenFailure(secured.srt, raw, true, 0.04);
    CHECK(startsWith(refusedSecured, "Input/output error. "));
    CHECK(contains(refusedSecured, "refused at once"));
    CHECK(contains(refusedSecured, "passphrase is probably not the same"));

    const std::string refusedPlain = explainSrtOpenFailure(plain.srt, raw, true, 0.04);
    CHECK(contains(refusedPlain, "refused at once"));
    CHECK(contains(refusedPlain, "may require a passphrase"));
    CHECK(!contains(refusedPlain, "not the same"));

    const std::string refusedNamed = explainSrtOpenFailure(named.srt, raw, true, 0.04);
    CHECK(contains(refusedNamed, "failed at once"));
    CHECK(contains(refusedNamed, "name of the computer"));

    const std::string silent = explainSrtOpenFailure(secured.srt, raw, true, 4.0);
    CHECK(contains(silent, "No SRT sender answered in time"));
    CHECK(!contains(silent, "passphrase"));
    CHECK(explainSrtOpenFailure(plain.srt, raw, true, 4.0) == silent);
    CHECK(explainSrtOpenFailure(named.srt, raw, true, 2.0) == silent);

    CHECK(contains(explainSrtOpenFailure(secured.srt, raw, true, 1.99), "refused at once"));
    CHECK(contains(explainSrtOpenFailure(secured.srt, raw, true, 2.01), "No SRT sender answered"));
    CHECK(contains(explainSrtOpenFailure(named.srt, raw, true, 0.99), "failed at once"));
    CHECK(contains(explainSrtOpenFailure(named.srt, raw, true, 1.01), "No SRT sender answered"));

    CHECK(explainSrtOpenFailure(secured.srt, "Connection refused", false, 0.04) == "Connection refused");
    CHECK(explainSrtOpenFailure(secured.srt, "Server returned 401 Unauthorized", false, 4.0) == "Server returned 401 Unauthorized");
    CHECK(explainSrtOpenFailure(listening.srt, raw, true, 0.04) == raw);
    CHECK(explainSrtOpenFailure(udp.srt, raw, true, 0.04) == raw);
    CHECK(explainSrtOpenFailure(SrtFacts{}, raw, true, 0.04) == raw);

    SrtFacts noTimeout = secured.srt;
    noTimeout.connectTimeoutMillis = 0;
    CHECK(explainSrtOpenFailure(noTimeout, raw, true, 0.04) == raw);

    const std::string passphrase = "GoodPassphrase-1";
    for (const OpenPlan* plan : {&secured, &plain, &named, &listening}) {
        for (const double seconds : {0.0, 0.5, 3.0, 9.0}) {
            const std::string text = explainSrtOpenFailure(plan->srt, raw, true, seconds);
            CHECK(!contains(text, passphrase));
            CHECK(text.size() < 300);
        }
    }
}

void testSrtHintsAreTranslated() {
    const std::string raw = "Input/output error";
    const OpenPlan secured = planOf("srt://203.0.113.5:9000?passphrase=GoodPassphrase-1");
    const OpenPlan plain = planOf("srt://203.0.113.5:9000");
    const OpenPlan named = planOf("srt://stage.example.org:9000");
    const std::string texts[] = {
        explainSrtOpenFailure(secured.srt, raw, true, 0.04),
        explainSrtOpenFailure(plain.srt, raw, true, 0.04),
        explainSrtOpenFailure(named.srt, raw, true, 0.04),
        explainSrtOpenFailure(secured.srt, raw, true, 4.0),
        parseUrl("srt://host:9000?mode=rendezvous").error,
    };
    for (const nvj::Language language : {nvj::Language::German, nvj::Language::Spanish, nvj::Language::French, nvj::Language::Italian, nvj::Language::Portuguese, nvj::Language::Dutch, nvj::Language::Japanese, nvj::Language::Polish, nvj::Language::Russian, nvj::Language::Turkish, nvj::Language::Swedish, nvj::Language::Czech, nvj::Language::Danish, nvj::Language::Korean, nvj::Language::Chinese}) {
        nvj::setLanguage(language);
        std::string seen[5];
        for (int i = 0; i < 5; ++i) {
            seen[i] = nvj::trMessage(texts[i]);
            CHECK(seen[i] != texts[i]);
            CHECK(!contains(seen[i], "Input/output error"));
            CHECK(!contains(seen[i], "SRT sender"));
            CHECK(!contains(seen[i], "was refused at once"));
            for (int j = 0; j < i; ++j) {
                CHECK(seen[i] != seen[j]);
            }
        }
    }
    nvj::setLanguage(nvj::Language::English);
    CHECK(nvj::trMessage(texts[0]) == texts[0]);
}

void testPlayoutClock() {
    PlayoutClock clock;
    CHECK(clock.waitSeconds(100.0, 7.0) == 0.0);
    double wall = 100.0;
    double stream = 7.0;
    double longest = 0.0;
    for (int i = 0; i < 180; ++i) {
        stream += 1.0 / 30.0;
        const double wait = clock.waitSeconds(wall, stream);
        longest = std::max(longest, wait);
        wall += wait;
    }
    CHECK(std::fabs((wall - 100.0) - 6.0) < 0.001);
    CHECK(longest < 0.05);
    wall += 0.1;
    stream += 1.0 / 30.0;
    CHECK(clock.waitSeconds(wall, stream) == 0.0);
    CHECK(clock.restarts() == 0);
    wall += 3.0;
    stream += 1.0 / 30.0;
    CHECK(clock.waitSeconds(wall, stream) == 0.0);
    CHECK(clock.restarts() == 1);
    stream += 1.0 / 30.0;
    CHECK(std::fabs(clock.waitSeconds(wall, stream) - 1.0 / 30.0) < 0.001);
    CHECK(clock.waitSeconds(wall, stream + 90000.0) == 0.0);
    CHECK(clock.waitSeconds(wall, 1.0) == 0.0);
    CHECK(clock.restarts() == 3);
}

int main() {
    testPlayoutClock();
    testAllowedAddresses();
    testRefusedAddresses();
    testFields();
    testMasking();
    testPlans();
    testProfiles();
    testLimits();
    testLagSteady();
    testLagBurstRecovers();
    testLagSlowDecoderResyncs();
    testLagDriftTolerated();
    testLagJumpResets();
    testLagLimitScales();
    testJitter();
    testSettings();
    testStoredAddressIsChecked();
    testSecretKeys();
    testSecretSplit();
    testSecretText();
    testSecretsFile();
    testSecretsLegacyFile();
    testSecretsMissingAndDamaged();
    testSecretsWriteFailure();
    testListenerScope();
    testListenPolicy();
    testSecretOptionsInPlan();
    testListenAnySetting();
    testSrtOpenFailureHint();
    testSrtHintsAreTranslated();
    testStoppableThread();
    return testing::finish();
}
