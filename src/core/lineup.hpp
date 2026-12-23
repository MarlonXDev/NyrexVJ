#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxLineUpEntries = 48;
constexpr size_t kMaxLineUpName = 80;
constexpr size_t kMaxLineUpNote = 400;
constexpr size_t kMaxLineUpClipName = 240;
constexpr size_t kMaxLineUpTitle = 80;
constexpr size_t kMaxLineUpText = 64 * 1024;
constexpr int kLineUpMinutesPerDay = 1440;
constexpr double kLineUpEveningSeconds = 12.0 * 3600.0;

struct LineUpEntry {
    std::uint32_t id = 0;
    std::string name;
    std::string note;
    std::string logo;
    std::string source;
    int minutes = -1;
    int deck = -1;
    int column = -1;
    bool ownColors = false;
    std::array<float, 3> colorA{1.0f, 0.45f, 0.0f};
    std::array<float, 3> colorB{0.0f, 0.8f, 1.0f};
    bool operator==(const LineUpEntry&) const = default;
};

struct LineUp {
    std::string title;
    std::vector<LineUpEntry> entries;
    bool operator==(const LineUp&) const = default;

    int indexOf(std::uint32_t id) const;
    bool full() const { return entries.size() >= kMaxLineUpEntries; }
};

struct LineUpProgress {
    std::uint32_t playing = 0;
    std::int64_t since = 0;
};

struct LineUpTokens {
    std::string dj;
    std::string time;
    std::string next;
    std::string nextTime;
    bool operator==(const LineUpTokens&) const = default;
};

int addLineUpEntry(LineUp& lineup, LineUpEntry entry, int at = -1);
int duplicateLineUpEntry(LineUp& lineup, int index);
bool removeLineUpEntry(LineUp& lineup, int index);
bool moveLineUpEntry(LineUp& lineup, int from, int to);
void tidyLineUp(LineUp& lineup, int deckCount, int columnCount);
bool renumberLineUpColumns(LineUp& lineup, const std::vector<int>& columns);
bool renumberLineUpDecks(LineUp& lineup, const std::vector<int>& decks);

int playingLineUpIndex(const LineUp& lineup, const LineUpProgress& progress);
int nextLineUpIndex(const LineUp& lineup, const LineUpProgress& progress);
int previousLineUpIndex(const LineUp& lineup, const LineUpProgress& progress);
bool progressFromThisEvening(const LineUpProgress& progress, std::int64_t now);
LineUpTokens lineUpTokens(const LineUp& lineup, int playing);

struct LineUpText {
    std::vector<LineUpEntry> entries;
    int skipped = 0;
};

int localMinutesOf(std::int64_t unixSeconds);
LineUpText parseLineUpText(const std::string& text);
int takeLineUpText(LineUp& lineup, const LineUpText& text, bool replace);
std::string lineUpAsText(const LineUp& lineup);

}
