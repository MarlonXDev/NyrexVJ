#include "audio/clip_audio_feeder.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>

namespace nvj {

namespace {

constexpr auto kRefillPause = std::chrono::milliseconds(10);

}

struct ClipAudioFeeder::Lane {
    struct Piece {
        std::array<float, kVoiceChunkFrames * 2> data{};
        size_t frames = 0;
        double startTimeline = 0.0;
        bool end = false;
        unsigned loops = 0;
    };

    Lane(AudioVoice& target, SourceFactory open) : voice(&target), factory(std::move(open)) {}

    bool serve();
    void run();
    void close();

    mutable std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable left;
    AudioVoice* voice;
    SourceFactory factory;
    FeedCommand wanted;
    FeedStatus status;
    bool stopping = false;
    bool running = false;
    std::thread thread;

private:
    bool flush();
    void apply(const FeedCommand& command);
    bool openFile(const std::string& path);
    void place(double seconds);
    bool fill();
    bool hungry();
    void decode();
    bool handOver();

    FeedCommand applied;
    bool hasApplied = false;
    std::unique_ptr<AudioFileSource> source;
    std::string openedPath;
    bool ended = false;
    uint32_t generation = 0;
    size_t written = 0;
    Piece piece;
};

bool ClipAudioFeeder::Lane::flush() {
    const std::lock_guard<std::mutex> lock(mutex);
    if (voice == nullptr) {
        return false;
    }
    generation = voice->generation() + 1;
    voice->setGeneration(generation);
    written = 0;
    return true;
}

bool ClipAudioFeeder::Lane::openFile(const std::string& path) {
    SourceFactory open;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        open = factory;
    }
    source.reset();
    openedPath = path;
    std::string error;
    source = open(path, error);
    if (source && !source->ok()) {
        source.reset();
    }
    const std::lock_guard<std::mutex> lock(mutex);
    if (wanted.path != path) {
        return false;
    }
    applied = wanted;
    if (!source) {
        ended = true;
        status.failed = true;
        status.error = error.empty() ? "the file could not be opened" : error;
        return false;
    }
    const AudioFileInfo& info = source->info();
    status.open = true;
    status.failed = false;
    status.error.clear();
    status.duration = info.duration;
    status.sampleRate = info.sampleRate;
    status.channels = info.channels;
    status.codec = info.codec;
    return true;
}

void ClipAudioFeeder::Lane::place(double seconds) {
    const bool placed = source->seek(std::max(seconds, 0.0));
    ended = !placed;
    const std::lock_guard<std::mutex> lock(mutex);
    if (wanted.path != openedPath) {
        return;
    }
    status.ended = false;
    status.failed = !placed;
    status.error = placed ? std::string() : std::string("the sound could not be positioned");
    status.seeks += placed ? 1 : 0;
}

void ClipAudioFeeder::Lane::apply(const FeedCommand& command) {
    applied = command;
    hasApplied = true;
    ended = false;
    if (!flush()) {
        return;
    }
    if (command.path.empty()) {
        source.reset();
        openedPath.clear();
        return;
    }
    if ((!source || openedPath != command.path) && !openFile(command.path)) {
        return;
    }
    place(applied.startSeconds);
}

void ClipAudioFeeder::Lane::decode() {
    const bool ranged = applied.loop && applied.loopOut > applied.loopIn + 0.01;
    const double limit = ranged ? applied.loopOut : applied.endAt;
    const double tiny = 0.5 / static_cast<double>(kClipAudioRate);
    piece.frames = 0;
    piece.end = false;
    piece.loops = 0;
    piece.startTimeline = source->position();
    int wraps = 0;
    size_t filledAtWrap = static_cast<size_t>(-1);
    while (piece.frames < kVoiceChunkFrames) {
        size_t want = kVoiceChunkFrames - piece.frames;
        if (limit > 0.0) {
            const double remaining = limit - source->position();
            want = remaining <= tiny ? 0 : std::min<size_t>(want, static_cast<size_t>(std::ceil(remaining * static_cast<double>(kClipAudioRate))));
        }
        size_t got = 0;
        if (want > 0) {
            got = source->read(piece.data.data() + piece.frames * 2, want);
            piece.frames += got;
        }
        const bool reachedLimit = limit > 0.0 && source->position() >= limit - tiny;
        const bool exhausted = (want > 0 && got < want) || source->atEnd();
        if (!reachedLimit && !exhausted) {
            continue;
        }
        const bool again = applied.loop && piece.frames != filledAtWrap && ++wraps <= 6;
        filledAtWrap = piece.frames;
        if (!again || !source->seek(ranged ? applied.loopIn : 0.0)) {
            piece.end = true;
            break;
        }
        ++piece.loops;
    }
    std::fill(piece.data.begin() + static_cast<std::ptrdiff_t>(piece.frames * 2), piece.data.end(), 0.0f);
}

bool ClipAudioFeeder::Lane::hungry() {
    const std::lock_guard<std::mutex> lock(mutex);
    return voice != nullptr && !stopping && wanted.serial == applied.serial && std::min(voice->chunksQueued(), written) < kTargetChunks && voice->beginWrite() != nullptr;
}

bool ClipAudioFeeder::Lane::handOver() {
    const std::lock_guard<std::mutex> lock(mutex);
    VoiceChunk* chunk = voice != nullptr ? voice->beginWrite() : nullptr;
    if (chunk == nullptr) {
        return false;
    }
    chunk->generation = generation;
    chunk->frames = static_cast<uint32_t>(piece.frames);
    chunk->end = piece.end;
    chunk->startTimeline = piece.startTimeline;
    std::copy(piece.data.begin(), piece.data.end(), chunk->data);
    voice->commitWrite();
    ++written;
    if (wanted.path == openedPath) {
        ++status.chunks;
        status.loops += piece.loops;
        status.ended = piece.end;
    }
    return true;
}

bool ClipAudioFeeder::Lane::fill() {
    bool worked = false;
    while (source && !ended && hungry()) {
        decode();
        if (!handOver()) {
            break;
        }
        ended = piece.end;
        worked = true;
    }
    return worked;
}

bool ClipAudioFeeder::Lane::serve() {
    FeedCommand command;
    bool fresh = false;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        fresh = !hasApplied || wanted.serial != applied.serial;
        if (fresh) {
            command = wanted;
        }
    }
    if (fresh) {
        apply(command);
    }
    return fill() || fresh;
}

void ClipAudioFeeder::Lane::close() {
    source.reset();
    openedPath.clear();
    hasApplied = false;
}

void ClipAudioFeeder::Lane::run() {
    for (;;) {
        const bool worked = serve();
        std::unique_lock<std::mutex> lock(mutex);
        const auto called = [this]() { return stopping || wanted.serial != applied.serial; };
        if (!worked && source && !ended) {
            wake.wait_for(lock, kRefillPause, called);
        } else if (!worked) {
            wake.wait(lock, called);
        }
        if (stopping) {
            return;
        }
    }
}

ClipAudioFeeder::ClipAudioFeeder(ClipAudioMixer& mixer) : mixer_(mixer) {
    factory_ = [](const std::string& path, std::string& error) { return openAudioSource(path, error); };
    for (int layer = 0; layer < kSoundLanes; ++layer) {
        lanes_[static_cast<size_t>(layer)] = std::make_shared<Lane>(mixer_.voice(layer), factory_);
    }
}

ClipAudioFeeder::~ClipAudioFeeder() {
    stop();
}

void ClipAudioFeeder::setSourceFactory(SourceFactory factory) {
    factory_ = std::move(factory);
    for (const std::shared_ptr<Lane>& lane : lanes_) {
        const std::lock_guard<std::mutex> lock(lane->mutex);
        lane->factory = factory_;
    }
}

void ClipAudioFeeder::launch(const std::shared_ptr<Lane>& lane) {
    {
        const std::lock_guard<std::mutex> lock(lane->mutex);
        if (lane->running) {
            return;
        }
        lane->running = true;
    }
    if (lane->thread.joinable()) {
        lane->thread.join();
    }
    try {
        lane->thread = std::thread([lane]() {
            const bool complete = runGuarded("Clip sound decoder", [&lane]() { lane->run(); });
            runGuarded("Clip sound decoder", [&lane]() { lane->close(); });
            const std::lock_guard<std::mutex> lock(lane->mutex);
            if (!complete) {
                lane->status.open = false;
                lane->status.failed = true;
                lane->status.error = "the file could not be opened";
            }
            lane->running = false;
            lane->left.notify_all();
        });
    } catch (const std::system_error& problem) {
        const std::lock_guard<std::mutex> lock(lane->mutex);
        lane->running = false;
        lane->status.failed = true;
        lane->status.error = problem.what();
    }
}

void ClipAudioFeeder::start() {
    if (threaded_) {
        return;
    }
    threaded_ = true;
    for (const std::shared_ptr<Lane>& lane : lanes_) {
        if (!lane->wanted.path.empty()) {
            launch(lane);
        }
    }
}

void ClipAudioFeeder::stop() {
    if (!threaded_) {
        return;
    }
    threaded_ = false;
    for (const std::shared_ptr<Lane>& lane : lanes_) {
        const std::lock_guard<std::mutex> lock(lane->mutex);
        lane->stopping = true;
        lane->wake.notify_all();
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(kLeaveSeconds));
    for (int layer = 0; layer < kSoundLanes; ++layer) {
        std::shared_ptr<Lane>& lane = lanes_[static_cast<size_t>(layer)];
        std::unique_lock<std::mutex> lock(lane->mutex);
        const bool ended = lane->left.wait_until(lock, deadline, [&lane]() { return !lane->running; });
        if (ended) {
            lane->stopping = false;
            lock.unlock();
            if (lane->thread.joinable()) {
                lane->thread.join();
            }
            continue;
        }
        lane->voice = nullptr;
        logLine("A sound file does not answer and is left behind: " + lane->status.path);
        lock.unlock();
        lane->thread.detach();
        lane = std::make_shared<Lane>(mixer_.voice(layer), factory_);
    }
}

void ClipAudioFeeder::command(int layer, const FeedCommand& command) {
    if (layer < 0 || layer >= kSoundLanes) {
        return;
    }
    const std::shared_ptr<Lane>& lane = lanes_[static_cast<size_t>(layer)];
    {
        const std::lock_guard<std::mutex> lock(lane->mutex);
        if (command.path != lane->status.path) {
            const unsigned long long seeks = lane->status.seeks;
            lane->status = FeedStatus{};
            lane->status.path = command.path;
            lane->status.seeks = seeks;
        }
        lane->wanted = command;
        lane->wake.notify_all();
    }
    if (threaded_ && !command.path.empty()) {
        launch(lane);
    }
}

FeedStatus ClipAudioFeeder::status(int layer) const {
    if (layer < 0 || layer >= kSoundLanes) {
        return FeedStatus{};
    }
    const std::shared_ptr<Lane>& lane = lanes_[static_cast<size_t>(layer)];
    const std::lock_guard<std::mutex> lock(lane->mutex);
    return lane->status;
}

bool ClipAudioFeeder::failed(int layer) const {
    if (layer < 0 || layer >= kSoundLanes) {
        return false;
    }
    const std::shared_ptr<Lane>& lane = lanes_[static_cast<size_t>(layer)];
    const std::lock_guard<std::mutex> lock(lane->mutex);
    return lane->status.failed;
}

bool ClipAudioFeeder::pump() {
    bool worked = false;
    for (const std::shared_ptr<Lane>& lane : lanes_) {
        worked = lane->serve() || worked;
    }
    return worked;
}

}
