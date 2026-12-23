#pragma once

#include "audio/audio_input.hpp"
#include "audio/rate_matcher.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

constexpr int kLiveSoundSlots = 4;
constexpr int kLiveSoundDj = kLiveSoundSlots;
constexpr int kLiveSoundRate = 48000;

int liveSoundFromId(const std::string& id);
std::string liveSoundId(int source);
bool liveSoundCodecAllowed(const std::string& codecName);

enum class LiveSoundState { Closed = 0, NoSound, Playing };

struct SoundCushionStats {
    double heldSeconds = 0.0;
    double reserveSeconds = 0.0;
    double trim = 0.0;
    size_t skippedFrames = 0;
    size_t dryRuns = 0;
};

class SoundCushion {
public:
    static constexpr double kFirstReserveSeconds = 0.12;
    static constexpr double kReserveStepSeconds = 0.1;
    static constexpr double kMaxReserveSeconds = 1.0;
    static constexpr double kStartSeconds = 0.1;
    static constexpr double kSurplusSeconds = 0.5;
    static constexpr double kMaxStoredSeconds = 3.0;

    void push(const float* stereo, size_t frames, int sampleRate);
    void restart();
    void pull(size_t frames, std::vector<float>& stereo);
    bool ready() const;
    SoundCushionStats stats() const;

private:
    enum class Taken { Nothing, First, More };

    size_t storedFrames() const { return stored_.size() / 2 - head_; }
    void drop(size_t frames);
    void skip(size_t frames);
    void steer(double left, double seconds);
    Taken take(size_t frames);
    void pullPiece(size_t frames, float* stereo);

    mutable std::mutex mutex_;
    std::vector<float> stored_;
    size_t head_ = 0;
    int sampleRate_ = kLiveSoundRate;
    bool restarted_ = false;

    RateMatcher matcher_;
    std::vector<float> piece_;
    std::vector<float> made_;
    int pieceRate_ = kLiveSoundRate;
    bool playing_ = false;
    double reserve_ = kFirstReserveSeconds;
    double lowest_ = kMaxStoredSeconds;
    double watched_ = 0.0;
    double trim_ = 0.0;
    double carry_ = 0.0;
    double held_ = 0.0;
    size_t skipped_ = 0;
    size_t dryRuns_ = 0;
};

class LiveSoundFeed {
public:
    bool wanted() const { return listeners_.load() > 0; }
    bool offered() const { return offered_.load(); }
    LiveSoundState state() const { return state_.load(); }

    void takeOver(const void* capture);
    void report(const void* capture, LiveSoundState state);
    void push(const void* capture, const float* stereo, size_t frames, int sampleRate);
    void release(const void* capture);

    void offer(bool on) { offered_.store(on); }
    void attach(const std::shared_ptr<SoundCushion>& cushion);
    void detach(const std::shared_ptr<SoundCushion>& cushion);

private:
    void restartCushions();

    std::mutex mutex_;
    const void* capture_ = nullptr;
    std::vector<std::shared_ptr<SoundCushion>> cushions_;
    std::atomic<int> listeners_{0};
    std::atomic<bool> offered_{false};
    std::atomic<LiveSoundState> state_{LiveSoundState::Closed};
};

class LiveSoundBoard {
public:
    void setAddresses(const std::array<std::string, kLiveSoundSlots>& addresses);
    void setDjs(int playing, const std::array<bool, kLiveSoundSlots>& lineUp);
    int playingDj() const;

    std::shared_ptr<LiveSoundFeed> feedFor(const std::string& address);
    std::shared_ptr<LiveSoundFeed> feedOf(int source) const;
    LiveSoundState state(int source) const;
    bool wanted(int slot) const;

    void addListener(int source);
    void removeListener(int source);

private:
    std::shared_ptr<LiveSoundFeed> knownFeed(const std::string& address);
    void offerFeeds();

    mutable std::mutex mutex_;
    std::array<std::string, kLiveSoundSlots> addresses_;
    std::array<std::shared_ptr<LiveSoundFeed>, kLiveSoundSlots> feeds_;
    std::map<std::string, std::weak_ptr<LiveSoundFeed>> known_;
    std::array<int, kLiveSoundSlots + 1> listeners_{};
    std::array<bool, kLiveSoundSlots> lineUp_{};
    int playing_ = -1;
};

LiveSoundBoard& liveSound();
std::unique_ptr<AudioInput> createLiveSoundInput(LiveSoundBoard& board = liveSound(), double (*clock)() = nullptr);

}
