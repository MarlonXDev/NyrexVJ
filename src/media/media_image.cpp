#include "media/media_image.hpp"

#include "core/utf.hpp"
#include "scene3d/image_decode.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <tuple>

namespace nvj {

namespace {

std::string extensionOf(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos) {
        return std::string();
    }
    std::string extension = name.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

}

bool isImageFileName(const std::string& name) {
    const std::string extension = extensionOf(name);
    return extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".bmp" || extension == ".tga" || extension == ".gif" || extension == ".tif" || extension == ".tiff";
}

bool isVideoFileName(const std::string& name) {
    const std::string extension = extensionOf(name);
    return extension == ".mp4" || extension == ".mov" || extension == ".m4v" || extension == ".mkv" || extension == ".avi" || extension == ".webm";
}

void premultiplyAlpha(std::vector<uint8_t>& rgba) {
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
        const unsigned alpha = rgba[i + 3];
        if (alpha == 255) {
            continue;
        }
        rgba[i] = static_cast<uint8_t>((rgba[i] * alpha + 127) / 255);
        rgba[i + 1] = static_cast<uint8_t>((rgba[i + 1] * alpha + 127) / 255);
        rgba[i + 2] = static_cast<uint8_t>((rgba[i + 2] * alpha + 127) / 255);
    }
}

bool loadMediaImage(const std::filesystem::path& file, SceneImage& out, std::string& error) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec) {
        error = "the file cannot be read";
        return false;
    }
    if (size == 0 || size > kMaxMediaFileBytes) {
        error = size == 0 ? "the file is empty" : "the file is larger than 256 MiB";
        return false;
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        error = "the file cannot be opened";
        return false;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (stream.gcount() != static_cast<std::streamsize>(bytes.size())) {
        error = "the file could not be read completely";
        return false;
    }
    SceneImage image;
    if (!decodeMediaImage(bytes.data(), bytes.size(), kMaxMediaImageDimension, kMaxMediaImageBytes, image, error)) {
        return false;
    }
    premultiplyAlpha(image.rgba);
    shrinkImage(image, kMaxShownImageSide);
    out = std::move(image);
    return true;
}

bool loadMediaFrames(const std::filesystem::path& file, std::vector<SceneImage>& frames, std::vector<int>& delaysMs, std::string& error, const std::atomic<bool>* cancelled) {
    frames.clear();
    delaysMs.clear();
    const std::u8string nameText = file.filename().u8string();
    if (extensionOf(std::string(nameText.begin(), nameText.end())) != ".gif") {
        SceneImage single;
        if (!loadMediaImage(file, single, error)) {
            return false;
        }
        frames.push_back(std::move(single));
        delaysMs.push_back(0);
        return true;
    }
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec || size == 0 || size > kMaxMediaFileBytes) {
        error = ec ? "the file cannot be read" : (size == 0 ? "the file is empty" : "the file is larger than 256 MiB");
        return false;
    }
    std::ifstream stream(file, std::ios::binary);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!stream || stream.gcount() != static_cast<std::streamsize>(bytes.size())) {
        error = "the file could not be read completely";
        return false;
    }
    if (cancelled != nullptr && cancelled->load()) {
        error = "loading was cancelled";
        return false;
    }
    if (!decodeGifFrames(bytes.data(), bytes.size(), kMaxMediaImageDimension, kMaxGifBytes, frames, delaysMs, error)) {
        return false;
    }
    for (SceneImage& frame : frames) {
        premultiplyAlpha(frame.rgba);
        shrinkImage(frame, kMaxShownImageSide);
    }
    return true;
}

bool findImageSequence(const std::filesystem::path& folder, ImageSequence& out) {
    namespace fs = std::filesystem;
    std::error_code ec;
    struct Group {
        int count = 0;
        int first = 0;
    };
    std::map<std::tuple<std::string, size_t, std::string>, Group> groups;
    int scanned = 0;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end && scanned < 20000; it.increment(ec)) {
        ++scanned;
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::u8string nameText = it->path().filename().u8string();
        const std::string name(nameText.begin(), nameText.end());
        if (!isImageFileName(name) || extensionOf(name) == ".gif") {
            continue;
        }
        const size_t dot = name.find_last_of('.');
        const std::string stem = name.substr(0, dot);
        size_t digits = 0;
        while (digits < stem.size() && digits < 9 && std::isdigit(static_cast<unsigned char>(stem[stem.size() - 1 - digits]))) {
            ++digits;
        }
        if (digits == 0) {
            continue;
        }
        const std::string prefix = stem.substr(0, stem.size() - digits);
        const int number = std::stoi(stem.substr(stem.size() - digits));
        Group& group = groups[{prefix, digits, name.substr(dot)}];
        group.first = group.count == 0 ? number : std::min(group.first, number);
        ++group.count;
    }
    const decltype(groups)::value_type* best = nullptr;
    for (const auto& entry : groups) {
        if (entry.second.count >= 2 && (best == nullptr || entry.second.count > best->second.count)) {
            best = &entry;
        }
    }
    if (best == nullptr) {
        return false;
    }
    std::string prefix;
    for (const char c : std::get<0>(best->first)) {
        prefix += c;
        if (c == '%') {
            prefix += '%';
        }
    }
    const std::string file = prefix + "%0" + std::to_string(std::get<1>(best->first)) + "d" + std::get<2>(best->first);
    const std::u8string folderText = folder.u8string();
    std::string base(folderText.begin(), folderText.end());
    if (!base.empty() && base.back() != '/' && base.back() != '\\') {
        base += '/';
    }
    out.pattern = base + file;
    out.first = best->second.first;
    out.count = best->second.count;
    return true;
}

bool isSequencePattern(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t mark = name.find("%0");
    return mark != std::string::npos && mark + 3 < name.size() && std::isdigit(static_cast<unsigned char>(name[mark + 2])) && name[mark + 3] == 'd' && isImageFileName(name);
}

namespace {

struct SequenceParts {
    std::filesystem::path folder;
    std::string prefix;
    size_t digits = 0;
    std::string suffix;

    bool matches(const std::string& name) const {
        if (name.size() != prefix.size() + digits + suffix.size() || name.compare(0, prefix.size(), prefix) != 0 || name.compare(prefix.size() + digits, suffix.size(), suffix) != 0) {
            return false;
        }
        for (size_t i = 0; i < digits; ++i) {
            if (!std::isdigit(static_cast<unsigned char>(name[prefix.size() + i]))) {
                return false;
            }
        }
        return true;
    }
};

bool splitSequence(const std::string& pattern, SequenceParts& out) {
    if (!isSequencePattern(pattern)) {
        return false;
    }
    const size_t slash = pattern.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? pattern : pattern.substr(slash + 1);
    out.folder = utf::toPath(slash == std::string::npos ? std::string(".") : pattern.substr(0, slash));
    const size_t mark = name.find("%0");
    for (size_t i = 0; i < mark; ++i) {
        out.prefix += name[i];
        if (name[i] == '%' && i + 1 < mark && name[i + 1] == '%') {
            ++i;
        }
    }
    out.digits = static_cast<size_t>(name[mark + 2] - '0');
    out.suffix = name.substr(mark + 4);
    return out.digits > 0;
}

}

std::filesystem::path sequenceFolder(const std::string& pattern) {
    SequenceParts parts;
    return splitSequence(pattern, parts) ? parts.folder : std::filesystem::path();
}

std::vector<std::filesystem::path> sequenceFiles(const std::string& pattern, size_t limit) {
    std::vector<std::filesystem::path> files;
    SequenceParts parts;
    if (!splitSequence(pattern, parts)) {
        return files;
    }
    std::error_code ec;
    for (std::filesystem::directory_iterator it(parts.folder, ec), end; !ec && it != end && files.size() < limit; it.increment(ec)) {
        std::error_code entryEc;
        if (parts.matches(utf::fromPath(it->path().filename())) && it->is_regular_file(entryEc) && !entryEc) {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

int sequenceStartFor(const std::string& pattern) {
    if (!isSequencePattern(pattern)) {
        return 0;
    }
    const size_t slash = pattern.find_last_of("/\\");
    const std::string folder = slash == std::string::npos ? std::string(".") : pattern.substr(0, slash);
    ImageSequence found;
    if (!findImageSequence(std::filesystem::path(std::u8string(folder.begin(), folder.end())), found)) {
        return 0;
    }
    return found.first;
}

}
