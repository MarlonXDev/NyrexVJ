#include "core/dj_show.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr const char* kCommandNames[kDjCommandCount] = {"next", "previous", "restart", "hold", "resume", "release", "manual", "automatic"};
constexpr const char* kTriggerNames[4] = {"midi", "osc", "timecode", "title"};
constexpr const char* kMidiNames[3] = {"note", "program", "controller"};
constexpr const char* kStartNames[2] = {"now", "nextbar"};
constexpr const char* kModeNames[3] = {"off", "dry", "live"};
constexpr double kHintTolerance = 0.03;

bool messageTriggersEqual(const DjTrigger& a, const DjTrigger& b) {
    if (a.kind != b.kind) {
        return false;
    }
    switch (a.kind) {
    case DjTriggerKind::Midi:
        return a.midi == b.midi && a.number == b.number && (a.channel == b.channel || a.channel == 0 || b.channel == 0);
    case DjTriggerKind::Osc:
        return a.address == b.address;
    case DjTriggerKind::Timecode:
        return a.from < b.to && b.from < a.to;
    case DjTriggerKind::Title:
        return djTitleContains(a.address, b.address) || djTitleContains(b.address, a.address);
    }
    return false;
}

}

int DjLibrary::find(const std::string& name) const {
    for (size_t i = 0; i < sets.size(); ++i) {
        if (sets[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const char* djCommandName(DjCommand command) {
    const int index = static_cast<int>(command);
    return index >= 0 && index < kDjCommandCount ? kCommandNames[index] : kCommandNames[0];
}

DjCommand djCommandFromName(const std::string& name, bool& known) {
    for (int i = 0; i < kDjCommandCount; ++i) {
        if (name == kCommandNames[i]) {
            known = true;
            return static_cast<DjCommand>(i);
        }
    }
    known = false;
    return DjCommand::Next;
}

const char* djTriggerKindName(DjTriggerKind kind) {
    const int index = static_cast<int>(kind);
    return index >= 0 && index < 4 ? kTriggerNames[index] : kTriggerNames[0];
}

DjTriggerKind djTriggerKindFromName(const std::string& name, bool& known) {
    for (int i = 0; i < 4; ++i) {
        if (name == kTriggerNames[i]) {
            known = true;
            return static_cast<DjTriggerKind>(i);
        }
    }
    known = false;
    return DjTriggerKind::Midi;
}

const char* djMidiKindName(DjMidiKind kind) {
    const int index = static_cast<int>(kind);
    return index >= 0 && index < 3 ? kMidiNames[index] : kMidiNames[0];
}

DjMidiKind djMidiKindFromName(const std::string& name, bool& known) {
    for (int i = 0; i < 3; ++i) {
        if (name == kMidiNames[i]) {
            known = true;
            return static_cast<DjMidiKind>(i);
        }
    }
    known = false;
    return DjMidiKind::Note;
}

const char* djStartName(DjStart start) {
    const int index = static_cast<int>(start);
    return index >= 0 && index < 2 ? kStartNames[index] : kStartNames[1];
}

DjStart djStartFromName(const std::string& name, bool& known) {
    for (int i = 0; i < 2; ++i) {
        if (name == kStartNames[i]) {
            known = true;
            return static_cast<DjStart>(i);
        }
    }
    known = false;
    return DjStart::NextBar;
}

const char* djModeName(DjMode mode) {
    const int index = static_cast<int>(mode);
    return index >= 0 && index < 3 ? kModeNames[index] : kModeNames[0];
}

DjMode djModeFromName(const std::string& name) {
    for (int i = 0; i < 3; ++i) {
        if (name == kModeNames[i]) {
            return static_cast<DjMode>(i);
        }
    }
    return DjMode::Off;
}

bool djTriggerMatches(const DjTrigger& trigger, const DjMessage& message) {
    switch (trigger.kind) {
    case DjTriggerKind::Midi: {
        if (message.osc || message.data1 != trigger.number) {
            return false;
        }
        const int type = message.status & 0xF0;
        const int channel = (message.status & 0x0F) + 1;
        if (trigger.channel != 0 && trigger.channel != channel) {
            return false;
        }
        switch (trigger.midi) {
        case DjMidiKind::Note:
            return type == 0x90 && message.data2 > 0;
        case DjMidiKind::Program:
            return type == 0xC0;
        case DjMidiKind::Controller:
            return type == 0xB0 && message.data2 >= 64;
        }
        return false;
    }
    case DjTriggerKind::Osc:
        if (!message.osc || message.address != trigger.address) {
            return false;
        }
        return !message.hasArgument || message.argument > 0.0f;
    case DjTriggerKind::Timecode:
        return false;
    case DjTriggerKind::Title:
        return message.title && djTitleContains(message.text, trigger.address);
    }
    return false;
}

std::string djCleanTitle(const std::string& raw) {
    std::string line;
    for (char c : raw) {
        if (c == '\n' || c == '\r') {
            if (!line.empty()) {
                break;
            }
            continue;
        }
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
        line.push_back(c);
        if (line.size() >= kDjMaxTitle) {
            break;
        }
    }
    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF && static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);
    }
    if (!line.empty()) {
        size_t start = line.size() - 1;
        while (start > 0 && (static_cast<unsigned char>(line[start]) & 0xC0) == 0x80) {
            --start;
        }
        const unsigned char lead = static_cast<unsigned char>(line[start]);
        const size_t need = lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : (lead >= 0xC0 ? 2 : 1));
        if (lead >= 0x80 && line.size() - start < need) {
            line.erase(start);
        }
    }
    const size_t first = line.find_first_not_of(' ');
    if (first == std::string::npos) {
        return std::string();
    }
    const size_t last = line.find_last_not_of(' ');
    return line.substr(first, last - first + 1);
}

bool djTitleContains(const std::string& title, const std::string& part) {
    if (part.empty() || part.size() > title.size()) {
        return false;
    }
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    for (size_t i = 0; i + part.size() <= title.size(); ++i) {
        size_t k = 0;
        while (k < part.size() && lower(title[i + k]) == lower(part[k])) {
            ++k;
        }
        if (k == part.size()) {
            return true;
        }
    }
    return false;
}

bool djTimecodeMatches(const DjTrigger& trigger, double seconds) {
    return trigger.kind == DjTriggerKind::Timecode && std::isfinite(seconds) && seconds >= trigger.from && seconds < trigger.to;
}

bool djTriggerUsable(const DjTrigger& trigger) {
    switch (trigger.kind) {
    case DjTriggerKind::Midi:
        return trigger.channel >= 0 && trigger.channel <= 16 && trigger.number >= 0 && trigger.number <= 127;
    case DjTriggerKind::Osc:
        return !trigger.address.empty() && trigger.address.size() <= kDjMaxAddress && trigger.address[0] == '/';
    case DjTriggerKind::Timecode:
        return std::isfinite(trigger.from) && std::isfinite(trigger.to) && trigger.from >= 0.0 && trigger.to > trigger.from && trigger.to <= kDjMaxTimecode;
    case DjTriggerKind::Title:
        return !trigger.address.empty() && trigger.address.size() <= kDjMaxAddress && djCleanTitle(trigger.address) == trigger.address;
    }
    return false;
}

DjTempoHint djTempoHint(double profileBpm, double clockBpm) {
    if (!std::isfinite(profileBpm) || !std::isfinite(clockBpm) || profileBpm < kMinBpm / 2.0 || clockBpm < 1.0) {
        return DjTempoHint::None;
    }
    const double ratio = clockBpm / profileBpm;
    if (std::fabs(ratio - 1.0) <= kHintTolerance) {
        return DjTempoHint::Matches;
    }
    if (std::fabs(ratio - 2.0) <= 2.0 * kHintTolerance || std::fabs(ratio - 0.5) <= 0.5 * kHintTolerance) {
        return DjTempoHint::MatchesHalfOrDouble;
    }
    return DjTempoHint::Differs;
}

int findDjCueSet(const DjSet& set, const std::string& name) {
    if (name.empty()) {
        return -1;
    }
    for (size_t i = 0; i < set.cueSets.size(); ++i) {
        if (set.cueSets[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void sortDjCues(std::vector<DjCue>& cues) {
    std::stable_sort(cues.begin(), cues.end(), [](const DjCue& a, const DjCue& b) { return a.beat < b.beat; });
}

std::string freeDjName(const std::vector<std::string>& taken, const std::string& wanted) {
    std::string base = wanted.empty() ? std::string("Untitled") : wanted;
    if (base.size() > kDjMaxName) {
        base.resize(kDjMaxName);
    }
    const auto used = [&](const std::string& name) { return std::find(taken.begin(), taken.end(), name) != taken.end(); };
    if (!used(base)) {
        return base;
    }
    for (int n = 2; n < 1000; ++n) {
        const std::string suffix = " " + std::to_string(n);
        std::string candidate = base;
        if (candidate.size() + suffix.size() > kDjMaxName) {
            candidate.resize(kDjMaxName - suffix.size());
        }
        candidate += suffix;
        if (!used(candidate)) {
            return candidate;
        }
    }
    return base;
}

bool addDjSet(DjLibrary& library, const std::string& name) {
    if (library.sets.size() >= kDjMaxSets) {
        return false;
    }
    std::vector<std::string> taken;
    for (const DjSet& set : library.sets) {
        taken.push_back(set.name);
    }
    DjSet set;
    set.name = freeDjName(taken, name);
    library.sets.push_back(set);
    return true;
}

bool addDjSong(DjSet& set) {
    if (set.songs.size() >= kDjMaxSongs) {
        return false;
    }
    DjSong song;
    song.name = "Song " + std::to_string(set.songs.size() + 1);
    set.songs.push_back(song);
    return true;
}

bool removeDjSong(DjSet& set, size_t index) {
    if (index >= set.songs.size()) {
        return false;
    }
    set.songs.erase(set.songs.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool addDjCueSet(DjSet& set, const std::string& name) {
    if (set.cueSets.size() >= kDjMaxCueSets) {
        return false;
    }
    std::vector<std::string> taken;
    for (const DjCueSet& entry : set.cueSets) {
        taken.push_back(entry.name);
    }
    DjCueSet cueSet;
    cueSet.name = freeDjName(taken, name);
    set.cueSets.push_back(cueSet);
    return true;
}

bool removeDjCueSet(DjSet& set, size_t index) {
    if (index >= set.cueSets.size()) {
        return false;
    }
    const std::string removed = set.cueSets[index].name;
    set.cueSets.erase(set.cueSets.begin() + static_cast<std::ptrdiff_t>(index));
    for (DjSong& song : set.songs) {
        if (song.cueSet == removed) {
            song.cueSet.clear();
        }
    }
    return true;
}

bool renameDjCueSet(DjSet& set, size_t index, const std::string& name) {
    if (index >= set.cueSets.size() || name.empty() || name.size() > kDjMaxName) {
        return false;
    }
    if (set.cueSets[index].name == name) {
        return true;
    }
    for (size_t i = 0; i < set.cueSets.size(); ++i) {
        if (i != index && set.cueSets[i].name == name) {
            return false;
        }
    }
    const std::string old = set.cueSets[index].name;
    set.cueSets[index].name = name;
    for (DjSong& song : set.songs) {
        if (song.cueSet == old) {
            song.cueSet = name;
        }
    }
    return true;
}

int addDjCue(DjCueSet& cueSet, const DjCue& cue) {
    if (cueSet.cues.size() >= kDjMaxCues || cue.target.empty() || cue.target.size() > kDjMaxTarget || !std::isfinite(cue.beat) || cue.beat < 0.0 || cue.beat > kDjMaxBeat) {
        return -1;
    }
    DjCue entry = cue;
    entry.value = std::isfinite(entry.value) ? std::clamp(entry.value, 0.0f, 1.0f) : 1.0f;
    const auto place = std::upper_bound(cueSet.cues.begin(), cueSet.cues.end(), entry.beat, [](double beat, const DjCue& other) { return beat < other.beat; });
    const auto at = cueSet.cues.insert(place, entry);
    return static_cast<int>(at - cueSet.cues.begin());
}

bool removeDjCue(DjCueSet& cueSet, size_t index) {
    if (index >= cueSet.cues.size()) {
        return false;
    }
    cueSet.cues.erase(cueSet.cues.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

std::vector<DjIssue> checkDjSet(const DjSet& set, const DjTargetLookup& lookup) {
    std::vector<DjIssue> issues;
    if (set.songs.empty()) {
        DjIssue issue;
        issue.kind = DjIssueKind::NoSongs;
        issues.push_back(issue);
    }
    for (size_t s = 0; s < set.songs.size(); ++s) {
        const DjSong& song = set.songs[s];
        if (!song.cueSet.empty()) {
            const int found = findDjCueSet(set, song.cueSet);
            DjIssue issue;
            issue.song = static_cast<int>(s);
            issue.cueSet = found;
            if (found < 0) {
                issue.kind = DjIssueKind::MissingCueSet;
                issues.push_back(issue);
            } else if (set.cueSets[static_cast<size_t>(found)].cues.empty()) {
                issue.kind = DjIssueKind::EmptyCueSet;
                issues.push_back(issue);
            }
        }
        if (song.triggers.empty()) {
            DjIssue issue;
            issue.kind = DjIssueKind::NoTriggers;
            issue.song = static_cast<int>(s);
            issues.push_back(issue);
        }
        for (const DjTrigger& trigger : song.triggers) {
            if (trigger.kind == DjTriggerKind::Timecode && !(trigger.to > trigger.from)) {
                DjIssue issue;
                issue.kind = DjIssueKind::EmptyTimecodeWindow;
                issue.song = static_cast<int>(s);
                issues.push_back(issue);
            }
        }
        bool duplicate = false;
        for (size_t earlier = 0; earlier < s && !duplicate; ++earlier) {
            for (const DjTrigger& a : set.songs[earlier].triggers) {
                for (const DjTrigger& b : song.triggers) {
                    if (messageTriggersEqual(a, b)) {
                        duplicate = true;
                    }
                }
            }
        }
        if (duplicate) {
            DjIssue issue;
            issue.kind = DjIssueKind::DuplicateTrigger;
            issue.song = static_cast<int>(s);
            issues.push_back(issue);
        }
        bool clash = false;
        for (const DjCommandBinding& binding : set.commands) {
            for (const DjTrigger& trigger : song.triggers) {
                if (messageTriggersEqual(binding.trigger, trigger)) {
                    clash = true;
                }
            }
        }
        if (clash) {
            DjIssue issue;
            issue.kind = DjIssueKind::CommandTriggerClash;
            issue.song = static_cast<int>(s);
            issues.push_back(issue);
        }
    }
    if (lookup) {
        for (size_t c = 0; c < set.cueSets.size(); ++c) {
            for (size_t k = 0; k < set.cueSets[c].cues.size(); ++k) {
                if (lookup(set.cueSets[c].cues[k].target) == DjTargetKind::Unknown) {
                    DjIssue issue;
                    issue.kind = DjIssueKind::UnknownTarget;
                    issue.cueSet = static_cast<int>(c);
                    issue.cue = static_cast<int>(k);
                    issues.push_back(issue);
                }
            }
        }
    }
    return issues;
}

}
