#include "app/offline_show_selftest.hpp"

#include "app/app.hpp"
#include "audio/audio_peaks.hpp"
#include "core/preset.hpp"
#include "core/record_plan.hpp"
#include "media/video_recorder.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr int kFps = 24;
constexpr double kFrame = 1.0 / kFps;
constexpr double kShowSeconds = 8.0;
constexpr int kEvery = 4;
constexpr double kVideoSeconds = 6.0;
constexpr const char* kClockName = "nvj_show_clock";
constexpr const char* kVideoName = "nvj_show_video";
constexpr const char* kToneName = "nvj_show_tone";
constexpr const char* kPauseName = "nvj_show_pause";
constexpr const char* kMissingName = "Not in the library";
constexpr const char* kClockShader = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; float t = max(iTime, 0.0) + 0.001; c = uv.x < 0.5 ? vec4(floor(t) / 64.0, fract(t), 0.25, 1.0) : vec4(fract(t), 0.0, 1.0 - fract(t), 1.0); }\n";

struct Area {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 1.0f;
    float y1 = 1.0f;
};

constexpr Area kClipArea{0.04f, 0.02f, 0.30f, 0.98f};
constexpr Area kVideoArea{0.37f, 0.02f, 0.63f, 0.98f};
constexpr Area kColumnArea{0.70f, 0.55f, 0.96f, 0.98f};
constexpr Area kCueArea{0.70f, 0.02f, 0.96f, 0.45f};

struct Shot {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;

    const uint8_t* at(float x, float y) const {
        const int px = std::clamp(static_cast<int>(x * static_cast<float>(width)), 0, width - 1);
        const int py = std::clamp(static_cast<int>(y * static_cast<float>(height)), 0, height - 1);
        return pixels.data() + (static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px)) * 4u;
    }
};

Shot shrink(const uint8_t* rgba, int width, int height, bool topFirst) {
    Shot shot;
    shot.width = (width + kEvery - 1) / kEvery;
    shot.height = (height + kEvery - 1) / kEvery;
    shot.pixels.resize(static_cast<size_t>(shot.width) * static_cast<size_t>(shot.height) * 4u);
    for (int y = 0; y < shot.height; ++y) {
        const int line = topFirst ? height - 1 - y * kEvery : y * kEvery;
        const uint8_t* row = rgba + static_cast<size_t>(line) * static_cast<size_t>(width) * 4u;
        uint8_t* to = shot.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(shot.width) * 4u;
        for (int x = 0; x < shot.width; ++x) {
            std::copy_n(row + static_cast<size_t>(x * kEvery) * 4u, 4, to + static_cast<size_t>(x) * 4u);
        }
    }
    return shot;
}

struct Difference {
    double mean = 255.0;
    int largest = 255;
};

Difference differ(const Shot& a, const Shot& b, const Area& area) {
    Difference result;
    if (a.width != b.width || a.height != b.height || a.pixels.empty()) {
        return result;
    }
    double total = 0.0;
    size_t count = 0;
    int largest = 0;
    for (int y = static_cast<int>(area.y0 * static_cast<float>(a.height)); y < static_cast<int>(area.y1 * static_cast<float>(a.height)); ++y) {
        for (int x = static_cast<int>(area.x0 * static_cast<float>(a.width)); x < static_cast<int>(area.x1 * static_cast<float>(a.width)); ++x) {
            const size_t offset = (static_cast<size_t>(y) * static_cast<size_t>(a.width) + static_cast<size_t>(x)) * 4u;
            for (size_t c = 0; c < 3; ++c) {
                const int d = std::abs(static_cast<int>(a.pixels[offset + c]) - static_cast<int>(b.pixels[offset + c]));
                largest = std::max(largest, d);
                total += d;
                ++count;
            }
        }
    }
    result.mean = count > 0 ? total / static_cast<double>(count) : 255.0;
    result.largest = largest;
    return result;
}

double shownSeconds(const Shot& shot, const Area& area) {
    const float x = area.x0 + (area.x1 - area.x0) * 0.25f;
    const uint8_t* pixel = shot.at(x, (area.y0 + area.y1) * 0.5f);
    if (pixel[2] < 40 || pixel[2] > 90) {
        return -1.0;
    }
    return std::round(static_cast<double>(pixel[0]) / 255.0 * 64.0) + static_cast<double>(pixel[1]) / 255.0;
}

double clockDistance(double a, double b) {
    return a < 0.0 || b < 0.0 ? 99.0 : std::fabs(a - b);
}

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

struct Frames {
    std::mutex mutex;
    std::vector<Shot> shots;
};

void keepFrame(void* user, const uint8_t* rgba, int width, int height, int64_t) {
    Frames* frames = static_cast<Frames*>(user);
    Shot shot = shrink(rgba, width, height, true);
    std::lock_guard<std::mutex> lock(frames->mutex);
    frames->shots.push_back(std::move(shot));
}

void writeTone(const fs::path& path, int length, double loudness) {
    constexpr int kRate = 48000;
    std::vector<int16_t> samples(static_cast<size_t>(kRate * length));
    for (size_t i = 0; i < samples.size(); ++i) {
        const double seconds = static_cast<double>(i) / kRate;
        const double level = loudness * (0.1 + 0.08 * std::floor(seconds));
        samples[i] = static_cast<int16_t>(std::lround(std::sin(2.0 * 3.14159265358979 * 440.0 * seconds) * level * 32767.0));
    }
    const uint32_t bytes = static_cast<uint32_t>(samples.size() * 2u);
    std::ofstream file(path, std::ios::binary);
    const auto put32 = [&file](uint32_t value) { file.write(reinterpret_cast<const char*>(&value), 4); };
    const auto put16 = [&file](uint16_t value) { file.write(reinterpret_cast<const char*>(&value), 2); };
    file.write("RIFF", 4);
    put32(36u + bytes);
    file.write("WAVEfmt ", 8);
    put32(16u);
    put16(1);
    put16(1);
    put32(static_cast<uint32_t>(kRate));
    put32(static_cast<uint32_t>(kRate) * 2u);
    put16(2);
    put16(16);
    file.write("data", 4);
    put32(bytes);
    file.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(bytes));
}

TimelineBlock block(double start, double length, const std::string& source, double offset = 0.0, double fadeIn = 0.0, double fadeOut = 0.0) {
    TimelineBlock made;
    made.start = start;
    made.length = length;
    made.source = source;
    made.offset = offset;
    made.fadeIn = fadeIn;
    made.fadeOut = fadeOut;
    return made;
}

Cue cueAt(double seconds, const std::string& target) {
    Cue cue;
    cue.seconds = seconds;
    cue.target = target;
    cue.value = 1.0f;
    return cue;
}

Lane laneOf(const std::string& target, std::initializer_list<Keyframe> keys) {
    Lane lane;
    lane.target = target;
    lane.keys = keys;
    return lane;
}

class ShowTest {
public:
    ShowTest(App& app, const std::string& directory, const OfflineShowCheck& check, nlohmann::json& out) : app_(app), engine_(app.engine()), off_(app.offline()), directory_(directory), check_(check), out_(out) {}

    void run() {
        if (!prepare()) {
            cleanUp();
            return;
        }
        doc_ = makeShow();
        comp_ = makeDeck();
        Frames first;
        Frames second;
        const std::string path = render("show", 0.0, kShowSeconds, first);
        render("show again", 0.0, kShowSeconds, second);
        const size_t frames = static_cast<size_t>(std::lround(kShowSeconds * kFps));
        check_(first.shots.size() == frames && second.shots.size() == frames, "The show with blocks renders completely", std::to_string(first.shots.size()) + " and " + std::to_string(second.shots.size()) + " frames");
        if (first.shots.size() == frames && second.shots.size() == frames) {
            offline_ = first.shots;
            compareRuns(second.shots);
            checkContent();
            checkSound(path);
            checkLaterStart();
            checkMovedVideo();
            checkLive();
            savePictures();
        }
        out_["showFindings"] = findings_;
        cleanUp();
    }

private:
    bool prepare() {
        std::error_code ec;
        shaderFile_ = fs::u8path(shaderDirectory()) / (std::string(kClockName) + ".glsl");
        videoFile_ = fs::u8path(mediaDirectory()) / (std::string(kVideoName) + ".mkv");
        toneFile_ = fs::u8path(mediaDirectory()) / (std::string(kToneName) + ".wav");
        fs::create_directories(shaderFile_.parent_path(), ec);
        fs::create_directories(videoFile_.parent_path(), ec);
        {
            std::ofstream file(shaderFile_, std::ios::binary | std::ios::trunc);
            file << kClockShader;
        }
        pauseFile_ = fs::u8path(mediaDirectory()) / (std::string(kPauseName) + ".wav");
        writeTone(toneFile_, 10, 1.0);
        writeTone(pauseFile_, 1, 0.0);
        rescanLibrary();
        engine_.syncLibrary();
        savedComp_ = std::make_unique<Composition>(engine_.comp);
        savedDoc_ = app_.timelineSystem().capture(app_.syncSystem());
        engine_.setResolutionIndex(0);
        const RecordCapabilities caps = probeRecordCapabilities();
        const bool usable = caps.available(RecordProfile::Ffv1);
        check_(usable && clipIndexByName(shaderClipName(kClockName)) >= 0 && clipIndexByName(audioClipName(kToneName)) >= 0 && clipIndexByName(audioClipName(kPauseName)) >= 0, "The show test has its shader, its sound and a lossless format", "");
        if (!usable || clipIndexByName(shaderClipName(kClockName)) < 0) {
            return false;
        }
        Composition plain = emptyDeck();
        plain.layers[0].setCell(0, clipIndexByName(shaderClipName(kClockName)));
        plain.layers[0].activeColumn = 0;
        offline::JobSpec spec = baseSpec("video", kVideoSeconds, plain);
        spec.width = 320;
        spec.height = 180;
        Frames unused;
        const std::string path = renderJob(spec, unused);
        if (!path.empty()) {
            fs::rename(fs::u8path(path), videoFile_, ec);
            if (ec) {
                fs::copy_file(fs::u8path(path), videoFile_, fs::copy_options::overwrite_existing, ec);
            }
        }
        rescanLibrary();
        engine_.syncLibrary();
        const bool video = clipIndexByName(videoClipName(kVideoName)) >= 0;
        check_(video, "The show test makes its own video", path);
        return video;
    }

    void cleanUp() {
        app_.setTimelineEnabled(false);
        app_.timelineSystem().runner().stop();
        app_.timelineSystem().apply(savedDoc_, app_.syncSystem());
        if (savedComp_) {
            engine_.applyComposition(*savedComp_);
        }
        for (int i = 0; i < 4; ++i) {
            app_.frame(kFrame, false);
        }
        std::error_code ec;
        for (const fs::path& file : {shaderFile_, videoFile_, toneFile_, pauseFile_}) {
            fs::remove(file, ec);
        }
        rescanLibrary();
        engine_.syncLibrary();
    }

    Composition emptyDeck() const {
        Composition comp = engine_.comp;
        for (Layer& layer : comp.layers) {
            layer = Layer{};
        }
        comp.master = Master{};
        comp.bpm = 120.0f;
        return comp;
    }

    Composition makeDeck() const {
        const int clock = clipIndexByName(shaderClipName(kClockName));
        Composition comp = emptyDeck();
        const auto put = [&comp](size_t layer, float x, float y, float width, float height) {
            comp.layers[layer].transform.x = x;
            comp.layers[layer].transform.y = y;
            comp.layers[layer].transform.scaleX = width;
            comp.layers[layer].transform.scaleY = height;
        };
        put(0, -0.33f, 0.0f, 0.3f, 1.0f);
        put(1, 0.0f, 0.0f, 0.3f, 1.0f);
        put(2, 0.33f, 0.25f, 0.3f, 0.45f);
        put(3, 0.33f, -0.25f, 0.3f, 0.45f);
        comp.layers[2].setCell(1, clock);
        comp.layers[3].setCell(0, clock);
        return comp;
    }

    TimelineDoc makeShow() const {
        const std::string clock = shaderClipName(kClockName);
        TimelineDoc doc;
        ShowTimeline& timeline = doc.timeline;
        const size_t clips = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 1));
        const size_t videos = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 2));
        const size_t layerFx = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 1));
        const size_t masterFx = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 0));
        const size_t columns = static_cast<size_t>(addTrack(timeline, TrackKind::Column, "", 1));
        const size_t sounds = static_cast<size_t>(addTrack(timeline, TrackKind::Audio, "", kLayerCount));
        placeBlock(timeline, clips, block(0.5, 2.0, clock, 10.0));
        placeBlock(timeline, clips, block(3.0, 3.0, clock, 20.0, 0.5, 1.0));
        placeBlock(timeline, clips, block(6.0, 0.5, kMissingName));
        placeBlock(timeline, videos, block(1.0, 4.5, videoClipName(kVideoName), 1.5));
        placeBlock(timeline, layerFx, block(1.25, 1.0, "Invert", 0.0, 0.5, 0.25));
        placeBlock(timeline, masterFx, block(7.0, 1.0, "Invert", 0.0, 0.5, 0.0));
        placeBlock(timeline, columns, block(5.5, 2.5, "2", 3.0));
        placeBlock(timeline, sounds, block(0.5, 0.5, audioClipName(kPauseName)));
        placeBlock(timeline, sounds, block(1.0, 5.0, audioClipName(kToneName), 2.0, 1.0, 1.0));
        timeline.lanes.push_back(laneOf("layer/3/transform/y", {{5.5, 0.625f, KeyShape::Linear}, {8.0, 0.605f, KeyShape::Linear}}));
        timeline.lanes.push_back(laneOf("layer/1/clip-transform/scale", {{0.0, 0.5f, KeyShape::Hold}, {3.0, 0.45f, KeyShape::Linear}, {5.0, 0.48f, KeyShape::Linear}}));
        timeline.lanes.push_back(laneOf("layer/2/opacity", {{0.0, 1.0f, KeyShape::Linear}, {4.0, 1.0f, KeyShape::Linear}, {5.5, 0.4f, KeyShape::Linear}}));
        doc.cues.push_back(cueAt(0.26, "layer/4/clip/1"));
        return doc;
    }

    offline::JobSpec baseSpec(const std::string& name, double seconds, const Composition& comp) const {
        offline::JobSpec spec;
        spec.name = name;
        spec.folder = directory_;
        spec.profile = RecordProfile::Ffv1;
        spec.width = engine_.width();
        spec.height = engine_.height();
        spec.fps = kFps;
        spec.durationSeconds = seconds;
        spec.audio = offline::AudioMode::Silent;
        spec.timeline = false;
        spec.show = compositionToJson(comp);
        return spec;
    }

    std::string renderJob(const offline::JobSpec& spec, Frames& frames) {
        RecorderTestHooks hooks;
        hooks.frameTap = &keepFrame;
        hooks.tapUser = &frames;
        off_.recorder().setTestHooks(hooks);
        std::string problem;
        std::string path;
        uint32_t id = 0;
        if (off_.enqueue(spec, app_.offlineContext(), problem, &id) && off_.start(id, problem)) {
            const auto began = Clock::now();
            while (off_.active()) {
                app_.frame(kFrame, false);
                if (std::chrono::duration<double>(Clock::now() - began).count() > 400.0) {
                    off_.cancel();
                    problem = "The job did not finish in time";
                }
            }
        }
        if (const offline::Job* job = off_.queue().find(id)) {
            for (const offline::Finding& finding : job->findings) {
                findings_.push_back(finding.area + ": " + finding.text);
            }
            if (job->state == offline::JobState::Done) {
                path = job->path;
                reports_.push_back(job->detail);
            } else {
                problem += " " + job->error;
            }
        }
        off_.queue().remove(id);
        off_.recorder().setTestHooks(RecorderTestHooks());
        check_(!path.empty(), "The job " + spec.name + " finishes", problem);
        return path;
    }

    std::string render(const std::string& name, double start, double seconds, Frames& frames) {
        offline::JobSpec spec = baseSpec(name, seconds, comp_);
        spec.startSeconds = start;
        spec.timeline = true;
        spec.clipSound = true;
        spec.timelineText = offlineTimelineText(doc_);
        return renderJob(spec, frames);
    }

    void compareRuns(const std::vector<Shot>& again) {
        int worst = 0;
        size_t where = 0;
        for (size_t i = 0; i < offline_.size(); ++i) {
            const Difference d = differ(offline_[i], again[i], Area{});
            if (d.largest > worst) {
                worst = d.largest;
                where = i;
            }
        }
        check_(worst == 0, "The show with blocks gives the same frames twice", "largest difference " + std::to_string(worst) + " at frame " + std::to_string(where));
    }

    const Shot& frameAt(double seconds) const {
        return offline_[std::min(static_cast<size_t>(std::lround(seconds * kFps)), offline_.size() - 1)];
    }

    void expectClock(const std::string& name, double seconds, const Area& area, double wanted, double tolerance) {
        const double shown = shownSeconds(frameAt(seconds), area);
        check_(clockDistance(shown, wanted) <= tolerance, name, "shows " + number(shown, 3) + " s, expected " + number(wanted, 3) + " s");
    }

    void checkContent() {
        const Shot& before = frameAt(0.25);
        check_(shownSeconds(before, kClipArea) < 0.0 && shownSeconds(before, kCueArea) < 0.0, "Nothing plays before the first block and cue", "");
        expectClock("A clip block begins at its clip start", 0.5, kClipArea, 10.0, 0.006);
        expectClock("A clip block follows the time", 1.0, kClipArea, 10.5, 0.006);
        check_(shownSeconds(frameAt(2.75), kClipArea) < 0.0, "A clip block ends", "");
        expectClock("The second clip block begins at its own clip start", 4.0, kClipArea, 21.0, 0.006);
        for (const double at : {1.0, 1.5, 2.5, 3.5}) {
            expectClock("A video block shows the picture of its time at " + number(at, 1) + " s", at, kVideoArea, at + 0.5, 0.012);
        }
        check_(shownSeconds(frameAt(6.25), kClipArea) < 0.0, "A block of a clip that is missing shows nothing", "");
        const bool named = std::any_of(findings_.begin(), findings_.end(), [](const std::string& text) { return text.find(kMissingName) != std::string::npos; });
        check_(named, "The check before the start names the missing clip", "");
        expectClock("A cue starts its clip with the time it is late", 0.5, kCueArea, 0.24, 0.006);
        expectClock("A clip started by a cue runs on", 3.0, kCueArea, 2.74, 0.006);
        check_(shownSeconds(frameAt(5.0), kColumnArea) < 0.0, "The column has not started before its block", "");
        expectClock("A column block starts the clips of its column at its clip start", 6.0, kColumnArea, 3.5, 0.006);

        const uint8_t* half = frameAt(3.25).at(0.10f, 0.5f);
        const uint8_t* full = frameAt(4.0).at(0.10f, 0.5f);
        check_(std::abs(static_cast<int>(half[2]) * 2 - static_cast<int>(full[2])) <= 6, "A clip block fades in", std::to_string(half[2]) + " and " + std::to_string(full[2]));
        const uint8_t* out = frameAt(5.5).at(0.10f, 0.5f);
        check_(std::abs(static_cast<int>(out[2]) * 2 - static_cast<int>(full[2])) <= 6, "A clip block fades out", std::to_string(out[2]) + " and " + std::to_string(full[2]));

        const uint8_t* plain = frameAt(1.0).at(0.10f, 0.5f);
        const uint8_t* inverted = frameAt(1.875).at(0.10f, 0.5f);
        const uint8_t* fading = frameAt(1.5).at(0.10f, 0.5f);
        check_(std::abs(static_cast<int>(plain[2]) - 64) <= 4 && std::abs(static_cast<int>(inverted[2]) - 191) <= 6 && std::abs(static_cast<int>(fading[2]) - 128) <= 10, "An effect block fades its effect in", std::to_string(plain[2]) + ", " + std::to_string(fading[2]) + ", " + std::to_string(inverted[2]));

        const uint8_t* left = frameAt(4.5).at(0.028f, 0.5f);
        check_(left[2] < 8, "A keyframe moves the control of the playing clip", std::to_string(left[2]));
        for (const std::string& report : reports_) {
            if (report.find("Video frames not exact: 0") == std::string::npos || report.find("Loading timeouts: 0") == std::string::npos) {
                check_(false, "Every video frame of the show is exact", report);
                return;
            }
        }
        check_(true, "Every video frame of the show is exact", "");
    }

    void checkSound(const std::string& path) {
        AudioPeaks peaks;
        std::string error;
        const bool read = computeAudioPeaks(path, peaks, error);
        check_(read && std::fabs(peaks.duration - kShowSeconds) < 0.1, "The video of the show has a sound track", read ? number(peaks.duration, 3) + " s" : error);
        if (!read) {
            return;
        }
        const double silence = std::max(peaks.peakOver(0.1, 0.9), peaks.peakOver(6.2, 7.9));
        const double early = peaks.peakOver(2.1, 2.9);
        const double late = peaks.peakOver(4.1, 4.9);
        const double fade = peaks.peakOver(1.45, 1.55);
        check_(silence < 0.01, "It is silent before and after the sound block", number(silence, 4));
        check_(early > 0.05 && std::fabs(late / std::max(early, 1.0e-6) - 0.50 / 0.34) < 0.12, "The sound block starts at its clip start and keeps the time", number(early, 3) + " and " + number(late, 3));
        check_(std::fabs(fade / std::max(early, 1.0e-6) - 0.5 * 0.26 / 0.34) < 0.1, "A sound block fades in", number(fade, 3));
        out_["showSound"] = {{"silence", silence}, {"early", early}, {"late", late}, {"fade", fade}};
    }

    void checkLaterStart() {
        Frames later;
        render("show later", 3.5, 1.0, later);
        int worst = 0;
        const size_t from = static_cast<size_t>(std::lround(3.5 * kFps));
        bool complete = later.shots.size() == static_cast<size_t>(kFps);
        for (size_t i = 0; complete && i < later.shots.size(); ++i) {
            worst = std::max(worst, differ(later.shots[i], offline_[from + i], Area{}).largest);
        }
        check_(complete && worst <= 1, "A render that starts in the middle shows the frames of the whole show", "largest difference " + std::to_string(worst));
    }

    void checkMovedVideo() {
        const int clip = clipIndexByName(videoClipName(kVideoName));
        MediaPlayer* player = engine_.mediaPlayer(clip);
        if (player == nullptr) {
            check_(false, "The video of the show test is in the library", "");
            return;
        }
        constexpr double kStart = 2.0;
        Composition comp = emptyDeck();
        comp.layers[0].setCell(0, clip);
        comp.layers[0].activeColumn = 0;
        engine_.applyComposition(comp);
        for (int i = 0; i < 400 && !player->ready(); ++i) {
            app_.frame(kFrame, false);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        player->scrubTo(4.5);
        for (int i = 0; i < 3; ++i) {
            app_.frame(kFrame, false);
        }
        offline::JobSpec spec = baseSpec("moved video", 0.5, comp);
        spec.startSeconds = kStart;
        Frames frames;
        renderJob(spec, frames);
        double worst = frames.shots.size() == static_cast<size_t>(kFps / 2) ? 0.0 : 99.0;
        for (size_t i = 0; i < frames.shots.size(); ++i) {
            worst = std::max(worst, clockDistance(shownSeconds(frames.shots[i], Area{}), kStart + static_cast<double>(i) * kFrame));
        }
        check_(worst <= 0.012, "A render does not depend on where a video stands in the live show", "at most " + number(worst, 3) + " s off in " + std::to_string(frames.shots.size()) + " frames");
    }

    Shot liveFrame() {
        app_.frame(kFrame, false);
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (!engine_.readOutput(pixels, width, height)) {
            return Shot{};
        }
        return shrink(pixels.data(), width, height, false);
    }

    size_t indexNow() {
        return std::min(static_cast<size_t>(std::lround(app_.timelineSystem().runner().position() * kFps)), offline_.size() - 1);
    }

    void waitForVideo() {
        for (int i = 0; i < 24; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            last_ = liveFrame();
        }
    }

    void compareLive(const std::string& name, const Shot& shot, std::initializer_list<Area> strict, bool video) {
        const Shot& wanted = offline_[indexNow()];
        int worst = 0;
        for (const Area& area : strict) {
            worst = std::max(worst, differ(shot, wanted, area).largest);
        }
        const double shown = shownSeconds(shot, kVideoArea);
        const double expected = shownSeconds(wanted, kVideoArea);
        const bool videoFits = !video || (shown < 0.0 && expected < 0.0) || clockDistance(shown, expected) <= kFrame * 0.5;
        check_(worst <= 2 && videoFits, name, "frame " + std::to_string(indexNow()) + ", largest difference " + std::to_string(worst) + ", video " + number(shown, 3) + " s of " + number(expected, 3) + " s");
    }

    void checkLive() {
        engine_.applyComposition(comp_);
        app_.timelineSystem().apply(doc_, app_.syncSystem());
        app_.setTimelineEnabled(true);
        TimelineRunner& runner = app_.timelineSystem().runner();
        runner.seek(0.0);
        for (int i = 0; i < 3; ++i) {
            app_.frame(kFrame, false);
        }
        runner.play();
        std::vector<Shot> live;
        for (size_t i = 0; i < offline_.size(); ++i) {
            const auto began = Clock::now();
            live.push_back(liveFrame());
            const double spent = std::chrono::duration<double>(Clock::now() - began).count();
            if (spent < 0.02) {
                std::this_thread::sleep_for(std::chrono::duration<double>(0.02 - spent));
            }
        }
        int worst = 0;
        size_t worstAt = 0;
        int videoLate = 0;
        double videoWorst = 0.0;
        for (size_t i = 0; i < offline_.size(); ++i) {
            for (const Area& area : {kClipArea, kColumnArea, kCueArea}) {
                const int d = differ(live[i], offline_[i], area).largest;
                if (d > worst) {
                    worst = d;
                    worstAt = i;
                }
            }
            const double shown = shownSeconds(live[i], kVideoArea);
            const double wanted = shownSeconds(offline_[i], kVideoArea);
            if (wanted >= 0.0) {
                const double distance = clockDistance(shown, wanted);
                videoLate += distance > kFrame * 1.5 ? 1 : 0;
                videoWorst = std::max(videoWorst, distance);
            }
        }
        check_(worst <= 2, "The live show and the render are the same at every frame", "largest difference " + std::to_string(worst) + " at frame " + std::to_string(worstAt));
        check_(videoLate <= 2, "The video of the live show and of the render fit at every frame", std::to_string(videoLate) + " frames off, at most " + number(videoWorst, 3) + " s");
        out_["showLive"] = {{"largestDifference", worst}, {"videoFramesOff", videoLate}, {"videoWorstSeconds", videoWorst}};
        live_ = live;

        runner.pause();
        for (const double at : {4.0, 1.5, 5.0, 2.0, 3.25}) {
            runner.seek(at);
            last_ = liveFrame();
            compareLive("A jump to " + number(at) + " s while paused shows the frame of the render", last_, {kClipArea}, false);
            waitForVideo();
            compareLive("The picture stands still at " + number(at) + " s with the right video frame", last_, {kClipArea}, true);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        runner.seek(6.5);
        last_ = liveFrame();
        compareLive("A jump into a column block starts its clips at the right place", last_, {kClipArea, kColumnArea}, false);
        for (int i = 0; i < 6; ++i) {
            last_ = liveFrame();
        }
        compareLive("A pause holds the clips of a column block", last_, {kColumnArea}, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        runner.seek(7.0);
        last_ = liveFrame();
        compareLive("A jump inside a column block moves its clips", last_, {kColumnArea}, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        runner.seek(6.0);
        last_ = liveFrame();
        compareLive("A jump back inside a column block moves its clips", last_, {kColumnArea}, false);

        runner.seek(3.0);
        waitForVideo();
        runner.play();
        for (int i = 0; i < 18; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            last_ = liveFrame();
        }
        compareLive("The clips go on after the timeline plays again", last_, {kClipArea}, true);

        std::uint64_t dice = 7;
        const unsigned long long seeks = app_.timelineBlocks().seeks();
        const auto scrubbed = Clock::now();
        for (int i = 0; i < 150; ++i) {
            dice = dice * 6364136223846793005ull + 1442695040888963407ull;
            runner.seek(static_cast<double>((dice >> 33) % 7900) / 1000.0);
            app_.frame(kFrame, false);
        }
        const double scrubSeconds = std::chrono::duration<double>(Clock::now() - scrubbed).count();
        const unsigned long long scrubSeeks = app_.timelineBlocks().seeks() - seeks;
        check_(static_cast<double>(scrubSeeks) <= (scrubSeconds * 12.5 + 2.0) * 4.0, "Scrubbing keeps the number of seeks low", std::to_string(scrubSeeks) + " in " + number(scrubSeconds) + " s on four tracks");
        out_["showScrub"] = {{"seeks", scrubSeeks}, {"seconds", scrubSeconds}, {"frames", 150}};
        runner.pause();
        runner.seek(3.5);
        waitForVideo();
        compareLive("The end of a scrub shows the exact frame", last_, {kClipArea}, true);

        ShowTimeline& timeline = app_.timelineSystem().timeline();
        setLoop(timeline, true, 3.25, 4.25);
        runner.seek(3.5);
        waitForVideo();
        runner.play();
        double lowest = 10.0;
        for (int i = 0; i < 30; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            last_ = liveFrame();
            lowest = i > 16 ? std::min(lowest, runner.position()) : lowest;
        }
        check_(lowest < 3.4, "The loop of the timeline jumps back", number(lowest, 3));
        compareLive("A loop inside a clip block moves the clip back", last_, {kClipArea}, true);
        setLoop(timeline, false, 0.0, 0.0);
        checkDeckSwitch();
        checkMovedShape();
        runner.stop();
        app_.setTimelineEnabled(false);
        app_.frame(kFrame, false);
        check_(looseThings(engine_.comp.layers) == 0, "Switching the timeline off takes its clips and effects away", std::to_string(looseThings(engine_.comp.layers)));
    }

    static int looseThings(const std::array<Layer, kLayerCount>& layers) {
        int count = 0;
        for (const Layer& layer : layers) {
            for (const EffectSlot& slot : layer.fx) {
                count += slot.loose ? 1 : 0;
            }
            for (const int guest : layer.guestOf) {
                count += guest == Engine::kLooseGuest ? 1 : 0;
            }
        }
        return count;
    }

    void checkDeckSwitch() {
        constexpr int kOther = 5;
        TimelineRunner& runner = app_.timelineSystem().runner();
        runner.pause();
        runner.seek(1.5);
        for (int i = 0; i < 3; ++i) {
            liveFrame();
        }
        std::swap(engine_.comp.layers[0].fx[0], engine_.comp.layers[0].fx[2]);
        liveFrame();
        liveFrame();
        const int before = looseThings(engine_.comp.layers);
        const auto plays = [this]() {
            const Layer& layer = engine_.comp.layers[0];
            return layer.activeColumn >= 0 && layer.guestOf[static_cast<size_t>(layer.activeColumn)] == Engine::kLooseGuest;
        };
        engine_.switchDeck(kOther);
        for (int i = 0; i < 3; ++i) {
            liveFrame();
        }
        const int left = looseThings(engine_.comp.decks[0].layers);
        check_(before == 4 && plays() && looseThings(engine_.comp.layers) == before && left == 0, "Blocks go on after a deck switch and leave nothing in the old deck", std::to_string(before) + " before, " + std::to_string(looseThings(engine_.comp.layers)) + " now, " + std::to_string(left) + " left behind");
        engine_.switchDeck(0);
        for (int i = 0; i < 3; ++i) {
            liveFrame();
        }
        check_(plays() && looseThings(engine_.comp.layers) == before && looseThings(engine_.comp.decks[kOther].layers) == 0, "Blocks come back with the first deck", std::to_string(looseThings(engine_.comp.layers)));
        engine_.applyComposition(comp_);
        liveFrame();
        liveFrame();
        check_(plays() && looseThings(engine_.comp.layers) == before, "Blocks go on after another show was loaded", std::to_string(looseThings(engine_.comp.layers)));
    }

    void checkMovedShape() {
        TimelineRunner& runner = app_.timelineSystem().runner();
        const std::vector<TimelineTrack>& tracks = app_.timelineSystem().timeline().tracks;
        const auto loose = [this](size_t layer) {
            const Layer& item = engine_.comp.layers[layer];
            return item.activeColumn >= 0 && item.guestOf[static_cast<size_t>(item.activeColumn)] == Engine::kLooseGuest;
        };
        const auto rest = [this]() {
            for (int i = 0; i < 3; ++i) {
                last_ = liveFrame();
            }
        };
        engine_.comp.layerCount = std::max(engine_.comp.layerCount, 5);
        engine_.comp.columnCount = std::max(engine_.comp.columnCount, 6);
        runner.pause();
        runner.seek(1.5);
        waitForVideo();
        const int things = looseThings(engine_.comp.layers);
        const std::uint32_t clipStarts = engine_.triggerCount(0);
        const std::uint32_t videoStarts = engine_.triggerCount(1);
        const bool swapped = loose(0) && loose(1) && moveLayer(engine_.comp, 0, 3);
        rest();
        check_(swapped && loose(3) && loose(0) && engine_.triggerCount(3) == clipStarts && engine_.triggerCount(0) == videoStarts && tracks[0].target == 4 && tracks[1].target == 1 && looseThings(engine_.comp.layers) == things, "A moved layer keeps its running block without a new start", std::to_string(engine_.triggerCount(3) - clipStarts) + " starts, track on layer " + std::to_string(tracks[0].target));
        compareLive("A moved layer shows the same moment of its block", last_, {kClipArea}, false);
        runner.seek(2.375);
        waitForVideo();
        compareLive("A moved layer and the video below it follow a jump", last_, {kClipArea}, true);

        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        runner.seek(6.5);
        rest();
        const std::uint32_t columnStarts = engine_.triggerCount(1);
        const bool shifted = engine_.comp.layers[1].activeColumn == 1 && moveColumn(engine_.comp, 1, 4);
        rest();
        check_(shifted && engine_.comp.layers[1].activeColumn == 4 && engine_.triggerCount(1) == columnStarts && tracks[4].blocks[0].source == "5", "A moved column keeps its running block without a new start", std::to_string(engine_.triggerCount(1) - columnStarts) + " starts, column " + tracks[4].blocks[0].source);
        compareLive("A moved column shows the same moment of its block", last_, {kColumnArea}, false);

        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        runner.seek(1.5);
        rest();
        const bool gone = loose(3) && removeLayer(engine_.comp, 3);
        rest();
        check_(gone && !loose(3), "The block of a removed layer does not start on the layer behind it", std::to_string(looseThings(engine_.comp.layers)));
        engine_.applyComposition(comp_);
        app_.timelineSystem().apply(doc_, app_.syncSystem());
        rest();
    }

    void savePictures() {
        const char* folder = std::getenv("NYREXVJ_SHOW_TEST_PICTURES");
        if (folder == nullptr) {
            return;
        }
        const auto write = [folder](const std::string& name, const std::vector<Shot>& shots) {
            const std::string base = std::string(folder) + "/" + name + ".ppm";
            constexpr int kAcross = 8;
            constexpr size_t kStep = 6;
            const int width = shots.front().width;
            const int height = shots.front().height;
            const int count = static_cast<int>((shots.size() + kStep - 1) / kStep);
            const int rows = (count + kAcross - 1) / kAcross;
            std::vector<uint8_t> sheet(static_cast<size_t>(width * kAcross) * static_cast<size_t>(height * rows) * 3u, 60);
            for (int n = 0; n < count; ++n) {
                const Shot& shot = shots[static_cast<size_t>(n) * kStep];
                for (int y = 0; y < height; ++y) {
                    for (int x = 0; x < width; ++x) {
                        const uint8_t* from = shot.pixels.data() + (static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
                        uint8_t* to = sheet.data() + (static_cast<size_t>((n / kAcross) * height + y) * static_cast<size_t>(width * kAcross) + static_cast<size_t>((n % kAcross) * width + x)) * 3u;
                        std::copy_n(from, 3, to);
                    }
                }
            }
            std::ofstream file(base, std::ios::binary);
            file << "P6\n" << width * kAcross << ' ' << height * rows << "\n255\n";
            file.write(reinterpret_cast<const char*>(sheet.data()), static_cast<std::streamsize>(sheet.size()));
        };
        write("offline", offline_);
        write("live", live_);
    }

    App& app_;
    Engine& engine_;
    OfflineSystem& off_;
    std::string directory_;
    const OfflineShowCheck& check_;
    nlohmann::json& out_;
    fs::path shaderFile_;
    fs::path videoFile_;
    fs::path toneFile_;
    fs::path pauseFile_;
    std::unique_ptr<Composition> savedComp_;
    TimelineDoc savedDoc_;
    TimelineDoc doc_;
    Composition comp_;
    std::vector<Shot> offline_;
    std::vector<Shot> live_;
    Shot last_;
    std::vector<std::string> findings_;
    std::vector<std::string> reports_;
};

}

void runOfflineShowTest(App& app, const std::string& directory, const OfflineShowCheck& check, nlohmann::json& out) {
    const auto test = std::make_unique<ShowTest>(app, directory, check, out);
    test->run();
}

}
