#include "core/dmx_input.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace nvj {

namespace {

constexpr size_t kSacnHeader = 126;
constexpr double kRateWindow = 1.0;

int word(const std::uint8_t* data, size_t at) {
    return (data[at] << 8) | data[at + 1];
}

bool newerSequence(int previous, int next) {
    if (previous < 0) {
        return true;
    }
    int difference = (next - previous) & 0xff;
    if (difference >= 128) {
        difference -= 256;
    }
    return difference > 0 || difference <= -20;
}

bool readNumber(const std::string& text, size_t& at, int& value) {
    if (at >= text.size() || text[at] < '0' || text[at] > '9') {
        return false;
    }
    value = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        value = std::min(value * 10 + (text[at] - '0'), 10000);
        ++at;
    }
    return true;
}

std::uint8_t scaled(std::uint8_t value, float factor) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(static_cast<float>(value) * factor), 0l, 255l));
}

}

bool parseSacn(const std::uint8_t* data, size_t size, SacnFrame& frame) {
    if (data == nullptr || size < kSacnHeader) {
        return false;
    }
    static constexpr char kIdentifier[13] = "ASC-E1.17\0\0\0";
    if (word(data, 0) != 0x0010 || word(data, 2) != 0 || std::memcmp(data + 4, kIdentifier, 12) != 0) {
        return false;
    }
    if (word(data, 18) != 0 || word(data, 20) != 4 || word(data, 40) != 0 || word(data, 42) != 2) {
        return false;
    }
    if (data[117] != 0x02 || data[118] != 0xa1 || word(data, 119) != 0 || word(data, 121) != 1) {
        return false;
    }
    const int count = word(data, 123);
    if (count < 1 || count > kDmxChannels + 1 || static_cast<size_t>(count - 1) > size - kSacnHeader || data[125] != 0) {
        return false;
    }
    std::memcpy(frame.cid.data(), data + 22, frame.cid.size());
    size_t nameLength = 0;
    while (nameLength < 64 && data[44 + nameLength] != 0) {
        ++nameLength;
    }
    frame.name.clear();
    for (size_t i = 0; i < nameLength; ++i) {
        const std::uint8_t c = data[44 + i];
        frame.name.push_back(c >= 0x20 && c < 0x7f ? static_cast<char>(c) : '?');
    }
    frame.priority = std::min<int>(data[108], 200);
    frame.sequence = data[111];
    frame.preview = (data[112] & 0x80) != 0;
    frame.terminated = (data[112] & 0x40) != 0;
    frame.universe = word(data, 113);
    frame.data = data + kSacnHeader;
    frame.length = count - 1;
    return frame.universe >= 1 && frame.universe <= 63999;
}

bool parseChannelSet(const std::string& text, DmxChannelSet& set) {
    DmxChannelSet result;
    size_t at = 0;
    bool any = false;
    while (at < text.size()) {
        const char c = text[at];
        if (c == ' ' || c == ',' || c == ';') {
            ++at;
            continue;
        }
        int first = 0;
        if (!readNumber(text, at, first) || first < 1 || first > kDmxChannels) {
            return false;
        }
        int last = first;
        int step = 1;
        if (at < text.size() && text[at] == '-') {
            ++at;
            if (!readNumber(text, at, last) || last < first || last > kDmxChannels) {
                return false;
            }
        }
        if (at < text.size() && text[at] == '/') {
            ++at;
            if (!readNumber(text, at, step) || step < 1) {
                return false;
            }
            const int width = last - first;
            for (int start = first; start <= kDmxChannels; start += step) {
                for (int channel = start; channel <= std::min(start + width, kDmxChannels); ++channel) {
                    result.set(static_cast<size_t>(channel - 1));
                }
            }
        } else {
            for (int channel = first; channel <= last; ++channel) {
                result.set(static_cast<size_t>(channel - 1));
            }
        }
        if (at < text.size() && text[at] != ' ' && text[at] != ',' && text[at] != ';') {
            return false;
        }
        any = true;
    }
    if (!any) {
        result.set();
    }
    set = result;
    return true;
}

bool DmxInputTable::store(const DmxPacket& packet, double now) {
    if (packet.data == nullptr && !packet.terminated) {
        return false;
    }
    auto found = std::find_if(universes_.begin(), universes_.end(), [&packet](const DmxLiveUniverse& entry) { return entry.kind == packet.kind && entry.universe == packet.universe; });
    if (found == universes_.end()) {
        if (packet.terminated) {
            return false;
        }
        if (universes_.size() >= kMaxLiveUniverses) {
            const bool wanted = preferred(packet.kind, packet.universe);
            const auto victim = std::find_if(universes_.begin(), universes_.end(), [this, now, wanted](const DmxLiveUniverse& entry) { return !preferred(entry.kind, entry.universe) && (wanted || now - entry.seen > kDmxUniverseTimeout); });
            if (victim == universes_.end()) {
                ++ignored_;
                return false;
            }
            universes_.erase(victim);
        }
        DmxLiveUniverse fresh;
        fresh.kind = packet.kind;
        fresh.universe = packet.universe;
        const auto place = std::find_if(universes_.begin(), universes_.end(), [&fresh](const DmxLiveUniverse& entry) { return entry.kind > fresh.kind || (entry.kind == fresh.kind && entry.universe > fresh.universe); });
        found = universes_.insert(place, fresh);
    }
    DmxLiveUniverse& universe = *found;
    auto source = std::find_if(universe.sources.begin(), universe.sources.end(), [&packet](const DmxLiveSource& entry) { return entry.source == packet.source; });
    if (packet.terminated) {
        if (source == universe.sources.end()) {
            return false;
        }
        const std::array<std::uint8_t, kDmxChannels> last = universe.data;
        universe.sources.erase(source);
        merge(universe);
        if (universe.sources.empty()) {
            universe.data = last;
            universe.ended = true;
        }
        return true;
    }
    if (source == universe.sources.end()) {
        if (universe.sources.size() >= kMaxUniverseSources) {
            const auto oldest = std::min_element(universe.sources.begin(), universe.sources.end(), [](const DmxLiveSource& a, const DmxLiveSource& b) { return a.seen < b.seen; });
            if (now - oldest->seen < kDmxSourceTimeout) {
                ++ignored_;
                return false;
            }
            universe.sources.erase(oldest);
        }
        universe.sources.emplace_back();
        source = universe.sources.end() - 1;
        source->source = packet.source;
    } else if (packet.kind == DmxInputKind::Sacn && now - source->seen < kDmxSourceTimeout && !newerSequence(source->sequence, packet.sequence)) {
        ++ignored_;
        return false;
    }
    source->name = packet.name;
    source->priority = packet.priority;
    source->sequence = packet.sequence;
    source->seen = now;
    source->length = std::clamp(packet.length, 0, kDmxChannels);
    source->data.fill(0);
    std::memcpy(source->data.data(), packet.data, static_cast<size_t>(source->length));
    universe.seen = now;
    universe.ended = false;
    ++universe.packets;
    ++universe.counted;
    std::erase_if(universe.sources, [now](const DmxLiveSource& entry) { return now - entry.seen > kDmxSourceTimeout; });
    merge(universe);
    return true;
}

void DmxInputTable::prefer(DmxInputKind kind, std::vector<int> universes) {
    (kind == DmxInputKind::Sacn ? preferredSacn_ : preferredArtnet_) = std::move(universes);
}

bool DmxInputTable::preferred(DmxInputKind kind, int universe) const {
    const std::vector<int>& list = kind == DmxInputKind::Sacn ? preferredSacn_ : preferredArtnet_;
    return std::find(list.begin(), list.end(), universe) != list.end();
}

void DmxInputTable::merge(DmxLiveUniverse& universe) const {
    int highest = -1;
    for (const DmxLiveSource& source : universe.sources) {
        highest = std::max(highest, source.priority);
    }
    universe.data.fill(0);
    for (const DmxLiveSource& source : universe.sources) {
        if (source.priority != highest) {
            continue;
        }
        for (size_t c = 0; c < universe.data.size(); ++c) {
            universe.data[c] = std::max(universe.data[c], source.data[c]);
        }
    }
}

void DmxInputTable::update(double now) {
    if (rateFrom_ < 0.0 || now < rateFrom_) {
        rateFrom_ = now;
        return;
    }
    const double span = now - rateFrom_;
    if (span < kRateWindow) {
        return;
    }
    rateFrom_ = now;
    for (DmxLiveUniverse& universe : universes_) {
        universe.rate = static_cast<float>(static_cast<double>(universe.counted) / span);
        universe.counted = 0;
    }
}

void DmxInputTable::clear() {
    universes_.clear();
    ignored_ = 0;
    rateFrom_ = -1.0;
}

const DmxLiveUniverse* DmxInputTable::find(DmxInputKind kind, int universe) const {
    for (const DmxLiveUniverse& entry : universes_) {
        if (entry.kind == kind && entry.universe == universe) {
            return &entry;
        }
    }
    return nullptr;
}

int DmxInputMixer::inputUniverse(const DmxInputConfig& config, int index) {
    return (config.kind == DmxInputKind::Sacn ? config.sacnFirst : config.artnetFirst) + index;
}

void DmxInputMixer::configure(const DmxInputConfig& config) {
    if (config == config_) {
        return;
    }
    if (config.kind != config_.kind || config.artnetFirst != config_.artnetFirst || config.sacnFirst != config_.sacnFirst) {
        reset();
    }
    config_ = config;
    if (!parseChannelSet(config_.followers, followers_)) {
        followers_.set();
    }
}

void DmxInputMixer::reset() {
    feeds_.fill(Feed{});
}

void DmxInputMixer::update(double now, const DmxInputTable* table) {
    for (int u = 0; u < kDmxUniverses; ++u) {
        Feed& feed = feeds_[static_cast<size_t>(u)];
        if (config_.kind == DmxInputKind::Off || config_.feeds[static_cast<size_t>(u)] == DmxFeed::Own || table == nullptr) {
            feed = Feed{};
            continue;
        }
        const DmxLiveUniverse* live = table->find(config_.kind, inputUniverse(config_, u));
        if (live != nullptr && !live->ended && now - live->seen <= static_cast<double>(config_.lossSeconds)) {
            feed.state = DmxFeedState::Live;
            feed.gain = 1.0f;
            feed.lostAt = -1.0;
            feed.data = live->data;
            continue;
        }
        if (feed.state == DmxFeedState::Off || feed.state == DmxFeedState::Waiting) {
            feed.state = DmxFeedState::Waiting;
            feed.gain = 0.0f;
            continue;
        }
        if (config_.loss == DmxLoss::Hold) {
            if (feed.state != DmxFeedState::Dark) {
                feed.state = DmxFeedState::Holding;
                feed.gain = 1.0f;
            }
            feed.lostAt = -1.0;
            continue;
        }
        if (feed.lostAt < 0.0) {
            feed.lostAt = now;
        }
        const double fade = static_cast<double>(config_.fadeSeconds);
        const double passed = now - feed.lostAt;
        feed.gain = fade > 0.0 && passed < fade ? static_cast<float>(1.0 - passed / fade) : 0.0f;
        feed.state = feed.gain > 0.0f ? DmxFeedState::Fading : DmxFeedState::Dark;
    }
}

bool DmxInputMixer::present(int index) const {
    const DmxFeedState state = feeds_[static_cast<size_t>(index)].state;
    return state != DmxFeedState::Off && state != DmxFeedState::Waiting;
}

void DmxInputMixer::apply(const DmxUniverses& own, float level, bool dark, DmxUniverses& out) const {
    out = own;
    if (config_.kind == DmxInputKind::Off) {
        return;
    }
    const float light = dark ? 0.0f : std::clamp(level, 0.0f, 1.0f);
    for (size_t u = 0; u < out.size(); ++u) {
        const DmxFeed mode = config_.feeds[u];
        if (mode == DmxFeed::Own) {
            continue;
        }
        const Feed& feed = feeds_[u];
        for (size_t c = 0; c < out[u].size(); ++c) {
            const float factor = followers_[c] ? feed.gain * light : 1.0f;
            const std::uint8_t value = factor >= 1.0f ? feed.data[c] : scaled(feed.data[c], factor);
            out[u][c] = mode == DmxFeed::Input ? value : std::max(out[u][c], value);
        }
    }
}

}
