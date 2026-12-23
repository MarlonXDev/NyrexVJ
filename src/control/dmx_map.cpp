#include "control/dmx_map.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

int lastChannel(const DmxBinding& binding) {
    return binding.channel + (binding.wide ? 1 : 0);
}

bool overlaps(const DmxBinding& a, const DmxBinding& b) {
    return a.universe == b.universe && a.channel <= lastChannel(b) && b.channel <= lastChannel(a);
}

bool sameRange(const DmxBinding& a, const DmxBinding& b) {
    return a.universe == b.universe && a.channel == b.channel && a.wide == b.wide;
}

std::string lowered(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool endsWith(const std::string& text, const std::string& tail) {
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

}

bool parseArtDmx(const std::uint8_t* data, size_t size, ArtDmxFrame& frame) {
    if (data == nullptr || size < 20) {
        return false;
    }
    if (std::memcmp(data, "Art-Net", 8) != 0 || data[8] != 0x00 || data[9] != 0x50) {
        return false;
    }
    const int version = (data[10] << 8) | data[11];
    if (version < 14) {
        return false;
    }
    const int length = (data[16] << 8) | data[17];
    if (length < 2 || length > kDmxInChannels || static_cast<size_t>(length) > size - 18) {
        return false;
    }
    frame.sequence = data[12];
    frame.universe = data[14] | ((data[15] & 0x7f) << 8);
    frame.length = length;
    frame.data = data + 18;
    return true;
}

bool isArtPoll(const std::uint8_t* data, size_t size) {
    return data != nullptr && size >= 14 && std::memcmp(data, "Art-Net", 8) == 0 && data[8] == 0x00 && data[9] == 0x20;
}

std::vector<std::uint8_t> buildArtPollReply(std::uint32_t ip, const std::string& shortName, const std::string& longName, const std::vector<int>& universes, int page) {
    std::vector<std::uint8_t> reply(239, 0);
    const auto putAddress = [&reply, ip](size_t at) {
        for (int i = 0; i < 4; ++i) {
            reply[at + static_cast<size_t>(i)] = static_cast<std::uint8_t>((ip >> (24 - 8 * i)) & 0xff);
        }
    };
    std::memcpy(reply.data(), "Art-Net", 8);
    reply[8] = 0x00;
    reply[9] = 0x21;
    putAddress(10);
    reply[14] = 0x36;
    reply[15] = 0x19;
    const int first = universes.empty() ? 0 : std::clamp(universes.front(), 0, kDmxInMaxUniverse);
    reply[18] = static_cast<std::uint8_t>((first >> 8) & 0x7f);
    reply[19] = static_cast<std::uint8_t>((first >> 4) & 0x0f);
    reply[23] = 0xd0;
    const auto put = [&](size_t at, size_t room, const std::string& text) {
        const size_t count = std::min(text.size(), room - 1);
        std::memcpy(reply.data() + at, text.data(), count);
    };
    put(26, 18, shortName);
    put(44, 64, longName);
    put(108, 64, "#0001 [0000] NyrexVJ ready");
    const size_t ports = std::min<size_t>(universes.size(), 4);
    reply[173] = static_cast<std::uint8_t>(ports);
    for (size_t i = 0; i < ports; ++i) {
        reply[174 + i] = 0x80;
        reply[182 + i] = 0x80;
        reply[190 + i] = static_cast<std::uint8_t>(universes[i] & 0x0f);
    }
    reply[200] = 0x00;
    putAddress(207);
    reply[211] = static_cast<std::uint8_t>(std::clamp(page, 1, 255));
    reply[212] = 0x08;
    return reply;
}

std::vector<std::vector<std::uint8_t>> buildArtPollReplies(std::uint32_t ip, const std::string& shortName, const std::string& longName, const std::vector<int>& universes) {
    std::vector<int> sorted = universes;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    std::vector<std::vector<std::uint8_t>> replies;
    std::vector<int> group;
    const auto close = [&]() {
        replies.push_back(buildArtPollReply(ip, shortName, longName, group, static_cast<int>(replies.size()) + 1));
        group.clear();
    };
    for (const int universe : sorted) {
        if (universe < 0 || universe > kDmxInMaxUniverse) {
            continue;
        }
        if (!group.empty() && (group.size() >= 4 || (group.front() >> 4) != (universe >> 4))) {
            close();
        }
        group.push_back(universe);
    }
    if (!group.empty() || replies.empty()) {
        close();
    }
    return replies;
}

bool DmxBank::store(const ArtDmxFrame& frame) {
    if (frame.data == nullptr || frame.length < 1 || frame.length > kDmxInChannels) {
        return false;
    }
    DmxUniverseData* slot = nullptr;
    for (DmxUniverseData& entry : universes_) {
        if (entry.universe == frame.universe) {
            slot = &entry;
            break;
        }
    }
    if (slot == nullptr) {
        if (universes_.size() >= static_cast<size_t>(kDmxInMaxUniverses)) {
            ++ignored_;
            return false;
        }
        universes_.emplace_back();
        slot = &universes_.back();
        slot->universe = frame.universe;
    }
    slot->data.fill(0);
    std::memcpy(slot->data.data(), frame.data, static_cast<size_t>(frame.length));
    slot->length = frame.length;
    return true;
}

const DmxUniverseData* DmxBank::find(int universe) const {
    for (const DmxUniverseData& entry : universes_) {
        if (entry.universe == universe) {
            return &entry;
        }
    }
    return nullptr;
}

void DmxBank::clear() {
    universes_.clear();
    ignored_ = 0;
}

int dmxFirstMovement(const DmxUniverseData* previous, const ArtDmxFrame& frame, int step) {
    if (previous == nullptr || frame.data == nullptr) {
        return 0;
    }
    const int count = std::min(previous->length, frame.length);
    for (int c = 0; c < count; ++c) {
        const int difference = std::abs(static_cast<int>(frame.data[c]) - static_cast<int>(previous->data[static_cast<size_t>(c)]));
        if (difference >= step) {
            return c + 1;
        }
    }
    return 0;
}

int dmxRawValue(const DmxBinding& binding, const ArtDmxFrame& frame) {
    if (frame.data == nullptr || binding.channel < 1 || lastChannel(binding) > frame.length) {
        return -1;
    }
    const int high = frame.data[binding.channel - 1];
    if (!binding.wide) {
        return high;
    }
    return (high << 8) | frame.data[binding.channel];
}

std::vector<char> dmxBlockedBindings(const std::vector<DmxBinding>& bindings) {
    std::vector<char> blocked(bindings.size(), 0);
    for (size_t j = 0; j < bindings.size(); ++j) {
        if (!dmxBindingValid(bindings[j])) {
            blocked[j] = 1;
            continue;
        }
        for (size_t i = 0; i < j; ++i) {
            if (blocked[i] == 0 && overlaps(bindings[i], bindings[j]) && !sameRange(bindings[i], bindings[j])) {
                blocked[j] = 1;
                break;
            }
        }
    }
    return blocked;
}

DmxApplyResult applyDmxFrame(const std::vector<DmxBinding>& bindings, const std::vector<char>& blocked, std::vector<int>& last, const ArtDmxFrame& frame, ControlRouter& router) {
    DmxApplyResult result;
    if (last.size() != bindings.size()) {
        last.resize(bindings.size(), -1);
    }
    for (size_t i = 0; i < bindings.size(); ++i) {
        const DmxBinding& binding = bindings[i];
        if (binding.universe != frame.universe || (i < blocked.size() && blocked[i] != 0)) {
            continue;
        }
        const int raw = dmxRawValue(binding, frame);
        if (raw < 0) {
            continue;
        }
        ++result.matched;
        if (last[i] < 0) {
            last[i] = raw;
            continue;
        }
        if (raw == last[i]) {
            continue;
        }
        last[i] = raw;
        const int target = controlTargetIndex(binding.target);
        if (target < 0) {
            continue;
        }
        const float scale = binding.wide ? 65535.0f : 255.0f;
        const float value = binding.low + (binding.high - binding.low) * (static_cast<float>(raw) / scale);
        router.set(target, value, true);
        ++result.changed;
    }
    return result;
}

bool dmxBindingValid(const DmxBinding& binding) {
    if (binding.universe < 0 || binding.universe > kDmxInMaxUniverse) {
        return false;
    }
    if (binding.channel < 1 || binding.channel > kDmxInChannels || lastChannel(binding) > kDmxInChannels) {
        return false;
    }
    if (!std::isfinite(binding.low) || !std::isfinite(binding.high) || binding.low < 0.0f || binding.low > 1.0f || binding.high < 0.0f || binding.high > 1.0f) {
        return false;
    }
    return controlTargetIndex(binding.target) >= 0;
}

std::string describeDmxBinding(const DmxBinding& binding) {
    std::string text = std::to_string(binding.universe) + " / " + std::to_string(binding.channel);
    if (binding.wide) {
        text += "-" + std::to_string(binding.channel + 1);
    }
    return text;
}

std::vector<DmxIssue> dmxBindingIssues(const std::vector<DmxBinding>& bindings, const std::vector<MidiBinding>& midi) {
    std::vector<DmxIssue> issues;
    auto add = [&issues](bool error, int index, const char* text, const std::string& detail) {
        DmxIssue issue;
        issue.error = error;
        issue.binding = index;
        issue.text = text;
        issue.detail = detail;
        issues.push_back(std::move(issue));
    };
    for (size_t j = 0; j < bindings.size(); ++j) {
        const DmxBinding& binding = bindings[j];
        if (!dmxBindingValid(binding)) {
            add(true, static_cast<int>(j), "A mapping is not valid: ", describeDmxBinding(binding));
            continue;
        }
        for (size_t i = 0; i < j; ++i) {
            const DmxBinding& other = bindings[i];
            if (!dmxBindingValid(other)) {
                continue;
            }
            if (sameRange(other, binding)) {
                if (other.target == binding.target) {
                    add(false, static_cast<int>(j), "The same channel is mapped twice to the same control: ", describeDmxBinding(binding));
                } else {
                    add(false, static_cast<int>(j), "One channel drives two controls: ", describeDmxBinding(binding));
                }
            } else if (overlaps(other, binding)) {
                add(true, static_cast<int>(j), "Two mappings use overlapping channels: ", describeDmxBinding(other) + ", " + describeDmxBinding(binding));
            } else if (other.target == binding.target) {
                add(false, static_cast<int>(j), "One control is driven by two channels: ", binding.target);
            }
        }
        for (const MidiBinding& entry : midi) {
            if (entry.target == binding.target) {
                add(false, static_cast<int>(j), "This control is also driven by a MIDI mapping: ", binding.target);
                break;
            }
        }
    }
    return issues;
}

int dmxBlockingBinding(const std::vector<DmxBinding>& bindings, const DmxBinding& candidate, int ignoreIndex) {
    for (size_t i = 0; i < bindings.size(); ++i) {
        if (static_cast<int>(i) == ignoreIndex) {
            continue;
        }
        const DmxBinding& other = bindings[i];
        if (sameRange(other, candidate)) {
            if (other.target == candidate.target) {
                return static_cast<int>(i);
            }
            continue;
        }
        if (overlaps(other, candidate)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool dmxHostIsThisComputer(const std::string& host) {
    const std::string name = lowered(host);
    return name == "localhost" || name == "::1" || name == "0.0.0.0" || name.rfind("127.", 0) == 0;
}

bool dmxHostIsBroadcast(const std::string& host) {
    const std::string name = lowered(host);
    return name == "255.255.255.255" || endsWith(name, ".255");
}

std::vector<DmxIssue> dmxLoopIssues(bool inputEnabled, int inputPort, bool inputRemote, const std::vector<DmxSender>& senders) {
    std::vector<DmxIssue> issues;
    if (!inputEnabled) {
        return issues;
    }
    for (const DmxSender& sender : senders) {
        if (!sender.enabled || sender.port != inputPort) {
            continue;
        }
        DmxIssue issue;
        issue.detail = sender.name;
        if (dmxHostIsThisComputer(sender.host)) {
            issue.error = true;
            issue.text = "This output sends into the DMX input: ";
            issues.push_back(std::move(issue));
        } else if (inputRemote && dmxHostIsBroadcast(sender.host)) {
            issue.error = false;
            issue.text = "This output broadcasts to the port of the DMX input and may reach it: ";
            issues.push_back(std::move(issue));
        }
    }
    return issues;
}

bool dmxHasLoop(const std::vector<DmxIssue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const DmxIssue& issue) { return issue.error; });
}

std::string dmxBindingsToJson(const std::vector<DmxBinding>& bindings) {
    nlohmann::json doc;
    doc["format"] = kDmxInFormat;
    doc["version"] = kDmxInVersion;
    nlohmann::json list = nlohmann::json::array();
    for (const DmxBinding& binding : bindings) {
        nlohmann::json entry;
        entry["universe"] = binding.universe;
        entry["channel"] = binding.channel;
        if (binding.wide) {
            entry["wide"] = true;
        }
        entry["target"] = binding.target;
        entry["low"] = binding.low;
        entry["high"] = binding.high;
        list.push_back(std::move(entry));
    }
    doc["bindings"] = std::move(list);
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool dmxBindingsFromJson(const std::string& text, std::vector<DmxBinding>& bindings, int& skipped, std::string& error) {
    skipped = 0;
    if (text.size() > kDmxInMaxFileBytes) {
        error = "The DMX input file is too large";
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    const auto format = doc.is_object() ? doc.find("format") : doc.end();
    if (!doc.is_object() || format == doc.end() || !format->is_string() || format->get<std::string>() != kDmxInFormat) {
        error = "This is not a DMX input file";
        return false;
    }
    const auto versionField = doc.find("version");
    if (versionField == doc.end() || !versionField->is_number_integer() || versionField->get<int>() < 1) {
        error = "The DMX input file has no valid version";
        return false;
    }
    if (versionField->get<int>() > kDmxInVersion) {
        error = "The DMX input file was written by a newer version of NyrexVJ";
        return false;
    }
    const auto list = doc.find("bindings");
    if (list == doc.end() || !list->is_array()) {
        error = "The DMX input file has no list of mappings";
        return false;
    }
    if (list->size() > kDmxInMaxBindings) {
        error = "The DMX input file has too many mappings";
        return false;
    }
    std::vector<DmxBinding> result;
    for (const nlohmann::json& entry : *list) {
        if (!entry.is_object()) {
            ++skipped;
            continue;
        }
        const auto universe = entry.find("universe");
        const auto channel = entry.find("channel");
        const auto target = entry.find("target");
        if (universe == entry.end() || !universe->is_number_integer() || channel == entry.end() || !channel->is_number_integer() || target == entry.end() || !target->is_string()) {
            ++skipped;
            continue;
        }
        DmxBinding binding;
        binding.universe = universe->get<int>();
        binding.channel = channel->get<int>();
        binding.target = target->get<std::string>();
        const auto wide = entry.find("wide");
        if (wide != entry.end() && wide->is_boolean()) {
            binding.wide = wide->get<bool>();
        }
        const auto low = entry.find("low");
        const auto high = entry.find("high");
        if (low != entry.end() && low->is_number()) {
            binding.low = low->get<float>();
        }
        if (high != entry.end() && high->is_number()) {
            binding.high = high->get<float>();
        }
        if (!dmxBindingValid(binding)) {
            ++skipped;
            continue;
        }
        result.push_back(std::move(binding));
    }
    bindings = std::move(result);
    return true;
}

}
