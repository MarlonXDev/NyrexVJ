#include "check.hpp"

#include "core/i18n.hpp"
#include "core/output_map.hpp"
#include "core/stream_output.hpp"
#include "core/stream_output_json.hpp"
#include "core/stream_retry.hpp"
#include "media/ffmpeg_log.hpp"
#include "media/stream_sound.hpp"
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
#include <algorithm>
#include <map>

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

bool hasIoOption(const Target& target, const std::string& key, const std::string& value) {
    for (const auto& option : target.ioOptions) {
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
    CHECK(udp.error == "The address of a network output must start with rtmp://, rtmps://, srt:// or rtsp://");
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
    CHECK(rtsp.target.login);
    CHECK(caller.target.login);
    CHECK(!plain.target.login);
}

void testRtmp() {
    const Check twitch = checkTarget("rtmps://live.example.tv/app", stream::Profile::Balanced, "live_123_abc?bandwidthtest=true");
    CHECK(twitch.ok);
    CHECK(twitch.target.role == Role::RtmpPublisher);
    CHECK(std::string(roleName(twitch.target.role)) == "rtmp-publisher");
    CHECK(twitch.target.muxer == "flv");
    CHECK(twitch.target.tls);
    CHECK(twitch.target.login);
    CHECK(!twitch.target.opensPort);
    CHECK(twitch.target.url == "rtmps://live.example.tv/app");
    CHECK(hasIoOption(twitch.target, "rtmp_app", "app"));
    CHECK(hasIoOption(twitch.target, "tls_verify", "1"));
    CHECK(hasSecretOption(twitch.target, "rtmp_playpath", "live_123_abc?bandwidthtest=true"));
    CHECK(twitch.target.display.find("live_123") == std::string::npos);
    CHECK(twitch.target.protocolWhitelist.find("file") == std::string::npos);

    const Check pasted = checkTarget("rtmp://topaz.example:1935/live/mykey", stream::Profile::Balanced);
    CHECK(pasted.ok);
    CHECK(pasted.target.url == "rtmp://topaz.example:1935/live");
    CHECK(!pasted.target.tls);
    CHECK(!hasIoOption(pasted.target, "tls_verify", "1"));
    CHECK(hasSecretOption(pasted.target, "rtmp_playpath", "mykey"));
    CHECK(pasted.target.display.find("mykey") == std::string::npos);

    const Check nested = checkTarget("rtmp://host/app/room", stream::Profile::Balanced, "key");
    CHECK(nested.ok);
    CHECK(hasIoOption(nested.target, "rtmp_app", "app/room"));
    CHECK(hasSecretOption(nested.target, "rtmp_playpath", "key"));

    const Check backup = checkTarget("rtmp://b.example.com/live2?backup=1", stream::Profile::Balanced, "abcd-efgh");
    CHECK(backup.ok);
    CHECK(hasIoOption(backup.target, "rtmp_app", "live2?backup=1"));

    CHECK(checkTarget("rtmp://host/live", stream::Profile::Balanced).error == "Enter the stream key of the server");
    CHECK(!checkTarget("rtmp://host", stream::Profile::Balanced, "key").ok);
    CHECK(!checkTarget("rtmp://host/", stream::Profile::Balanced, "key").ok);
    CHECK(!checkTarget("rtmp:///live", stream::Profile::Balanced, "key").ok);
    CHECK(!checkTarget("rtmp://user:pw@host/live", stream::Profile::Balanced, "key").ok);
    CHECK(!checkTarget("rtmp://host/live", stream::Profile::Balanced, "a key").ok);
    CHECK(!checkTarget("rtmp://host/live", stream::Profile::Balanced, std::string(600, 'a')).ok);
    CHECK(!checkTarget("rtmpt://host/live", stream::Profile::Balanced, "key").ok);

    std::string url = "rtmp://host/live/secretkey?x=a/b";
    std::string key;
    CHECK(splitRtmpKey(url, key));
    CHECK(url == "rtmp://host/live" && key == "secretkey?x=a/b");
    url = "rtmp://host/live2?backup=1";
    key.clear();
    CHECK(!splitRtmpKey(url, key) && key.empty());
    url = "srt://host:9000";
    CHECK(!splitRtmpKey(url, key));
    CHECK(stream::maskUrl("rtmp://host/live/secretkey?x=1").find("secretkey") == std::string::npos);
    CHECK(stream::maskUrl("rtmp://host/live") == "rtmp://host/live");
}

void testEnterAddress() {
    TargetEntry entry{"Main", "rtmp://old.example/live", "oldkey-1234", false};
    enterAddress(entry, " rtmp://new.example/live/newkey-5678 ", "oldkey-1234");
    CHECK(entry.url == "rtmp://new.example/live" && entry.key == "newkey-5678");
    CHECK(entry.name == "Main" && !entry.on);
    enterAddress(entry, "rtmp://new.example/live/nextkey?x=1", entry.key);
    CHECK(entry.url == "rtmp://new.example/live" && entry.key == "nextkey?x=1");
    Settings settings;
    settings.targets.push_back(entry);
    std::map<std::string, std::string> addresses;
    std::map<int, std::string> keys;
    collectSecrets(normalize(settings), addresses, keys);
    CHECK(settingsToJson(normalize(settings), addresses).dump().find("nextkey") == std::string::npos);
    CHECK(keys.at(0) == "nextkey?x=1");
    enterAddress(entry, "rtmp://other.example/live", entry.key);
    CHECK(entry.url == "rtmp://other.example/live" && entry.key == "nextkey?x=1");
    enterAddress(entry, entry.url, " typed ");
    CHECK(entry.url == "rtmp://other.example/live" && entry.key == "typed");
    enterAddress(entry, "rtmp://other.example/live/room/", "typed");
    CHECK(entry.url == "rtmp://other.example/live/room/" && entry.key == "typed");
    enterAddress(entry, "srt://host:9000", "typed");
    CHECK(entry.url == "srt://host:9000" && entry.key == "typed");
}

void testRtspt() {
    const Check check = checkTarget("rtspt://media.example:8554/live", stream::Profile::Balanced);
    CHECK(check.ok);
    CHECK(check.target.url == "rtsp://media.example:8554/live");
    CHECK(hasOption(check.target, "rtsp_transport", "tcp"));
}

void testPlan() {
    Settings settings;
    CHECK(!planTargets(settings).ok());
    CHECK(planTargets(settings).error == "No address is entered");
    CHECK(!settings.anyAddress());
    settings.targets.push_back({"Main", "srt://host:9000", "", true});
    settings.targets.push_back({"", "rtmp://live.example.tv/app", "abc", true});
    settings.targets.push_back({"", "rtsp://server/live", "", false});
    settings.targets.push_back({"", "", "", true});
    CHECK(settings.anyAddress());
    Plan plan = planTargets(settings);
    CHECK(plan.ok());
    CHECK(plan.targets.size() == 2);
    CHECK(plan.targets[0].slot == 0 && plan.targets[0].name == "Main");
    CHECK(plan.targets[1].slot == 1 && plan.targets[1].name == "live.example.tv");
    settings.codec = "hevc-gpu";
    CHECK(planTargets(settings).error == "An RTMP server takes H.264 only. Choose another codec");
    settings.targets[1].on = false;
    CHECK(planTargets(settings).ok());
    settings.targets[0].url = "srt://host";
    CHECK(!planTargets(settings).ok());
}

void testServices() {
    for (const Service& service : services()) {
        Settings settings;
        applyService(settings, service.id);
        CHECK(settings.service == service.id);
        CHECK(settings.rateMode == static_cast<int>(RateMode::Constant));
        CHECK(service.maxBitrate == 0 || settings.bitrate <= service.maxBitrate);
        CHECK(settings.fps == 30);
        CHECK(!settings.fullRange && !settings.mainProfile);
        CHECK(normalize(settings) == settings);
        const RecordSettings record = toRecordSettings(settings);
        CHECK(record.constantBitrate == settings.bitrate);
        CHECK(record.live == LiveTuning::Quality);
        CHECK(record.keyframeInterval == settings.fps * settings.keyframeMillis / 1000);
        CHECK(settings.firstUrl() == service.server);
    }
    const Service* topaz = findService("topazchat");
    CHECK(topaz != nullptr && topaz->maxBitrate == 2000);
    CHECK(findService("vrchat")->keyframeMillis == 1000);
    CHECK(findService("twitch")->keyframeMillis == 2000);
    Settings filled;
    filled.setFirstUrl("srt://host:9000");
    filled.codec = "hevc-gpu";
    applyService(filled, "twitch");
    CHECK(filled.firstUrl() == "srt://host:9000");
    CHECK(filled.codec == "h264-gpu");
    const int before = filled.bitrate;
    applyService(filled, "");
    CHECK(filled.service.empty() && filled.bitrate == before);
}

struct Refusals {
    int attempts = 0;
    double seconds = 0.0;
    double longestPause = 0.0;
    bool gaveUp = false;
};

Refusals refuseFor(RetryPlan& plan, double seconds) {
    Refusals run;
    const double begin = 1000.0;
    double now = begin;
    while (!run.gaveUp && now - begin <= seconds) {
        const RetryPlan::Step step = plan.failed(now, true);
        CHECK(step.refused);
        ++run.attempts;
        run.seconds = now - begin;
        run.longestPause = std::max(run.longestPause, step.delay);
        run.gaveUp = step.giveUp;
        now += std::max(step.delay, 0.01);
    }
    return run;
}

void testRefusedKey() {
    RetryPlan wrongKey(RetryRules(), true);
    const Refusals wrong = refuseFor(wrongKey, 3600.0);
    CHECK(wrong.gaveUp);
    CHECK(wrong.seconds >= 90.0 && wrong.seconds < 90.1);
    CHECK(wrong.attempts == 14);
    CHECK(wrong.longestPause >= 9.9 && wrong.longestPause <= 10.0);

    RetryPlan powerCut(RetryRules(), true);
    CHECK(!refuseFor(powerCut, 89.0).gaveUp);
    CHECK(!powerCut.live());

    RetryPlan restarted(RetryRules(), true);
    CHECK(!restarted.failed(100.0, true).giveUp);
    CHECK(!restarted.failed(180.0, true).giveUp);
    const RetryPlan::Step away = restarted.failed(185.0, false);
    CHECK(!away.refused && !away.giveUp);
    CHECK(!restarted.failed(200.0, true).giveUp);
    CHECK(!restarted.failed(289.0, true).giveUp);
    CHECK(restarted.failed(290.5, true).giveUp);

    RetryPlan offline(RetryRules(), true);
    double longest = 0.0;
    for (int i = 0; i < 200; ++i) {
        const RetryPlan::Step step = offline.failed(10.0 * i, false);
        CHECK(!step.giveUp && !step.refused);
        longest = std::max(longest, step.delay);
    }
    CHECK(longest >= 9.9 && longest <= 10.0);
}

void testRefusedAfterLive() {
    RetryPlan live(RetryRules(), true);
    live.connected(100.0);
    CHECK(!live.sent(100.1) && !live.sent(105.9) && !live.live());
    CHECK(live.sent(106.1));
    CHECK(live.live() && !live.sent(107.0));
    CHECK(!live.lost(108.0, Loss::Closed).refused);
    const Refusals hour = refuseFor(live, 3600.0);
    CHECK(!hour.gaveUp && hour.attempts > 300);
    CHECK(hour.longestPause >= 9.9 && hour.longestPause <= 10.0);

    RetryPlan known(RetryRules(), true, true);
    CHECK(!refuseFor(known, 3600.0).gaveUp);

    RetryPlan shortly(RetryRules(), true);
    shortly.connected(100.0);
    CHECK(!shortly.sent(103.0));
    CHECK(!shortly.lost(103.0, Loss::Closed).refused);
    CHECK(refuseFor(shortly, 3600.0).gaveUp);
}

void testClosedAgainAndAgain() {
    RetryPlan closing(RetryRules(), true);
    double now = 100.0;
    double firstLoss = -1.0;
    int losses = 0;
    RetryPlan::Step step;
    while (!step.giveUp && losses < 100) {
        closing.connected(now);
        now += 0.5;
        CHECK(!closing.sent(now));
        firstLoss = firstLoss < 0.0 ? now : firstLoss;
        const double lastDelay = step.delay;
        step = closing.lost(now, Loss::Closed);
        ++losses;
        CHECK(step.giveUp || step.delay > lastDelay || step.delay >= 9.9 || now + step.delay - firstLoss >= 89.9);
        CHECK(step.refused == (losses >= RetryRules().quickLosses));
        now += step.giveUp ? 0.0 : step.delay;
    }
    CHECK(step.giveUp);
    CHECK(now - firstLoss >= 90.0 && now - firstLoss < 91.0);

    RetryPlan slow(RetryRules(), true);
    for (int i = 0; i < 50; ++i) {
        slow.connected(now);
        now += 3.0;
        step = slow.lost(now, Loss::Stalled);
        CHECK(!step.refused && !step.giveUp);
        now += step.delay;
    }

    RetryPlan plain(RetryRules(), false);
    for (int i = 0; i < 50; ++i) {
        plain.connected(now);
        now += 0.5;
        CHECK(!plain.lost(now, Loss::Closed).giveUp);
    }
    CHECK(plain.attempt() == 50);
    plain.connected(now);
    now += RetryRules().stableSeconds + 1.0;
    const RetryPlan::Step afterStable = plain.lost(now, Loss::Closed);
    CHECK(plain.attempt() == 1);
    CHECK(afterStable.delay < 0.6);
}

void testRateMeter() {
    RateMeter meter;
    CHECK(meter.kilobitsPerSecond(5.0) == 0.0);
    double now = 10.0;
    for (int i = 0; i < 300; ++i) {
        meter.add(now, 12500);
        now += 1.0 / 30.0;
    }
    const double measured = meter.kilobitsPerSecond(now);
    CHECK(measured > 2700.0 && measured < 3300.0);
    CHECK(meter.kilobitsPerSecond(now + 10.0) == 0.0);
    meter.reset();
    CHECK(meter.kilobitsPerSecond(now) == 0.0);
}

void testPictureSource() {
    CHECK(pictureSourceValid(""));
    CHECK(pictureSourceValid("bus:a") && pictureSourceValid("bus:b") && !pictureSourceValid("bus:c"));
    CHECK(pictureSourceOutput("output:1") == 0);
    CHECK(pictureSourceOutput("output:4") == kMaxOutputs - 1);
    CHECK(pictureSourceOutput("output:0") == -1 && pictureSourceOutput("output:9") == -1);
    CHECK(pictureSourceOutput("output:11") == -1 && pictureSourceOutput("output:") == -1);
    CHECK(!pictureSourceValid("layer:1"));
}

void testFit() {
    const FitRect same = fitPicture(1920, 1080, 1280, 720);
    CHECK(same.x == 0 && same.y == 0 && same.width == 1280 && same.height == 720);
    const FitRect wide = fitPicture(3840, 1080, 1920, 1080);
    CHECK(wide.x == 0 && wide.width == 1920 && wide.height == 540 && wide.y == 270);
    const FitRect tall = fitPicture(1080, 1920, 1920, 1080);
    CHECK(tall.height == 1080 && tall.y == 0 && tall.width == 608 && tall.x == 656);
    const FitRect nearly = fitPicture(1366, 768, 1280, 720);
    CHECK(nearly.width == 1280 && nearly.height == 720);
    const FitRect odd = fitPicture(0, 0, 640, 360);
    CHECK(odd.width == 640 && odd.height == 360);
    const FitRect strip = fitPicture(8000, 16, 64, 64);
    CHECK(strip.height >= 2 && strip.y + strip.height <= 64);
}

void testStreamJson() {
    Settings settings;
    applyService(settings, "topazchat");
    settings.targets[0].key = "roomkey";
    settings.targets.push_back({"Backup", "srt://host:9000?passphrase=0123456789ab", "", false});
    settings.from = "output:2";
    settings.fullRange = true;
    settings.mainProfile = true;
    settings.sound = "tone";
    settings.soundOffsetMs = -120;
    settings.fps = 60;
    settings = normalize(settings);
    std::map<std::string, std::string> addresses;
    std::map<int, std::string> keys;
    collectSecrets(settings, addresses, keys);
    CHECK(addresses.size() == 2 && keys.at(0) == "roomkey" && keys.at(1).empty());
    streamsecrets::Store store;
    for (auto& item : addresses) {
        const streamsecrets::Split parts = streamsecrets::split(item.second);
        item.second = parts.clean;
        store.entries[item.first] = {parts.clean, parts.values};
    }
    store.entries[streamsecrets::keySlot(0)] = {addresses[streamsecrets::outputSlot(0)], {"roomkey"}};
    const nlohmann::json doc = settingsToJson(settings, addresses);
    const std::string text = doc.dump();
    CHECK(text.find("roomkey") == std::string::npos);
    CHECK(text.find("0123456789ab") == std::string::npos);
    CHECK(settingsFromJson(doc, store) == settings);

    streamsecrets::Store moved = store;
    moved.entries[streamsecrets::keySlot(0)].address = "rtmp://other.example/live";
    CHECK(settingsFromJson(doc, moved).targets[0].key.empty());

    const nlohmann::json older = {{"url", "srt://host:9000"}, {"profile", 2}, {"codec", "h264-gpu"}, {"width", 1920}, {"height", 1080}, {"fps", 60}, {"quality", 80}};
    const Settings fromOlder = settingsFromJson(older, streamsecrets::Store());
    CHECK(fromOlder.targets.size() == 1 && fromOlder.targets[0].on && fromOlder.firstUrl() == "srt://host:9000");
    CHECK(fromOlder.rateMode == 0 && fromOlder.keyframeMillis == 0 && fromOlder.sound.empty() && !fromOlder.fullRange);
    CHECK(keyframeSeconds(fromOlder) == 2.0);
    CHECK(toRecordSettings(fromOlder).constantBitrate == 0);

    const nlohmann::json hostile = {{"url", 5}, {"targets", nlohmann::json::array({1, "x", {{"url", "file:///etc/passwd"}}, {{"url", "rtsp://a/b"}}, {{"url", "rtsp://a/b"}}, {{"url", "rtsp://a/b"}}, {{"url", "rtsp://a/b"}}, {{"url", "rtsp://a/b"}}})}, {"bitrate", 1e300}, {"fps", "x"}, {"from", "layer:1"}};
    const Settings safe = settingsFromJson(hostile, streamsecrets::Store());
    CHECK(safe.targets.size() == static_cast<size_t>(kMaxTargets));
    CHECK(safe.targets[0].url.empty());
    CHECK(safe.from.empty());
    CHECK(settingsFromJson(nlohmann::json(3), streamsecrets::Store()) == Settings());
}

void testSoundPump() {
    SoundPump pump;
    ToneSource tone(440.0, 660.0, 0.5f);
    CHECK(pump.pull(&tone, 5.0, 48000).empty());
    size_t frames = 0;
    for (int i = 1; i <= 100; ++i) {
        frames += pump.pull(&tone, 5.0 + static_cast<double>(i) / 30.0, 48000).size() / 2u;
    }
    CHECK(frames == 160000);
    const StereoPeaks peaks = pump.takePeaks();
    CHECK(peaks.left > 0.45f && peaks.left <= 0.5f && peaks.right > 0.45f && peaks.right <= 0.5f);
    CHECK(pump.takePeaks().left == 0.0f);
    CHECK(pump.silentFrames() == 0);
    const std::vector<float>& quiet = pump.pull(nullptr, 8.5, 48000);
    CHECK(!quiet.empty());
    CHECK(pump.silentFrames() == quiet.size() / 2u);
    CHECK(pump.pull(&tone, 30.0, 48000).empty());
    CHECK(pump.pull(&tone, 30.1, 48000).size() == 9600);
    CHECK(pump.pull(&tone, 30.1, 48000).empty());
}

void testFfmpegLines() {
    const std::string key = "live_9f8e7d6c5b4a";
    CHECK(cleanFfmpegLine("[rtmp @ 0x1] Server error: wrong stream key " + key + "\n", {key}) == "[rtmp @ 0x1] Server error: wrong stream key [hidden]\n");
    CHECK(cleanFfmpegLine("wrong stream key abc abc", {"abc", ""}) == "wrong stream key [hidden] [hidden]");
    CHECK(cleanFfmpegLine("Failed to open rtmp://server:1935/live/" + key + ": refused", {}) == "Failed to open rtmp://server:1935/... refused");
    CHECK(cleanFfmpegLine("'https://ada:secret@host/path/token/index.m3u8?token=1' failed", {}) == "'https://host/...' failed");
    CHECK(cleanFfmpegLine("tcp://127.0.0.1:1935?tcp_nodelay=0 and srt://host:9000", {}) == "tcp://127.0.0.1:1935/... and srt://host:9000");
    CHECK(cleanFfmpegLine("Connection to rtsp://[::1]:8554/live lost\n", {}) == "Connection to rtsp://[::1]:8554/... lost\n");
    CHECK(cleanFfmpegLine("bad \x1b[31mred\x07 text\n", {}) == "bad ?[31mred? text\n");
    CHECK(cleanFfmpegLine("moov atom not found\n", {}) == "moov atom not found\n");
    CHECK(cleanFfmpegLine("", {key}).empty());
    CHECK(FfmpegLogSecrets::current().empty());
    {
        const FfmpegLogSecrets outer({"short", "much longer"});
        CHECK(FfmpegLogSecrets::current().size() == 2 && FfmpegLogSecrets::current().front() == "much longer");
        {
            const FfmpegLogSecrets inner({"other"});
            CHECK(FfmpegLogSecrets::current().front() == "other");
        }
        CHECK(FfmpegLogSecrets::current().front() == "much longer");
        std::thread([] { CHECK(FfmpegLogSecrets::current().empty()); }).join();
    }
    CHECK(FfmpegLogSecrets::current().empty());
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
    broken.setFirstUrl("  srt://host:9000  ");
    broken.bitrate = 5;
    broken.keyframeMillis = 20;
    broken.soundBitrate = 5000;
    broken.soundOffsetMs = -99999;
    broken.service = "unknown";
    broken.from = "output:9";
    broken.profile = 9;
    broken.codec = "prores";
    broken.width = 99999;
    broken.height = -4;
    broken.fps = 33;
    broken.quality = 500;
    const Settings clean = normalize(broken);
    CHECK(clean.firstUrl() == "srt://host:9000");
    CHECK(clean.bitrate == kMinBitrate && clean.keyframeMillis == kMinKeyframeMillis);
    CHECK(clean.soundBitrate == kMaxSoundBitrate && clean.soundOffsetMs == -kMaxSoundOffsetMs);
    CHECK(clean.service.empty() && clean.from.empty());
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
    longText.setFirstUrl(std::string(5000, 'x'));
    CHECK(normalize(longText).firstUrl().empty());
    Settings pasted;
    pasted.setFirstUrl("rtmp://host/live/pastedkey");
    CHECK(normalize(pasted).firstUrl() == "rtmp://host/live" && normalize(pasted).targets[0].key == "pastedkey");
    Settings many;
    many.targets.resize(9);
    CHECK(normalize(many).targets.size() == static_cast<size_t>(kMaxTargets));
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
    settings.profile = 0;
    const RecordSettings record = toRecordSettings(settings);
    CHECK(record.profile == RecordProfile::H264Hardware);
    CHECK(!record.audio);
    CHECK(!record.alpha);
    CHECK(!record.crashSafe);
    CHECK(record.fps == 60);
    CHECK(record.keyframeInterval == 30);
    CHECK(record.live == LiveTuning::Latency);
    CHECK(record.constantBitrate == 0);
    settings.profile = 2;
    CHECK(toRecordSettings(settings).keyframeInterval == 120);
    CHECK(toRecordSettings(settings).live == LiveTuning::Quality);
    settings.keyframeMillis = 1000;
    settings.rateMode = 1;
    settings.bitrate = 4200;
    settings.sound = "tone";
    settings.soundBitrate = 320;
    const RecordSettings constant = toRecordSettings(settings);
    CHECK(constant.keyframeInterval == 60 && constant.constantBitrate == 4200);
    CHECK(constant.audio && constant.audioChannels == 2 && constant.audioBitrate == 320);
    CHECK(estimatedBitrate(settings) == 4200000);
    Settings slow;
    slow.fps = 24;
    slow.profile = 0;
    CHECK(toRecordSettings(slow).keyframeInterval == 12);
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
    CHECK(defaults.targets.empty() && defaults.firstUrl().empty());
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
    testFfmpegLines();
    testRtsp();
    testRtmp();
    testEnterAddress();
    testRtspt();
    testPlan();
    testServices();
    testRefusedKey();
    testRefusedAfterLive();
    testClosedAgainAndAgain();
    testRateMeter();
    testPictureSource();
    testFit();
    testStreamJson();
    testSoundPump();
    testProfiles();
    testNormalize();
    testCodecs();
    testRecordSettings();
    testBitrate();
    testRecordTargetBitrate();
    testSettingsKeys();
    return testing::finish();
}
