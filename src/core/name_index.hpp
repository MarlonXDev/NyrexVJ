#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

class NameIndex {
public:
    template <typename Item>
    int find(const std::vector<Item>& items, const std::string& name) {
        const std::lock_guard<std::mutex> lock(mutex_);
        for (; known_ < items.size(); ++known_) {
            places_.emplace(lowerCase(items[known_].name), static_cast<int>(known_));
        }
        const auto found = places_.find(lowerCase(name));
        return found != places_.end() ? found->second : -1;
    }

private:
    static std::string lowerCase(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    std::mutex mutex_;
    std::unordered_map<std::string, int> places_;
    size_t known_ = 0;
};

}
