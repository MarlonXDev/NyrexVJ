#pragma once

#include <string>
#include <vector>

namespace nvj {

enum class ChangeKind {
    None,
    New,
    Change,
    Removed,
    Fix,
    Note,
};

struct ChangelogItem {
    ChangeKind kind = ChangeKind::None;
    std::string text;
};

struct ChangelogEntry {
    std::string version;
    std::string date;
    std::vector<ChangelogItem> items;
};

ChangelogItem parseChangelogItem(const std::string& line);
int changelogKindRank(ChangeKind kind);
void sortChangelogItems(std::vector<ChangelogItem>& items);
std::vector<ChangelogItem> parseChangelogItems(const std::string& markdown);
std::vector<ChangelogEntry> parseChangelog(const std::string& markdown);
const char* changelogKindLabel(ChangeKind kind, bool german);
const char* changelogKindMeaning(ChangeKind kind, bool german);
std::string stripItalicMarks(const std::string& text);
const std::vector<ChangelogEntry>& changelog(bool german);
std::string baseVersionString(const std::string& version);
bool isNewerVersion(const std::string& candidate, const std::string& reference);

enum class WelcomeKind {
    None,
    FirstRun,
    Update,
};

WelcomeKind welcomeKind(const std::string& lastSeenVersion, const std::string& currentVersion);

}
