#include "core/fixture_library.hpp"

#include "core/json_field.hpp"
#include "core/log.hpp"
#include "core/recovery.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

const char* const kRoleNames[kChannelRoleCount] = {"red", "green", "blue", "white", "intensity", "fixed", "off", "cyan", "magenta", "yellow", "amber", "luminance"};

PersonalityChannel channel(ChannelRole role, int value = 0) {
    PersonalityChannel entry;
    entry.role = role;
    entry.value = value;
    return entry;
}

Personality make(const char* name, std::vector<PersonalityChannel> channels) {
    Personality personality;
    personality.name = name;
    personality.channels = std::move(channels);
    return personality;
}

std::vector<Personality> buildBuiltins() {
    using R = ChannelRole;
    std::vector<Personality> list;
    list.push_back(make("RGB", {channel(R::Red), channel(R::Green), channel(R::Blue)}));
    list.push_back(make("RBG", {channel(R::Red), channel(R::Blue), channel(R::Green)}));
    list.push_back(make("GRB", {channel(R::Green), channel(R::Red), channel(R::Blue)}));
    list.push_back(make("GBR", {channel(R::Green), channel(R::Blue), channel(R::Red)}));
    list.push_back(make("BRG", {channel(R::Blue), channel(R::Red), channel(R::Green)}));
    list.push_back(make("BGR", {channel(R::Blue), channel(R::Green), channel(R::Red)}));
    list.push_back(make("RGBW", {channel(R::Red), channel(R::Green), channel(R::Blue), channel(R::White)}));
    list.push_back(make("GRBW", {channel(R::Green), channel(R::Red), channel(R::Blue), channel(R::White)}));
    list.push_back(make("Dimmer RGB", {channel(R::Intensity), channel(R::Red), channel(R::Green), channel(R::Blue)}));
    list.push_back(make("RGB Dimmer", {channel(R::Red), channel(R::Green), channel(R::Blue), channel(R::Intensity)}));
    list.push_back(make("RGBW Dimmer", {channel(R::Red), channel(R::Green), channel(R::Blue), channel(R::White), channel(R::Intensity)}));
    list.push_back(make("Dimmer", {channel(R::Intensity)}));
    return list;
}

std::string trimmed(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string cutUtf8(const std::string& text, size_t limit) {
    if (text.size() <= limit) {
        return text;
    }
    size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    return text.substr(0, end);
}

bool nameTaken(const std::vector<Personality>& list, const std::string& name) {
    return std::any_of(list.begin(), list.end(), [&](const Personality& entry) { return entry.name == name; });
}

}

const char* channelRoleName(ChannelRole role) {
    const int index = static_cast<int>(role);
    return index >= 0 && index < kChannelRoleCount ? kRoleNames[index] : kRoleNames[0];
}

bool channelRoleFromName(const std::string& name, ChannelRole& role) {
    for (int i = 0; i < kChannelRoleCount; ++i) {
        if (name == kRoleNames[i]) {
            role = static_cast<ChannelRole>(i);
            return true;
        }
    }
    return false;
}

bool personalityNameValid(const std::string& name) {
    if (name.empty() || name.size() > kPersonalityMaxNameLength || name != trimmed(name)) {
        return false;
    }
    return std::none_of(name.begin(), name.end(), [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return u < 0x20 || u == 0x7f;
    });
}

void normalizePersonality(Personality& personality) {
    std::string clean;
    for (const char c : personality.name) {
        const unsigned char u = static_cast<unsigned char>(c);
        clean.push_back(u < 0x20 || u == 0x7f ? ' ' : c);
    }
    personality.name = trimmed(cutUtf8(trimmed(clean), kPersonalityMaxNameLength));
    if (personality.channels.size() > static_cast<size_t>(kPersonalityMaxChannels)) {
        personality.channels.resize(static_cast<size_t>(kPersonalityMaxChannels));
    }
    for (PersonalityChannel& entry : personality.channels) {
        const int role = static_cast<int>(entry.role);
        if (role < 0 || role >= kChannelRoleCount) {
            entry.role = ChannelRole::Off;
        }
        entry.value = entry.role == ChannelRole::Fixed ? std::clamp(entry.value, 0, 255) : 0;
    }
    personality.gamma = std::isfinite(personality.gamma) ? std::clamp(personality.gamma, kMinFixtureGamma, kMaxFixtureGamma) : 1.0f;
}

bool roleCarriesPicture(ChannelRole role) {
    return role != ChannelRole::Fixed && role != ChannelRole::Off;
}

bool personalityValid(const Personality& personality, std::string& why) {
    if (!personalityNameValid(personality.name)) {
        why = "This is not a usable name";
        return false;
    }
    if (personality.channels.empty() || personality.channels.size() > static_cast<size_t>(kPersonalityMaxChannels)) {
        why = "A type has 1 to 16 channels";
        return false;
    }
    bool carries = false;
    for (const PersonalityChannel& entry : personality.channels) {
        const int role = static_cast<int>(entry.role);
        if (role < 0 || role >= kChannelRoleCount || entry.value < 0 || entry.value > 255) {
            why = "A channel has a value that is not allowed";
            return false;
        }
        carries = carries || roleCarriesPicture(entry.role);
    }
    if (!carries) {
        why = "A type needs at least one channel that carries the picture";
        return false;
    }
    return true;
}

PersonalityShape personalityShape(const Personality& personality) {
    PersonalityShape shape;
    for (const PersonalityChannel& entry : personality.channels) {
        if (entry.role == ChannelRole::Red || entry.role == ChannelRole::Green || entry.role == ChannelRole::Blue || entry.role == ChannelRole::White || entry.role == ChannelRole::Cyan || entry.role == ChannelRole::Magenta || entry.role == ChannelRole::Yellow || entry.role == ChannelRole::Amber) {
            ++shape.colour;
        }
        shape.white = shape.white || entry.role == ChannelRole::White;
        shape.intensity = shape.intensity || entry.role == ChannelRole::Intensity;
    }
    return shape;
}

const std::vector<Personality>& builtinPersonalities() {
    static const std::vector<Personality> list = buildBuiltins();
    return list;
}

const Personality* findBuiltinPersonality(const std::string& name) {
    for (const Personality& entry : builtinPersonalities()) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

bool isBuiltinPersonalityName(const std::string& name) {
    return findBuiltinPersonality(name) != nullptr;
}

std::string uniquePersonalityName(const std::vector<Personality>& existing, const std::string& wanted) {
    std::string base = cutUtf8(trimmed(wanted), kPersonalityMaxNameLength - 6);
    if (base.empty()) {
        base = "Fixture";
    }
    if (!nameTaken(existing, base) && !isBuiltinPersonalityName(base)) {
        return base;
    }
    for (int n = 2; n < 1000; ++n) {
        const std::string candidate = base + " " + std::to_string(n);
        if (!nameTaken(existing, candidate) && !isBuiltinPersonalityName(candidate)) {
            return candidate;
        }
    }
    return base;
}

Json personalityToJson(const Personality& personality) {
    Json item;
    item["name"] = personality.name;
    Json list = Json::array();
    for (const PersonalityChannel& entry : personality.channels) {
        Json channelItem;
        channelItem["role"] = channelRoleName(entry.role);
        if (entry.role == ChannelRole::Fixed) {
            channelItem["value"] = entry.value;
        }
        list.push_back(std::move(channelItem));
    }
    item["channels"] = std::move(list);
    if (personality.gamma != 1.0f) {
        item["gamma"] = personality.gamma;
    }
    return item;
}

bool personalityFromJson(const Json& item, Personality& personality) {
    if (!item.is_object()) {
        return false;
    }
    const auto name = item.find("name");
    const auto channels = item.find("channels");
    if (name == item.end() || !name->is_string() || channels == item.end() || !channels->is_array()) {
        return false;
    }
    if (channels->empty() || channels->size() > static_cast<size_t>(kPersonalityMaxChannels)) {
        return false;
    }
    Personality result;
    result.name = name->get<std::string>();
    for (const Json& entry : *channels) {
        if (!entry.is_object()) {
            return false;
        }
        const auto role = entry.find("role");
        if (role == entry.end() || !role->is_string()) {
            return false;
        }
        PersonalityChannel parsed;
        if (!channelRoleFromName(role->get<std::string>(), parsed.role)) {
            return false;
        }
        const auto value = entry.find("value");
        if (value != entry.end()) {
            if (!value->is_number_integer()) {
                return false;
            }
            const long long number = value->get<long long>();
            if (number < 0 || number > 255) {
                return false;
            }
            parsed.value = parsed.role == ChannelRole::Fixed ? static_cast<int>(number) : 0;
        }
        result.channels.push_back(parsed);
    }
    const auto gamma = item.find("gamma");
    if (gamma != item.end() && gamma->is_number()) {
        const float value = gamma->get<float>();
        result.gamma = std::isfinite(value) ? std::clamp(value, kMinFixtureGamma, kMaxFixtureGamma) : 1.0f;
    }
    std::string why;
    if (!personalityValid(result, why)) {
        return false;
    }
    personality = std::move(result);
    return true;
}

std::string libraryToJson(const std::vector<Personality>& personalities) {
    Json doc;
    doc["format"] = kLibraryFormat;
    doc["version"] = kLibraryVersion;
    Json list = Json::array();
    for (const Personality& entry : personalities) {
        list.push_back(personalityToJson(entry));
    }
    doc["personalities"] = std::move(list);
    return doc.dump(2, ' ', false, Json::error_handler_t::replace);
}

bool libraryFromJson(const std::string& text, std::vector<Personality>& personalities, int& skipped, std::string& error) {
    skipped = 0;
    if (text.size() > kLibraryMaxFileBytes) {
        error = "The fixture library is too large";
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || field::text(doc, "format") != kLibraryFormat) {
        error = "This is not a fixture library";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() < 1) {
        error = "The fixture library has no valid version";
        return false;
    }
    if (version->get<int>() > kLibraryVersion) {
        error = "The fixture library was written by a newer version of NyrexVJ";
        return false;
    }
    const auto list = doc.find("personalities");
    if (list == doc.end() || !list->is_array()) {
        error = "The fixture library has no list of personalities";
        return false;
    }
    if (list->size() > kLibraryMaxPersonalities) {
        error = "The fixture library has too many personalities";
        return false;
    }
    std::vector<Personality> result;
    for (const Json& item : *list) {
        Personality parsed;
        if (!personalityFromJson(item, parsed) || nameTaken(result, parsed.name) || isBuiltinPersonalityName(parsed.name)) {
            ++skipped;
            continue;
        }
        result.push_back(std::move(parsed));
    }
    personalities = std::move(result);
    return true;
}

std::filesystem::path fixtureLibraryPath() {
    return std::filesystem::path(userDataDir()) / "fixtures.json";
}

bool loadFixtureLibrary(std::vector<Personality>& personalities, int& skipped, bool& damaged) {
    damaged = false;
    skipped = 0;
    std::error_code ec;
    const auto size = std::filesystem::file_size(fixtureLibraryPath(), ec);
    if (ec) {
        return false;
    }
    std::string text;
    std::string error;
    std::vector<Personality> parsed;
    const bool readable = size <= kLibraryMaxFileBytes && readWholeFile(fixtureLibraryPath(), text);
    if (!readable || !libraryFromJson(text, parsed, skipped, error)) {
        damaged = true;
        std::filesystem::path copy = fixtureLibraryPath();
        copy += ".damaged";
        std::filesystem::copy_file(fixtureLibraryPath(), copy, std::filesystem::copy_options::overwrite_existing, ec);
        return false;
    }
    personalities = std::move(parsed);
    return true;
}

bool saveFixtureLibrary(const std::vector<Personality>& personalities) {
    return writeFileAtomic(fixtureLibraryPath(), libraryToJson(personalities));
}

}
