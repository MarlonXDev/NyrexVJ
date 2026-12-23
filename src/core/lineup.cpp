#include "core/lineup.hpp"

#include "core/show_schedule.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace nvj {

namespace {

std::uint32_t freeId(const LineUp& lineup) {
    std::uint32_t highest = 0;
    for (const LineUpEntry& entry : lineup.entries) {
        highest = std::max(highest, entry.id);
    }
    return highest + 1;
}

bool digit(char c) {
    return c >= '0' && c <= '9';
}

bool letter(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}

bool blank(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

void replaceAll(std::string& text, std::string_view from, std::string_view to) {
    size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
}

std::string plainLine(std::string line) {
    static const std::pair<std::string_view, std::string_view> kPlain[] = {
        {"\xEF\xBB\xBF", ""},
        {"\xE2\x80\x8B", ""},
        {"\xC2\xA0", " "},
        {"\xE2\x80\x93", "-"},
        {"\xE2\x80\x94", "-"},
        {"\xE2\x88\x92", "-"},
        {"\xE2\x80\xA2", "-"},
        {"\xC2\xB7", "-"},
        {"\xE2\x96\xB6", "-"},
        {"\xE2\x96\xBA", "-"},
        {"\xE2\x9E\x9C", "-"},
        {"\xE2\x86\x92", "-"},
        {"\xEF\xB8\x8F", ""},
        {"\xEF\xBC\x9A", ":"},
        {"**", ""},
        {"__", ""},
        {"~~", ""},
        {"`", ""},
    };
    for (const auto& [from, to] : kPlain) {
        replaceAll(line, from, to);
    }
    return line;
}

struct FoundTime {
    size_t begin = 0;
    size_t end = 0;
    int minutes = -1;
};

int halfDayHour(int hour, bool evening) {
    const int base = hour % 12;
    return evening ? base + 12 : base;
}

bool wordAt(const std::string& line, size_t at, std::string_view word) {
    if (at + word.size() > line.size()) {
        return false;
    }
    for (size_t i = 0; i < word.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(line[at + i])) != word[i]) {
            return false;
        }
    }
    return at + word.size() == line.size() || !letter(line[at + word.size()]);
}

bool stampAt(const std::string& line, size_t at, FoundTime& found) {
    if (line.compare(at, 3, "<t:") != 0) {
        return false;
    }
    size_t end = at + 3;
    std::int64_t seconds = 0;
    int digits = 0;
    while (end < line.size() && digit(line[end]) && digits < 12) {
        seconds = seconds * 10 + (line[end] - '0');
        ++end;
        ++digits;
    }
    if (digits == 0) {
        return false;
    }
    if (end + 1 < line.size() && line[end] == ':' && letter(line[end + 1])) {
        end += 2;
    }
    if (end >= line.size() || line[end] != '>') {
        return false;
    }
    found = {at, end + 1, localMinutesOf(seconds)};
    return found.minutes >= 0;
}

bool clockAt(const std::string& line, size_t at, FoundTime& found) {
    if (!digit(line[at]) || (at > 0 && (digit(line[at - 1]) || letter(line[at - 1])))) {
        return false;
    }
    size_t end = at;
    int hour = 0;
    int digits = 0;
    while (end < line.size() && digit(line[end])) {
        hour = hour * 10 + (line[end] - '0');
        ++end;
        if (++digits > 2) {
            return false;
        }
    }
    int minute = 0;
    bool written = false;
    if (end + 2 < line.size() && (line[end] == ':' || line[end] == '.' || line[end] == 'h' || line[end] == 'H') && digit(line[end + 1]) && digit(line[end + 2]) && (end + 3 >= line.size() || !digit(line[end + 3]))) {
        minute = (line[end + 1] - '0') * 10 + (line[end + 2] - '0');
        end += 3;
        written = true;
    }
    size_t after = end;
    while (after < line.size() && blank(line[after])) {
        ++after;
    }
    bool named = false;
    static const std::pair<std::string_view, bool> kHalfDay[] = {{"am", false}, {"pm", true}, {"a.m.", false}, {"p.m.", true}};
    for (const auto& [word, evening] : kHalfDay) {
        if (!named && wordAt(line, after, word) && hour >= 1 && hour <= 12) {
            hour = halfDayHour(hour, evening);
            end = after + word.size();
            named = true;
        }
    }
    if (!named && wordAt(line, after, "uhr")) {
        end = after + 3;
        named = true;
    }
    if ((!written && !named) || hour > 24 || minute > 59) {
        return false;
    }
    found = {at, end, (hour % 24) * 60 + minute};
    return true;
}

bool findTime(const std::string& line, size_t from, FoundTime& found) {
    for (size_t at = from; at < line.size(); ++at) {
        if ((line[at] == '<' && stampAt(line, at, found)) || clockAt(line, at, found)) {
            return true;
        }
    }
    return false;
}

bool between(const std::string& line, size_t begin, size_t end) {
    std::string gap;
    for (size_t i = begin; i < end; ++i) {
        if (!blank(line[i])) {
            gap += static_cast<char>(std::tolower(static_cast<unsigned char>(line[i])));
        }
    }
    return gap.empty() || gap == "-" || gap == "--" || gap == "to" || gap == "bis" || gap == "until" || gap == "till" || gap == "|" || gap == "/";
}

bool separator(char c) {
    return blank(c) || c == '-' || c == '|' || c == ':' || c == ',' || c == ';' || c == '>' || c == '*' || c == '#' || c == '=' || c == '+' || c == '_';
}

void dropEmptyBrackets(std::string& text) {
    static const std::pair<char, char> kPairs[] = {{'(', ')'}, {'[', ']'}, {'{', '}'}};
    for (const auto& [open, close] : kPairs) {
        size_t begin = text.find(open);
        while (begin != std::string::npos) {
            size_t end = begin + 1;
            while (end < text.size() && separator(text[end])) {
                ++end;
            }
            if (end < text.size() && text[end] == close) {
                text.erase(begin, end - begin + 1);
            } else {
                ++begin;
            }
            begin = text.find(open, begin);
        }
    }
}

std::string nameFrom(std::string text) {
    dropEmptyBrackets(text);
    size_t begin = 0;
    while (begin < text.size() && separator(text[begin])) {
        ++begin;
    }
    size_t number = begin;
    while (number < text.size() && digit(text[number]) && number - begin < 3) {
        ++number;
    }
    if (number > begin && number + 1 < text.size() && (text[number] == '.' || text[number] == ')') && blank(text[number + 1])) {
        begin = number + 1;
        while (begin < text.size() && separator(text[begin])) {
            ++begin;
        }
    }
    size_t end = text.size();
    while (end > begin && separator(text[end - 1])) {
        --end;
    }
    std::string name = text.substr(begin, end - begin);
    std::string single;
    for (const char c : name) {
        if (!(blank(c) && !single.empty() && single.back() == ' ')) {
            single += c == '\t' ? ' ' : c;
        }
    }
    return utf::cut(utf::repaired(single), kMaxLineUpName);
}

std::string withoutLinks(std::string line) {
    for (const std::string_view scheme : {std::string_view("https://"), std::string_view("http://")}) {
        size_t begin = line.find(scheme);
        while (begin != std::string::npos) {
            const size_t end = std::min(line.find_first_of(" \t\r<>()", begin), line.size());
            const bool framed = begin > 0 && line[begin - 1] == '<' && end < line.size() && line[end] == '>';
            line.erase(framed ? begin - 1 : begin, end - begin + (framed ? 2 : 0));
            begin = line.find(scheme);
        }
    }
    return line;
}

std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    for (const char c : text.substr(0, kMaxLineUpText)) {
        if (c == '\n') {
            lines.push_back(std::exchange(line, {}));
        } else {
            line += c;
        }
    }
    lines.push_back(line);
    return lines;
}

}

int LineUp::indexOf(std::uint32_t id) const {
    if (id == 0) {
        return -1;
    }
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int addLineUpEntry(LineUp& lineup, LineUpEntry entry, int at) {
    if (lineup.full()) {
        return -1;
    }
    entry.id = freeId(lineup);
    const int count = static_cast<int>(lineup.entries.size());
    const int place = at < 0 || at > count ? count : at;
    lineup.entries.insert(lineup.entries.begin() + place, std::move(entry));
    return place;
}

int duplicateLineUpEntry(LineUp& lineup, int index) {
    if (index < 0 || index >= static_cast<int>(lineup.entries.size())) {
        return -1;
    }
    return addLineUpEntry(lineup, lineup.entries[static_cast<size_t>(index)], index + 1);
}

bool removeLineUpEntry(LineUp& lineup, int index) {
    if (index < 0 || index >= static_cast<int>(lineup.entries.size())) {
        return false;
    }
    lineup.entries.erase(lineup.entries.begin() + index);
    return true;
}

bool moveLineUpEntry(LineUp& lineup, int from, int to) {
    const int count = static_cast<int>(lineup.entries.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) {
        return false;
    }
    LineUpEntry entry = std::move(lineup.entries[static_cast<size_t>(from)]);
    lineup.entries.erase(lineup.entries.begin() + from);
    lineup.entries.insert(lineup.entries.begin() + to, std::move(entry));
    return true;
}

void tidyLineUp(LineUp& lineup, int deckCount, int columnCount) {
    utf::clamp(lineup.title, kMaxLineUpTitle);
    if (lineup.entries.size() > kMaxLineUpEntries) {
        lineup.entries.resize(kMaxLineUpEntries);
    }
    std::unordered_set<std::uint32_t> used;
    for (LineUpEntry& entry : lineup.entries) {
        utf::clamp(entry.name, kMaxLineUpName);
        utf::clamp(entry.note, kMaxLineUpNote);
        utf::clamp(entry.logo, kMaxLineUpClipName);
        utf::clamp(entry.source, kMaxLineUpClipName);
        entry.minutes = entry.minutes >= 0 && entry.minutes < kLineUpMinutesPerDay ? entry.minutes : -1;
        entry.deck = entry.deck >= 0 && entry.deck < deckCount ? entry.deck : -1;
        entry.column = entry.column >= 0 && entry.column < columnCount ? entry.column : -1;
        for (std::array<float, 3>* color : {&entry.colorA, &entry.colorB}) {
            for (float& part : *color) {
                part = std::isfinite(part) ? std::clamp(part, 0.0f, 1.0f) : 0.0f;
            }
        }
        if (entry.id == 0 || !used.insert(entry.id).second) {
            entry.id = freeId(lineup);
            used.insert(entry.id);
        }
    }
}

namespace {

bool renumber(LineUp& lineup, const std::vector<int>& map, int LineUpEntry::*field) {
    bool changed = false;
    for (LineUpEntry& entry : lineup.entries) {
        int& index = entry.*field;
        if (index < 0 || index >= static_cast<int>(map.size())) {
            continue;
        }
        const int moved = map[static_cast<size_t>(index)];
        changed = changed || moved != index;
        index = moved;
    }
    return changed;
}

}

bool renumberLineUpColumns(LineUp& lineup, const std::vector<int>& columns) {
    return renumber(lineup, columns, &LineUpEntry::column);
}

bool renumberLineUpDecks(LineUp& lineup, const std::vector<int>& decks) {
    return renumber(lineup, decks, &LineUpEntry::deck);
}

int playingLineUpIndex(const LineUp& lineup, const LineUpProgress& progress) {
    return lineup.indexOf(progress.playing);
}

int nextLineUpIndex(const LineUp& lineup, const LineUpProgress& progress) {
    const int next = playingLineUpIndex(lineup, progress) + 1;
    return next < static_cast<int>(lineup.entries.size()) ? next : -1;
}

int previousLineUpIndex(const LineUp& lineup, const LineUpProgress& progress) {
    const int playing = playingLineUpIndex(lineup, progress);
    return playing > 0 ? playing - 1 : -1;
}

bool progressFromThisEvening(const LineUpProgress& progress, std::int64_t now) {
    return progress.playing != 0 && progress.since > 0 && now >= progress.since - 60 && static_cast<double>(now - progress.since) < kLineUpEveningSeconds;
}

LineUpTokens lineUpTokens(const LineUp& lineup, int playing) {
    LineUpTokens tokens;
    const int count = static_cast<int>(lineup.entries.size());
    if (playing >= 0 && playing < count) {
        const LineUpEntry& entry = lineup.entries[static_cast<size_t>(playing)];
        tokens.dj = entry.name;
        tokens.time = planTimeText(entry.minutes);
    }
    const int next = playing + 1;
    if (next >= 0 && next < count) {
        const LineUpEntry& entry = lineup.entries[static_cast<size_t>(next)];
        tokens.next = entry.name;
        tokens.nextTime = planTimeText(entry.minutes);
    }
    return tokens;
}

int localMinutesOf(std::int64_t unixSeconds) {
    const std::time_t when = static_cast<std::time_t>(unixSeconds);
    std::tm local{};
#if defined(_WIN32)
    if (localtime_s(&local, &when) != 0) {
        return -1;
    }
#else
    if (localtime_r(&when, &local) == nullptr) {
        return -1;
    }
#endif
    return local.tm_hour * 60 + local.tm_min;
}

LineUpText parseLineUpText(const std::string& text) {
    struct Line {
        std::string name;
        int minutes = -1;
        bool afterGap = false;
    };
    std::vector<Line> lines;
    bool gap = false;
    for (const std::string& raw : linesOf(text)) {
        std::string line = withoutLinks(plainLine(raw));
        Line parsed;
        FoundTime first;
        if (findTime(line, 0, first)) {
            parsed.minutes = first.minutes;
            FoundTime second;
            size_t end = first.end;
            if (findTime(line, first.end, second) && between(line, first.end, second.begin)) {
                end = second.end;
            } else if (end < line.size() && line.find('-', end) != std::string::npos && between(line, end, line.find('-', end) + 1) && line.find_first_not_of(" \t\r", line.find('-', end) + 1) == std::string::npos) {
                end = line.size();
            }
            line = line.substr(0, first.begin) + " " + line.substr(end);
        }
        parsed.name = nameFrom(line);
        if (parsed.name.empty() && parsed.minutes < 0) {
            gap = true;
            continue;
        }
        parsed.afterGap = std::exchange(gap, false);
        lines.push_back(std::move(parsed));
    }
    const auto timed = [](const Line& line) { return line.minutes >= 0; };
    const auto firstTimed = std::find_if(lines.begin(), lines.end(), timed);
    const auto afterTimes = std::find_if(lines.rbegin(), lines.rend(), timed).base();
    const bool anyTime = firstTimed != lines.end();
    const bool describesDjs = anyTime && std::any_of(firstTimed, afterTimes, [](const Line& line) { return line.name.empty() || line.minutes < 0; });
    const auto listEnd = std::find_if(afterTimes, lines.end(), [](const Line& line) { return line.afterGap; });
    LineUpText result;
    int waiting = -1;
    for (auto it = lines.begin(); it != lines.end(); ++it) {
        if (it->name.empty()) {
            waiting = it->minutes;
            continue;
        }
        const int minutes = it->minutes < 0 ? waiting : it->minutes;
        waiting = -1;
        const bool withoutTime = !describesDjs && it >= afterTimes && it < listEnd;
        if ((anyTime && minutes < 0 && !withoutTime) || result.entries.size() >= kMaxLineUpEntries) {
            ++result.skipped;
            continue;
        }
        LineUpEntry entry;
        entry.name = it->name;
        entry.minutes = minutes;
        result.entries.push_back(std::move(entry));
    }
    return result;
}

int takeLineUpText(LineUp& lineup, const LineUpText& text, bool replace) {
    std::uint32_t highest = freeId(lineup) - 1;
    std::vector<LineUpEntry> before = replace ? std::exchange(lineup.entries, {}) : std::vector<LineUpEntry>();
    int taken = 0;
    for (const LineUpEntry& wanted : text.entries) {
        const auto sameName = [&wanted](const LineUpEntry& entry) { return entry.name == wanted.name; };
        const auto here = std::find_if(lineup.entries.begin(), lineup.entries.end(), sameName);
        if (!replace && here != lineup.entries.end()) {
            here->minutes = wanted.minutes >= 0 ? wanted.minutes : here->minutes;
            ++taken;
            continue;
        }
        if (lineup.full()) {
            break;
        }
        LineUpEntry entry = wanted;
        const auto known = std::find_if(before.begin(), before.end(), sameName);
        if (known != before.end()) {
            entry = std::move(*known);
            entry.minutes = wanted.minutes;
            before.erase(known);
        } else {
            entry.id = ++highest;
        }
        lineup.entries.push_back(std::move(entry));
        ++taken;
    }
    return taken;
}

std::string lineUpAsText(const LineUp& lineup) {
    std::string text;
    for (const LineUpEntry& entry : lineup.entries) {
        const std::string time = planTimeText(entry.minutes);
        text += time.empty() ? entry.name : time + " " + entry.name;
        text += '\n';
    }
    return text;
}

}
