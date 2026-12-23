#include "core/dj_show.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

constexpr const char* kLibraryFormat = "nyrexvj-dj-show";
constexpr const char* kSetFormat = "nyrexvj-dj-set";
constexpr double kMaxProfileBpm = 400.0;

bool readNumber(const Json& item, const char* key, double low, double high, double& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number()) {
        return false;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value) || value < low || value > high) {
        return false;
    }
    out = value;
    return true;
}

bool readInt(const Json& item, const char* key, int low, int high, int& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number_integer()) {
        return false;
    }
    const long long value = it->get<long long>();
    if (value < low || value > high) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

bool readBool(const Json& item, const char* key, bool& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_boolean()) {
        return false;
    }
    out = it->get<bool>();
    return true;
}

bool readText(const Json& item, const char* key, size_t limit, bool required, std::string& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return !required;
    }
    if (!it->is_string()) {
        return false;
    }
    const std::string value = it->get<std::string>();
    if (value.size() > limit || (required && value.empty())) {
        return false;
    }
    out = value;
    return true;
}

Json triggerJson(const DjTrigger& trigger) {
    Json doc;
    doc["kind"] = djTriggerKindName(trigger.kind);
    switch (trigger.kind) {
    case DjTriggerKind::Midi:
        doc["midi"] = djMidiKindName(trigger.midi);
        doc["channel"] = trigger.channel;
        doc["number"] = trigger.number;
        break;
    case DjTriggerKind::Osc:
        doc["address"] = trigger.address;
        break;
    case DjTriggerKind::Timecode:
        doc["from"] = trigger.from;
        doc["to"] = trigger.to;
        break;
    case DjTriggerKind::Title:
        doc["title"] = trigger.address;
        break;
    }
    return doc;
}

bool readTrigger(const Json& item, bool allowTimecode, DjTrigger& trigger) {
    if (!item.is_object()) {
        return false;
    }
    std::string kindName;
    if (!readText(item, "kind", 16, true, kindName)) {
        return false;
    }
    bool known = false;
    DjTrigger parsed;
    parsed.kind = djTriggerKindFromName(kindName, known);
    if (!known || (parsed.kind == DjTriggerKind::Timecode && !allowTimecode)) {
        return false;
    }
    switch (parsed.kind) {
    case DjTriggerKind::Midi: {
        std::string midiName = "note";
        if (!readText(item, "midi", 16, false, midiName)) {
            return false;
        }
        parsed.midi = djMidiKindFromName(midiName, known);
        if (!known || !readInt(item, "channel", 0, 16, parsed.channel) || !readInt(item, "number", 0, 127, parsed.number)) {
            return false;
        }
        break;
    }
    case DjTriggerKind::Osc:
        if (!readText(item, "address", kDjMaxAddress, true, parsed.address)) {
            return false;
        }
        break;
    case DjTriggerKind::Timecode:
        if (!readNumber(item, "from", 0.0, kDjMaxTimecode, parsed.from) || !readNumber(item, "to", 0.0, kDjMaxTimecode, parsed.to)) {
            return false;
        }
        break;
    case DjTriggerKind::Title:
        if (!readText(item, "title", kDjMaxAddress, true, parsed.address)) {
            return false;
        }
        break;
    }
    if (!djTriggerUsable(parsed)) {
        return false;
    }
    trigger = parsed;
    return true;
}

Json setJson(const DjSet& set) {
    Json doc;
    doc["name"] = set.name;
    doc["note"] = set.note;
    Json options;
    options["start"] = djStartName(set.options.start);
    options["lossSeconds"] = set.options.lossSeconds;
    options["exactLaunch"] = set.options.exactLaunch;
    options["handUntilReleased"] = set.options.handUntilReleased;
    doc["options"] = options;
    Json cueSets = Json::array();
    for (const DjCueSet& cueSet : set.cueSets) {
        Json entry;
        entry["name"] = cueSet.name;
        Json cues = Json::array();
        for (const DjCue& cue : cueSet.cues) {
            Json item;
            item["beat"] = cue.beat;
            item["target"] = cue.target;
            item["value"] = cue.value;
            cues.push_back(item);
        }
        entry["cues"] = cues;
        cueSets.push_back(entry);
    }
    doc["cueSets"] = cueSets;
    Json songs = Json::array();
    for (const DjSong& song : set.songs) {
        Json entry;
        entry["name"] = song.name;
        entry["cueSet"] = song.cueSet;
        entry["bpm"] = song.bpm;
        Json triggers = Json::array();
        for (const DjTrigger& trigger : song.triggers) {
            triggers.push_back(triggerJson(trigger));
        }
        entry["triggers"] = triggers;
        songs.push_back(entry);
    }
    doc["songs"] = songs;
    Json commands = Json::array();
    for (const DjCommandBinding& binding : set.commands) {
        Json entry;
        entry["command"] = djCommandName(binding.command);
        entry["trigger"] = triggerJson(binding.trigger);
        commands.push_back(entry);
    }
    doc["commands"] = commands;
    return doc;
}

bool readOptions(const Json& doc, DjOptions& options) {
    const auto it = doc.find("options");
    if (it == doc.end()) {
        return true;
    }
    if (!it->is_object()) {
        return false;
    }
    std::string startName = djStartName(options.start);
    if (!readText(*it, "start", 16, false, startName)) {
        return false;
    }
    bool known = false;
    options.start = djStartFromName(startName, known);
    return known && readNumber(*it, "lossSeconds", 0.0, kDjMaxLossSeconds, options.lossSeconds) && readBool(*it, "exactLaunch", options.exactLaunch) && readBool(*it, "handUntilReleased", options.handUntilReleased);
}

bool readCueSets(const Json& doc, std::vector<DjCueSet>& cueSets) {
    const auto it = doc.find("cueSets");
    if (it == doc.end()) {
        return true;
    }
    if (!it->is_array() || it->size() > kDjMaxCueSets) {
        return false;
    }
    for (const Json& entry : *it) {
        if (!entry.is_object()) {
            return false;
        }
        DjCueSet cueSet;
        if (!readText(entry, "name", kDjMaxName, true, cueSet.name)) {
            return false;
        }
        for (const DjCueSet& other : cueSets) {
            if (other.name == cueSet.name) {
                return false;
            }
        }
        const auto cues = entry.find("cues");
        if (cues != entry.end()) {
            if (!cues->is_array() || cues->size() > kDjMaxCues) {
                return false;
            }
            for (const Json& item : *cues) {
                if (!item.is_object()) {
                    return false;
                }
                DjCue cue;
                if (!readNumber(item, "beat", 0.0, kDjMaxBeat, cue.beat) || !readText(item, "target", kDjMaxTarget, true, cue.target)) {
                    return false;
                }
                double value = cue.value;
                if (!readNumber(item, "value", 0.0, 1.0, value)) {
                    return false;
                }
                cue.value = static_cast<float>(value);
                cueSet.cues.push_back(cue);
            }
        }
        sortDjCues(cueSet.cues);
        cueSets.push_back(cueSet);
    }
    return true;
}

bool readSongs(const Json& doc, std::vector<DjSong>& songs) {
    const auto it = doc.find("songs");
    if (it == doc.end()) {
        return true;
    }
    if (!it->is_array() || it->size() > kDjMaxSongs) {
        return false;
    }
    for (const Json& entry : *it) {
        if (!entry.is_object()) {
            return false;
        }
        DjSong song;
        if (!readText(entry, "name", kDjMaxName, true, song.name) || !readText(entry, "cueSet", kDjMaxName, false, song.cueSet)) {
            return false;
        }
        double bpm = 0.0;
        if (!readNumber(entry, "bpm", 0.0, kMaxProfileBpm, bpm) || (bpm != 0.0 && bpm < kMinBpm / 2.0)) {
            return false;
        }
        song.bpm = bpm;
        const auto triggers = entry.find("triggers");
        if (triggers != entry.end()) {
            if (!triggers->is_array() || triggers->size() > kDjMaxTriggers) {
                return false;
            }
            for (const Json& item : *triggers) {
                DjTrigger trigger;
                if (!readTrigger(item, true, trigger)) {
                    return false;
                }
                song.triggers.push_back(trigger);
            }
        }
        songs.push_back(song);
    }
    return true;
}

bool readCommands(const Json& doc, std::vector<DjCommandBinding>& commands) {
    const auto it = doc.find("commands");
    if (it == doc.end()) {
        return true;
    }
    if (!it->is_array() || it->size() > kDjMaxCommands) {
        return false;
    }
    for (const Json& entry : *it) {
        if (!entry.is_object()) {
            return false;
        }
        std::string name;
        if (!readText(entry, "command", 16, true, name)) {
            return false;
        }
        bool known = false;
        DjCommandBinding binding;
        binding.command = djCommandFromName(name, known);
        const auto trigger = entry.find("trigger");
        if (!known || trigger == entry.end() || !readTrigger(*trigger, false, binding.trigger)) {
            return false;
        }
        commands.push_back(binding);
    }
    return true;
}

bool readSet(const Json& doc, DjSet& set) {
    if (!doc.is_object()) {
        return false;
    }
    DjSet parsed;
    if (!readText(doc, "name", kDjMaxName, true, parsed.name) || !readText(doc, "note", kDjMaxNote, false, parsed.note) || !readOptions(doc, parsed.options) || !readCueSets(doc, parsed.cueSets) || !readSongs(doc, parsed.songs) || !readCommands(doc, parsed.commands)) {
        return false;
    }
    set = parsed;
    return true;
}

}

std::string djLibraryToJson(const DjLibrary& library) {
    Json doc;
    doc["format"] = kLibraryFormat;
    doc["version"] = kDjFormatVersion;
    Json sets = Json::array();
    for (const DjSet& set : library.sets) {
        sets.push_back(setJson(set));
    }
    doc["sets"] = sets;
    return doc.dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool djLibraryFromJson(const std::string& text, DjLibrary& library) {
    if (text.size() > kDjFileMax) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kLibraryFormat || version == doc.end() || !version->is_number_integer() || version->get<long long>() != kDjFormatVersion) {
        return false;
    }
    const auto sets = doc.find("sets");
    if (sets == doc.end() || !sets->is_array() || sets->size() > kDjMaxSets) {
        return false;
    }
    DjLibrary parsed;
    for (const Json& entry : *sets) {
        DjSet set;
        if (!readSet(entry, set) || parsed.find(set.name) >= 0) {
            return false;
        }
        parsed.sets.push_back(set);
    }
    library = parsed;
    return true;
}

std::string djSetExport(const DjSet& set) {
    Json doc;
    doc["format"] = kSetFormat;
    doc["version"] = kDjFormatVersion;
    doc["set"] = setJson(set);
    return doc.dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool djSetImport(const std::string& text, DjSet& set) {
    if (text.size() > kDjOneMax) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    const auto body = doc.find("set");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kSetFormat || version == doc.end() || !version->is_number_integer() || version->get<long long>() != kDjFormatVersion || body == doc.end()) {
        return false;
    }
    return readSet(*body, set);
}

}
