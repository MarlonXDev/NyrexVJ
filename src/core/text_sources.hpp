#pragma once

#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

struct SubtitleCue {
    double start = 0.0;
    double end = 0.0;
    std::string text;
};

std::vector<SubtitleCue> parseSrt(const std::string& text);
const SubtitleCue* subtitleAt(const std::vector<SubtitleCue>& cues, double seconds);
bool validSubtitleName(const std::string& name);

std::string webTextFromBody(const std::string& body, const std::string& key);
bool validWebTextUrl(const std::string& url);

class SubtitleFiles {
public:
    static SubtitleFiles& instance();
    std::filesystem::path folder() const;
    std::string textAt(const std::string& name, double seconds);
    void setFolderForTests(const std::filesystem::path& folder);

private:
    struct Entry {
        std::filesystem::file_time_type stamp{};
        double checked = -100.0;
        std::vector<SubtitleCue> cues;
    };
    std::mutex mutex_;
    std::map<std::string, Entry> entries_;
    std::filesystem::path testFolder_;
};

class WebTexts {
public:
    static WebTexts& instance();
    std::string text(const std::string& url, const std::string& key);
    void setRefreshSeconds(double seconds);

private:
    struct Entry {
        std::string text;
        double fetched = -1e9;
        bool running = false;
    };
    std::mutex mutex_;
    std::map<std::string, Entry> entries_;
    double refresh_ = 30.0;
    int running_ = 0;
};

}
