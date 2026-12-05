#include "update/changelog.hpp"

#include "update/update_logic.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

extern const unsigned char nvjChangelogEn[];
extern const unsigned long long nvjChangelogEnSize;
extern const unsigned char nvjChangelogDe[];
extern const unsigned long long nvjChangelogDeSize;

namespace nvj {

namespace {

std::string trim(const std::string& text) {
    size_t start = text.find_first_not_of(" \t\r");
    if (start == std::string::npos) {
        return std::string();
    }
    size_t end = text.find_last_not_of(" \t\r");
    return text.substr(start, end - start + 1);
}

}

ChangelogItem parseChangelogItem(const std::string& line) {
    struct Label {
        const char* word;
        ChangeKind kind;
    };
    static const Label labels[] = {
        {"New", ChangeKind::New},
        {"Neu", ChangeKind::New},
        {"Change", ChangeKind::Change},
        {"\xC3\x84nderung", ChangeKind::Change},
        {"Removed", ChangeKind::Removed},
        {"Entfernt", ChangeKind::Removed},
        {"Fix", ChangeKind::Fix},
        {"Note", ChangeKind::Note},
        {"Hinweis", ChangeKind::Note},
    };
    ChangelogItem item;
    item.text = trim(line);
    for (const Label& label : labels) {
        const std::string prefix = std::string(label.word) + ":";
        if (item.text.compare(0, prefix.size(), prefix) == 0) {
            item.kind = label.kind;
            item.text = trim(item.text.substr(prefix.size()));
            break;
        }
    }
    return item;
}

int changelogKindRank(ChangeKind kind) {
    switch (kind) {
    case ChangeKind::New:
        return 0;
    case ChangeKind::Change:
        return 1;
    case ChangeKind::Fix:
        return 2;
    case ChangeKind::Removed:
        return 3;
    case ChangeKind::Note:
        return 4;
    case ChangeKind::None:
        break;
    }
    return 5;
}

void sortChangelogItems(std::vector<ChangelogItem>& items) {
    std::stable_sort(items.begin(), items.end(), [](const ChangelogItem& a, const ChangelogItem& b) {
        return changelogKindRank(a.kind) < changelogKindRank(b.kind);
    });
}

std::vector<ChangelogItem> parseChangelogItems(const std::string& markdown) {
    std::vector<ChangelogItem> items;
    std::vector<std::string> lines;
    std::istringstream stream(markdown);
    std::string line;
    while (std::getline(stream, line)) {
        std::string clean = trim(line);
        if (clean.rfind("#", 0) == 0 && !lines.empty()) {
            break;
        }
        if (clean.rfind("- ", 0) == 0) {
            lines.push_back(trim(clean.substr(2)));
        } else if (!lines.empty() && !clean.empty() && clean.rfind("#", 0) != 0 && (line.front() == ' ' || line.front() == '\t')) {
            lines.back() += " " + clean;
        }
    }
    for (const std::string& text : lines) {
        items.push_back(parseChangelogItem(text));
    }
    sortChangelogItems(items);
    return items;
}

std::vector<ChangelogEntry> parseChangelog(const std::string& markdown) {
    std::vector<ChangelogEntry> entries;
    std::vector<std::vector<std::string>> bullets;
    std::istringstream stream(markdown);
    std::string line;
    while (std::getline(stream, line)) {
        std::string clean = trim(line);
        if (clean.rfind("## ", 0) == 0) {
            ChangelogEntry entry;
            std::string heading = trim(clean.substr(3));
            size_t split = heading.find(" - ");
            if (split == std::string::npos) {
                entry.version = heading;
            } else {
                entry.version = trim(heading.substr(0, split));
                entry.date = trim(heading.substr(split + 3));
            }
            if (!entry.version.empty() && entry.version.front() == '[') {
                entry.version = entry.version.substr(1);
            }
            if (!entry.version.empty() && entry.version.back() == ']') {
                entry.version.pop_back();
            }
            entries.push_back(entry);
            bullets.emplace_back();
        } else if (!entries.empty() && clean.rfind("- ", 0) == 0) {
            bullets.back().push_back(trim(clean.substr(2)));
        } else if (!entries.empty() && !clean.empty() && clean.rfind("#", 0) != 0 && !bullets.back().empty()) {
            bullets.back().back() += " " + clean;
        }
    }
    for (size_t i = 0; i < entries.size(); ++i) {
        for (const std::string& text : bullets[i]) {
            entries[i].items.push_back(parseChangelogItem(text));
        }
        sortChangelogItems(entries[i].items);
    }
    return entries;
}

const char* changelogKindLabel(ChangeKind kind, bool german) {
    switch (kind) {
    case ChangeKind::New:
        return german ? "Neu" : "New";
    case ChangeKind::Change:
        return german ? "\xC3\x84nderung" : "Change";
    case ChangeKind::Removed:
        return german ? "Entfernt" : "Removed";
    case ChangeKind::Fix:
        return "Fix";
    case ChangeKind::Note:
        return german ? "Hinweis" : "Note";
    case ChangeKind::None:
        break;
    }
    return "";
}

const char* changelogKindMeaning(ChangeKind kind, bool german) {
    switch (kind) {
    case ChangeKind::New:
        return german ? "etwas Neues" : "something added";
    case ChangeKind::Change:
        return german ? "funktioniert jetzt anders" : "works differently now";
    case ChangeKind::Removed:
        return german ? "herausgenommen" : "taken out";
    case ChangeKind::Fix:
        return german ? "ein behobener Fehler" : "an error that was corrected";
    case ChangeKind::Note:
        return german ? "Grenzen, Tests, Dokumente" : "limits, tests, documents";
    case ChangeKind::None:
        break;
    }
    return "";
}

std::string stripItalicMarks(const std::string& text) {
    auto isWord = [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return std::isalnum(u) != 0 || u >= 0x80;
    };
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '`') {
            const size_t close = text.find('`', i + 1);
            if (close == std::string::npos) {
                out.append(text, i, std::string::npos);
                break;
            }
            out.append(text, i, close - i + 1);
            i = close + 1;
            continue;
        }
        if (c == '*' && i + 1 < text.size() && text[i + 1] == '*') {
            const size_t close = text.find("**", i + 2);
            if (close == std::string::npos) {
                out.append(text, i, std::string::npos);
                break;
            }
            out.append(text, i, close + 2 - i);
            i = close + 2;
            continue;
        }
        if (c == '*' && i + 1 < text.size() && text[i + 1] != ' ' && (i == 0 || !isWord(text[i - 1]))) {
            size_t close = i + 1;
            while (close < text.size() && text[close] != '*' && text[close] != '`') {
                ++close;
            }
            const bool closes = close < text.size() && text[close] == '*' && close > i + 1 && text[close - 1] != ' ' && (close + 1 >= text.size() || !isWord(text[close + 1])) && !(close + 1 < text.size() && text[close + 1] == '*');
            if (closes) {
                out.append(text, i + 1, close - i - 1);
                i = close + 1;
                continue;
            }
        }
        out.push_back(c);
        ++i;
    }
    return out;
}

const std::vector<ChangelogEntry>& changelog(bool german) {
    static const std::vector<ChangelogEntry> english = parseChangelog(std::string(reinterpret_cast<const char*>(nvjChangelogEn), static_cast<size_t>(nvjChangelogEnSize)));
    static const std::vector<ChangelogEntry> deutsch = parseChangelog(std::string(reinterpret_cast<const char*>(nvjChangelogDe), static_cast<size_t>(nvjChangelogDeSize)));
    return german && !deutsch.empty() ? deutsch : english;
}

std::string baseVersionString(const std::string& version) {
    Version parsed = parseVersion(version);
    if (!parsed.valid) {
        return version;
    }
    return std::to_string(parsed.major) + "." + std::to_string(parsed.minor) + "." + std::to_string(parsed.patch);
}

bool isNewerVersion(const std::string& candidate, const std::string& reference) {
    Version a = parseVersion(candidate);
    Version b = parseVersion(reference);
    if (!a.valid) {
        return false;
    }
    if (!b.valid) {
        return true;
    }
    a.dev = false;
    b.dev = false;
    return compareVersions(a, b) > 0;
}

WelcomeKind welcomeKind(const std::string& lastSeenVersion, const std::string& currentVersion) {
    if (lastSeenVersion.empty()) {
        return WelcomeKind::FirstRun;
    }
    if (isNewerVersion(currentVersion, lastSeenVersion)) {
        return WelcomeKind::Update;
    }
    return WelcomeKind::None;
}

}
