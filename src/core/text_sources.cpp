#include "core/text_sources.hpp"

#include "core/guarded.hpp"
#include "core/log.hpp"
#include "platform/platform.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>

namespace nvj {

namespace fs = std::filesystem;

namespace {

constexpr size_t kMaxSubtitleBytes = 4u * 1024u * 1024u;
constexpr size_t kMaxSubtitleCues = 20000;
constexpr size_t kMaxWebText = 200;
constexpr size_t kMaxWebEntries = 16;
constexpr int kMaxWebRequests = 4;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool parseSrtTime(const std::string& text, double& out) {
    int h = 0;
    int m = 0;
    int s = 0;
    int ms = 0;
    size_t at = 0;
    const auto number = [&](int& value, size_t maxDigits) {
        size_t digits = 0;
        value = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < maxDigits) {
            value = value * 10 + (text[at] - '0');
            ++at;
            ++digits;
        }
        return digits > 0;
    };
    while (at < text.size() && text[at] == ' ') {
        ++at;
    }
    if (!number(h, 3) || at >= text.size() || text[at++] != ':') {
        return false;
    }
    if (!number(m, 2) || at >= text.size() || text[at++] != ':') {
        return false;
    }
    if (!number(s, 2)) {
        return false;
    }
    if (at < text.size() && (text[at] == ',' || text[at] == '.')) {
        ++at;
        const size_t before = at;
        number(ms, 3);
        const size_t digits = at - before;
        if (digits == 1) {
            ms *= 100;
        } else if (digits == 2) {
            ms *= 10;
        }
    }
    out = h * 3600.0 + m * 60.0 + s + ms / 1000.0;
    return m < 60 && s < 60;
}

std::string trimText(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string stripTags(const std::string& text) {
    std::string out;
    bool inTag = false;
    for (const char c : text) {
        if (c == '<') {
            inTag = true;
        } else if (c == '>') {
            inTag = false;
        } else if (!inTag) {
            out += c;
        }
    }
    return out;
}

std::string collapseSpace(const std::string& text) {
    std::string out;
    bool space = false;
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            space = true;
            continue;
        }
        if (space && !out.empty()) {
            out += ' ';
        }
        space = false;
        out += c;
    }
    return out;
}

std::string cutUtf8(const std::string& text, size_t maxBytes) {
    if (text.size() <= maxBytes) {
        return text;
    }
    size_t end = maxBytes;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    return text.substr(0, end);
}

fs::path utf8Path(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

}

std::vector<SubtitleCue> parseSrt(const std::string& input) {
    std::string text = input;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
        start = end + 1;
    }
    std::vector<SubtitleCue> cues;
    for (size_t i = 0; i < lines.size() && cues.size() < kMaxSubtitleCues; ++i) {
        const size_t arrow = lines[i].find("-->");
        if (arrow == std::string::npos) {
            continue;
        }
        SubtitleCue cue;
        if (!parseSrtTime(lines[i].substr(0, arrow), cue.start) || !parseSrtTime(lines[i].substr(arrow + 3), cue.end) || cue.end < cue.start) {
            continue;
        }
        std::string body;
        size_t j = i + 1;
        for (; j < lines.size() && !trimText(lines[j]).empty(); ++j) {
            if (lines[j].find("-->") != std::string::npos) {
                break;
            }
            if (!body.empty()) {
                body += '\n';
            }
            body += stripTags(lines[j]);
        }
        cue.text = cutUtf8(trimText(body), 1000);
        cues.push_back(std::move(cue));
        i = j > i ? j - 1 : i;
    }
    std::stable_sort(cues.begin(), cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) { return a.start < b.start; });
    return cues;
}

const SubtitleCue* subtitleAt(const std::vector<SubtitleCue>& cues, double seconds) {
    auto it = std::upper_bound(cues.begin(), cues.end(), seconds, [](double value, const SubtitleCue& cue) { return value < cue.start; });
    while (it != cues.begin()) {
        --it;
        if (seconds >= it->start && seconds < it->end) {
            return &*it;
        }
        if (it->end <= seconds && it->start + 600.0 < seconds) {
            break;
        }
    }
    return nullptr;
}

bool validSubtitleName(const std::string& name) {
    if (name.empty() || name.size() > 128 || name.find("..") != std::string::npos || name.find('/') != std::string::npos || name.find('\\') != std::string::npos || name.find(':') != std::string::npos) {
        return false;
    }
    if (name.size() < 5) {
        return false;
    }
    std::string ending = name.substr(name.size() - 4);
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c); });
    return ending == ".srt";
}

bool validWebTextUrl(const std::string& url) {
    if (url.size() > 400 || url.find(' ') != std::string::npos) {
        return false;
    }
    return (url.rfind("http://", 0) == 0 && url.size() > 7) || (url.rfind("https://", 0) == 0 && url.size() > 8);
}

std::string webTextFromBody(const std::string& body, const std::string& key) {
    if (!key.empty()) {
        nlohmann::json doc = nlohmann::json::parse(body, nullptr, false);
        if (doc.is_discarded()) {
            return std::string();
        }
        const nlohmann::json* node = &doc;
        size_t start = 0;
        while (start <= key.size()) {
            size_t end = key.find('.', start);
            if (end == std::string::npos) {
                end = key.size();
            }
            const std::string part = key.substr(start, end - start);
            if (node->is_object()) {
                auto it = node->find(part);
                if (it == node->end()) {
                    return std::string();
                }
                node = &*it;
            } else if (node->is_array() && !part.empty() && part.find_first_not_of("0123456789") == std::string::npos && std::atoi(part.c_str()) < static_cast<int>(node->size())) {
                node = &(*node)[static_cast<size_t>(std::atoi(part.c_str()))];
            } else {
                return std::string();
            }
            start = end + 1;
        }
        std::string value;
        if (node->is_string()) {
            value = node->get<std::string>();
        } else if (node->is_number_integer()) {
            value = std::to_string(node->get<long long>());
        } else if (node->is_number()) {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%.2f", node->get<double>());
            value = buffer;
        } else if (node->is_boolean()) {
            value = node->get<bool>() ? "true" : "false";
        } else {
            return std::string();
        }
        return cutUtf8(collapseSpace(value), kMaxWebText);
    }
    const std::string trimmed = trimText(body);
    std::string text = !trimmed.empty() && trimmed[0] == '<' ? stripTags(trimmed) : trimmed;
    return cutUtf8(collapseSpace(text), kMaxWebText);
}

SubtitleFiles& SubtitleFiles::instance() {
    static SubtitleFiles files;
    return files;
}

fs::path SubtitleFiles::folder() const {
    if (!testFolder_.empty()) {
        return testFolder_;
    }
    return utf8Path(userDataDir()) / "subtitles";
}

void SubtitleFiles::setFolderForTests(const fs::path& folder) {
    std::lock_guard<std::mutex> lock(mutex_);
    testFolder_ = folder;
    entries_.clear();
}

std::string SubtitleFiles::textAt(const std::string& name, double seconds) {
    if (!validSubtitleName(name)) {
        return std::string();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    Entry& entry = entries_[name];
    const double now = nowSeconds();
    if (now - entry.checked > 2.0) {
        entry.checked = now;
        const fs::path path = folder() / utf8Path(name);
        std::error_code ec;
        const auto stamp = fs::last_write_time(path, ec);
        if (ec) {
            entry.cues.clear();
            entry.stamp = {};
        } else if (stamp != entry.stamp) {
            entry.stamp = stamp;
            const auto size = fs::file_size(path, ec);
            if (!ec && size <= kMaxSubtitleBytes) {
                std::ifstream file(path, std::ios::binary);
                std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                entry.cues = parseSrt(data);
            } else {
                entry.cues.clear();
            }
        }
    }
    const SubtitleCue* cue = subtitleAt(entry.cues, seconds);
    return cue != nullptr ? cue->text : std::string();
}

WebTexts& WebTexts::instance() {
    static WebTexts* texts = new WebTexts();
    return *texts;
}

void WebTexts::setRefreshSeconds(double seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    refresh_ = std::clamp(seconds, 1.0, 3600.0);
}

std::string WebTexts::text(const std::string& url, const std::string& key) {
    if (!validWebTextUrl(url)) {
        return std::string();
    }
    const std::string id = url + "\n" + key;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(id);
    if (it == entries_.end()) {
        if (entries_.size() >= kMaxWebEntries) {
            return std::string();
        }
        it = entries_.emplace(id, Entry{}).first;
    }
    Entry& entry = it->second;
    const double now = nowSeconds();
    if (!entry.running && now - entry.fetched > refresh_ && running_ < kMaxWebRequests) {
        entry.running = true;
        entry.fetched = now;
        ++running_;
        std::thread(guarded("Text source", [this, id, url, key]() {
            platform::HttpResult result;
            const bool ok = platform::httpGet(url, result);
            std::string value;
            if (ok && result.status >= 200 && result.status < 300 && result.body.size() <= 1024u * 1024u) {
                value = webTextFromBody(std::string(result.body.begin(), result.body.end()), key);
            } else {
                logLine("Web text could not be read: " + url);
            }
            std::lock_guard<std::mutex> done(mutex_);
            auto found = entries_.find(id);
            if (found != entries_.end()) {
                if (ok) {
                    found->second.text = value;
                }
                found->second.running = false;
                found->second.fetched = nowSeconds();
            }
            --running_;
        })).detach();
    }
    return entry.text;
}

}
