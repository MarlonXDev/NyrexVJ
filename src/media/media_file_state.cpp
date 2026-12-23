#include "media/media_file_state.hpp"

#include "core/utf.hpp"
#include "media/media_image.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr int kMaxBoxes = 4096;

std::string lowerExtension(const fs::path& file) {
    std::string text = utf::fromPath(file.extension());
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::uint64_t bigEndian(const unsigned char* data, int count) {
    std::uint64_t value = 0;
    for (int i = 0; i < count; ++i) {
        value = (value << 8) | data[i];
    }
    return value;
}

bool movieComplete(std::ifstream& in, unsigned long long size) {
    unsigned long long at = 0;
    bool index = false;
    for (int box = 0; box < kMaxBoxes && at + 8 <= size; ++box) {
        std::array<unsigned char, 16> head{};
        in.clear();
        in.seekg(static_cast<std::streamoff>(at));
        in.read(reinterpret_cast<char*>(head.data()), at + 16 <= size ? 16 : 8);
        if (in.gcount() < 8) {
            return false;
        }
        std::uint64_t length = bigEndian(head.data(), 4);
        if (length == 1) {
            length = bigEndian(head.data() + 8, 8);
        } else if (length == 0) {
            length = size - at;
        }
        if (length < 8 || length > size - at) {
            return false;
        }
        index = index || std::memcmp(head.data() + 4, "moov", 4) == 0;
        at += length;
    }
    return index;
}

bool pictureComplete(std::ifstream& in, unsigned long long size) {
    if (size < 20) {
        return false;
    }
    std::array<char, 12> tail{};
    in.seekg(static_cast<std::streamoff>(size - tail.size()));
    in.read(tail.data(), static_cast<std::streamsize>(tail.size()));
    return in.gcount() == static_cast<std::streamsize>(tail.size()) && std::memcmp(tail.data() + 4, "IEND", 4) == 0;
}

bool fileComplete(const fs::path& file, unsigned long long size) {
    if (size == 0) {
        return false;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return false;
    }
    const std::string extension = lowerExtension(file);
    if (extension == ".mp4" || extension == ".mov" || extension == ".m4v") {
        return movieComplete(in, size);
    }
    return extension == ".png" ? pictureComplete(in, size) : true;
}

long long stampOf(fs::file_time_type time) {
    return static_cast<long long>(time.time_since_epoch().count());
}

}

MediaFileState readMediaFileState(const std::string& path) {
    MediaFileState state;
    std::error_code ec;
    if (isSequencePattern(path)) {
        for (const fs::path& frame : sequenceFiles(path, kMaxSequenceFrames)) {
            const fs::directory_entry entry(frame, ec);
            const auto size = entry.file_size(ec);
            state.bytes += ec ? 0 : static_cast<unsigned long long>(size);
            const auto time = entry.last_write_time(ec);
            if (!ec) {
                state.stamp = state.stamp == 0 ? stampOf(time) : std::max(state.stamp, stampOf(time));
            }
            state.present = true;
        }
        state.complete = state.present && state.bytes > 0;
        return state;
    }
    const fs::path file = utf::toPath(path);
    if (!fs::is_regular_file(file, ec) || ec) {
        return state;
    }
    state.present = true;
    const auto size = fs::file_size(file, ec);
    state.bytes = ec ? 0 : static_cast<unsigned long long>(size);
    const auto time = fs::last_write_time(file, ec);
    state.stamp = ec ? 0 : stampOf(time);
    return state;
}

bool mediaFileComplete(const std::string& path, const MediaFileState& state) {
    return isSequencePattern(path) ? state.complete : fileComplete(utf::toPath(path), state.bytes);
}

}
