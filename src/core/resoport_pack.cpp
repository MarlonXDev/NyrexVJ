#include "core/resoport_pack.hpp"

#include "core/archive.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace nvj::resoport_pack {

namespace {

namespace fs = std::filesystem;

constexpr const char* kMarker = ".nyrexvj-pack-staging";
constexpr const char* kStagingPrefix = "pack-";
constexpr size_t kStagingNameLength = 21;
constexpr size_t kStagingPathOverhead = 1 + kStagingNameLength + 1 + 5;
constexpr unsigned long long kMaxDirectoryBytes = 64ull * 1024ull * 1024ull;
constexpr size_t kDisplayLength = 120;

std::string utf8Of(const fs::path& path) {
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string genericUtf8Of(const fs::path& path) {
    const auto text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

std::string lowerAscii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + 32);
        }
    }
    return text;
}

bool endsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

unsigned int le16(const unsigned char* p) {
    return static_cast<unsigned int>(p[0]) | (static_cast<unsigned int>(p[1]) << 8);
}

unsigned long long le32(const unsigned char* p) {
    return static_cast<unsigned long long>(p[0]) | (static_cast<unsigned long long>(p[1]) << 8) | (static_cast<unsigned long long>(p[2]) << 16) | (static_cast<unsigned long long>(p[3]) << 24);
}

bool decodeUtf8(const std::string& text, size_t& index, char32_t& code) {
    const unsigned char lead = static_cast<unsigned char>(text[index]);
    if (lead < 0x80) {
        code = lead;
        ++index;
        return true;
    }
    size_t length = 0;
    char32_t minimum = 0;
    if ((lead & 0xE0) == 0xC0) {
        length = 2;
        code = lead & 0x1F;
        minimum = 0x80;
    } else if ((lead & 0xF0) == 0xE0) {
        length = 3;
        code = lead & 0x0F;
        minimum = 0x800;
    } else if ((lead & 0xF8) == 0xF0) {
        length = 4;
        code = lead & 0x07;
        minimum = 0x10000;
    } else {
        return false;
    }
    if (index + length > text.size()) {
        return false;
    }
    for (size_t i = 1; i < length; ++i) {
        const unsigned char next = static_cast<unsigned char>(text[index + i]);
        if ((next & 0xC0) != 0x80) {
            return false;
        }
        code = (code << 6) | (next & 0x3F);
    }
    if (code < minimum || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
        return false;
    }
    index += length;
    return true;
}

void appendUtf8(std::string& out, char32_t code) {
    if (code < 0x80) {
        out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

char32_t foldCode(char32_t c) {
    if (c < 0x80) {
        return (c >= 'A' && c <= 'Z') ? c + 32 : c;
    }
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) {
        return c + 32;
    }
    if ((c >= 0x100 && c <= 0x12F) || (c >= 0x132 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) {
        return (c & 1) == 0 ? c + 1 : c;
    }
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) {
        return (c & 1) != 0 ? c + 1 : c;
    }
    if (c == 0x130) {
        return 'i';
    }
    if (c == 0x178) {
        return 0xFF;
    }
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) {
        return c + 32;
    }
    if (c == 0x3C2) {
        return 0x3C3;
    }
    if (c >= 0x410 && c <= 0x42F) {
        return c + 32;
    }
    if (c >= 0x400 && c <= 0x40F) {
        return c + 80;
    }
    if (c == 0x212A) {
        return 'k';
    }
    return c;
}

bool hiddenCodePoint(char32_t c) {
    return (c >= 0x80 && c <= 0x9F) || c == 0xAD || c == 0x180E || (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) ||
           (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF || (c >= 0xFFF9 && c <= 0xFFFB) || c == 0xFFFE || c == 0xFFFF || (c >= 0xE0000 && c <= 0xE007F);
}

bool separatorLookalike(char32_t c) {
    switch (c) {
    case 0x2024:
    case 0x2025:
    case 0x2044:
    case 0x2215:
    case 0x2216:
    case 0xFE52:
    case 0xFE55:
    case 0xFE68:
    case 0xFF0E:
    case 0xFF0F:
    case 0xFF1A:
    case 0xFF3C:
        return true;
    default:
        return false;
    }
}

bool deviceName(const std::string& part) {
    size_t length = part.find('.');
    if (length == std::string::npos) {
        length = part.size();
    }
    while (length > 0 && part[length - 1] == ' ') {
        --length;
    }
    const std::string base = lowerAscii(part.substr(0, length));
    if (base == "con" || base == "prn" || base == "aux" || base == "nul" || base == "conin$" || base == "conout$" || base == "clock$") {
        return true;
    }
    if (base.size() == 4 && (base.compare(0, 3, "com") == 0 || base.compare(0, 3, "lpt") == 0) && base[3] >= '0' && base[3] <= '9') {
        return true;
    }
    if (base.size() == 5 && (base.compare(0, 3, "com") == 0 || base.compare(0, 3, "lpt") == 0) && static_cast<unsigned char>(base[3]) == 0xC2) {
        const unsigned char last = static_cast<unsigned char>(base[4]);
        return last == 0xB9 || last == 0xB2 || last == 0xB3;
    }
    return false;
}

bool checkComponent(const std::string& part, const Limits& limits, std::string& reason) {
    if (part.empty()) {
        reason = "empty-part";
        return false;
    }
    if (part == "..") {
        reason = "traversal";
        return false;
    }
    if (part == ".") {
        reason = "dot-part";
        return false;
    }
    if (part.size() > limits.maxComponentBytes) {
        reason = "too-long";
        return false;
    }
    size_t index = 0;
    while (index < part.size()) {
        char32_t code = 0;
        if (!decodeUtf8(part, index, code)) {
            reason = "bad-utf8";
            return false;
        }
        if (code < 0x20 || code == 0x7F) {
            reason = "control-char";
            return false;
        }
        if (code == '<' || code == '>' || code == '"' || code == '|' || code == '?' || code == '*') {
            reason = "forbidden-char";
            return false;
        }
        if (hiddenCodePoint(code)) {
            reason = "hidden-unicode";
            return false;
        }
        if (separatorLookalike(code)) {
            reason = "separator-lookalike";
            return false;
        }
    }
    if (part.back() == '.' || part.back() == ' ') {
        reason = "trailing-dot-or-space";
        return false;
    }
    if (deviceName(part)) {
        reason = "device-name";
        return false;
    }
    return true;
}

std::string displayName(const std::string& name) {
    std::string out;
    for (size_t i = 0; i < name.size() && out.size() < kDisplayLength; ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        out.push_back(c < 0x20 || c == 0x7F ? '?' : static_cast<char>(c));
    }
    size_t index = 0;
    std::string clean;
    while (index < out.size()) {
        const size_t start = index;
        char32_t code = 0;
        if (decodeUtf8(out, index, code)) {
            if (hiddenCodePoint(code) || separatorLookalike(code)) {
                clean.push_back('?');
            } else {
                clean.append(out, start, index - start);
            }
        } else {
            clean.push_back('?');
            index = start + 1;
        }
    }
    return clean;
}

class NameRegistry {
public:
    bool add(const std::string& path, bool directory, std::string& reason) {
        const std::string key = foldName(path);
        const auto existing = files_.find(key);
        if (directory) {
            if (existing != files_.end()) {
                reason = "file-and-folder";
                return false;
            }
        } else {
            if (existing != files_.end()) {
                reason = existing->second == path ? "duplicate" : "case-variant";
                return false;
            }
            if (dirs_.count(key) != 0) {
                reason = "file-and-folder";
                return false;
            }
        }
        size_t slash = key.find('/');
        while (slash != std::string::npos) {
            const std::string prefix = key.substr(0, slash);
            if (files_.count(prefix) != 0) {
                reason = "file-and-folder";
                return false;
            }
            dirs_.insert(prefix);
            slash = key.find('/', slash + 1);
        }
        if (directory) {
            dirs_.insert(key);
        } else {
            files_[key] = path;
        }
        return true;
    }

private:
    std::unordered_map<std::string, std::string> files_;
    std::unordered_set<std::string> dirs_;
};

bool cancelRequested(const Options& options) {
    return options.cancel != nullptr && options.cancel->load();
}

bool keepGoing(const Options& options, Stage stage, unsigned long long done, unsigned long long total) {
    if (cancelRequested(options)) {
        return false;
    }
    if (options.progress && !options.progress(stage, done, total)) {
        return false;
    }
    return true;
}

bool checkPathBudget(const std::string& path, const Limits& limits, size_t rootBudget, std::string& reason) {
    if (!checkEntryName(path, limits, reason)) {
        return false;
    }
    if (rootBudget + 1 + path.size() > limits.maxFullPathBytes) {
        reason = "too-long";
        return false;
    }
    return true;
}

struct ZipItem {
    std::string path;
    bool directory = false;
    unsigned long long size = 0;
    unsigned long long packed = 0;
    unsigned long long offset = 0;
    unsigned long long end = 0;
};

struct ZipScan {
    ErrorKind error = ErrorKind::None;
    std::string message;
    bool cancelled = false;
    std::vector<Finding> findings;
    std::vector<ZipItem> items;
    unsigned long long unpacked = 0;
    unsigned long long archiveBytes = 0;
    size_t files = 0;
};

void failScan(ZipScan& scan, ErrorKind kind, const std::string& message) {
    if (scan.error == ErrorKind::None) {
        scan.error = kind;
        scan.message = message;
    }
}

void addFinding(ZipScan& scan, const Limits& limits, ErrorKind kind, const std::string& entry, const std::string& reason) {
    if (scan.findings.size() < limits.maxFindings) {
        scan.findings.push_back({kind, displayName(entry), reason});
    }
    if (scan.error == ErrorKind::None) {
        scan.error = kind;
    }
}

bool readAt(std::ifstream& in, unsigned long long offset, unsigned char* buffer, size_t size) {
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    in.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(size));
    return static_cast<bool>(in) && static_cast<size_t>(in.gcount()) == size;
}

void scanZip(const fs::path& archive, const Options& options, size_t rootBudget, ZipScan& scan) {
    const Limits& limits = options.limits;
    std::ifstream in(archive, std::ios::binary);
    if (!in) {
        failScan(scan, ErrorKind::Unreadable, "The archive cannot be opened");
        return;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff endPosition = in.tellg();
    if (endPosition < 0) {
        failScan(scan, ErrorKind::Unreadable, "The archive cannot be read");
        return;
    }
    const unsigned long long fileSize = static_cast<unsigned long long>(endPosition);
    scan.archiveBytes = fileSize;
    if (fileSize < 22) {
        failScan(scan, ErrorKind::NotAnArchive, "The file is too short for a zip archive");
        return;
    }
    unsigned char head[4];
    if (!readAt(in, 0, head, 4) || head[0] != 0x50 || head[1] != 0x4B || !((head[2] == 3 && head[3] == 4) || (head[2] == 5 && head[3] == 6))) {
        failScan(scan, ErrorKind::NotAnArchive, "The file does not start like a zip archive");
        return;
    }
    const size_t tailSize = static_cast<size_t>(std::min<unsigned long long>(fileSize, 22 + 65535));
    std::vector<unsigned char> tail(tailSize);
    if (!readAt(in, fileSize - tailSize, tail.data(), tailSize)) {
        failScan(scan, ErrorKind::Unreadable, "The archive cannot be read");
        return;
    }
    size_t eocd = std::string::npos;
    for (size_t i = tailSize - 22 + 1; i-- > 0;) {
        if (tail[i] == 0x50 && tail[i + 1] == 0x4B && tail[i + 2] == 0x05 && tail[i + 3] == 0x06) {
            eocd = i;
            break;
        }
    }
    if (eocd == std::string::npos) {
        failScan(scan, ErrorKind::NotAnArchive, "The end of the zip archive was not found");
        return;
    }
    const size_t commentLength = le16(&tail[eocd + 20]);
    if (eocd + 22 + commentLength != tailSize) {
        failScan(scan, ErrorKind::Damaged, "The end of the archive is ambiguous");
        return;
    }
    for (size_t j = eocd; j-- > 0;) {
        if (tail[j] == 0x50 && tail[j + 1] == 0x4B && tail[j + 2] == 0x05 && tail[j + 3] == 0x06 && j + 22 + le16(&tail[j + 20]) == tailSize) {
            failScan(scan, ErrorKind::Damaged, "The end of the archive is ambiguous");
            return;
        }
    }
    const unsigned long long eocdOffset = fileSize - tailSize + eocd;
    if (le16(&tail[eocd + 4]) != 0 || le16(&tail[eocd + 6]) != 0 || le16(&tail[eocd + 8]) != le16(&tail[eocd + 10])) {
        failScan(scan, ErrorKind::Unsupported, "Split zip archives are not supported");
        return;
    }
    if (eocdOffset >= 20) {
        unsigned char locator[4];
        if (readAt(in, eocdOffset - 20, locator, 4) && locator[0] == 0x50 && locator[1] == 0x4B && locator[2] == 0x06 && locator[3] == 0x07) {
            failScan(scan, ErrorKind::Unsupported, "Zip64 archives are not supported");
            return;
        }
    }
    const unsigned int entryTotal = le16(&tail[eocd + 10]);
    const unsigned long long directorySize = le32(&tail[eocd + 12]);
    const unsigned long long directoryOffset = le32(&tail[eocd + 16]);
    if (entryTotal == 0xFFFF || directorySize == 0xFFFFFFFFull || directoryOffset == 0xFFFFFFFFull) {
        failScan(scan, ErrorKind::Unsupported, "Zip64 archives are not supported");
        return;
    }
    if (entryTotal > limits.maxEntries) {
        failScan(scan, ErrorKind::TooManyEntries, "The archive has too many entries");
        return;
    }
    if (directorySize > kMaxDirectoryBytes) {
        failScan(scan, ErrorKind::TooLarge, "The directory of the archive is too large");
        return;
    }
    if (directoryOffset + directorySize > eocdOffset) {
        failScan(scan, ErrorKind::Damaged, "The directory of the archive is damaged");
        return;
    }
    std::vector<unsigned char> directory(static_cast<size_t>(directorySize));
    if (!directory.empty() && !readAt(in, directoryOffset, directory.data(), directory.size())) {
        failScan(scan, ErrorKind::Unreadable, "The archive cannot be read");
        return;
    }

    NameRegistry registry;
    size_t position = 0;
    for (unsigned int i = 0; i < entryTotal; ++i) {
        if ((i % 64) == 0 && !keepGoing(options, Stage::Scanning, i, entryTotal)) {
            scan.cancelled = true;
            failScan(scan, ErrorKind::Cancelled, "Cancelled");
            return;
        }
        if (position + 46 > directory.size() || le32(&directory[position]) != 0x02014B50ull) {
            failScan(scan, ErrorKind::Damaged, "The directory of the archive is damaged");
            return;
        }
        const unsigned char* p = &directory[position];
        const unsigned int madeBy = le16(p + 4);
        const unsigned int flags = le16(p + 8);
        const unsigned int method = le16(p + 10);
        const unsigned long long packed = le32(p + 20);
        const unsigned long long size = le32(p + 24);
        const size_t nameLength = le16(p + 28);
        const size_t extraLength = le16(p + 30);
        const size_t entryComment = le16(p + 32);
        const unsigned int disk = le16(p + 34);
        const unsigned long long external = le32(p + 38);
        const unsigned long long offset = le32(p + 42);
        if (position + 46 + nameLength + extraLength + entryComment > directory.size()) {
            failScan(scan, ErrorKind::Damaged, "The directory of the archive is damaged");
            return;
        }
        const std::string raw(reinterpret_cast<const char*>(p + 46), nameLength);
        const unsigned char* extra = p + 46 + nameLength;
        position += 46 + nameLength + extraLength + entryComment;

        bool zip64 = size == 0xFFFFFFFFull || packed == 0xFFFFFFFFull || offset == 0xFFFFFFFFull;
        for (size_t at = 0; at + 4 <= extraLength;) {
            const unsigned int id = le16(extra + at);
            const size_t length = le16(extra + at + 2);
            if (at + 4 + length > extraLength) {
                failScan(scan, ErrorKind::Damaged, "The directory of the archive is damaged");
                return;
            }
            if (id == 0x0001) {
                zip64 = true;
            }
            at += 4 + length;
        }
        if (zip64) {
            failScan(scan, ErrorKind::Unsupported, "Zip64 archives are not supported");
            return;
        }

        const bool directoryEntry = !raw.empty() && raw.back() == '/';
        const std::string path = directoryEntry ? raw.substr(0, raw.size() - 1) : raw;
        std::string reason;
        if (!checkPathBudget(path, limits, rootBudget, reason)) {
            addFinding(scan, limits, ErrorKind::UnsafePath, raw, reason);
            continue;
        }
        if ((flags & 0x2041u) != 0) {
            addFinding(scan, limits, ErrorKind::Unsupported, raw, "encrypted");
            continue;
        }
        if (method != 0 && method != 8) {
            addFinding(scan, limits, ErrorKind::Unsupported, raw, "method");
            continue;
        }
        if (disk != 0) {
            addFinding(scan, limits, ErrorKind::Unsupported, raw, "split");
            continue;
        }
        if (method == 0 && packed != size) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "stored-size");
            continue;
        }
        const unsigned int host = madeBy >> 8;
        const unsigned long long mode = (external >> 16) & 0xF000u;
        if (mode == 0xA000u) {
            addFinding(scan, limits, ErrorKind::LinkEntry, raw, "symlink");
            continue;
        }
        if ((host == 0 || host == 10) && (external & 0x400u) != 0) {
            addFinding(scan, limits, ErrorKind::LinkEntry, raw, "reparse-point");
            continue;
        }
        if (mode == 0x1000u || mode == 0x2000u || mode == 0x6000u || mode == 0xC000u) {
            addFinding(scan, limits, ErrorKind::SpecialEntry, raw, "special-file");
            continue;
        }
        if (mode != 0 && mode != 0x8000u && mode != 0x4000u) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "type-mismatch");
            continue;
        }
        if (mode != 0 && (mode == 0x4000u) != directoryEntry) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "type-mismatch");
            continue;
        }
        if (directoryEntry && (size != 0 || packed > 2)) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "folder-with-data");
            continue;
        }
        if (!registry.add(path, directoryEntry, reason)) {
            addFinding(scan, limits, ErrorKind::DuplicateEntry, raw, reason);
            continue;
        }
        if (size > limits.maxEntryBytes) {
            addFinding(scan, limits, ErrorKind::TooLarge, raw, "entry-size");
            continue;
        }
        scan.unpacked += size;
        if (scan.unpacked > limits.maxTotalBytes) {
            addFinding(scan, limits, ErrorKind::TooLarge, raw, "total-size");
            scan.unpacked -= size;
            continue;
        }
        if (size > limits.ratioMinBytes && static_cast<double>(size) > static_cast<double>(std::max<unsigned long long>(packed, 1)) * limits.maxRatio) {
            addFinding(scan, limits, ErrorKind::CompressionRatio, raw, "entry-ratio");
            continue;
        }

        unsigned char local[30];
        if (!readAt(in, offset, local, 30) || le32(local) != 0x04034B50ull) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "local-header");
            continue;
        }
        const size_t localName = le16(local + 26);
        const size_t localExtra = le16(local + 28);
        std::string localText(localName, '\0');
        if (localName != nameLength || le16(local + 8) != method || (localName > 0 && !readAt(in, offset + 30, reinterpret_cast<unsigned char*>(&localText[0]), localName)) || localText != raw) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "local-header-differs");
            continue;
        }
        const unsigned long long dataStart = offset + 30 + localName + localExtra;
        const unsigned long long dataEnd = dataStart + packed;
        if (dataEnd > directoryOffset) {
            addFinding(scan, limits, ErrorKind::Damaged, raw, "data-outside");
            continue;
        }

        ZipItem item;
        item.path = path;
        item.directory = directoryEntry;
        item.size = size;
        item.packed = packed;
        item.offset = offset;
        item.end = dataEnd;
        scan.items.push_back(std::move(item));
        if (!directoryEntry) {
            ++scan.files;
        }
    }
    if (position != directory.size()) {
        failScan(scan, ErrorKind::Damaged, "The directory of the archive is damaged");
        return;
    }
    keepGoing(options, Stage::Scanning, entryTotal, entryTotal);
    if (scan.findings.empty()) {
        std::vector<const ZipItem*> order;
        order.reserve(scan.items.size());
        for (const ZipItem& item : scan.items) {
            order.push_back(&item);
        }
        std::sort(order.begin(), order.end(), [](const ZipItem* a, const ZipItem* b) { return a->offset < b->offset; });
        for (size_t i = 1; i < order.size(); ++i) {
            if (order[i - 1]->end > order[i]->offset) {
                scan.findings.push_back({ErrorKind::Damaged, displayName(order[i]->path), "overlap"});
                failScan(scan, ErrorKind::Damaged, "Entries of the archive overlap");
                return;
            }
        }
        if (scan.unpacked > limits.ratioMinBytes && static_cast<double>(scan.unpacked) > static_cast<double>(fileSize) * limits.maxRatio) {
            scan.findings.push_back({ErrorKind::CompressionRatio, std::string(), "total-ratio"});
            failScan(scan, ErrorKind::CompressionRatio, "The archive expands far more than a normal archive does");
        }
    }
}

bool tarHeaderLooksValid(const unsigned char* header) {
    if (header[0] == 0) {
        return false;
    }
    unsigned long long unsignedSum = 0;
    long long signedSum = 0;
    for (size_t i = 0; i < 512; ++i) {
        const unsigned char c = (i >= 148 && i < 156) ? ' ' : header[i];
        unsignedSum += c;
        signedSum += static_cast<signed char>(c);
    }
    size_t i = 148;
    while (i < 156 && header[i] == ' ') {
        ++i;
    }
    unsigned long long stored = 0;
    size_t digits = 0;
    for (; i < 156 && header[i] >= '0' && header[i] <= '7'; ++i) {
        stored = stored * 8 + (header[i] - '0');
        ++digits;
    }
    return digits > 0 && (stored == unsignedSum || static_cast<long long>(stored) == signedSum);
}

Signature signatureOfHead(const unsigned char* head, size_t got) {
    if (got == 0) {
        return Signature::Empty;
    }
    const auto starts = [head, got](const unsigned char* magic, size_t size) { return got >= size && std::memcmp(head, magic, size) == 0; };
    if (got >= 4 && head[0] == 0x50 && head[1] == 0x4B && ((head[2] == 3 && head[3] == 4) || (head[2] == 5 && head[3] == 6))) {
        return Signature::Zip;
    }
    static const unsigned char kXz[6] = {0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00};
    static const unsigned char kSevenZip[6] = {0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C};
    static const unsigned char kRar[6] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07};
    static const unsigned char kZstd[4] = {0x28, 0xB5, 0x2F, 0xFD};
    static const unsigned char kSqlite[16] = {'S', 'Q', 'L', 'i', 't', 'e', ' ', 'f', 'o', 'r', 'm', 'a', 't', ' ', '3', 0};
    if (starts(kXz, sizeof(kXz))) {
        return Signature::Xz;
    }
    if (starts(kSevenZip, sizeof(kSevenZip))) {
        return Signature::SevenZip;
    }
    if (starts(kRar, sizeof(kRar))) {
        return Signature::Rar;
    }
    if (starts(kZstd, sizeof(kZstd))) {
        return Signature::Zstd;
    }
    if (starts(kSqlite, sizeof(kSqlite))) {
        return Signature::Sqlite;
    }
    if (got == 512 && tarHeaderLooksValid(head)) {
        return Signature::Tar;
    }
    if (got >= 3 && head[0] == 0x1F && head[1] == 0x8B && head[2] == 0x08) {
        return Signature::Gzip;
    }
    if (got >= 4 && head[0] == 'B' && head[1] == 'Z' && head[2] == 'h' && head[3] >= '1' && head[3] <= '9') {
        return Signature::Bzip2;
    }
    size_t i = 0;
    if (got >= 3 && head[0] == 0xEF && head[1] == 0xBB && head[2] == 0xBF) {
        i = 3;
    }
    while (i < got && (head[i] == ' ' || head[i] == '\t' || head[i] == '\r' || head[i] == '\n')) {
        ++i;
    }
    if (i < got && head[i] == '<') {
        return Signature::Xml;
    }
    return Signature::Unknown;
}

std::string hexOf(const unsigned char* data, size_t count) {
    static const char kDigits[] = "0123456789ABCDEF";
    std::string out;
    for (size_t i = 0; i < count; ++i) {
        if (i > 0) {
            out.push_back(' ');
        }
        out.push_back(kDigits[data[i] >> 4]);
        out.push_back(kDigits[data[i] & 0x0F]);
    }
    return out;
}

std::string firstXmlElement(const unsigned char* head, size_t got) {
    for (size_t i = 0; i + 1 < got; ++i) {
        if (head[i] != '<') {
            continue;
        }
        const unsigned char first = head[i + 1];
        if (!((first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') || first == '_')) {
            continue;
        }
        std::string name;
        for (size_t j = i + 1; j < got && name.size() < 64; ++j) {
            const unsigned char c = head[j];
            const bool part = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':';
            if (!part) {
                break;
            }
            name.push_back(static_cast<char>(c));
        }
        return name;
    }
    return std::string();
}

bool archiveSignature(Signature signature) {
    switch (signature) {
    case Signature::Zip:
    case Signature::Tar:
    case Signature::Xz:
    case Signature::Gzip:
    case Signature::Bzip2:
    case Signature::SevenZip:
    case Signature::Rar:
    case Signature::Zstd:
        return true;
    case Signature::Unknown:
    case Signature::Empty:
    case Signature::Xml:
    case Signature::Sqlite:
        break;
    }
    return false;
}

NoticeKind noticeFor(Extension extension, Signature signature) {
    if (extension == Extension::Unverified) {
        return NoticeKind::UnverifiedName;
    }
    if (archiveSignature(signature) || extension == Extension::Archive) {
        return NoticeKind::Archive;
    }
    return NoticeKind::None;
}

bool compositionEntry(const std::string& path) {
    if (!endsWith(lowerAscii(path), ".avc")) {
        return false;
    }
    size_t start = 0;
    while (start <= path.size()) {
        const size_t slash = path.find('/', start);
        const size_t stop = slash == std::string::npos ? path.size() : slash;
        const std::string part = path.substr(start, stop - start);
        if (part == "__MACOSX") {
            return false;
        }
        if (slash == std::string::npos) {
            return part.compare(0, 2, "._") != 0;
        }
        start = slash + 1;
    }
    return true;
}

ErrorKind classifyExtractorError(const std::string& message) {
    const std::string text = lowerAscii(message);
    const auto has = [&text](const char* part) { return text.find(part) != std::string::npos; };
    if (has("announced")) {
        return ErrorKind::Damaged;
    }
    if (has("too many entries")) {
        return ErrorKind::TooManyEntries;
    }
    if (has("unsafe path")) {
        return ErrorKind::UnsafePath;
    }
    if (has("link")) {
        return ErrorKind::LinkEntry;
    }
    if (has("larger than allowed")) {
        return ErrorKind::TooLarge;
    }
    if (has("encrypted") || has("zip64") || has("unsupported compression") || has("not supported on this system") || has("xz library")) {
        return ErrorKind::Unsupported;
    }
    if (has("not a zip")) {
        return ErrorKind::NotAnArchive;
    }
    if (has("disk full")) {
        return ErrorKind::NoSpace;
    }
    if (has("damaged") || has("checksum") || has("ends too early") || has("header")) {
        return ErrorKind::Damaged;
    }
    if (has("cannot be opened") || has("cannot be read")) {
        return ErrorKind::Unreadable;
    }
    return ErrorKind::ExtractFailed;
}

void fail(Result& result, ErrorKind kind, const std::string& message) {
    result.ok = false;
    result.error = kind;
    result.cancelled = kind == ErrorKind::Cancelled;
    result.message = message.empty() ? describe(kind) : message;
}

std::string findingMessage(const Finding& finding) {
    std::string text = describe(finding.kind);
    if (!finding.entry.empty()) {
        text += ": " + finding.entry;
    }
    if (!finding.reason.empty()) {
        text += " (" + finding.reason + ")";
    }
    return text;
}

void failFromFindings(Result& result, const std::vector<Finding>& findings, ErrorKind kind, const std::string& message) {
    result.findings = findings;
    fail(result, kind, findings.empty() ? message : findingMessage(findings.front()));
}

bool prepare(const fs::path& archive, Result& result, bool byContent = false) {
    const Extension extension = classifyExtension(archive);
    if (!byContent) {
        if (extension == Extension::Unverified) {
            fail(result, ErrorKind::UnverifiedFormat, "Not supported: the format of this file type is not documented and was never checked against a real file");
            return false;
        }
        if (extension == Extension::Composition) {
            fail(result, ErrorKind::NotAnArchive, "This is a composition file, not an archive");
            return false;
        }
        if (extension == Extension::Unknown) {
            fail(result, ErrorKind::NotAnArchive, "Only .zip, .tar and .tar.xz archives can be unpacked");
            return false;
        }
    }
    std::error_code ec;
    if (!fs::is_regular_file(archive, ec)) {
        fail(result, ErrorKind::Unreadable, "The archive cannot be opened");
        return false;
    }
    const auto size = fs::file_size(archive, ec);
    if (ec) {
        fail(result, ErrorKind::Unreadable, "The archive cannot be read");
        return false;
    }
    result.archiveBytes = static_cast<unsigned long long>(size);
    result.container = detectContainer(archive);
    if (result.container == Container::Xml) {
        fail(result, ErrorKind::NotAnArchive, "The file is plain XML, not an archive");
        return false;
    }
    if (result.container == Container::Unknown) {
        fail(result, ErrorKind::NotAnArchive, "The file is not a zip, tar or tar.xz archive");
        return false;
    }
    if (result.container == Container::TarXz && !archive::xzAvailable()) {
        fail(result, ErrorKind::Unsupported, "The xz library is not available on this computer");
        return false;
    }
    return true;
}

void fillFromScan(Result& result, const ZipScan& scan) {
    result.findings = scan.findings;
    result.entryCount = scan.items.size();
    result.unpackedBytes = scan.unpacked;
    result.archiveBytes = scan.archiveBytes != 0 ? scan.archiveBytes : result.archiveBytes;
    result.ratio = result.archiveBytes > 0 ? static_cast<double>(scan.unpacked) / static_cast<double>(result.archiveBytes) : 0.0;
    result.files.clear();
    for (const ZipItem& item : scan.items) {
        if (!item.directory) {
            result.files.push_back(item.path);
        }
    }
}

struct WalkResult {
    bool ok = true;
    ErrorKind kind = ErrorKind::None;
    std::string message;
    std::vector<Finding> findings;
    std::set<std::string> files;
    unsigned long long bytes = 0;
};

void walkStaging(const fs::path& root, const Limits& limits, WalkResult& walk) {
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::none, ec);
    const fs::recursive_directory_iterator end;
    if (ec) {
        walk.ok = false;
        walk.kind = ErrorKind::ExtractFailed;
        walk.message = "The staging folder cannot be read";
        return;
    }
    for (; it != end; it.increment(ec)) {
        if (ec) {
            walk.ok = false;
            walk.kind = ErrorKind::ExtractFailed;
            walk.message = "The staging folder cannot be read";
            return;
        }
        std::error_code statusEc;
        const fs::file_status status = it->symlink_status(statusEc);
        if (statusEc) {
            walk.ok = false;
            walk.kind = ErrorKind::ExtractFailed;
            walk.message = "The staging folder cannot be read";
            return;
        }
        const fs::path relative = it->path().lexically_relative(root);
        const std::string shown = displayName(genericUtf8Of(relative));
        if (fs::is_symlink(status)) {
            walk.ok = false;
            if (walk.findings.size() < limits.maxFindings) {
                walk.findings.push_back({ErrorKind::LinkEntry, shown, "symlink"});
            }
            if (walk.kind == ErrorKind::None) {
                walk.kind = ErrorKind::LinkEntry;
            }
            continue;
        }
        if (fs::is_directory(status)) {
            continue;
        }
        if (!fs::is_regular_file(status)) {
            walk.ok = false;
            if (walk.findings.size() < limits.maxFindings) {
                walk.findings.push_back({ErrorKind::SpecialEntry, shown, "special-file"});
            }
            if (walk.kind == ErrorKind::None) {
                walk.kind = ErrorKind::SpecialEntry;
            }
            continue;
        }
        std::error_code sizeEc;
        const auto size = it->file_size(sizeEc);
        if (!sizeEc) {
            walk.bytes += static_cast<unsigned long long>(size);
        }
        fs::path preferred = relative;
        preferred.make_preferred();
        walk.files.insert(utf8Of(preferred));
    }
}

std::set<std::string> nativeSet(const std::vector<std::string>& names) {
    std::set<std::string> out;
    for (const std::string& name : names) {
        fs::path path(name);
        path.make_preferred();
        out.insert(utf8Of(path));
    }
    return out;
}

bool hiddenComponent(const fs::path& relative) {
    for (const fs::path& part : relative) {
        const std::string name = utf8Of(part);
        if (name == "__MACOSX") {
            return true;
        }
    }
    const std::string leaf = utf8Of(relative.filename());
    return leaf.compare(0, 2, "._") == 0;
}

struct NameHook {
    NameHook(const Limits& limitsIn, size_t rootBudgetIn) : limits(limitsIn), rootBudget(rootBudgetIn) {}

    const Limits& limits;
    size_t rootBudget;
    const std::unordered_set<std::string>* expected = nullptr;
    NameRegistry registry;
    bool violated = false;
    Finding finding;

    std::string operator()(const std::string& name, bool) {
        if (violated) {
            return "..";
        }
        if (expected != nullptr) {
            if (expected->count(name) == 0) {
                violated = true;
                finding = {ErrorKind::Damaged, displayName(name), "scan-mismatch"};
                return "..";
            }
            return name;
        }
        std::string path = name;
        while (path.compare(0, 2, "./") == 0) {
            path.erase(0, 2);
        }
        if (path.empty()) {
            return std::string();
        }
        const bool folder = path.back() == '/';
        if (folder) {
            path.pop_back();
        }
        std::string reason;
        if (!checkPathBudget(path, limits, rootBudget, reason)) {
            violated = true;
            finding = {ErrorKind::UnsafePath, displayName(name), reason};
            return "..";
        }
        if (!registry.add(path, folder, reason)) {
            violated = true;
            finding = {ErrorKind::DuplicateEntry, displayName(name), reason};
            return "..";
        }
        return folder ? std::string() : path;
    }
};

unsigned long long saturatingAdd(unsigned long long a, unsigned long long b) {
    return a > ~0ull - b ? ~0ull : a + b;
}

void runUnpack(const fs::path& archivePath, const fs::path& stagingParent, const Options& options, Result& result, bool byContent = false) {
    const Limits& limits = options.limits;
    if (cancelRequested(options)) {
        fail(result, ErrorKind::Cancelled, "Cancelled");
        return;
    }
    if (!prepare(archivePath, result, byContent)) {
        return;
    }

    const size_t rootBudget = stagingParent.native().size() + kStagingPathOverhead;
    ZipScan scan;
    std::unordered_set<std::string> expected;
    unsigned long long needed = 0;
    if (result.container == Container::Zip) {
        scanZip(archivePath, options, rootBudget, scan);
        fillFromScan(result, scan);
        if (scan.cancelled) {
            fail(result, ErrorKind::Cancelled, "Cancelled");
            return;
        }
        if (scan.error != ErrorKind::None) {
            failFromFindings(result, scan.findings, scan.error, scan.message);
            return;
        }
        for (const ZipItem& item : scan.items) {
            if (!item.directory) {
                expected.insert(item.path);
            }
        }
        needed = scan.unpacked;
    } else if (result.container == Container::TarXz) {
        needed = limits.maxTotalBytes;
    } else {
        needed = std::min(result.archiveBytes, limits.maxTotalBytes);
    }

    std::error_code ec;
    fs::create_directories(stagingParent, ec);
    if (ec) {
        fail(result, ErrorKind::StagingFailed, "The staging folder cannot be created");
        return;
    }
    const fs::space_info space = fs::space(stagingParent, ec);
    if (!ec && space.available < saturatingAdd(needed, limits.minFreeBytes)) {
        fail(result, ErrorKind::NoSpace, describe(ErrorKind::NoSpace));
        return;
    }

    auto staging = std::make_shared<Staging>();
    std::string stagingError;
    if (!staging->create(stagingParent, stagingError)) {
        fail(result, ErrorKind::StagingFailed, stagingError);
        return;
    }
    if (cancelRequested(options)) {
        fail(result, ErrorKind::Cancelled, "Cancelled");
        return;
    }

    NameHook hook(limits, rootBudget);
    if (result.container == Container::Zip) {
        hook.expected = &expected;
    }
    bool userCancelled = false;
    archive::Options extractOptions;
    extractOptions.maxTotalBytes = limits.maxTotalBytes;
    extractOptions.maxEntryBytes = limits.maxEntryBytes;
    extractOptions.maxEntries = limits.maxEntries;
    extractOptions.map = [&hook](const std::string& name, bool directory) { return hook(name, directory); };
    extractOptions.progress = [&](unsigned long long done, unsigned long long total) {
        if (!keepGoing(options, Stage::Unpacking, done, total)) {
            userCancelled = true;
            return false;
        }
        return true;
    };

    archive::Result extracted;
    if (result.container == Container::Zip) {
        extracted = archive::extractZip(archivePath, staging->root(), extractOptions);
    } else if (result.container == Container::TarXz) {
        extracted = archive::extractTarXz(archivePath, staging->root(), extractOptions);
    } else {
        extracted = archive::extractTar(archivePath, staging->root(), extractOptions);
    }

    if (hook.violated) {
        failFromFindings(result, {hook.finding}, hook.finding.kind, std::string());
        return;
    }
    if (userCancelled || extracted.cancelled) {
        fail(result, ErrorKind::Cancelled, "Cancelled");
        return;
    }
    if (!extracted.ok) {
        const ErrorKind kind = classifyExtractorError(extracted.error);
        fail(result, kind, extracted.error.empty() ? describe(kind) : extracted.error);
        return;
    }
    if (!keepGoing(options, Stage::Verifying, 0, 1)) {
        fail(result, ErrorKind::Cancelled, "Cancelled");
        return;
    }

    WalkResult walk;
    walkStaging(staging->root(), limits, walk);
    if (!walk.ok) {
        failFromFindings(result, walk.findings, walk.kind, walk.message);
        return;
    }
    if (nativeSet(extracted.files) != walk.files || extracted.files.size() != walk.files.size()) {
        failFromFindings(result, {Finding{ErrorKind::Damaged, std::string(), "staging-mismatch"}}, ErrorKind::Damaged, "The unpacked files do not match the list of the archive");
        return;
    }
    if (result.container == Container::Zip) {
        if (extracted.files.size() != scan.files || walk.bytes != scan.unpacked) {
            failFromFindings(result, {Finding{ErrorKind::Damaged, std::string(), "staging-mismatch"}}, ErrorKind::Damaged, "The unpacked files do not match the list of the archive");
            return;
        }
    } else {
        result.unpackedBytes = walk.bytes;
        result.entryCount = walk.files.size();
        result.files = extracted.files;
        result.ratio = result.archiveBytes > 0 ? static_cast<double>(walk.bytes) / static_cast<double>(result.archiveBytes) : 0.0;
        if (walk.bytes > limits.ratioMinBytes && static_cast<double>(walk.bytes) > static_cast<double>(result.archiveBytes) * limits.maxRatio) {
            failFromFindings(result, {Finding{ErrorKind::CompressionRatio, std::string(), "total-ratio"}}, ErrorKind::CompressionRatio, describe(ErrorKind::CompressionRatio));
            return;
        }
    }

    std::vector<std::string> found = findCompositions(staging->root());
    if (limits.maxEntries > 0 && found.size() > limits.maxEntries) {
        found.resize(limits.maxEntries);
    }
    result.compositions = std::move(found);
    if (options.requireComposition) {
        if (result.compositions.empty()) {
            fail(result, ErrorKind::NoComposition, describe(ErrorKind::NoComposition));
            return;
        }
        if (result.compositions.size() > 1) {
            fail(result, ErrorKind::SeveralCompositions, describe(ErrorKind::SeveralCompositions));
            return;
        }
    }
    result.staging = staging;
    result.ok = true;
    result.error = ErrorKind::None;
    result.message.clear();
}

}

Staging::~Staging() {
    remove();
}

bool Staging::create(const fs::path& parent, std::string& error) {
    remove();
    std::error_code ec;
    fs::create_directories(parent, ec);
    if (ec) {
        error = "The staging folder cannot be created";
        return false;
    }
    std::random_device device;
    std::mt19937_64 engine((static_cast<std::uint64_t>(device()) << 32) ^ static_cast<std::uint64_t>(device()) ^ static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
    for (int attempt = 0; attempt < 16; ++attempt) {
        char name[40];
        std::snprintf(name, sizeof(name), "%s%016llx", kStagingPrefix, static_cast<unsigned long long>(engine()));
        const fs::path candidate = parent / name;
        ec.clear();
        if (!fs::create_directory(candidate, ec)) {
            if (ec) {
                error = "The staging folder cannot be created";
                return false;
            }
            continue;
        }
        std::ofstream marker(candidate / kMarker, std::ios::binary | std::ios::trunc);
        marker.close();
        const fs::path files = candidate / "files";
        if (!marker || !fs::create_directory(files, ec)) {
            std::error_code removeEc;
            fs::remove_all(candidate, removeEc);
            error = "The staging folder cannot be created";
            return false;
        }
        directory_ = candidate;
        root_ = files;
        active_ = true;
        return true;
    }
    error = "The staging folder cannot be created";
    return false;
}

void Staging::remove() {
    if (active_) {
        std::error_code ec;
        fs::remove_all(directory_, ec);
        active_ = false;
    }
}

void Staging::keep() {
    active_ = false;
}

Extension classifyExtension(const fs::path& file) {
    const std::string name = lowerAscii(utf8Of(file.filename()));
    if (endsWith(name, ".tar.xz") || endsWith(name, ".txz") || endsWith(name, ".zip") || endsWith(name, ".tar")) {
        return Extension::Archive;
    }
    if (endsWith(name, ".avc")) {
        return Extension::Composition;
    }
    if (endsWith(name, ".pack") || endsWith(name, ".avc2")) {
        return Extension::Unverified;
    }
    return Extension::Unknown;
}

Signature sniffSignature(const fs::path& file) {
    std::error_code kindError;
    if (fs::is_directory(file, kindError)) {
        return Signature::Unknown;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return Signature::Unknown;
    }
    unsigned char head[512] = {};
    in.read(reinterpret_cast<char*>(head), sizeof(head));
    if (in.bad()) {
        return Signature::Unknown;
    }
    return signatureOfHead(head, static_cast<size_t>(in.gcount()));
}

Container detectContainer(const fs::path& file) {
    switch (sniffSignature(file)) {
    case Signature::Zip:
        return Container::Zip;
    case Signature::Xz:
        return Container::TarXz;
    case Signature::Tar:
        return Container::Tar;
    case Signature::Xml:
        return Container::Xml;
    case Signature::Unknown:
    case Signature::Empty:
    case Signature::Gzip:
    case Signature::Bzip2:
    case Signature::SevenZip:
    case Signature::Rar:
    case Signature::Zstd:
    case Signature::Sqlite:
        break;
    }
    return Container::Unknown;
}

FileExam examineFile(const fs::path& file) {
    FileExam exam;
    exam.fileName = displayName(utf8Of(file.filename()));
    exam.extension = classifyExtension(file);
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        exam.notice = noticeFor(exam.extension, Signature::Unknown);
        return exam;
    }
    const auto size = fs::file_size(file, ec);
    if (ec) {
        exam.notice = noticeFor(exam.extension, Signature::Unknown);
        return exam;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        exam.notice = noticeFor(exam.extension, Signature::Unknown);
        return exam;
    }
    unsigned char head[512] = {};
    in.read(reinterpret_cast<char*>(head), sizeof(head));
    const size_t got = static_cast<size_t>(in.gcount());
    exam.readable = true;
    exam.bytes = static_cast<unsigned long long>(size);
    exam.signature = signatureOfHead(head, got);
    exam.firstBytes = hexOf(head, std::min<size_t>(got, 16));
    if (exam.signature == Signature::Xml) {
        exam.firstElement = firstXmlElement(head, got);
    }
    exam.notice = noticeFor(exam.extension, exam.signature);
    return exam;
}

bool checkEntryName(const std::string& name, const Limits& limits, std::string& reason) {
    reason.clear();
    if (name.empty()) {
        reason = "empty-part";
        return false;
    }
    if (name.size() > limits.maxPathBytes) {
        reason = "too-long";
        return false;
    }
    if (name.find('\0') != std::string::npos) {
        reason = "control-char";
        return false;
    }
    if (name.find('\\') != std::string::npos) {
        reason = "backslash";
        return false;
    }
    if (name.find(':') != std::string::npos) {
        reason = "drive-or-stream";
        return false;
    }
    if (name.front() == '/') {
        reason = "absolute";
        return false;
    }
    size_t depth = 0;
    size_t start = 0;
    while (true) {
        size_t end = name.find('/', start);
        if (end == std::string::npos) {
            end = name.size();
        }
        if (!checkComponent(name.substr(start, end - start), limits, reason)) {
            return false;
        }
        ++depth;
        if (end == name.size()) {
            break;
        }
        start = end + 1;
    }
    if (depth > limits.maxDepth) {
        reason = "too-deep";
        return false;
    }
    return true;
}

std::string foldName(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    size_t index = 0;
    while (index < name.size()) {
        const size_t start = index;
        char32_t code = 0;
        if (!decodeUtf8(name, index, code)) {
            out.push_back(name[start]);
            index = start + 1;
            continue;
        }
        appendUtf8(out, foldCode(code));
    }
    return out;
}

std::vector<std::string> findCompositions(const fs::path& root) {
    std::vector<std::string> found;
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::none, ec);
    const fs::recursive_directory_iterator end;
    if (ec) {
        return found;
    }
    for (; it != end; it.increment(ec)) {
        if (ec) {
            break;
        }
        std::error_code statusEc;
        const fs::file_status status = it->symlink_status(statusEc);
        if (statusEc || !fs::is_regular_file(status)) {
            continue;
        }
        if (lowerAscii(utf8Of(it->path().extension())) != ".avc") {
            continue;
        }
        const fs::path relative = it->path().lexically_relative(root);
        if (hiddenComponent(relative)) {
            continue;
        }
        found.push_back(genericUtf8Of(relative));
    }
    std::sort(found.begin(), found.end());
    return found;
}

Result inspect(const fs::path& archivePath, const fs::path& stagingParent, const Options& options) {
    Result result;
    try {
        if (!prepare(archivePath, result)) {
            return result;
        }
        if (result.container != Container::Zip) {
            result.ok = true;
            result.listed = false;
            result.message = "The entries of a tar archive are checked while it is unpacked into the staging folder";
            return result;
        }
        ZipScan scan;
        scanZip(archivePath, options, stagingParent.native().size() + kStagingPathOverhead, scan);
        fillFromScan(result, scan);
        result.listed = true;
        if (scan.cancelled) {
            fail(result, ErrorKind::Cancelled, "Cancelled");
            return result;
        }
        if (scan.error != ErrorKind::None) {
            failFromFindings(result, scan.findings, scan.error, scan.message);
            return result;
        }
        result.ok = true;
    } catch (const std::exception& e) {
        fail(result, ErrorKind::Internal, std::string(describe(ErrorKind::Internal)) + ": " + e.what());
    } catch (...) {
        fail(result, ErrorKind::Internal, describe(ErrorKind::Internal));
    }
    return result;
}

Result unpack(const fs::path& archivePath, const fs::path& stagingParent, const Options& options) {
    Result result;
    try {
        runUnpack(archivePath, stagingParent, options, result);
    } catch (const std::exception& e) {
        result.staging.reset();
        fail(result, ErrorKind::Internal, std::string(describe(ErrorKind::Internal)) + ": " + e.what());
    } catch (...) {
        result.staging.reset();
        fail(result, ErrorKind::Internal, describe(ErrorKind::Internal));
    }
    if (!result.ok) {
        result.staging.reset();
    }
    return result;
}

namespace {

void listZipEntries(const fs::path& file, const fs::path& stagingParent, const Options& options, Investigation& out) {
    ZipScan scan;
    scanZip(file, options, stagingParent.native().size() + kStagingPathOverhead, scan);
    out.findings = scan.findings;
    for (const ZipItem& item : scan.items) {
        out.entries.push_back({displayName(item.path), item.size, item.directory});
        if (!item.directory && compositionEntry(item.path)) {
            out.compositions.push_back(displayName(item.path));
        }
    }
    std::sort(out.compositions.begin(), out.compositions.end());
    out.entryCount = scan.items.size();
    out.unpackedBytes = scan.unpacked;
    out.archiveBytes = scan.archiveBytes != 0 ? scan.archiveBytes : out.archiveBytes;
    out.ratio = out.archiveBytes > 0 ? static_cast<double>(scan.unpacked) / static_cast<double>(out.archiveBytes) : 0.0;
    out.listed = scan.error == ErrorKind::None || !scan.findings.empty() || !scan.items.empty();
    if (scan.cancelled) {
        out.cancelled = true;
        out.error = ErrorKind::Cancelled;
        out.message = "Cancelled";
        return;
    }
    if (scan.error != ErrorKind::None) {
        out.error = scan.error;
        out.message = scan.findings.empty() ? scan.message : findingMessage(scan.findings.front());
        return;
    }
    out.ok = true;
}

void listThroughStaging(const fs::path& file, const fs::path& stagingParent, const Options& options, Investigation& out) {
    Result unpacked;
    runUnpack(file, stagingParent, options, unpacked, true);
    out.viaStaging = true;
    out.archiveBytes = unpacked.archiveBytes != 0 ? unpacked.archiveBytes : out.archiveBytes;
    if (!unpacked.ok) {
        out.cancelled = unpacked.cancelled;
        out.error = unpacked.error;
        out.message = unpacked.message;
        out.findings = unpacked.findings;
        out.listed = !unpacked.findings.empty();
        unpacked.staging.reset();
        return;
    }
    std::map<std::string, unsigned long long> sizes;
    std::error_code ec;
    const fs::path root = unpacked.root();
    fs::recursive_directory_iterator it(root, fs::directory_options::none, ec);
    const fs::recursive_directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        std::error_code statusEc;
        const fs::file_status status = it->symlink_status(statusEc);
        if (statusEc || !fs::is_regular_file(status)) {
            continue;
        }
        std::error_code sizeEc;
        const auto size = it->file_size(sizeEc);
        sizes[genericUtf8Of(it->path().lexically_relative(root))] = sizeEc ? 0ull : static_cast<unsigned long long>(size);
    }
    for (const auto& item : sizes) {
        out.entries.push_back({displayName(item.first), item.second, false});
    }
    for (const std::string& name : unpacked.compositions) {
        out.compositions.push_back(displayName(name));
    }
    out.entryCount = out.entries.size();
    out.unpackedBytes = unpacked.unpackedBytes;
    out.ratio = unpacked.ratio;
    out.listed = true;
    out.ok = true;
    unpacked.staging.reset();
}

}

bool importableContainer(Container container) {
    return container == Container::Zip || container == Container::Tar || container == Container::TarXz;
}

bool importableArchive(const FileExam& exam, Container container) {
    return exam.readable && exam.notice == NoticeKind::Archive && exam.extension == Extension::Archive && importableContainer(container);
}

ArchiveImport unpackForImport(const fs::path& archive, const fs::path& stagingParent, const Options& userOptions) {
    ArchiveImport out;
    const FileExam exam = examineFile(archive);
    if (!importableArchive(exam, detectContainer(archive))) {
        out.unpacked.error = exam.extension == Extension::Unverified ? ErrorKind::UnverifiedFormat : ErrorKind::Unsupported;
        out.unpacked.message = describe(out.unpacked.error);
        return out;
    }
    Options options = userOptions;
    options.requireComposition = true;
    out.unpacked = unpack(archive, stagingParent, options);
    if (!out.unpacked.ok) {
        out.unpacked.staging.reset();
        return out;
    }
    if (out.unpacked.compositions.size() != 1 || !out.unpacked.staging) {
        out.unpacked.ok = false;
        out.unpacked.error = ErrorKind::Internal;
        out.unpacked.message = describe(ErrorKind::Internal);
        out.unpacked.staging.reset();
        return out;
    }
    const fs::path root = out.unpacked.root();
    const fs::path file = (root / fs::path(out.unpacked.compositions[0])).lexically_normal();
    const fs::path relative = file.lexically_relative(root.lexically_normal());
    std::error_code ec;
    const fs::file_status status = fs::symlink_status(file, ec);
    if (ec || !fs::is_regular_file(status) || relative.empty() || *relative.begin() == "..") {
        out.unpacked.ok = false;
        out.unpacked.error = ErrorKind::UnsafePath;
        out.unpacked.message = describe(ErrorKind::UnsafePath);
        out.unpacked.staging.reset();
        return out;
    }
    out.composition = file;
    out.compositionName = out.unpacked.compositions[0];
    return out;
}

Investigation investigate(const fs::path& file, const fs::path& stagingParent, const Options& userOptions) {
    Investigation out;
    Options options = userOptions;
    options.requireComposition = false;
    try {
        out.exam = examineFile(file);
        out.archiveBytes = out.exam.bytes;
        if (cancelRequested(options)) {
            out.cancelled = true;
            out.error = ErrorKind::Cancelled;
            out.message = "Cancelled";
            return out;
        }
        if (!out.exam.readable) {
            out.error = ErrorKind::Unreadable;
            out.message = "The file cannot be opened";
            return out;
        }
        switch (out.exam.signature) {
        case Signature::Zip:
            listZipEntries(file, stagingParent, options, out);
            break;
        case Signature::Tar:
        case Signature::Xz:
            listThroughStaging(file, stagingParent, options, out);
            break;
        case Signature::Gzip:
        case Signature::Bzip2:
        case Signature::SevenZip:
        case Signature::Rar:
        case Signature::Zstd:
            out.error = ErrorKind::Unsupported;
            out.message = "The container is recognised by its first bytes, but NyrexVJ cannot list or unpack it";
            break;
        case Signature::Unknown:
        case Signature::Empty:
        case Signature::Xml:
        case Signature::Sqlite:
            out.error = ErrorKind::NotAnArchive;
            out.message = "The first bytes do not match a zip, tar or tar.xz archive";
            break;
        }
    } catch (const std::exception& e) {
        out.ok = false;
        out.error = ErrorKind::Internal;
        out.message = std::string(describe(ErrorKind::Internal)) + ": " + e.what();
    } catch (...) {
        out.ok = false;
        out.error = ErrorKind::Internal;
        out.message = describe(ErrorKind::Internal);
    }
    return out;
}

std::string formatInvestigation(const Investigation& investigation, size_t maxEntries) {
    const FileExam& exam = investigation.exam;
    std::string text = "NyrexVJ file inspection. Nothing was imported and nothing was changed.\n";
    text += "File: " + exam.fileName + "\n";
    if (!exam.readable) {
        text += "The file cannot be read.\n";
        return text;
    }
    char buffer[160];
    text += "Size: " + std::to_string(exam.bytes) + " bytes\n";
    text += "First bytes (hex): " + exam.firstBytes + "\n";
    text += std::string("Container, from the first bytes only: ") + signatureKey(exam.signature) + "\n";
    if (!exam.firstElement.empty()) {
        text += "First XML element in the first 512 bytes: " + exam.firstElement + "\n";
    }
    switch (exam.notice) {
    case NoticeKind::UnverifiedName:
        text += "Import: not supported. The format of .pack and .avc2 files is not documented and was never checked against a real file.\n";
        break;
    case NoticeKind::Archive:
        text += "Import: archives are not imported. Unpack the archive with another program and import the .avc file inside it.\n";
        break;
    case NoticeKind::None:
        text += "Import: nothing is imported by this inspection.\n";
        break;
    }
    if (investigation.cancelled) {
        text += "Listing: cancelled.\n";
        return text;
    }
    if (investigation.ok) {
        text += investigation.viaStaging ? "Listing: complete. A tar archive is checked by unpacking it into a temporary folder that is removed again.\n" : "Listing: complete. The entries were read from the directory of the zip archive; nothing was unpacked.\n";
    } else if (investigation.listed) {
        text += "Listing: refused. " + investigation.message + "\n";
    } else {
        text += "Listing: not possible. " + investigation.message + "\n";
    }
    if (investigation.listed || investigation.ok) {
        const double ratio = investigation.ratio;
        std::snprintf(buffer, sizeof(buffer), "Entries: %zu, unpacked size: %llu bytes, size of the archive: %llu bytes, ratio %.1f to 1\n", investigation.entryCount, investigation.unpackedBytes, investigation.archiveBytes, ratio);
        text += buffer;
        std::snprintf(buffer, sizeof(buffer), "Composition files (.avc): %zu\n", investigation.compositions.size());
        text += buffer;
        for (const std::string& name : investigation.compositions) {
            text += "  " + name + "\n";
        }
    }
    if (!investigation.findings.empty()) {
        text += "Refused entries:\n";
        for (const Finding& finding : investigation.findings) {
            text += "  " + findingMessage(finding) + "\n";
        }
    }
    if (!investigation.entries.empty()) {
        text += "Entries:\n";
        size_t shown = 0;
        for (const EntryInfo& entry : investigation.entries) {
            if (shown >= maxEntries) {
                break;
            }
            ++shown;
            if (entry.directory) {
                text += "  " + entry.path + "/  (folder)\n";
            } else {
                text += "  " + entry.path + "  " + std::to_string(entry.size) + " bytes\n";
            }
        }
        if (investigation.entries.size() > shown) {
            std::snprintf(buffer, sizeof(buffer), "  ... and %zu more entries\n", investigation.entries.size() - shown);
            text += buffer;
        }
    }
    text += "This list holds names and sizes only, no media. Read it before you send it to anyone.\n";
    return text;
}

int inspectCommand(const fs::path& file, const fs::path& stagingParent, std::FILE* out) {
    cleanupStaging(stagingParent, std::chrono::hours(1));
    const Investigation investigation = investigate(file, stagingParent, Options());
    const std::string text = formatInvestigation(investigation, 100000);
    std::fwrite(text.data(), 1, text.size(), out);
    std::fflush(out);
    if (!investigation.exam.readable) {
        return 1;
    }
    return investigation.ok ? 0 : 2;
}

size_t cleanupStaging(const fs::path& stagingParent, std::chrono::seconds olderThan) {
    std::error_code ec;
    fs::directory_iterator it(stagingParent, ec);
    const fs::directory_iterator end;
    if (ec) {
        return 0;
    }
    std::vector<fs::path> stale;
    const auto now = fs::file_time_type::clock::now();
    for (; it != end; it.increment(ec)) {
        if (ec) {
            break;
        }
        const std::string name = utf8Of(it->path().filename());
        if (name.size() != kStagingNameLength || name.compare(0, 5, kStagingPrefix) != 0) {
            continue;
        }
        bool hex = true;
        for (size_t i = 5; i < name.size(); ++i) {
            const char c = name[i];
            hex = hex && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        }
        std::error_code statusEc;
        const fs::file_status status = it->symlink_status(statusEc);
        if (!hex || statusEc || fs::is_symlink(status) || !fs::is_directory(status)) {
            continue;
        }
        const fs::path marker = it->path() / kMarker;
        const fs::file_status markerStatus = fs::symlink_status(marker, statusEc);
        if (statusEc || !fs::is_regular_file(markerStatus)) {
            continue;
        }
        const auto written = fs::last_write_time(marker, statusEc);
        if (statusEc) {
            continue;
        }
        if (olderThan.count() > 0 && now - written < olderThan) {
            continue;
        }
        stale.push_back(it->path());
    }
    size_t removed = 0;
    for (const fs::path& path : stale) {
        std::error_code removeEc;
        fs::remove_all(path, removeEc);
        if (!removeEc) {
            ++removed;
        }
    }
    return removed;
}

const char* errorKey(ErrorKind kind) {
    switch (kind) {
    case ErrorKind::None:
        return "none";
    case ErrorKind::Cancelled:
        return "cancelled";
    case ErrorKind::Unreadable:
        return "unreadable";
    case ErrorKind::UnverifiedFormat:
        return "unverified-format";
    case ErrorKind::NotAnArchive:
        return "not-an-archive";
    case ErrorKind::Unsupported:
        return "unsupported";
    case ErrorKind::Damaged:
        return "damaged";
    case ErrorKind::UnsafePath:
        return "unsafe-path";
    case ErrorKind::LinkEntry:
        return "link";
    case ErrorKind::SpecialEntry:
        return "special-file";
    case ErrorKind::DuplicateEntry:
        return "duplicate";
    case ErrorKind::TooManyEntries:
        return "too-many-entries";
    case ErrorKind::TooLarge:
        return "too-large";
    case ErrorKind::CompressionRatio:
        return "compression-ratio";
    case ErrorKind::NoSpace:
        return "no-space";
    case ErrorKind::StagingFailed:
        return "staging-failed";
    case ErrorKind::ExtractFailed:
        return "extract-failed";
    case ErrorKind::NoComposition:
        return "no-composition";
    case ErrorKind::SeveralCompositions:
        return "several-compositions";
    case ErrorKind::Internal:
        return "internal";
    }
    return "internal";
}

const char* signatureKey(Signature signature) {
    switch (signature) {
    case Signature::Empty:
        return "empty";
    case Signature::Zip:
        return "zip";
    case Signature::Tar:
        return "tar";
    case Signature::Xz:
        return "xz";
    case Signature::Xml:
        return "xml";
    case Signature::Gzip:
        return "gzip";
    case Signature::Bzip2:
        return "bzip2";
    case Signature::SevenZip:
        return "7z";
    case Signature::Rar:
        return "rar";
    case Signature::Zstd:
        return "zstd";
    case Signature::Sqlite:
        return "sqlite";
    case Signature::Unknown:
        break;
    }
    return "unknown";
}

const char* containerKey(Container container) {
    switch (container) {
    case Container::Zip:
        return "zip";
    case Container::Tar:
        return "tar";
    case Container::TarXz:
        return "tar.xz";
    case Container::Xml:
        return "xml";
    case Container::Unknown:
        break;
    }
    return "unknown";
}

std::string describe(ErrorKind kind) {
    switch (kind) {
    case ErrorKind::None:
        return std::string();
    case ErrorKind::Cancelled:
        return "Cancelled";
    case ErrorKind::Unreadable:
        return "The archive cannot be read";
    case ErrorKind::UnverifiedFormat:
        return "Not supported: the format of this file type is not documented and was never checked against a real file";
    case ErrorKind::NotAnArchive:
        return "The file is not a zip, tar or tar.xz archive";
    case ErrorKind::Unsupported:
        return "The archive uses a feature that is not supported";
    case ErrorKind::Damaged:
        return "The archive is damaged";
    case ErrorKind::UnsafePath:
        return "The archive contains an unsafe path";
    case ErrorKind::LinkEntry:
        return "The archive contains a link";
    case ErrorKind::SpecialEntry:
        return "The archive contains a special file";
    case ErrorKind::DuplicateEntry:
        return "The archive contains the same name twice";
    case ErrorKind::TooManyEntries:
        return "The archive has too many entries";
    case ErrorKind::TooLarge:
        return "The archive is larger than allowed";
    case ErrorKind::CompressionRatio:
        return "The archive expands far more than a normal archive does";
    case ErrorKind::NoSpace:
        return "There is not enough free space to unpack the archive";
    case ErrorKind::StagingFailed:
        return "The staging folder cannot be created";
    case ErrorKind::ExtractFailed:
        return "The archive cannot be unpacked";
    case ErrorKind::NoComposition:
        return "The archive contains no .avc composition";
    case ErrorKind::SeveralCompositions:
        return "The archive contains more than one .avc composition";
    case ErrorKind::Internal:
        return "An unexpected error stopped the unpacking";
    }
    return std::string();
}

}
