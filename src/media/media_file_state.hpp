#pragma once

#include <cstdint>
#include <string>

namespace nvj {

struct MediaFileState {
    bool present = false;
    bool complete = false;
    long long stamp = 0;
    unsigned long long bytes = 0;
};

MediaFileState readMediaFileState(const std::string& path);
bool mediaFileComplete(const std::string& path, const MediaFileState& state);

}
