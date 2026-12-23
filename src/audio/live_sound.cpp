#include "audio/live_sound.hpp"

#include "core/live_source.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

constexpr const char* kPrefix = "live:";
constexpr const char* kDj = "dj";
constexpr size_t kPieceFrames = 4800;
constexpr size_t kRampFrames = 240;
constexpr size_t kBlendFrames = 480;
constexpr double kStartSurplusSeconds = 0.3;
constexpr double kWatchSeconds = 2.0;
constexpr double kTrimPerSecond = 0.05;
constexpr double kMaxTrim = 0.01;
constexpr double kLongestDrain = 1.0;
constexpr double kLongestHandover = 1.5;

}

int liveSoundFromId(const std::string& id) {
    const std::string prefix = kPrefix;
    if (id.rfind(prefix, 0) != 0) {
        return -1;
    }
    const std::string rest = id.substr(prefix.size());
    if (rest == kDj) {
        return kLiveSoundDj;
    }
    return rest.size() == 1 && rest[0] >= '1' && rest[0] < '1' + kLiveSoundSlots ? rest[0] - '1' : -1;
}

std::string liveSoundId(int source) {
    if (source == kLiveSoundDj) {
        return std::string(kPrefix) + kDj;
    }
    return source >= 0 && source < kLiveSoundSlots ? kPrefix + std::to_string(source + 1) : std::string();
}

bool liveSoundCodecAllowed(const std::string& codecName) {
    for (const char* name : {"aac", "aac_latm", "mp3", "mp2", "opus", "vorbis", "ac3", "eac3", "flac", "pcm_alaw", "pcm_mulaw", "pcm_s16be", "pcm_s16le", "pcm_s24be", "adpcm_g722"}) {
        if (codecName == name) {
            return true;
        }
    }
    return false;
}

void SoundCushion::drop(size_t frames) {
    head_ += std::min(frames, storedFrames());
    if (head_ > 8192 && head_ * 4 > stored_.size()) {
        stored_.erase(stored_.begin(), stored_.begin() + static_cast<std::ptrdiff_t>(head_ * 2));
        head_ = 0;
    }
}

void SoundCushion::push(const float* stereo, size_t frames, int sampleRate) {
    if (stereo == nullptr || frames == 0 || sampleRate < 8000 || sampleRate > 384000) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (sampleRate != sampleRate_) {
        sampleRate_ = sampleRate;
        stored_.clear();
        head_ = 0;
        restarted_ = true;
    }
    stored_.insert(stored_.end(), stereo, stereo + frames * 2);
    const size_t limit = static_cast<size_t>(kMaxStoredSeconds * sampleRate_);
    if (storedFrames() > limit) {
        drop(storedFrames() - limit);
    }
}

void SoundCushion::restart() {
    std::lock_guard<std::mutex> lock(mutex_);
    stored_.clear();
    head_ = 0;
    restarted_ = true;
}

bool SoundCushion::ready() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !restarted_ && (playing_ || static_cast<double>(storedFrames()) >= (reserve_ + kStartSeconds) * sampleRate_);
}

SoundCushionStats SoundCushion::stats() const {
    return {held_, reserve_, trim_, skipped_, dryRuns_};
}

void SoundCushion::skip(size_t frames) {
    const size_t skipped = std::min(frames, storedFrames());
    const size_t blend = playing_ ? std::min(kBlendFrames, storedFrames() - skipped) : 0;
    for (size_t i = 0; i < blend; ++i) {
        const float share = static_cast<float>(i + 1) / static_cast<float>(blend + 1);
        for (size_t side = 0; side < 2; ++side) {
            float& next = stored_[(head_ + skipped + i) * 2 + side];
            next = stored_[(head_ + i) * 2 + side] * (1.0f - share) + next * share;
        }
    }
    skipped_ += skipped;
    drop(skipped);
}

void SoundCushion::steer(double left, double seconds) {
    lowest_ = std::min(lowest_, left);
    watched_ += seconds;
    if (watched_ < kWatchSeconds) {
        return;
    }
    const double surplus = lowest_ - reserve_;
    if (surplus > kSurplusSeconds) {
        skip(static_cast<size_t>(surplus * sampleRate_));
        trim_ = 0.0;
    } else {
        trim_ = std::clamp(surplus * kTrimPerSecond, -kMaxTrim, kMaxTrim);
    }
    lowest_ = kMaxStoredSeconds;
    watched_ = 0.0;
}

SoundCushion::Taken SoundCushion::take(size_t frames) {
    std::lock_guard<std::mutex> lock(mutex_);
    const double rate = static_cast<double>(sampleRate_);
    const double seconds = static_cast<double>(frames) / static_cast<double>(kLiveSoundRate);
    if (std::exchange(restarted_, false)) {
        playing_ = false;
        reserve_ = kFirstReserveSeconds;
    }
    const bool first = !playing_;
    held_ = static_cast<double>(storedFrames()) / rate + (first ? 0.0 : matcher_.stats().fillSeconds);
    double wanted = seconds * rate * (1.0 + trim_);
    if (first) {
        const double start = reserve_ + kStartSeconds;
        if (held_ < start) {
            return Taken::Nothing;
        }
        if (held_ > start + kStartSurplusSeconds) {
            skip(static_cast<size_t>((held_ - start - kStartSurplusSeconds * 0.5) * rate));
        }
        pieceRate_ = sampleRate_;
        lowest_ = kMaxStoredSeconds;
        watched_ = 0.0;
        trim_ = 0.0;
        carry_ = 0.0;
        wanted = (seconds + RateMatcher::kTargetFillSeconds + 0.002) * rate;
    } else {
        steer(held_ - seconds, seconds);
    }
    carry_ += wanted;
    const double whole = std::floor(carry_);
    carry_ -= whole;
    const size_t taken = std::min(static_cast<size_t>(whole), storedFrames());
    const auto from = stored_.begin() + static_cast<std::ptrdiff_t>(head_ * 2);
    piece_.assign(from, from + static_cast<std::ptrdiff_t>(taken * 2));
    drop(taken);
    return first ? Taken::First : Taken::More;
}

void SoundCushion::pullPiece(size_t frames, float* stereo) {
    const bool sounded = playing_;
    const Taken taken = take(frames);
    if (taken == Taken::Nothing && !sounded) {
        return;
    }
    if (taken == Taken::First) {
        matcher_.configure(pieceRate_, kLiveSoundRate, 2);
        matcher_.reset();
    }
    if (taken != Taken::Nothing) {
        matcher_.push(piece_.data(), piece_.size() / 2);
    }
    const size_t made = matcher_.pull(frames, made_);
    playing_ = taken != Taken::Nothing && made == frames;
    if (!playing_) {
        const size_t ramp = std::min(kRampFrames, made);
        for (size_t i = 0; i < ramp; ++i) {
            const float share = static_cast<float>(i) / static_cast<float>(ramp);
            made_[(made - 1 - i) * 2] *= share;
            made_[(made - 1 - i) * 2 + 1] *= share;
        }
    }
    if (taken == Taken::First) {
        const size_t ramp = std::min(kRampFrames, frames);
        for (size_t i = 0; i < ramp; ++i) {
            const float share = static_cast<float>(i) / static_cast<float>(ramp);
            made_[i * 2] *= share;
            made_[i * 2 + 1] *= share;
        }
    }
    if (!playing_ && taken != Taken::Nothing) {
        reserve_ = std::min(reserve_ + kReserveStepSeconds, kMaxReserveSeconds);
        ++dryRuns_;
    }
    std::copy_n(made_.begin(), frames * 2, stereo);
}

void SoundCushion::pull(size_t frames, std::vector<float>& stereo) {
    stereo.assign(frames * 2, 0.0f);
    for (size_t done = 0; done < frames; done += kPieceFrames) {
        pullPiece(std::min(kPieceFrames, frames - done), stereo.data() + done * 2);
    }
}

void LiveSoundFeed::restartCushions() {
    for (const std::shared_ptr<SoundCushion>& cushion : cushions_) {
        cushion->restart();
    }
}

void LiveSoundFeed::takeOver(const void* capture) {
    std::lock_guard<std::mutex> lock(mutex_);
    capture_ = capture;
    state_.store(LiveSoundState::Closed);
    restartCushions();
}

void LiveSoundFeed::report(const void* capture, LiveSoundState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (capture_ == nullptr && state != LiveSoundState::Closed) {
        capture_ = capture;
    }
    if (capture_ != capture || state_.load() == state) {
        return;
    }
    state_.store(state);
    restartCushions();
}

void LiveSoundFeed::push(const void* capture, const float* stereo, size_t frames, int sampleRate) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (capture_ != capture) {
        return;
    }
    for (const std::shared_ptr<SoundCushion>& cushion : cushions_) {
        cushion->push(stereo, frames, sampleRate);
    }
}

void LiveSoundFeed::release(const void* capture) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (capture_ != capture) {
        return;
    }
    capture_ = nullptr;
    state_.store(LiveSoundState::Closed);
    restartCushions();
}

void LiveSoundFeed::attach(const std::shared_ptr<SoundCushion>& cushion) {
    std::lock_guard<std::mutex> lock(mutex_);
    cushions_.push_back(cushion);
    listeners_.store(static_cast<int>(cushions_.size()));
}

void LiveSoundFeed::detach(const std::shared_ptr<SoundCushion>& cushion) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::erase(cushions_, cushion);
    listeners_.store(static_cast<int>(cushions_.size()));
}

std::shared_ptr<LiveSoundFeed> LiveSoundBoard::knownFeed(const std::string& address) {
    if (address.empty()) {
        return nullptr;
    }
    std::erase_if(known_, [](const auto& entry) { return entry.second.expired(); });
    std::weak_ptr<LiveSoundFeed>& known = known_[address];
    std::shared_ptr<LiveSoundFeed> feed = known.lock();
    if (!feed) {
        feed = std::make_shared<LiveSoundFeed>();
        known = feed;
    }
    return feed;
}

void LiveSoundBoard::offerFeeds() {
    const auto offered = [this](size_t slot) { return listeners_[slot] > 0 || (listeners_[kLiveSoundDj] > 0 && (lineUp_[slot] || static_cast<int>(slot) == playing_)); };
    for (const std::shared_ptr<LiveSoundFeed>& feed : feeds_) {
        bool any = false;
        for (size_t slot = 0; slot < feeds_.size(); ++slot) {
            any = any || (feeds_[slot] == feed && offered(slot));
        }
        if (feed) {
            feed->offer(any);
        }
    }
}

void LiveSoundBoard::setAddresses(const std::array<std::string, kLiveSoundSlots>& addresses) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (addresses == addresses_) {
        return;
    }
    for (size_t slot = 0; slot < feeds_.size(); ++slot) {
        if (addresses[slot] == addresses_[slot]) {
            continue;
        }
        if (feeds_[slot]) {
            feeds_[slot]->offer(false);
        }
        feeds_[slot] = knownFeed(addresses[slot]);
    }
    addresses_ = addresses;
    offerFeeds();
}

void LiveSoundBoard::setDjs(int playing, const std::array<bool, kLiveSoundSlots>& lineUp) {
    std::lock_guard<std::mutex> lock(mutex_);
    playing = playing >= 0 && playing < kLiveSoundSlots ? playing : -1;
    if (playing == playing_ && lineUp == lineUp_) {
        return;
    }
    playing_ = playing;
    lineUp_ = lineUp;
    offerFeeds();
}

int LiveSoundBoard::playingDj() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return playing_;
}

std::shared_ptr<LiveSoundFeed> LiveSoundBoard::feedFor(const std::string& address) {
    std::lock_guard<std::mutex> lock(mutex_);
    return knownFeed(address);
}

std::shared_ptr<LiveSoundFeed> LiveSoundBoard::feedOf(int source) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const int slot = source == kLiveSoundDj ? playing_ : source;
    return slot >= 0 && slot < kLiveSoundSlots ? feeds_[static_cast<size_t>(slot)] : nullptr;
}

LiveSoundState LiveSoundBoard::state(int source) const {
    const std::shared_ptr<LiveSoundFeed> feed = feedOf(source);
    return feed ? feed->state() : LiveSoundState::Closed;
}

bool LiveSoundBoard::wanted(int slot) const {
    const std::shared_ptr<LiveSoundFeed> feed = feedOf(slot);
    return feed && feed->wanted();
}

void LiveSoundBoard::addListener(int source) {
    std::lock_guard<std::mutex> lock(mutex_);
    ++listeners_[static_cast<size_t>(std::clamp(source, 0, kLiveSoundDj))];
    offerFeeds();
}

void LiveSoundBoard::removeListener(int source) {
    std::lock_guard<std::mutex> lock(mutex_);
    --listeners_[static_cast<size_t>(std::clamp(source, 0, kLiveSoundDj))];
    offerFeeds();
}

LiveSoundBoard& liveSound() {
    static LiveSoundBoard board;
    return board;
}

namespace {

class LiveSoundInput final : public AudioInput {
public:
    LiveSoundInput(LiveSoundBoard& board, double (*clock)()) : board_(board), clock_(clock != nullptr ? clock : &steadySeconds) {}
    ~LiveSoundInput() override { stop(); }

    std::vector<AudioDevice> listDevices() override { return {}; }

    bool start(const std::string& id, std::string& error) override {
        stop();
        source_ = liveSoundFromId(id);
        if (source_ < 0) {
            error = "The audio device could not be opened";
            return false;
        }
        board_.addListener(source_);
        now_ = listenTo(board_.feedOf(source_));
        drainedAt_ = clock_();
        carry_ = 0.0;
        return true;
    }

    void stop() override {
        if (source_ < 0) {
            return;
        }
        leave(now_);
        leave(next_);
        board_.removeListener(std::exchange(source_, -1));
    }

    bool running() const override { return source_ >= 0; }
    bool waiting() const override { return !now_.playing(); }
    int sampleRate() const override { return kLiveSoundRate; }

    void drain(std::vector<float>& stereo) override {
        stereo.clear();
        if (source_ < 0) {
            return;
        }
        const double time = clock_();
        const double elapsed = std::clamp(time - drainedAt_, 0.0, kLongestDrain);
        drainedAt_ = time;
        const bool handover = follow(time);
        if (!now_.playing()) {
            carry_ = 0.0;
            return;
        }
        carry_ += elapsed * static_cast<double>(kLiveSoundRate);
        const double whole = std::floor(carry_);
        carry_ -= whole;
        const size_t frames = static_cast<size_t>(whole);
        now_.cushion->pull(frames, stereo);
        if (handover) {
            next_.cushion->pull(frames, other_);
            for (size_t i = 0; i < frames; ++i) {
                const float share = static_cast<float>(i + 1) / static_cast<float>(frames);
                for (size_t side = 0; side < 2; ++side) {
                    float& sample = stereo[i * 2 + side];
                    sample = sample * (1.0f - share) + other_[i * 2 + side] * share;
                }
            }
            leave(now_);
            now_ = std::exchange(next_, Listening());
        }
    }

private:
    struct Listening {
        std::shared_ptr<LiveSoundFeed> feed;
        std::shared_ptr<SoundCushion> cushion;

        bool playing() const { return feed && feed->state() == LiveSoundState::Playing; }
    };

    static Listening listenTo(const std::shared_ptr<LiveSoundFeed>& feed) {
        Listening listening{feed, std::make_shared<SoundCushion>()};
        if (feed) {
            feed->attach(listening.cushion);
        }
        return listening;
    }

    static void leave(Listening& listening) {
        if (listening.feed) {
            listening.feed->detach(listening.cushion);
        }
        listening = Listening();
    }

    bool follow(double time) {
        const std::shared_ptr<LiveSoundFeed> wanted = board_.feedOf(source_);
        if (wanted == now_.feed) {
            leave(next_);
            return false;
        }
        if (next_.cushion == nullptr || next_.feed != wanted) {
            leave(next_);
            next_ = listenTo(wanted);
            nextSince_ = time;
        }
        if (!now_.playing()) {
            leave(now_);
            now_ = std::exchange(next_, Listening());
            return false;
        }
        return next_.cushion->ready() || time - nextSince_ > kLongestHandover;
    }

    LiveSoundBoard& board_;
    double (*clock_)();
    int source_ = -1;
    Listening now_;
    Listening next_;
    double nextSince_ = 0.0;
    double drainedAt_ = 0.0;
    double carry_ = 0.0;
    std::vector<float> other_;
};

}

std::unique_ptr<AudioInput> createLiveSoundInput(LiveSoundBoard& board, double (*clock)()) {
    return std::make_unique<LiveSoundInput>(board, clock);
}

}
