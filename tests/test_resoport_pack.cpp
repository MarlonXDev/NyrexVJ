#include "check.hpp"

#include "core/archive.hpp"
#include "core/resoport.hpp"
#include "core/resoport_pack.hpp"
#include "core/sha256.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace rp = nvj::resoport_pack;

using Bytes = std::vector<unsigned char>;

const fs::path kData = NYREXVJ_TEST_DATA;

fs::path pathOfUtf8(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

fs::path scratchRoot() {
    static const fs::path root = fs::temp_directory_path() / "nvj_resoport_pack_tests";
    return root;
}

void put16(Bytes& out, unsigned int value) {
    out.push_back(static_cast<unsigned char>(value & 0xFF));
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
}

void put32(Bytes& out, unsigned long long value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<unsigned char>((value >> (8 * i)) & 0xFF));
    }
}

void putText(Bytes& out, const std::string& text) {
    out.insert(out.end(), text.begin(), text.end());
}

Bytes bytesOf(const std::string& text) {
    return Bytes(text.begin(), text.end());
}

unsigned int crcOf(const Bytes& data) {
    return nvj::archive::crc32Update(0, data.data(), data.size());
}

Bytes filler(size_t size, unsigned int seed) {
    Bytes out(size);
    std::mt19937 engine(seed);
    for (unsigned char& c : out) {
        c = static_cast<unsigned char>(engine());
    }
    return out;
}

Bytes readBytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void writeBytes(const fs::path& path, const Bytes& data) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}

Bytes deflateStored(const Bytes& data) {
    Bytes out;
    out.push_back(0x01);
    put16(out, static_cast<unsigned int>(data.size()));
    put16(out, static_cast<unsigned int>(~data.size() & 0xFFFF));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

struct BitWriter {
    Bytes out;
    unsigned int current = 0;
    int used = 0;

    void push(unsigned int bit) {
        current |= bit << used;
        if (++used == 8) {
            out.push_back(static_cast<unsigned char>(current));
            current = 0;
            used = 0;
        }
    }

    void lsb(unsigned int value, int count) {
        for (int i = 0; i < count; ++i) {
            push((value >> i) & 1u);
        }
    }

    void msb(unsigned int value, int count) {
        for (int i = count - 1; i >= 0; --i) {
            push((value >> i) & 1u);
        }
    }

    void flush() {
        if (used > 0) {
            out.push_back(static_cast<unsigned char>(current));
            current = 0;
            used = 0;
        }
    }
};

Bytes deflateZeros(size_t matches) {
    BitWriter bits;
    bits.lsb(1, 1);
    bits.lsb(1, 2);
    bits.msb(0x30, 8);
    for (size_t i = 0; i < matches; ++i) {
        bits.msb(0xC5, 8);
        bits.msb(0, 5);
    }
    bits.msb(0, 7);
    bits.flush();
    return bits.out;
}

struct ZipSpec {
    std::string name;
    Bytes data;
    unsigned int method = 0;
    Bytes raw;
    bool hasRaw = false;
    std::optional<unsigned int> crc;
    std::optional<unsigned long long> size;
    std::optional<unsigned long long> packed;
    unsigned int flags = 0;
    unsigned int madeBy = 0x031E;
    unsigned long long external = 0x81A40000ull;
    Bytes centralExtra;
    std::optional<std::string> localName;
    std::optional<unsigned long long> offset;
};

struct ZipOptions {
    std::string comment;
    std::optional<unsigned int> entryCount;
    unsigned int diskNumber = 0;
};

ZipSpec stored(const std::string& name, const Bytes& data) {
    ZipSpec spec;
    spec.name = name;
    spec.data = data;
    return spec;
}

ZipSpec stored(const std::string& name, const std::string& text) {
    return stored(name, bytesOf(text));
}

ZipSpec folder(const std::string& name) {
    ZipSpec spec;
    spec.name = name;
    spec.external = 0x41ED0010ull;
    return spec;
}

Bytes localHeader(const ZipSpec& spec, const Bytes& raw, unsigned long long packed, unsigned long long size, unsigned int crc) {
    Bytes out;
    put32(out, 0x04034B50);
    put16(out, 20);
    put16(out, spec.flags & 0xFFFF);
    put16(out, spec.method);
    put16(out, 0);
    put16(out, 0x21);
    put32(out, crc);
    put32(out, packed);
    put32(out, size);
    const std::string name = spec.localName ? *spec.localName : spec.name;
    put16(out, static_cast<unsigned int>(name.size()));
    put16(out, 0);
    putText(out, name);
    out.insert(out.end(), raw.begin(), raw.end());
    return out;
}

Bytes buildZip(const std::vector<ZipSpec>& specs, const ZipOptions& options = ZipOptions()) {
    Bytes out;
    std::vector<unsigned long long> offsets;
    std::vector<unsigned long long> packedSizes;
    std::vector<unsigned long long> sizes;
    std::vector<unsigned int> crcs;
    for (const ZipSpec& spec : specs) {
        const Bytes raw = spec.hasRaw ? spec.raw : (spec.method == 8 ? deflateStored(spec.data) : spec.data);
        const unsigned long long packed = spec.packed ? *spec.packed : raw.size();
        const unsigned long long size = spec.size ? *spec.size : spec.data.size();
        const unsigned int crc = spec.crc ? *spec.crc : crcOf(spec.data);
        offsets.push_back(out.size());
        const Bytes header = localHeader(spec, raw, packed, size, crc);
        out.insert(out.end(), header.begin(), header.end());
        packedSizes.push_back(packed);
        sizes.push_back(size);
        crcs.push_back(crc);
    }
    const unsigned long long directoryStart = out.size();
    for (size_t i = 0; i < specs.size(); ++i) {
        const ZipSpec& spec = specs[i];
        put32(out, 0x02014B50);
        put16(out, spec.madeBy);
        put16(out, 20);
        put16(out, spec.flags & 0xFFFF);
        put16(out, spec.method);
        put16(out, 0);
        put16(out, 0x21);
        put32(out, crcs[i]);
        put32(out, packedSizes[i]);
        put32(out, sizes[i]);
        put16(out, static_cast<unsigned int>(spec.name.size()));
        put16(out, static_cast<unsigned int>(spec.centralExtra.size()));
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        put32(out, spec.external);
        put32(out, spec.offset ? *spec.offset : offsets[i]);
        putText(out, spec.name);
        out.insert(out.end(), spec.centralExtra.begin(), spec.centralExtra.end());
    }
    const unsigned long long directorySize = out.size() - directoryStart;
    put32(out, 0x06054B50);
    put16(out, options.diskNumber);
    put16(out, 0);
    const unsigned int count = options.entryCount ? *options.entryCount : static_cast<unsigned int>(specs.size());
    put16(out, count);
    put16(out, count);
    put32(out, directorySize);
    put32(out, directoryStart);
    put16(out, static_cast<unsigned int>(options.comment.size()));
    putText(out, options.comment);
    return out;
}

struct TarSpec {
    TarSpec(std::string nameIn, std::string dataIn = std::string(), char typeIn = '0', std::string linkIn = std::string()) : name(std::move(nameIn)), data(std::move(dataIn)), type(typeIn), link(std::move(linkIn)) {}

    std::string name;
    std::string data;
    char type;
    std::string link;
};

void tarHeader(Bytes& out, const std::string& name, unsigned long long size, char type, const std::string& link) {
    Bytes h(512, 0);
    std::memcpy(h.data(), name.data(), std::min<size_t>(name.size(), 100));
    std::memcpy(h.data() + 100, "0000644", 8);
    std::memcpy(h.data() + 108, "0000000", 8);
    std::memcpy(h.data() + 116, "0000000", 8);
    char sizeText[16];
    std::snprintf(sizeText, sizeof(sizeText), "%011llo", size);
    std::memcpy(h.data() + 124, sizeText, 12);
    std::memcpy(h.data() + 136, "00000000000", 12);
    std::memset(h.data() + 148, ' ', 8);
    h[156] = static_cast<unsigned char>(type);
    std::memcpy(h.data() + 157, link.data(), std::min<size_t>(link.size(), 100));
    std::memcpy(h.data() + 257, "ustar", 6);
    std::memcpy(h.data() + 263, "00", 2);
    unsigned int sum = 0;
    for (unsigned char c : h) {
        sum += c;
    }
    char sumText[16];
    std::snprintf(sumText, sizeof(sumText), "%06o", sum);
    std::memcpy(h.data() + 148, sumText, 6);
    h[154] = 0;
    h[155] = ' ';
    out.insert(out.end(), h.begin(), h.end());
}

void tarData(Bytes& out, const std::string& data) {
    out.insert(out.end(), data.begin(), data.end());
    const size_t pad = (512 - data.size() % 512) % 512;
    out.insert(out.end(), pad, 0);
}

Bytes buildTar(const std::vector<TarSpec>& specs, bool terminate = true) {
    Bytes out;
    for (const TarSpec& spec : specs) {
        if (spec.name.size() > 100) {
            std::string longName = spec.name;
            longName.push_back('\0');
            tarHeader(out, "././@LongLink", longName.size(), 'L', std::string());
            tarData(out, longName);
        }
        tarHeader(out, spec.name, spec.type == '0' ? spec.data.size() : 0, spec.type, spec.link);
        if (spec.type == '0') {
            tarData(out, spec.data);
        }
    }
    if (terminate) {
        out.insert(out.end(), 1024, 0);
    }
    return out;
}

void varint(Bytes& out, unsigned long long value) {
    while (value >= 0x80) {
        out.push_back(static_cast<unsigned char>(value | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<unsigned char>(value));
}

Bytes buildXz(const Bytes& payload) {
    Bytes out = {0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00, 0x00, 0x01};
    put32(out, crcOf(Bytes{0x00, 0x01}));
    Bytes header = {0x02, 0x00, 0x21, 0x01, 0x16, 0x00, 0x00, 0x00};
    Bytes block = header;
    put32(block, crcOf(header));
    Bytes chunks;
    size_t position = 0;
    bool first = true;
    while (position < payload.size()) {
        const size_t take = std::min<size_t>(payload.size() - position, 65536);
        chunks.push_back(first ? 0x01 : 0x02);
        chunks.push_back(static_cast<unsigned char>(((take - 1) >> 8) & 0xFF));
        chunks.push_back(static_cast<unsigned char>((take - 1) & 0xFF));
        chunks.insert(chunks.end(), payload.begin() + static_cast<std::ptrdiff_t>(position), payload.begin() + static_cast<std::ptrdiff_t>(position + take));
        position += take;
        first = false;
    }
    chunks.push_back(0x00);
    block.insert(block.end(), chunks.begin(), chunks.end());
    while (block.size() % 4 != 0) {
        block.push_back(0);
    }
    put32(block, crcOf(payload));
    out.insert(out.end(), block.begin(), block.end());
    const unsigned long long unpadded = 12 + chunks.size() + 4;
    Bytes index = {0x00};
    varint(index, 1);
    varint(index, unpadded);
    varint(index, payload.size());
    while ((index.size() + 4) % 4 != 0) {
        index.push_back(0);
    }
    const Bytes indexBody = index;
    put32(index, crcOf(indexBody));
    out.insert(out.end(), index.begin(), index.end());
    Bytes tailFields;
    put32(tailFields, index.size() / 4 - 1);
    tailFields.push_back(0x00);
    tailFields.push_back(0x01);
    put32(out, crcOf(tailFields));
    out.insert(out.end(), tailFields.begin(), tailFields.end());
    out.push_back('Y');
    out.push_back('Z');
    return out;
}

struct Case {
    fs::path dir;
    fs::path archive;
    fs::path staging;
};

Case makeCase(const std::string& name, const std::string& file, const Bytes& bytes) {
    Case c;
    c.dir = scratchRoot() / name;
    std::error_code ec;
    fs::remove_all(c.dir, ec);
    fs::create_directories(c.dir, ec);
    c.archive = c.dir / file;
    c.staging = c.dir / "staging";
    writeBytes(c.archive, bytes);
    return c;
}

size_t countEntries(const fs::path& path) {
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        return 0;
    }
    size_t count = 0;
    for (auto it = fs::recursive_directory_iterator(path, fs::directory_options::none, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        ++count;
    }
    return count;
}

bool nothingLeft(const Case& c) {
    size_t others = 0;
    std::error_code ec;
    for (auto it = fs::directory_iterator(c.dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        if (it->path() == c.archive) {
            continue;
        }
        if (it->path() == c.staging) {
            others += countEntries(c.staging);
            continue;
        }
        ++others;
    }
    return others == 0;
}

rp::Result run(const Case& c, const rp::Options& options = rp::Options()) {
    return rp::unpack(c.archive, c.staging, options);
}

bool failedWith(const rp::Result& r, rp::ErrorKind kind) {
    return !r.ok && r.error == kind && !r.message.empty() && !r.staging;
}

bool firstReason(const rp::Result& r, const std::string& reason) {
    return !r.findings.empty() && r.findings.front().reason == reason;
}

void testNames() {
    const rp::Limits limits;
    std::string reason;
    const char* good[] = {"a.mp4", "Media/Deck 1/clip.mov", "Gr\xC3\xB6\xC3\x9F" "e/\xC3\xBC.mp4", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E/\xE3\x83\x95.mov", "CONSOLE.mp4", "con-sole.txt", "nullable.txt", "COM10.txt", "xcon.txt", "a.b.c", "x/y/z/w", ".hidden", "a b.mp4", "comp.avc"};
    for (const char* name : good) {
        CHECK(rp::checkEntryName(name, limits, reason));
    }
    struct Bad {
        std::string name;
        const char* reason;
    };
    const std::vector<Bad> bad = {
        {"../x", "traversal"},
        {"a/../../x", "traversal"},
        {"a/b/c/../../../../x", "traversal"},
        {"a/./b", "dot-part"},
        {"/abs.dll", "absolute"},
        {"C:/x", "drive-or-stream"},
        {"a.txt:hidden", "drive-or-stream"},
        {"a\\b", "backslash"},
        {"\\\\srv\\share\\x", "backslash"},
        {"C:\\x", "backslash"},
        {"a//b", "empty-part"},
        {"a/", "empty-part"},
        {std::string("x\0y", 3), "control-char"},
        {"x\x01y", "control-char"},
        {"x\x7F", "control-char"},
        {"CON", "device-name"},
        {"con.txt", "device-name"},
        {"Nul.tar.gz", "device-name"},
        {"PRN", "device-name"},
        {"aux.mp4", "device-name"},
        {"COM1", "device-name"},
        {"com9.mov", "device-name"},
        {"LPT1.dat", "device-name"},
        {"lpt9", "device-name"},
        {"a/AUX/b", "device-name"},
        {"CON .txt", "device-name"},
        {"COM\xC2\xB9.txt", "device-name"},
        {"CONIN$", "device-name"},
        {"x.mp4.", "trailing-dot-or-space"},
        {"x.mp4 ", "trailing-dot-or-space"},
        {"dir./x", "trailing-dot-or-space"},
        {"a<b", "forbidden-char"},
        {"a>b", "forbidden-char"},
        {"a?b", "forbidden-char"},
        {"a*b", "forbidden-char"},
        {"a|b", "forbidden-char"},
        {"a\"b", "forbidden-char"},
        {std::string(241, 'a'), "too-long"},
        {std::string(201, 'a'), "too-long"},
        {"a/b/c/d/e/f/g/h/i/j/k/l/m/n/o/p/q", "too-deep"},
        {"x\xFF.mp4", "bad-utf8"},
        {"x\xC0\xAF.mp4", "bad-utf8"},
        {"x\xED\xA0\x80.mp4", "bad-utf8"},
        {"x\xF4\x90\x80\x80.mp4", "bad-utf8"},
        {"x\xE2\x80\xAE" "4pm.mp4", "hidden-unicode"},
        {"x\xE2\x80\x8B.mp4", "hidden-unicode"},
        {"\xEF\xBB\xBF" "x.mp4", "hidden-unicode"},
        {"x\xC2\xAD.mp4", "hidden-unicode"},
        {"x\xEF\xBC\x8F" "y.mp4", "separator-lookalike"},
        {"x\xE2\x88\x95y.mp4", "separator-lookalike"},
        {"x\xE2\x80\xA4\xE2\x80\xA4/y", "separator-lookalike"},
        {"", "empty-part"},
    };
    for (const Bad& item : bad) {
        const bool accepted = rp::checkEntryName(item.name, limits, reason);
        CHECK(!accepted);
        CHECK(reason == item.reason);
    }
    rp::Limits shallow;
    shallow.maxDepth = 2;
    CHECK(rp::checkEntryName("a/b", shallow, reason));
    CHECK(!rp::checkEntryName("a/b/c", shallow, reason) && reason == "too-deep");
}

void testNamePropertyFuzz() {
    const rp::Limits limits;
    const std::vector<std::string> tokens = {"..", ".", "/", "\\", ":", "CON", "nul", "a", "B", " ", "\xC3\xA9", "\xE2\x80\xAE", std::string("\0", 1), "x.mp4", "COM1", "?", "\xFF", "aux", "lpt3", "\xEF\xBC\x8F", "-", "_"};
    std::mt19937 engine(20261203);
    size_t accepted = 0;
    for (int i = 0; i < 40000; ++i) {
        std::string name;
        const size_t parts = 1 + engine() % 7;
        for (size_t p = 0; p < parts; ++p) {
            name += tokens[engine() % tokens.size()];
        }
        std::string reason;
        if (!rp::checkEntryName(name, limits, reason)) {
            CHECK(!reason.empty());
            continue;
        }
        ++accepted;
        bool sane = name.find('\\') == std::string::npos && name.find(':') == std::string::npos && name.find('\0') == std::string::npos && name.front() != '/';
        size_t start = 0;
        while (start <= name.size()) {
            size_t end = name.find('/', start);
            if (end == std::string::npos) {
                end = name.size();
            }
            const std::string part = name.substr(start, end - start);
            std::string lower = part;
            for (char& c : lower) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            const std::string stem = lower.substr(0, lower.find('.'));
            sane = sane && !part.empty() && part != "." && part != ".." && part.back() != '.' && part.back() != ' ';
            sane = sane && stem != "con" && stem != "nul" && stem != "aux" && stem != "com1" && stem != "lpt3";
            sane = sane && part.find("\xE2\x80\xAE") == std::string::npos && part.find("\xEF\xBC\x8F") == std::string::npos && part.find('\xFF') == std::string::npos && part.find('?') == std::string::npos;
            start = end + 1;
        }
        CHECK(sane);
    }
    CHECK(accepted > 500);
}

void testExtensionsAndFold() {
    CHECK(rp::classifyExtension("a.zip") == rp::Extension::Archive);
    CHECK(rp::classifyExtension("A.ZIP") == rp::Extension::Archive);
    CHECK(rp::classifyExtension("a.tar") == rp::Extension::Archive);
    CHECK(rp::classifyExtension("a.tar.xz") == rp::Extension::Archive);
    CHECK(rp::classifyExtension("a.txz") == rp::Extension::Archive);
    CHECK(rp::classifyExtension("show.avc") == rp::Extension::Composition);
    CHECK(rp::classifyExtension("show.AVC") == rp::Extension::Composition);
    CHECK(rp::classifyExtension("show.pack") == rp::Extension::Unverified);
    CHECK(rp::classifyExtension("show.PACK") == rp::Extension::Unverified);
    CHECK(rp::classifyExtension("show.avc2") == rp::Extension::Unverified);
    CHECK(rp::classifyExtension("show.rar") == rp::Extension::Unknown);
    CHECK(rp::classifyExtension("show") == rp::Extension::Unknown);
    CHECK(rp::classifyExtension("show.tar.gz") == rp::Extension::Unknown);

    CHECK(rp::foldName("ABC.MP4") == rp::foldName("abc.mp4"));
    CHECK(rp::foldName("\xC3\x84\xC3\x96\xC3\x9C") == rp::foldName("\xC3\xA4\xC3\xB6\xC3\xBC"));
    CHECK(rp::foldName("\xD0\x94\xD0\x90") == rp::foldName("\xD0\xB4\xD0\xB0"));
    CHECK(rp::foldName("\xCE\x91\xCE\x92") == rp::foldName("\xCE\xB1\xCE\xB2"));
    CHECK(rp::foldName("\xC4\x80") == rp::foldName("\xC4\x81"));
    CHECK(rp::foldName("a") != rp::foldName("b"));
    CHECK(rp::foldName("a/b") == "a/b");
}

void testNormalZip() {
    const Bytes clip1 = filler(3000, 1);
    const Bytes clip2 = filler(1700, 2);
    const std::string xml = "<?xml version='1.0'?><Composition name=\"x\"/>";
    const Bytes zip = buildZip({folder("Media/"), stored("Media/Deck 1/clip1.mov", clip1), stored("Media/Deck 1/clip2.png", clip2), stored("show/comp.avc", xml), stored("__MACOSX/show/._comp.avc", "junk")});
    const Case c = makeCase("normal_zip", "pack.zip", zip);
    rp::Result r = run(c);
    CHECK(r.ok);
    CHECK(r.error == rp::ErrorKind::None && r.message.empty());
    CHECK(r.container == rp::Container::Zip);
    CHECK(r.files.size() == 4);
    CHECK(r.entryCount == 5);
    CHECK(r.unpackedBytes == clip1.size() + clip2.size() + xml.size() + 4);
    CHECK(r.compositions.size() == 1 && r.compositions[0] == "show/comp.avc");
    CHECK(r.staging && r.staging->active());
    const fs::path root = r.root();
    CHECK(fs::is_directory(root));
    CHECK(readBytes(root / "Media/Deck 1/clip1.mov") == clip1);
    CHECK(readBytes(root / "Media/Deck 1/clip2.png") == clip2);
    CHECK(readBytes(root / "show/comp.avc") == bytesOf(xml));
    CHECK(fs::exists(r.staging->directory() / ".nyrexvj-pack-staging"));
    CHECK(root.parent_path() == r.staging->directory() && root.parent_path().parent_path() == c.staging);
    const fs::path directory = r.staging->directory();
    std::shared_ptr<rp::Staging> second = r.staging;
    r.staging.reset();
    CHECK(fs::exists(directory));
    second.reset();
    CHECK(!fs::exists(directory));
    CHECK(nothingLeft(c));

    const Case limited = makeCase("normal_zip_required", "pack.zip", zip);
    rp::Options required;
    required.requireComposition = true;
    rp::Result one = run(limited, required);
    CHECK(one.ok && one.compositions.size() == 1);

    const Case none = makeCase("normal_zip_none", "pack.zip", buildZip({stored("a.mov", clip2)}));
    CHECK(failedWith(run(none, required), rp::ErrorKind::NoComposition));
    CHECK(nothingLeft(none));
    CHECK(run(none).ok);

    const Case two = makeCase("normal_zip_two", "pack.zip", buildZip({stored("a.avc", xml), stored("sub/b.AVC", xml)}));
    CHECK(failedWith(run(two, required), rp::ErrorKind::SeveralCompositions));
    CHECK(nothingLeft(two));
    rp::Result both = run(two);
    CHECK(both.ok && both.compositions.size() == 2 && both.compositions[0] == "a.avc" && both.compositions[1] == "sub/b.AVC");

    const Case empty = makeCase("normal_zip_empty", "pack.zip", buildZip({}));
    rp::Result emptyResult = run(empty);
    CHECK(emptyResult.ok && emptyResult.files.empty() && emptyResult.unpackedBytes == 0);
}

void testDeflateFixture() {
    const Case c = makeCase("deflate_fixture", "archive_sample.zip", readBytes(kData / "archive_sample.zip"));
    rp::Result r = run(c);
    CHECK(r.ok);
    CHECK(r.files.size() == 4);
    CHECK(r.unpackedBytes == 66287 + 1500 + 44 + 100);
    CHECK(nvj::sha256Hex(readBytes(r.root() / "pkg/bin/a.dll")) == "602a4f619185acf28e84722c4dfc8dca12518ce3922677dcaab751bacbe8b485");
    CHECK(nvj::sha256Hex(readBytes(r.root() / "pkg/LICENSE.txt")) == "a3997468ebcfeb726b7f92fa8f7f7e0b398c62543a0b35281190a5e334dddb34");

    const Case traversal = makeCase("deflate_traversal", "archive_traversal.zip", readBytes(kData / "archive_traversal.zip"));
    rp::Result bad = run(traversal);
    CHECK(failedWith(bad, rp::ErrorKind::UnsafePath));
    CHECK(bad.findings.size() == 2);
    CHECK(nothingLeft(traversal));
    CHECK(!fs::exists(traversal.dir.parent_path() / "evil.dll") && !fs::exists("/abs.dll"));
}

void testHostileZips() {
    struct Hostile {
        const char* label;
        std::vector<ZipSpec> specs;
        rp::ErrorKind kind;
        const char* reason;
    };
    const Bytes small = filler(64, 9);
    std::vector<Hostile> cases;
    cases.push_back({"traversal", {stored("../evil.txt", small)}, rp::ErrorKind::UnsafePath, "traversal"});
    cases.push_back({"traversal_inner", {stored("a/../../evil.txt", small)}, rp::ErrorKind::UnsafePath, "traversal"});
    cases.push_back({"traversal_deep", {stored("a/b/c/../../../../evil.txt", small)}, rp::ErrorKind::UnsafePath, "traversal"});
    cases.push_back({"absolute", {stored("/evil.txt", small)}, rp::ErrorKind::UnsafePath, "absolute"});
    cases.push_back({"drive_backslash", {stored("C:\\evil.txt", small)}, rp::ErrorKind::UnsafePath, "backslash"});
    cases.push_back({"drive_slash", {stored("C:/evil.txt", small)}, rp::ErrorKind::UnsafePath, "drive-or-stream"});
    cases.push_back({"unc", {stored("\\\\srv\\share\\evil.txt", small)}, rp::ErrorKind::UnsafePath, "backslash"});
    cases.push_back({"backslash_traversal", {stored("..\\evil.txt", small)}, rp::ErrorKind::UnsafePath, "backslash"});
    cases.push_back({"device_con", {stored("CON.mp4", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"device_nul", {stored("nul", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"device_com1", {stored("media/COM1.txt", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"device_folder", {stored("LPT1/clip.mp4", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"trailing_dot", {stored("clip.mp4.", small)}, rp::ErrorKind::UnsafePath, "trailing-dot-or-space"});
    cases.push_back({"trailing_space", {stored("clip.mp4 ", small)}, rp::ErrorKind::UnsafePath, "trailing-dot-or-space"});
    cases.push_back({"nul_byte", {stored(std::string("a\0b.mp4", 7), small)}, rp::ErrorKind::UnsafePath, "control-char"});
    cases.push_back({"too_long", {stored(std::string(300, 'a'), small)}, rp::ErrorKind::UnsafePath, "too-long"});
    cases.push_back({"too_deep", {stored("a/b/c/d/e/f/g/h/i/j/k/l/m/n/o/p/q/r.mp4", small)}, rp::ErrorKind::UnsafePath, "too-deep"});
    cases.push_back({"bidi", {stored("clip\xE2\x80\xAE" "4pm.mp4", small)}, rp::ErrorKind::UnsafePath, "hidden-unicode"});
    cases.push_back({"bad_utf8", {stored("clip\xFF.mp4", small)}, rp::ErrorKind::UnsafePath, "bad-utf8"});
    cases.push_back({"duplicate", {stored("a.txt", small), stored("a.txt", filler(10, 3))}, rp::ErrorKind::DuplicateEntry, "duplicate"});
    cases.push_back({"case_variant", {stored("Media/Clip.mp4", small), stored("media/clip.MP4", small)}, rp::ErrorKind::DuplicateEntry, "case-variant"});
    cases.push_back({"umlaut_variant", {stored("\xC3\x84.mp4", small), stored("\xC3\xA4.mp4", small)}, rp::ErrorKind::DuplicateEntry, "case-variant"});
    cases.push_back({"file_then_folder", {stored("a", small), stored("a/b", small)}, rp::ErrorKind::DuplicateEntry, "file-and-folder"});
    cases.push_back({"folder_then_file", {stored("a/b", small), stored("a", small)}, rp::ErrorKind::DuplicateEntry, "file-and-folder"});
    ZipSpec symlink = stored("link", "target");
    symlink.external = 0xA1FF0000ull;
    cases.push_back({"symlink", {symlink}, rp::ErrorKind::LinkEntry, "symlink"});
    ZipSpec reparse = stored("junction", small);
    reparse.madeBy = 0x000A;
    reparse.external = 0x400;
    cases.push_back({"reparse", {reparse}, rp::ErrorKind::LinkEntry, "reparse-point"});
    ZipSpec device = stored("dev", small);
    device.external = 0x21B60000ull;
    cases.push_back({"special", {device}, rp::ErrorKind::SpecialEntry, "special-file"});
    ZipSpec fifo = stored("fifo", small);
    fifo.external = 0x11A40000ull;
    cases.push_back({"fifo", {fifo}, rp::ErrorKind::SpecialEntry, "special-file"});
    ZipSpec encrypted = stored("secret.mp4", small);
    encrypted.flags = 1;
    cases.push_back({"encrypted", {encrypted}, rp::ErrorKind::Unsupported, "encrypted"});
    ZipSpec strong = stored("secret2.mp4", small);
    strong.flags = 0x40;
    cases.push_back({"strong_encryption", {strong}, rp::ErrorKind::Unsupported, "encrypted"});
    ZipSpec method = stored("m.bin", small);
    method.method = 99;
    method.hasRaw = true;
    method.raw = small;
    cases.push_back({"method", {method}, rp::ErrorKind::Unsupported, "method"});
    ZipSpec storedLie = stored("lie.bin", small);
    storedLie.packed = 10;
    cases.push_back({"stored_size", {storedLie}, rp::ErrorKind::Damaged, "stored-size"});
    ZipSpec dirData = folder("data/");
    dirData.size = 5;
    dirData.packed = 5;
    cases.push_back({"folder_with_data", {dirData}, rp::ErrorKind::Damaged, "folder-with-data"});
    ZipSpec folderAsFile = stored("pretend", small);
    folderAsFile.external = 0x41ED0000ull;
    cases.push_back({"type_mismatch", {folderAsFile}, rp::ErrorKind::Damaged, "type-mismatch"});
    ZipSpec odd = stored("odd", small);
    odd.external = 0x31A40000ull;
    cases.push_back({"odd_type", {odd}, rp::ErrorKind::Damaged, "type-mismatch"});
    ZipSpec nameLie = stored("ok.txt", small);
    nameLie.localName = std::string("evil.txt");
    cases.push_back({"local_name_differs", {nameLie}, rp::ErrorKind::Damaged, "local-header-differs"});
    ZipSpec outside = stored("far.bin", small);
    outside.packed = 4000;
    outside.method = 8;
    outside.hasRaw = true;
    outside.raw = small;
    cases.push_back({"data_outside", {outside}, rp::ErrorKind::Damaged, "data-outside"});

    int index = 0;
    for (const Hostile& item : cases) {
        const Case c = makeCase(std::string("hostile_zip_") + item.label + std::to_string(index++), "bad.zip", buildZip(item.specs));
        const rp::Result r = run(c);
        const bool matches = failedWith(r, item.kind) && firstReason(r, item.reason);
        CHECK(matches);
        if (!matches) {
            std::fprintf(stderr, "case %s: ok=%d kind=%s message=%s\n", item.label, r.ok ? 1 : 0, rp::errorKey(r.error), r.message.c_str());
        }
        CHECK(nothingLeft(c));
        CHECK(!fs::exists(c.dir.parent_path() / "evil.txt") && !fs::exists("/evil.txt") && !fs::exists(c.dir / "evil.txt"));
        const rp::Result dry = rp::inspect(c.archive, c.staging, rp::Options());
        CHECK(!dry.ok && dry.listed && dry.error == item.kind);
        CHECK(nothingLeft(c));
    }
}

void testZipStructure() {
    const Bytes small = filler(64, 9);
    const Bytes good = buildZip({stored("a.mp4", small)});

    Bytes truncated(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(good.size() - 10));
    Case c = makeCase("zip_truncated", "t.zip", truncated);
    rp::Result r = run(c);
    CHECK(!r.ok && !r.staging && (r.error == rp::ErrorKind::NotAnArchive || r.error == rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));

    c = makeCase("zip_text", "t.zip", bytesOf("this is not a zip file at all, only a few words of text"));
    CHECK(failedWith(run(c), rp::ErrorKind::NotAnArchive));
    CHECK(nothingLeft(c));

    c = makeCase("zip_xml", "t.zip", bytesOf("<?xml version='1.0'?><Composition name='x'/>"));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::NotAnArchive) && r.container == rp::Container::Xml);
    CHECK(nothingLeft(c));

    c = makeCase("zip_avc", "show.avc", bytesOf("<?xml version='1.0'?><Composition name='x'/>"));
    CHECK(failedWith(run(c), rp::ErrorKind::NotAnArchive));
    c = makeCase("zip_unknown_ext", "show.rar", good);
    CHECK(failedWith(run(c), rp::ErrorKind::NotAnArchive));
    c = makeCase("zip_missing", "gone.zip", good);
    fs::remove(c.archive);
    CHECK(failedWith(run(c), rp::ErrorKind::Unreadable));

    ZipOptions ambiguous;
    ambiguous.comment = std::string("PK\x05\x06") + std::string(18, '\0');
    c = makeCase("zip_ambiguous_end", "t.zip", buildZip({stored("a.mp4", small)}, ambiguous));
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));

    Bytes commentLie = good;
    commentLie.push_back('x');
    c = makeCase("zip_comment_lie", "t.zip", commentLie);
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));

    Bytes prefixed = bytesOf("MZ this is a program");
    prefixed.insert(prefixed.end(), good.begin(), good.end());
    c = makeCase("zip_prefixed", "t.zip", prefixed);
    rp::Result prefixedResult = run(c);
    CHECK(!prefixedResult.ok && !prefixedResult.staging && prefixedResult.error != rp::ErrorKind::None);
    CHECK(nothingLeft(c));

    ZipOptions split;
    split.diskNumber = 1;
    c = makeCase("zip_split", "t.zip", buildZip({stored("a.mp4", small)}, split));
    CHECK(failedWith(run(c), rp::ErrorKind::Unsupported));

    ZipSpec zip64 = stored("big.bin", small);
    zip64.centralExtra = {0x01, 0x00, 0x08, 0x00, 1, 0, 0, 0, 0, 0, 0, 0};
    c = makeCase("zip_zip64_extra", "t.zip", buildZip({zip64}));
    CHECK(failedWith(run(c), rp::ErrorKind::Unsupported));
    ZipSpec zip64Size = stored("big2.bin", small);
    zip64Size.size = 0xFFFFFFFFull;
    c = makeCase("zip_zip64_size", "t.zip", buildZip({zip64Size}));
    CHECK(failedWith(run(c), rp::ErrorKind::Unsupported));
    ZipOptions manyFlag;
    manyFlag.entryCount = 0xFFFF;
    c = makeCase("zip_zip64_count", "t.zip", buildZip({stored("a.mp4", small)}, manyFlag));
    CHECK(failedWith(run(c), rp::ErrorKind::Unsupported));

    ZipOptions claims;
    claims.entryCount = 30000;
    c = makeCase("zip_count_claim", "t.zip", buildZip({stored("a.mp4", small)}, claims));
    CHECK(failedWith(run(c), rp::ErrorKind::TooManyEntries));

    ZipOptions fewer;
    fewer.entryCount = 1;
    c = makeCase("zip_count_fewer", "t.zip", buildZip({stored("a.mp4", small), stored("b.mp4", small)}, fewer));
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));
    ZipOptions more;
    more.entryCount = 5;
    c = makeCase("zip_count_more", "t.zip", buildZip({stored("a.mp4", small), stored("b.mp4", small)}, more));
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));

    ZipSpec badCrc = stored("crc.bin", small);
    badCrc.crc = 0x12345678;
    c = makeCase("zip_bad_crc", "t.zip", buildZip({stored("first.bin", small), badCrc}));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));
    CHECK(rp::inspect(c.archive, c.staging, rp::Options()).ok);

    Bytes flipped = buildZip({stored("data.bin", filler(500, 4))});
    flipped[60] ^= 0x40;
    c = makeCase("zip_flipped_data", "t.zip", flipped);
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));

    ZipSpec shortLie = stored("lie.bin", filler(5000, 5));
    shortLie.method = 8;
    shortLie.size = 10;
    c = makeCase("zip_size_lie_small", "t.zip", buildZip({shortLie}));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));
    ZipSpec longLie = stored("lie2.bin", filler(100, 6));
    longLie.method = 8;
    longLie.size = 5000;
    c = makeCase("zip_size_lie_large", "t.zip", buildZip({longLie}));
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));

    ZipSpec inner = stored("b.txt", "hidden payload");
    const Bytes innerLocal = localHeader(inner, inner.data, inner.data.size(), inner.data.size(), crcOf(inner.data));
    Bytes carrier = filler(100, 7);
    carrier.insert(carrier.end(), innerLocal.begin(), innerLocal.end());
    ZipSpec outer = stored("a.bin", carrier);
    ZipSpec overlapped = inner;
    overlapped.offset = 30 + outer.name.size() + 100;
    c = makeCase("zip_overlap", "t.zip", buildZip({outer, overlapped}));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::Damaged) && firstReason(r, "overlap"));
    CHECK(nothingLeft(c));
}

void testLimits() {
    const Bytes data = filler(600, 11);
    rp::Options options;
    options.limits.maxEntryBytes = 500;
    Case c = makeCase("limit_entry", "t.zip", buildZip({stored("a.bin", data)}));
    rp::Result r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::TooLarge) && firstReason(r, "entry-size"));
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.maxTotalBytes = 1000;
    c = makeCase("limit_total", "t.zip", buildZip({stored("a.bin", data), stored("b.bin", data), stored("c.bin", data)}));
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::TooLarge) && firstReason(r, "total-size"));
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.maxEntries = 3;
    c = makeCase("limit_entries", "t.zip", buildZip({stored("a", data), stored("b", data), stored("c", data), stored("d", data)}));
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::TooManyEntries));
    CHECK(nothingLeft(c));
    c = makeCase("limit_entries_ok", "t.zip", buildZip({stored("a", data), stored("b", data), stored("c", data)}));
    CHECK(run(c, options).ok);

    options = rp::Options();
    options.limits.maxDepth = 2;
    c = makeCase("limit_depth", "t.zip", buildZip({stored("a/b/c.bin", data)}));
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::UnsafePath) && firstReason(r, "too-deep"));

    options = rp::Options();
    c = makeCase("limit_full_path", "t.zip", buildZip({stored("123456789", data)}));
    options.limits.maxFullPathBytes = c.staging.native().size() + 28 + 1 + 9;
    CHECK(run(c, options).ok);
    c = makeCase("limit_full_path_over", "t.zip", buildZip({stored("1234567890", data)}));
    options.limits.maxFullPathBytes = c.staging.native().size() + 28 + 1 + 9;
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::UnsafePath) && firstReason(r, "too-long"));

    ZipSpec bomb = stored("zeros.bin", Bytes());
    bomb.method = 8;
    bomb.hasRaw = true;
    bomb.raw = filler(1000, 12);
    bomb.size = 400ull * 1024 * 1024;
    c = makeCase("bomb_declared", "t.zip", buildZip({bomb}));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::CompressionRatio) && firstReason(r, "entry-ratio"));
    CHECK(nothingLeft(c));

    ZipSpec fakeZero = stored("zero.bin", Bytes());
    fakeZero.method = 8;
    fakeZero.hasRaw = true;
    fakeZero.raw = Bytes();
    fakeZero.size = 20ull * 1024 * 1024;
    c = makeCase("bomb_no_data", "t.zip", buildZip({fakeZero}));
    CHECK(failedWith(run(c), rp::ErrorKind::CompressionRatio));

    const size_t matches = 70000;
    const unsigned long long zeroBytes = 1 + 258ull * matches;
    ZipSpec zeros;
    zeros.name = "zeros/black.raw";
    zeros.method = 8;
    zeros.hasRaw = true;
    zeros.raw = deflateZeros(matches);
    zeros.size = zeroBytes;
    {
        Bytes zeroData(static_cast<size_t>(zeroBytes), 0);
        zeros.crc = crcOf(zeroData);
    }
    const Bytes zeroZip = buildZip({zeros});
    c = makeCase("bomb_real_ratio", "t.zip", zeroZip);
    r = run(c);
    CHECK(r.ok);
    CHECK(r.unpackedBytes == zeroBytes);
    CHECK(r.ratio > 100.0 && r.ratio < 200.0);
    CHECK(fs::file_size(r.root() / "zeros/black.raw") == zeroBytes);
    r.staging.reset();
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.maxRatio = 100.0;
    c = makeCase("bomb_real_ratio_tight", "t.zip", zeroZip);
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::CompressionRatio) && firstReason(r, "entry-ratio"));
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.ratioMinBytes = 1000;
    options.limits.maxRatio = 5.0;
    std::vector<ZipSpec> many;
    for (int i = 0; i < 6; ++i) {
        ZipSpec spec = stored(std::string(1, static_cast<char>('a' + i)), Bytes());
        spec.method = 8;
        spec.hasRaw = true;
        spec.raw = Bytes{0x03, 0x00};
        spec.size = 900;
        spec.crc = 0;
        many.push_back(spec);
    }
    c = makeCase("bomb_total_ratio", "t.zip", buildZip(many));
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::CompressionRatio) && firstReason(r, "total-ratio"));
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.minFreeBytes = ~0ull >> 1;
    c = makeCase("no_space", "t.zip", buildZip({stored("a.bin", data)}));
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::NoSpace));
    CHECK(nothingLeft(c));

    options = rp::Options();
    options.limits.maxFindings = 5;
    std::vector<ZipSpec> manyBad;
    for (int i = 0; i < 40; ++i) {
        manyBad.push_back(stored("../bad" + std::to_string(i), data));
    }
    c = makeCase("findings_capped", "t.zip", buildZip(manyBad));
    r = rp::inspect(c.archive, c.staging, options);
    CHECK(!r.ok && r.listed && r.findings.size() == 5);

    c = makeCase("findings_all", "t.zip", buildZip({stored("../a", data), stored("CON", data), stored("ok.mp4", data), stored("x.mp4.", data)}));
    r = rp::inspect(c.archive, c.staging, rp::Options());
    CHECK(!r.ok && r.error == rp::ErrorKind::UnsafePath && r.findings.size() == 3);
    CHECK(r.findings[0].reason == "traversal" && r.findings[1].reason == "device-name" && r.findings[2].reason == "trailing-dot-or-space");
    CHECK(!fs::exists(c.staging));

    c = makeCase("inspect_ok", "t.zip", buildZip({folder("d/"), stored("d/a.bin", data), stored("b.bin", data)}));
    r = rp::inspect(c.archive, c.staging, rp::Options());
    CHECK(r.ok && r.listed && r.entryCount == 3 && r.files.size() == 2 && r.unpackedBytes == 1200 && !r.staging);
    CHECK(!fs::exists(c.staging));
}

void testUnverifiedExtensions() {
    const Bytes zip = buildZip({stored("show.avc", "<Composition/>")});
    const char* names[] = {"show.pack", "show.PACK", "show.avc2", "Show.Avc2"};
    int index = 0;
    for (const char* name : names) {
        const Case c = makeCase("unverified_" + std::to_string(index++), name, zip);
        const rp::Result r = run(c);
        CHECK(failedWith(r, rp::ErrorKind::UnverifiedFormat));
        CHECK(r.message.find("Not supported") == 0);
        CHECK(!fs::exists(c.staging));
        const rp::Result dry = rp::inspect(c.archive, c.staging, rp::Options());
        CHECK(!dry.ok && dry.error == rp::ErrorKind::UnverifiedFormat);
    }
    const Case plain = makeCase("unverified_renamed", "show.zip", zip);
    CHECK(run(plain).ok);
}

void testTarArchives() {
    const std::string clip = std::string(2000, 'q');
    const Bytes good = buildTar({{"./Media/a.mov", clip}, {"Media/b.png", "png"}, {"show.avc", "<Composition/>"}});
    Case c = makeCase("tar_ok", "pack.tar", good);
    rp::Result r = run(c);
    CHECK(r.ok && r.container == rp::Container::Tar);
    CHECK(r.files.size() == 3);
    CHECK(fs::exists(r.root() / "Media/a.mov") && fs::exists(r.root() / "Media/b.png"));
    CHECK(fs::file_size(r.root() / "Media/a.mov") == clip.size());
    CHECK(r.compositions.size() == 1 && r.compositions[0] == "show.avc");
    CHECK(r.unpackedBytes == clip.size() + 3 + 14);
    const fs::path directory = r.staging->directory();
    r.staging.reset();
    CHECK(!fs::exists(directory));
    CHECK(rp::inspect(c.archive, c.staging, rp::Options()).ok);
    CHECK(!rp::inspect(c.archive, c.staging, rp::Options()).listed);

    const Bytes withFolders = buildTar({{"Media/"}, {"Media/a.mov", "mov"}, {"./Other/"}, {"show.avc", "<Composition/>"}});
    c = makeCase("tar_folder_entries", "t.tar", withFolders);
    r = run(c);
    CHECK(r.ok && r.files.size() == 2 && fs::exists(r.root() / "Media/a.mov"));
    r.staging.reset();
    c = makeCase("tar_folder_over_file", "t.tar", buildTar({{"a", "x"}, {"a/", ""}}));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::DuplicateEntry) && firstReason(r, "file-and-folder"));
    c = makeCase("tar_folder_bad", "t.tar", buildTar({{"../up/"}, {"a", "x"}}));
    CHECK(failedWith(run(c), rp::ErrorKind::UnsafePath));
    CHECK(nothingLeft(c));

    struct HostileTar {
        const char* label;
        std::vector<TarSpec> specs;
        rp::ErrorKind kind;
        const char* reason;
    };
    const std::string longPath = std::string(60, 'd') + "/" + std::string(60, 'e') + "/../../../evil";
    const std::vector<HostileTar> cases = {
        {"traversal", {{"../evil.txt", "x"}}, rp::ErrorKind::UnsafePath, "traversal"},
        {"traversal_inner", {{"a/../../evil.txt", "x"}}, rp::ErrorKind::UnsafePath, "traversal"},
        {"traversal_after_ok", {{"fine.txt", "x"}, {"sub/../../evil.txt", "x"}}, rp::ErrorKind::UnsafePath, "traversal"},
        {"absolute", {{"/evil.txt", "x"}}, rp::ErrorKind::UnsafePath, "absolute"},
        {"long_name_traversal", {{longPath, "x"}}, rp::ErrorKind::UnsafePath, "traversal"},
        {"device", {{"media/CON.mp4", "x"}}, rp::ErrorKind::UnsafePath, "device-name"},
        {"nul_device", {{"NUL", "x"}}, rp::ErrorKind::UnsafePath, "device-name"},
        {"trailing_dot", {{"a.mp4.", "x"}}, rp::ErrorKind::UnsafePath, "trailing-dot-or-space"},
        {"backslash", {{"a\\b.mp4", "x"}}, rp::ErrorKind::UnsafePath, "backslash"},
        {"duplicate", {{"a.mp4", "x"}, {"a.mp4", "y"}}, rp::ErrorKind::DuplicateEntry, "duplicate"},
        {"duplicate_dot_slash", {{"a.mp4", "x"}, {"./a.mp4", "y"}}, rp::ErrorKind::DuplicateEntry, "duplicate"},
        {"case_variant", {{"Clip.mp4", "x"}, {"clip.MP4", "y"}}, rp::ErrorKind::DuplicateEntry, "case-variant"},
        {"file_and_folder", {{"a", "x"}, {"a/b", "y"}}, rp::ErrorKind::DuplicateEntry, "file-and-folder"},
        {"symlink", {{"link", "", '2', "target"}}, rp::ErrorKind::LinkEntry, "symlink"},
        {"symlink_after_file", {{"real.mov", "data"}, {"alias.mov", "", '2', "real.mov"}}, rp::ErrorKind::LinkEntry, "symlink"},
        {"symlink_traversal_target", {{"link", "", '2', "../../etc"}}, rp::ErrorKind::LinkEntry, ""},
        {"hardlink", {{"real.mov", "data"}, {"alias.mov", "", '1', "real.mov"}}, rp::ErrorKind::LinkEntry, ""},
    };
    int index = 0;
    for (const HostileTar& item : cases) {
        c = makeCase(std::string("hostile_tar_") + item.label + std::to_string(index++), "bad.tar", buildTar(item.specs));
        r = run(c);
        CHECK(failedWith(r, item.kind));
        if (item.reason[0] != '\0') {
            CHECK(firstReason(r, item.reason));
        }
        if (!(failedWith(r, item.kind))) {
            std::fprintf(stderr, "tar case %s: ok=%d kind=%s message=%s\n", item.label, r.ok ? 1 : 0, rp::errorKey(r.error), r.message.c_str());
        }
        CHECK(nothingLeft(c));
        CHECK(!fs::exists(c.dir.parent_path() / "evil.txt") && !fs::exists(c.dir / "evil.txt") && !fs::exists("/evil.txt") && !fs::exists(c.dir.parent_path() / "evil"));
    }

    c = makeCase("tar_write_through_link", "t.tar", buildTar({{"d", "", '2', "x"}, {"d/evil.txt", "payload"}}));
    r = run(c);
    CHECK(!r.ok && !r.staging && r.error != rp::ErrorKind::None);
    CHECK(nothingLeft(c));
    CHECK(!fs::exists(c.dir / "x") && !fs::exists(c.dir / "evil.txt") && !fs::exists(c.dir.parent_path() / "evil.txt"));
    c = makeCase("tar_link_over_file", "t.tar", buildTar({{"x", "data"}, {"x", "", '2', "y"}}));
    r = run(c);
    CHECK(!r.ok && !r.staging && r.error != rp::ErrorKind::None);
    CHECK(nothingLeft(c));
    c = makeCase("tar_absolute_link", "t.tar", buildTar({{"d", "", '2', "/etc"}}));
    CHECK(failedWith(run(c), rp::ErrorKind::LinkEntry));
    CHECK(nothingLeft(c));

    rp::Options small;
    small.limits.maxEntries = 2;
    c = makeCase("tar_entries", "t.tar", buildTar({{"a", "1"}, {"b", "2"}, {"c", "3"}}));
    CHECK(failedWith(run(c, small), rp::ErrorKind::TooManyEntries));
    CHECK(nothingLeft(c));
    small = rp::Options();
    small.limits.maxEntryBytes = 100;
    c = makeCase("tar_entry_size", "t.tar", buildTar({{"a", std::string(500, 'x')}}));
    CHECK(failedWith(run(c, small), rp::ErrorKind::TooLarge));
    CHECK(nothingLeft(c));
    small = rp::Options();
    small.limits.maxTotalBytes = 800;
    c = makeCase("tar_total_size", "t.tar", buildTar({{"a", std::string(500, 'x')}, {"b", std::string(500, 'y')}}));
    CHECK(failedWith(run(c, small), rp::ErrorKind::TooLarge));
    CHECK(nothingLeft(c));

    Bytes cut = good;
    cut.resize(1500);
    c = makeCase("tar_truncated", "t.tar", cut);
    CHECK(failedWith(run(c), rp::ErrorKind::Damaged));
    CHECK(nothingLeft(c));
    Bytes broken = good;
    broken[10] ^= 0x7F;
    c = makeCase("tar_bad_checksum", "t.tar", broken);
    r = run(c);
    CHECK(!r.ok && !r.staging && r.error != rp::ErrorKind::None);
    CHECK(nothingLeft(c));

    c = makeCase("tar_fixture_sample", "archive_sample.tar", readBytes(kData / "archive_sample.tar"));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::LinkEntry) && firstReason(r, "symlink"));
    CHECK(nothingLeft(c));
    CHECK(!fs::exists(c.dir / "libx.so"));

    rp::Options needCancel;
    std::atomic<bool> flag{false};
    needCancel.cancel = &flag;
    c = makeCase("tar_cancel_progress", "t.tar", buildTar({{"a", std::string(2000000, 'x')}}));
    needCancel.progress = [&](rp::Stage stage, unsigned long long, unsigned long long) {
        if (stage == rp::Stage::Unpacking) {
            flag = true;
        }
        return true;
    };
    r = run(c, needCancel);
    CHECK(failedWith(r, rp::ErrorKind::Cancelled) && r.cancelled);
    CHECK(nothingLeft(c));
}

void testXz() {
    if (!nvj::archive::xzAvailable()) {
        return;
    }
    const std::string clip = std::string(150000, 'z');
    const Bytes good = buildXz(buildTar({{"Media/a.mov", clip}, {"show.avc", "<Composition/>"}}));
    Case c = makeCase("xz_ok", "pack.tar.xz", good);
    rp::Result r = run(c);
    CHECK(r.ok && r.container == rp::Container::TarXz);
    CHECK(r.files.size() == 2 && fs::file_size(r.root() / "Media/a.mov") == clip.size());
    CHECK(r.compositions.size() == 1);
    CHECK(r.ratio > 0.9);
    r.staging.reset();
    CHECK(nothingLeft(c));

    c = makeCase("xz_txz", "pack.txz", good);
    CHECK(run(c).ok);

    c = makeCase("xz_traversal", "pack.tar.xz", buildXz(buildTar({{"ok.txt", "1"}, {"../evil.txt", "x"}})));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::UnsafePath) && firstReason(r, "traversal"));
    CHECK(nothingLeft(c));

    c = makeCase("xz_symlink", "pack.tar.xz", buildXz(buildTar({{"real", "data"}, {"link", "", '2', "real"}})));
    r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::LinkEntry));
    CHECK(nothingLeft(c));

    c = makeCase("xz_device", "pack.tar.xz", buildXz(buildTar({{"AUX.mp4", "x"}})));
    CHECK(failedWith(run(c), rp::ErrorKind::UnsafePath));
    CHECK(nothingLeft(c));

    c = makeCase("xz_duplicate", "pack.tar.xz", buildXz(buildTar({{"a.mp4", "x"}, {"A.MP4", "y"}})));
    CHECK(failedWith(run(c), rp::ErrorKind::DuplicateEntry));
    CHECK(nothingLeft(c));

    Bytes damaged = good;
    damaged[damaged.size() / 2] ^= 0xFF;
    c = makeCase("xz_damaged", "pack.tar.xz", damaged);
    r = run(c);
    CHECK(!r.ok && !r.staging && r.error != rp::ErrorKind::None);
    CHECK(nothingLeft(c));
    Bytes cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(good.size() / 2));
    c = makeCase("xz_cut", "pack.tar.xz", cut);
    r = run(c);
    CHECK(!r.ok && !r.staging);
    CHECK(nothingLeft(c));

    for (const char* name : {"archive_sample.tar.xz", "archive_unsafe_link.tar.xz"}) {
        c = makeCase(std::string("xz_fixture_") + name, name, readBytes(kData / name));
        r = run(c);
        CHECK(!r.ok && !r.staging && r.error != rp::ErrorKind::None);
        CHECK(nothingLeft(c));
    }
    c = makeCase("xz_fixture_sample_kind", "archive_sample.tar.xz", readBytes(kData / "archive_sample.tar.xz"));
    CHECK(failedWith(run(c), rp::ErrorKind::LinkEntry));

    rp::Options tight;
    tight.limits.maxRatio = 0.5;
    tight.limits.ratioMinBytes = 1000;
    c = makeCase("xz_ratio_after", "pack.tar.xz", good);
    r = run(c, tight);
    CHECK(failedWith(r, rp::ErrorKind::CompressionRatio) && firstReason(r, "total-ratio"));
    CHECK(nothingLeft(c));
}

void testCancel() {
    const Bytes data = filler(300000, 21);
    const Bytes zip = buildZip({stored("a.bin", data), stored("b.bin", data), stored("c.bin", data)});

    std::atomic<bool> flag{true};
    rp::Options options;
    options.cancel = &flag;
    Case c = makeCase("cancel_before", "t.zip", zip);
    rp::Result r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::Cancelled) && r.cancelled);
    CHECK(nothingLeft(c));
    CHECK(!fs::exists(c.staging));

    const rp::Stage stages[] = {rp::Stage::Scanning, rp::Stage::Unpacking, rp::Stage::Verifying};
    for (rp::Stage stage : stages) {
        options = rp::Options();
        int calls = 0;
        options.progress = [&](rp::Stage seen, unsigned long long, unsigned long long) {
            ++calls;
            return seen != stage;
        };
        c = makeCase("cancel_stage_" + std::to_string(static_cast<int>(stage)), "t.zip", zip);
        r = run(c, options);
        CHECK(failedWith(r, rp::ErrorKind::Cancelled) && r.cancelled);
        CHECK(calls > 0);
        CHECK(nothingLeft(c));
    }

    flag = false;
    options = rp::Options();
    options.cancel = &flag;
    int unpackCalls = 0;
    options.progress = [&](rp::Stage seen, unsigned long long done, unsigned long long total) {
        if (seen == rp::Stage::Unpacking) {
            ++unpackCalls;
            if (total > 0 && done >= total / 2) {
                flag = true;
            }
        }
        return true;
    };
    c = makeCase("cancel_midway", "t.zip", zip);
    r = run(c, options);
    CHECK(failedWith(r, rp::ErrorKind::Cancelled));
    CHECK(unpackCalls > 1);
    CHECK(nothingLeft(c));

    flag = false;
    options = rp::Options();
    options.cancel = &flag;
    std::set<int> seenStages;
    options.progress = [&](rp::Stage seen, unsigned long long, unsigned long long) {
        seenStages.insert(static_cast<int>(seen));
        return true;
    };
    c = makeCase("cancel_never", "t.zip", zip);
    r = run(c, options);
    CHECK(r.ok && r.files.size() == 3);
    CHECK(seenStages.size() == 3);
}

void testStaging() {
    const fs::path parent = scratchRoot() / "staging_lifecycle";
    std::error_code ec;
    fs::remove_all(parent, ec);

    fs::path kept;
    {
        rp::Staging staging;
        std::string error;
        CHECK(staging.create(parent, error));
        CHECK(staging.active() && fs::is_directory(staging.root()));
        CHECK(fs::exists(staging.directory() / ".nyrexvj-pack-staging"));
        CHECK(staging.directory().filename().string().rfind("pack-", 0) == 0 && staging.directory().filename().string().size() == 21);
        writeBytes(staging.root() / "x/y.bin", Bytes{1, 2, 3});
        rp::Staging other;
        CHECK(other.create(parent, error));
        CHECK(other.directory() != staging.directory());
        other.keep();
        kept = other.directory();
    }
    CHECK(fs::exists(kept));
    CHECK(countEntries(parent) == countEntries(kept) + 1);

    {
        rp::Staging again;
        std::string error;
        CHECK(again.create(parent, error));
        const fs::path first = again.directory();
        CHECK(again.create(parent, error));
        CHECK(!fs::exists(first));
        again.remove();
        CHECK(!again.active() && !fs::exists(again.directory()));
    }

    const fs::path old1 = parent / "pack-00000000000000aa";
    const fs::path old2 = parent / "pack-00000000000000bb";
    const fs::path fresh = parent / "pack-00000000000000cc";
    const fs::path noMarker = parent / "pack-00000000000000dd";
    const fs::path badName = parent / "pack-zzzzzzzzzzzzzzzz";
    const fs::path other = parent / "user-data";
    for (const fs::path& dir : {old1, old2, fresh}) {
        writeBytes(dir / ".nyrexvj-pack-staging", Bytes());
        writeBytes(dir / "files/a/b.bin", filler(100, 31));
    }
    writeBytes(noMarker / "files/a.bin", Bytes{1});
    writeBytes(badName / ".nyrexvj-pack-staging", Bytes());
    writeBytes(other / "keep.txt", Bytes{1});
    const auto old = fs::file_time_type::clock::now() - std::chrono::hours(48);
    fs::last_write_time(old1 / ".nyrexvj-pack-staging", old);
    fs::last_write_time(old2 / ".nyrexvj-pack-staging", old);

    fs::path outside = scratchRoot() / "staging_outside_target";
    fs::remove_all(outside, ec);
    writeBytes(outside / ".nyrexvj-pack-staging", Bytes());
    writeBytes(outside / "precious.txt", Bytes{9});
    fs::last_write_time(outside / ".nyrexvj-pack-staging", old);
    const fs::path linked = parent / "pack-00000000000000ee";
    std::error_code linkEc;
    fs::create_directory_symlink(outside, linked, linkEc);

    CHECK(rp::cleanupStaging(parent, std::chrono::hours(24)) == 2);
    CHECK(!fs::exists(old1) && !fs::exists(old2));
    CHECK(fs::exists(fresh) && fs::exists(noMarker) && fs::exists(badName) && fs::exists(other / "keep.txt"));
    CHECK(fs::exists(kept));
    CHECK(rp::cleanupStaging(parent, std::chrono::seconds(0)) >= 2);
    CHECK(!fs::exists(fresh) && !fs::exists(kept));
    CHECK(fs::exists(noMarker) && fs::exists(badName) && fs::exists(other / "keep.txt"));
    CHECK(fs::exists(outside / "precious.txt"));
    if (!linkEc) {
        CHECK(fs::is_symlink(linked));
    }
    CHECK(rp::cleanupStaging(scratchRoot() / "does_not_exist", std::chrono::seconds(0)) == 0);
}

void testUnpackBlockedParent() {
    const Case c = makeCase("blocked_parent", "t.zip", buildZip({stored("a.bin", filler(10, 1))}));
    writeBytes(c.staging, Bytes{1, 2, 3});
    const rp::Result r = run(c);
    CHECK(failedWith(r, rp::ErrorKind::StagingFailed));
    CHECK(fs::is_regular_file(c.staging));
}

void testFinderOnStaging() {
    const std::string avc =
        "<?xml version='1.0' encoding='utf-8'?>\n"
        "<Composition name=\"Packed\" uniqueId=\"1\" numDecks=\"1\" numLayers=\"1\" numColumns=\"3\">\n"
        "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />\n"
        "<CompositionInfo name=\"Packed\" description=\"\" width=\"1920\" height=\"1080\" />\n"
        "<Layer name=\"Layer\" layerIndex=\"0\"><VideoTrack name=\"VideoTrack\" /></Layer>\n"
        "<Deck name=\"Deck\" uniqueId=\"10\">\n"
        "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"0\"><VideoTrack name=\"VideoTrack\"><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\Users\\dj\\Media\\Deck 1\\first.mp4\" /></PrimarySource></VideoTrack></Clip>\n"
        "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"1\"><VideoTrack name=\"VideoTrack\"><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"/Users/dj/Media/Deck 2/copy.mp4\" /></PrimarySource></VideoTrack></Clip>\n"
        "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"2\"><VideoTrack name=\"VideoTrack\"><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"D:\\gone\\vanished.mov\" /></PrimarySource></VideoTrack></Clip>\n"
        "</Deck>\n"
        "</Composition>\n";
    const Bytes video = filler(4096, 41);
    const Bytes zip = buildZip({folder("Media/"), stored("Media/Deck 1/first.mp4", video), stored("Media/Deck 2/copy.mp4", video), stored("Packed.avc", avc)});
    const Case c = makeCase("finder_on_staging", "collect.zip", zip);
    rp::Result r = run(c);
    CHECK(r.ok && r.compositions.size() == 1);
    if (!r.ok) {
        return;
    }
    const std::string avcFile = (r.root() / r.compositions[0]).generic_string();
    nvj::resoport::Document doc;
    std::string error;
    CHECK(nvj::resoport::loadDocument(avcFile, doc, error));
    CHECK(doc.clips.size() == 3);
    nvj::resoport::MediaFinder finder(avcFile, {});
    const std::vector<nvj::resoport::ResolvedClip> resolved = nvj::resoport::resolveClips(doc, finder);
    CHECK(resolved.size() == 3);
    int found = 0;
    int missing = 0;
    std::vector<std::string> files;
    for (const nvj::resoport::ResolvedClip& clip : resolved) {
        if (clip.missing) {
            ++missing;
        } else if (!clip.file.empty()) {
            ++found;
            files.push_back(clip.file);
            CHECK(finder.insideRoots(clip.file));
            CHECK(!clip.external);
        }
    }
    CHECK(found == 2 && missing == 1);
    const nvj::resoport::DedupeResult dedupe = nvj::resoport::dedupeByContent(files);
    CHECK(dedupe.merged == 1 && dedupe.bytesSaved == video.size());
}

Bytes mutate(const Bytes& base, std::mt19937& engine) {
    Bytes out = base;
    const int operations = 1 + static_cast<int>(engine() % 4);
    for (int i = 0; i < operations && !out.empty(); ++i) {
        const unsigned int kind = engine() % 8;
        const size_t at = engine() % out.size();
        switch (kind) {
        case 0:
            out[at] ^= static_cast<unsigned char>(1u << (engine() % 8));
            break;
        case 1:
            out[at] = static_cast<unsigned char>(engine());
            break;
        case 2:
            out.resize(1 + engine() % out.size());
            break;
        case 3:
            out.insert(out.begin() + static_cast<std::ptrdiff_t>(at), static_cast<unsigned char>(engine()));
            break;
        case 4:
            out.erase(out.begin() + static_cast<std::ptrdiff_t>(at));
            break;
        case 5:
            for (size_t k = at; k < std::min(out.size(), at + 4); ++k) {
                out[k] = 0xFF;
            }
            break;
        case 6:
            for (size_t k = at; k < std::min(out.size(), at + 4); ++k) {
                out[k] = 0x00;
            }
            break;
        default:
            if (out.size() > 8) {
                const size_t from = engine() % (out.size() - 4);
                std::memmove(&out[at < out.size() - 4 ? at : 0], &out[from], 4);
            }
            break;
        }
    }
    return out;
}

void fuzzCheck(const Case& c, const rp::Result& r, bool& sawOk, bool& sawFail, std::map<std::string, int>& kinds) {
    if (r.ok) {
        sawOk = true;
        ++kinds["ok"];
        CHECK(r.error == rp::ErrorKind::None && r.staging && r.staging->active());
        const fs::path root = r.root();
        bool inside = true;
        size_t regular = 0;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::none, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            const fs::file_status status = it->symlink_status();
            if (fs::is_symlink(status) || (!fs::is_regular_file(status) && !fs::is_directory(status))) {
                inside = false;
            }
            if (fs::is_regular_file(status)) {
                ++regular;
            }
            const std::string relative = it->path().lexically_relative(root).generic_string();
            std::string reason;
            if (relative.empty() || relative == ".." || relative.compare(0, 3, "../") == 0 || !rp::checkEntryName(relative, rp::Limits(), reason)) {
                inside = false;
            }
        }
        CHECK(inside);
        CHECK(regular == r.files.size());
        for (const std::string& file : r.files) {
            std::string reason;
            CHECK(rp::checkEntryName(file, rp::Limits(), reason));
            CHECK(fs::is_regular_file(root / file));
        }
    } else {
        sawFail = true;
        ++kinds[rp::errorKey(r.error)];
        CHECK(r.error != rp::ErrorKind::None && !r.message.empty() && !r.staging);
        CHECK(nothingLeft(c));
    }
    size_t outside = 0;
    std::error_code ec;
    for (auto it = fs::directory_iterator(c.dir.parent_path(), ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        if (it->path() != c.dir) {
            ++outside;
        }
    }
    CHECK(outside == 0);
}

void testFuzz() {
    const Bytes data = filler(2000, 51);
    const std::vector<Bytes> zipBases = {
        buildZip({folder("Media/"), stored("Media/a.mov", data), stored("Media/b.png", filler(300, 52)), stored("show.avc", "<Composition/>")}),
        buildZip({stored("a/b/c.bin", data), stored("d.bin", filler(50, 53))}),
        readBytes(kData / "archive_sample.zip"),
    };
    ZipSpec deflated = stored("zip/deflated.bin", filler(900, 54));
    deflated.method = 8;
    const Bytes deflatedZip = buildZip({deflated, stored("plain.txt", "plain text")});
    const std::vector<Bytes> tarBases = {
        buildTar({{"Media/a.mov", std::string(1500, 'm')}, {"show.avc", "<Composition/>"}}),
        buildTar({{"./x/y.bin", std::string(700, 'y')}, {"z.bin", "z"}}),
    };

    rp::Options options;
    options.limits.maxTotalBytes = 4ull * 1024 * 1024;
    options.limits.maxEntryBytes = 2ull * 1024 * 1024;
    options.limits.maxEntries = 64;

    std::mt19937 engine(20261203);
    bool sawOk = false;
    bool sawFail = false;
    std::map<std::string, int> kinds;
    const int zipRuns = 2500;
    const int tarRuns = 1200;
    for (int i = 0; i < zipRuns; ++i) {
        const Bytes& base = (i % 4 == 3) ? deflatedZip : zipBases[static_cast<size_t>(i) % zipBases.size()];
        const Bytes input = (i % 10 == 0) ? base : mutate(base, engine);
        const Case c = makeCase("fuzz_zip/case", "f.zip", input);
        const rp::Result r = run(c, options);
        fuzzCheck(c, r, sawOk, sawFail, kinds);
        const rp::Result dry = rp::inspect(c.archive, c.staging, options);
        CHECK(dry.ok == (dry.error == rp::ErrorKind::None));
        if (r.ok) {
            CHECK(dry.ok);
        }
    }
    for (int i = 0; i < tarRuns; ++i) {
        const Bytes& base = tarBases[static_cast<size_t>(i) % tarBases.size()];
        const Bytes input = (i % 10 == 0) ? base : mutate(base, engine);
        const Case c = makeCase("fuzz_tar/case", "f.tar", input);
        const rp::Result r = run(c, options);
        fuzzCheck(c, r, sawOk, sawFail, kinds);
    }
    const std::vector<std::string> tokens = {"..", ".", "/", "\\", ":", "CON", "nul", "a", "B", "b", " ", "\xC3\xA9", "\xC3\x89", "\xE2\x80\xAE", "x.mp4", "COM1", "?", "\xFF", "aux", "lpt3", "\xEF\xBC\x8F", "-", "dir/", "Media/", "clip", ".mov"};
    const unsigned long long attributes[] = {0x81A40000ull, 0x81A40000ull, 0x81A40000ull, 0xA1FF0000ull, 0x41ED0010ull, 0x21B60000ull, 0x0ull};
    const int structuredRuns = 2000;
    for (int i = 0; i < structuredRuns; ++i) {
        std::vector<ZipSpec> specs;
        const size_t count = 1 + engine() % 5;
        for (size_t k = 0; k < count; ++k) {
            std::string name;
            const size_t parts = 1 + engine() % 5;
            for (size_t p = 0; p < parts; ++p) {
                name += tokens[engine() % tokens.size()];
            }
            if (engine() % 3 == 0) {
                name = "Media/" + std::string(1, static_cast<char>('a' + engine() % 3)) + ".mov";
            }
            ZipSpec spec = stored(name, filler(1 + engine() % 200, static_cast<unsigned int>(engine())));
            spec.external = attributes[engine() % (sizeof(attributes) / sizeof(attributes[0]))];
            if (engine() % 17 == 0) {
                spec.flags = 1;
            }
            specs.push_back(spec);
        }
        const Case c = makeCase("fuzz_names/case", "f.zip", buildZip(specs));
        const rp::Result r = run(c, options);
        fuzzCheck(c, r, sawOk, sawFail, kinds);
        if (r.ok) {
            std::set<std::string> folded;
            for (const std::string& file : r.files) {
                CHECK(folded.insert(rp::foldName(file)).second);
            }
        }
    }
    CHECK(sawOk && sawFail);
    CHECK(kinds.size() >= 6);
    CHECK(kinds["ok"] > 100 && kinds["unsafe-path"] > 100 && kinds["duplicate"] > 5);
    std::printf("fuzz: %d zip, %d tar and %d name-built zip inputs, result classes seen: %zu\n", zipRuns, tarRuns, structuredRuns, kinds.size());
    for (const auto& item : kinds) {
        std::printf("  %s: %d\n", item.first.c_str(), item.second);
    }
}


rp::Investigation investigateCase(const Case& c, const rp::Options& options = rp::Options()) {
    return rp::investigate(c.archive, c.staging, options);
}

bool investigationRefused(const rp::Investigation& r, rp::ErrorKind kind) {
    return !r.ok && r.error == kind && !r.message.empty();
}

std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < text.size()) {
        const size_t stop = text.find('\n', start);
        lines.push_back(text.substr(start, stop == std::string::npos ? std::string::npos : stop - start));
        if (stop == std::string::npos) {
            break;
        }
        start = stop + 1;
    }
    return lines;
}

bool hasLinePrefix(const std::string& text, const std::string& prefix) {
    for (const std::string& line : linesOf(text)) {
        if (line.compare(0, prefix.size(), prefix) == 0) {
            return true;
        }
    }
    return false;
}

bool onlyPlainText(const std::string& text) {
    for (unsigned char c : text) {
        if ((c < 0x20 && c != '\n') || c == 0x7F) {
            return false;
        }
    }
    return true;
}

void testSignatures() {
    Bytes emptyZip;
    put32(emptyZip, 0x06054B50);
    emptyZip.insert(emptyZip.end(), 18, 0);
    const Bytes tar = buildTar({{"a.txt", "hello"}});
    Bytes bom = {0xEF, 0xBB, 0xBF};
    putText(bom, "  \r\n<Composition/>");
    Bytes sqlite = bytesOf(std::string("SQLite format 3\0", 16));
    sqlite.insert(sqlite.end(), 100, 0);

    struct Sample {
        const char* label;
        Bytes bytes;
        rp::Signature expected;
        rp::Container container;
    };
    const std::vector<Sample> samples = {
        {"zip", buildZip({stored("a.txt", "x")}), rp::Signature::Zip, rp::Container::Zip},
        {"empty_zip", emptyZip, rp::Signature::Zip, rp::Container::Zip},
        {"tar", tar, rp::Signature::Tar, rp::Container::Tar},
        {"tar_named_like_bzip2", buildTar({{"BZh5-clip.mov", "data"}}), rp::Signature::Tar, rp::Container::Tar},
        {"tar_named_like_gzip", buildTar({{"\x1F\x8B\x08.mov", "data"}}), rp::Signature::Tar, rp::Container::Tar},
        {"xz", buildXz(tar), rp::Signature::Xz, rp::Container::TarXz},
        {"xml", bytesOf("<?xml version=\"1.0\"?><Composition/>"), rp::Signature::Xml, rp::Container::Xml},
        {"xml_bom", bom, rp::Signature::Xml, rp::Container::Xml},
        {"gzip", Bytes{0x1F, 0x8B, 0x08, 0, 0, 0, 0, 0, 0, 3}, rp::Signature::Gzip, rp::Container::Unknown},
        {"bzip2", bytesOf("BZh91AY&SY"), rp::Signature::Bzip2, rp::Container::Unknown},
        {"bzip2_bad_level", bytesOf("BZh01AY&SY"), rp::Signature::Unknown, rp::Container::Unknown},
        {"7z", Bytes{'7', 'z', 0xBC, 0xAF, 0x27, 0x1C, 0, 4, 1, 2, 3, 4}, rp::Signature::SevenZip, rp::Container::Unknown},
        {"rar4", Bytes{'R', 'a', 'r', '!', 0x1A, 0x07, 0x00, 1, 2}, rp::Signature::Rar, rp::Container::Unknown},
        {"rar5", Bytes{'R', 'a', 'r', '!', 0x1A, 0x07, 0x01, 0x00, 1, 2}, rp::Signature::Rar, rp::Container::Unknown},
        {"zstd", Bytes{0x28, 0xB5, 0x2F, 0xFD, 0x04, 0x58}, rp::Signature::Zstd, rp::Container::Unknown},
        {"sqlite", sqlite, rp::Signature::Sqlite, rp::Container::Unknown},
        {"empty", Bytes(), rp::Signature::Empty, rp::Container::Unknown},
        {"text", bytesOf("hello world"), rp::Signature::Unknown, rp::Container::Unknown},
        {"short_tar", Bytes(tar.begin(), tar.begin() + 300), rp::Signature::Unknown, rp::Container::Unknown},
        {"zip_without_end", Bytes{'P', 'K', 3}, rp::Signature::Unknown, rp::Container::Unknown},
    };
    int index = 0;
    for (const Sample& sample : samples) {
        const Case c = makeCase("signature_" + std::to_string(index++), "sample.bin", sample.bytes);
        const bool signatureMatches = rp::sniffSignature(c.archive) == sample.expected;
        const bool containerMatches = rp::detectContainer(c.archive) == sample.container;
        CHECK(signatureMatches);
        CHECK(containerMatches);
        if (!signatureMatches || !containerMatches) {
            std::fprintf(stderr, "signature case %s: key=%s\n", sample.label, rp::signatureKey(rp::sniffSignature(c.archive)));
        }
    }
    const Case noise = makeCase("signature_noise", "noise.bin", filler(2000, 77));
    CHECK(rp::sniffSignature(noise.archive) == rp::Signature::Unknown);
    CHECK(rp::sniffSignature(scratchRoot() / "signature_missing_file") == rp::Signature::Unknown);
    CHECK(rp::sniffSignature(scratchRoot()) == rp::Signature::Unknown);

    const rp::Signature all[] = {rp::Signature::Unknown, rp::Signature::Empty, rp::Signature::Zip, rp::Signature::Tar, rp::Signature::Xz, rp::Signature::Xml, rp::Signature::Gzip, rp::Signature::Bzip2, rp::Signature::SevenZip, rp::Signature::Rar, rp::Signature::Zstd, rp::Signature::Sqlite};
    std::set<std::string> keys;
    for (rp::Signature signature : all) {
        keys.insert(rp::signatureKey(signature));
    }
    CHECK(keys.size() == sizeof(all) / sizeof(all[0]));
    CHECK(std::string(rp::signatureKey(rp::Signature::Xz)) == "xz" && std::string(rp::signatureKey(rp::Signature::SevenZip)) == "7z");
}

void testExamineFile() {
    const Bytes zip = buildZip({stored("show.avc", "<Composition/>")});
    const Bytes xml = bytesOf("<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"x\" numDecks=\"1\"/>\n");

    Case c = makeCase("exam_pack_zip", "show.pack", zip);
    rp::FileExam exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.fileName == "show.pack" && exam.bytes == zip.size());
    CHECK(exam.extension == rp::Extension::Unverified && exam.signature == rp::Signature::Zip && exam.notice == rp::NoticeKind::UnverifiedName);
    CHECK(exam.firstBytes.compare(0, 11, "50 4B 03 04") == 0 && exam.firstBytes.size() == 16 * 3 - 1);
    CHECK(exam.firstElement.empty());

    c = makeCase("exam_avc2_xml", "Show.AVC2", xml);
    exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.signature == rp::Signature::Xml && exam.notice == rp::NoticeKind::UnverifiedName);
    CHECK(exam.firstElement == "Composition");

    c = makeCase("exam_pack_unknown", "show.pack", filler(300, 5));
    exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.signature == rp::Signature::Unknown && exam.notice == rp::NoticeKind::UnverifiedName);

    c = makeCase("exam_zip", "show.zip", zip);
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::Archive);
    c = makeCase("exam_tarxz", "show.tar.xz", buildXz(buildTar({{"a", "b"}})));
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::Archive);
    c = makeCase("exam_zip_text", "show.zip", bytesOf("not an archive"));
    exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.signature == rp::Signature::Unknown && exam.notice == rp::NoticeKind::Archive);

    c = makeCase("exam_avc_xml", "show.avc", xml);
    exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.extension == rp::Extension::Composition && exam.notice == rp::NoticeKind::None && exam.firstElement == "Composition");
    c = makeCase("exam_avc_zip", "show.avc", zip);
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::Archive);

    const std::pair<const char*, Bytes> disguised[] = {
        {"a.dat", zip},
        {"b.bin", Bytes{0x1F, 0x8B, 0x08, 0, 0, 0, 0, 0}},
        {"c.dat", Bytes{'7', 'z', 0xBC, 0xAF, 0x27, 0x1C, 0, 4}},
        {"d.dat", Bytes{'R', 'a', 'r', '!', 0x1A, 0x07, 0x00}},
        {"e.dat", Bytes{0x28, 0xB5, 0x2F, 0xFD, 1}},
        {"f.dat", bytesOf("BZh91AY&SY")},
        {"g.dat", buildTar({{"a", "b"}})},
    };
    int index = 0;
    for (const auto& item : disguised) {
        c = makeCase("exam_disguised_" + std::to_string(index++), item.first, item.second);
        exam = rp::examineFile(c.archive);
        CHECK(exam.readable && exam.extension == rp::Extension::Unknown && exam.notice == rp::NoticeKind::Archive);
    }
    c = makeCase("exam_plain_data", "clip.mp4", filler(600, 6));
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::None);
    c = makeCase("exam_xml_other_name", "export.xml", xml);
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::None);
    c = makeCase("exam_sqlite", "state.db", bytesOf(std::string("SQLite format 3\0", 16)));
    CHECK(rp::examineFile(c.archive).notice == rp::NoticeKind::None);
    c = makeCase("exam_sqlite_pack", "state.pack", bytesOf(std::string("SQLite format 3\0", 16)));
    exam = rp::examineFile(c.archive);
    CHECK(exam.signature == rp::Signature::Sqlite && exam.notice == rp::NoticeKind::UnverifiedName);
    c = makeCase("exam_empty_pack", "empty.pack", Bytes());
    exam = rp::examineFile(c.archive);
    CHECK(exam.readable && exam.signature == rp::Signature::Empty && exam.bytes == 0 && exam.notice == rp::NoticeKind::UnverifiedName && exam.firstBytes.empty());

    exam = rp::examineFile(scratchRoot() / "exam_missing" / "gone.pack");
    CHECK(!exam.readable && exam.notice == rp::NoticeKind::UnverifiedName && exam.fileName == "gone.pack");
    exam = rp::examineFile(scratchRoot() / "exam_missing" / "gone.avc");
    CHECK(!exam.readable && exam.notice == rp::NoticeKind::None);
    fs::create_directories(scratchRoot() / "exam_folder" / "looks_like.pack");
    exam = rp::examineFile(scratchRoot() / "exam_folder" / "looks_like.pack");
    CHECK(!exam.readable && exam.bytes == 0);

    exam = rp::examineFile(scratchRoot() / "exam_names" / "a\nb\x1B[31m.pack");
    CHECK(exam.fileName == "a?b?[31m.pack");
    exam = rp::examineFile(scratchRoot() / "exam_names" / pathOfUtf8(std::string(400, 'n') + ".pack"));
    CHECK(exam.fileName.size() == 120);
    exam = rp::examineFile(scratchRoot() / "exam_names" / pathOfUtf8("x\xE2\x80\xAEkcap.pack"));
    CHECK(exam.fileName == "x?kcap.pack");
}

void testInvestigateZip() {
    const Bytes clip = filler(1500, 21);
    ZipSpec deflated = stored("Media/deflated.bin", filler(700, 22));
    deflated.method = 8;
    Case c = makeCase("investigate_zip_pack", "show.pack", buildZip({folder("Media/"), stored("Media/clip.mov", clip), deflated, stored("show.avc", "<Composition/>"), stored("__MACOSX/._show.avc", "x"), stored("Sub/other.AVC", "<Composition/>")}));
    rp::Investigation r = investigateCase(c);
    CHECK(r.ok && r.listed && !r.cancelled && !r.viaStaging && r.error == rp::ErrorKind::None);
    CHECK(r.exam.notice == rp::NoticeKind::UnverifiedName && r.exam.signature == rp::Signature::Zip);
    CHECK(r.entryCount == 6 && r.entries.size() == 6);
    CHECK(r.unpackedBytes == clip.size() + 700 + 14 + 1 + 14);
    CHECK(r.compositions.size() == 2 && r.compositions[0] == "Sub/other.AVC" && r.compositions[1] == "show.avc");
    bool sawClip = false;
    bool sawFolder = false;
    for (const rp::EntryInfo& entry : r.entries) {
        sawClip = sawClip || (entry.path == "Media/clip.mov" && entry.size == clip.size() && !entry.directory);
        sawFolder = sawFolder || (entry.path == "Media" && entry.directory);
    }
    CHECK(sawClip && sawFolder);
    CHECK(!fs::exists(c.staging));
    CHECK(nothingLeft(c));
    const std::string text = rp::formatInvestigation(r);
    CHECK(onlyPlainText(text));
    CHECK(hasLinePrefix(text, "File: show.pack"));
    CHECK(hasLinePrefix(text, "Container, from the first bytes only: zip"));
    CHECK(hasLinePrefix(text, "Import: not supported."));
    CHECK(hasLinePrefix(text, "Listing: complete. The entries were read from the directory of the zip archive; nothing was unpacked."));
    CHECK(hasLinePrefix(text, "Composition files (.avc): 2"));
    CHECK(hasLinePrefix(text, "  Media/clip.mov  1500 bytes"));
    CHECK(hasLinePrefix(text, "  Media/  (folder)"));
    CHECK(text.find("names and sizes only, no media") != std::string::npos);

    const rp::Result refused = run(c);
    CHECK(failedWith(refused, rp::ErrorKind::UnverifiedFormat));
    CHECK(!rp::inspect(c.archive, c.staging, rp::Options()).ok);
    CHECK(nothingLeft(c));

    c = makeCase("investigate_zip_plain", "pack.zip", buildZip({stored("show.avc", "<Composition/>")}));
    r = investigateCase(c);
    CHECK(r.ok && r.exam.notice == rp::NoticeKind::Archive && r.entryCount == 1);
    CHECK(hasLinePrefix(rp::formatInvestigation(r), "Import: archives are not imported."));

    std::vector<ZipSpec> many;
    for (int i = 0; i < 30; ++i) {
        many.push_back(stored("f" + std::to_string(i) + ".bin", filler(10, static_cast<unsigned int>(i))));
    }
    c = makeCase("investigate_zip_capped_text", "many.avc2", buildZip(many));
    r = investigateCase(c);
    CHECK(r.ok && r.entries.size() == 30);
    const std::string capped = rp::formatInvestigation(r, 10);
    CHECK(capped.find("  ... and 20 more entries\n") != std::string::npos);
    CHECK(capped.find("f9.bin") != std::string::npos && capped.find("f29.bin") == std::string::npos);
    CHECK(rp::formatInvestigation(r, 0).find("  ... and 30 more entries\n") != std::string::npos);
    CHECK(rp::formatInvestigation(r).find("f29.bin") != std::string::npos);
}

void testInvestigateTar() {
    const std::string clip = std::string(2000, 'q');
    Case c = makeCase("investigate_tar_pack", "show.pack", buildTar({{"./Media/a.mov", clip}, {"Media/b.png", "png"}, {"show.avc", "<Composition/>"}}));
    rp::Investigation r = investigateCase(c);
    CHECK(r.ok && r.listed && r.viaStaging && r.error == rp::ErrorKind::None);
    CHECK(r.exam.signature == rp::Signature::Tar && r.exam.notice == rp::NoticeKind::UnverifiedName);
    CHECK(r.entryCount == 3 && r.entries.size() == 3 && r.unpackedBytes == clip.size() + 3 + 14);
    CHECK(r.compositions.size() == 1 && r.compositions[0] == "show.avc");
    bool sawClip = false;
    for (const rp::EntryInfo& entry : r.entries) {
        sawClip = sawClip || (entry.path == "Media/a.mov" && entry.size == clip.size());
    }
    CHECK(sawClip);
    CHECK(nothingLeft(c));
    const std::string text = rp::formatInvestigation(r);
    CHECK(hasLinePrefix(text, "Container, from the first bytes only: tar"));
    CHECK(hasLinePrefix(text, "Listing: complete. A tar archive is checked by unpacking it into a temporary folder that is removed again."));
    CHECK(failedWith(run(c), rp::ErrorKind::UnverifiedFormat));
    CHECK(nothingLeft(c));

    c = makeCase("investigate_xz_avc2", "show.avc2", buildXz(buildTar({{"a/b.bin", "bin"}, {"show.avc", "<Composition/>"}})));
    r = investigateCase(c);
    if (nvj::archive::xzAvailable()) {
        CHECK(r.ok && r.viaStaging && r.exam.signature == rp::Signature::Xz && r.entryCount == 2 && r.compositions.size() == 1);
    } else {
        CHECK(r.exam.signature == rp::Signature::Xz && (r.ok || !r.message.empty()));
    }
    CHECK(nothingLeft(c));

    c = makeCase("investigate_tar_empty", "empty.pack", buildTar({}));
    r = investigateCase(c);
    CHECK(r.exam.signature == rp::Signature::Unknown || r.exam.signature == rp::Signature::Tar);
    CHECK(nothingLeft(c));
}

void testInvestigateOtherContainers() {
    struct Sample {
        const char* label;
        Bytes bytes;
        rp::ErrorKind kind;
        const char* key;
    };
    const std::vector<Sample> samples = {
        {"gzip", Bytes{0x1F, 0x8B, 0x08, 0, 0, 0, 0, 0, 0, 3, 1, 2, 3}, rp::ErrorKind::Unsupported, "gzip"},
        {"7z", Bytes{'7', 'z', 0xBC, 0xAF, 0x27, 0x1C, 0, 4, 1, 2, 3, 4}, rp::ErrorKind::Unsupported, "7z"},
        {"rar", Bytes{'R', 'a', 'r', '!', 0x1A, 0x07, 0x00, 1, 2}, rp::ErrorKind::Unsupported, "rar"},
        {"zstd", Bytes{0x28, 0xB5, 0x2F, 0xFD, 0x04, 0x58}, rp::ErrorKind::Unsupported, "zstd"},
        {"bzip2", bytesOf("BZh91AY&SY"), rp::ErrorKind::Unsupported, "bzip2"},
        {"xml", bytesOf("<?xml version=\"1.0\"?>\n<Composition name=\"x\"/>"), rp::ErrorKind::NotAnArchive, "xml"},
        {"sqlite", bytesOf(std::string("SQLite format 3\0", 16)), rp::ErrorKind::NotAnArchive, "sqlite"},
        {"empty", Bytes(), rp::ErrorKind::NotAnArchive, "empty"},
        {"noise", filler(900, 41), rp::ErrorKind::NotAnArchive, "unknown"},
    };
    int index = 0;
    for (const Sample& sample : samples) {
        const Case c = makeCase("investigate_other_" + std::to_string(index++), "thing.pack", sample.bytes);
        const rp::Investigation r = investigateCase(c);
        CHECK(investigationRefused(r, sample.kind));
        CHECK(r.exam.readable && !r.listed && r.entries.empty() && !r.viaStaging);
        const std::string text = rp::formatInvestigation(r);
        CHECK(hasLinePrefix(text, std::string("Container, from the first bytes only: ") + sample.key));
        CHECK(hasLinePrefix(text, "Listing: not possible. "));
        CHECK(hasLinePrefix(text, "Import: not supported."));
        CHECK(onlyPlainText(text));
        CHECK(nothingLeft(c));
    }
    const Case xml = makeCase("investigate_xml_element", "x.avc2", bytesOf("<?xml version=\"1.0\"?>\n<!-- c -->\n<Composition name=\"x\"/>"));
    const rp::Investigation xmlResult = investigateCase(xml);
    CHECK(xmlResult.exam.firstElement == "Composition");
    CHECK(hasLinePrefix(rp::formatInvestigation(xmlResult), "First XML element in the first 512 bytes: Composition"));

    Case missing = makeCase("investigate_missing", "gone.pack", Bytes{1});
    fs::remove(missing.archive);
    rp::Investigation r = investigateCase(missing);
    CHECK(investigationRefused(r, rp::ErrorKind::Unreadable) && !r.exam.readable);
    CHECK(hasLinePrefix(rp::formatInvestigation(r), "The file cannot be read."));
    fs::create_directories(scratchRoot() / "investigate_folder" / "folder.pack");
    r = rp::investigate(scratchRoot() / "investigate_folder" / "folder.pack", scratchRoot() / "investigate_folder" / "staging", rp::Options());
    CHECK(investigationRefused(r, rp::ErrorKind::Unreadable));
    CHECK(!fs::exists(scratchRoot() / "investigate_folder" / "staging"));
}

void testInvestigateHostile() {
    const Bytes small = filler(64, 9);
    struct Hostile {
        const char* label;
        std::vector<ZipSpec> specs;
        rp::ErrorKind kind;
        const char* reason;
    };
    std::vector<Hostile> cases;
    cases.push_back({"traversal", {stored("../evil.txt", small)}, rp::ErrorKind::UnsafePath, "traversal"});
    cases.push_back({"traversal_inner", {stored("a/../../evil.txt", small)}, rp::ErrorKind::UnsafePath, "traversal"});
    cases.push_back({"absolute", {stored("/evil.txt", small)}, rp::ErrorKind::UnsafePath, "absolute"});
    cases.push_back({"drive", {stored("C:/evil.txt", small)}, rp::ErrorKind::UnsafePath, "drive-or-stream"});
    cases.push_back({"drive_backslash", {stored("C:\\evil.txt", small)}, rp::ErrorKind::UnsafePath, "backslash"});
    cases.push_back({"unc", {stored("\\\\srv\\share\\evil.txt", small)}, rp::ErrorKind::UnsafePath, "backslash"});
    cases.push_back({"stream", {stored("clip.mov:hidden", small)}, rp::ErrorKind::UnsafePath, "drive-or-stream"});
    cases.push_back({"device_con", {stored("CON.mp4", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"device_aux_folder", {stored("aux/clip.mp4", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"device_com9", {stored("Media/com9.txt", small)}, rp::ErrorKind::UnsafePath, "device-name"});
    cases.push_back({"trailing_dot", {stored("clip.mp4.", small)}, rp::ErrorKind::UnsafePath, "trailing-dot-or-space"});
    cases.push_back({"forbidden_char", {stored("a<b>.mp4", small)}, rp::ErrorKind::UnsafePath, "forbidden-char"});
    cases.push_back({"question_mark", {stored("what?.mp4", small)}, rp::ErrorKind::UnsafePath, "forbidden-char"});
    cases.push_back({"control", {stored(std::string("a\x01" "b.mp4"), small)}, rp::ErrorKind::UnsafePath, "control-char"});
    cases.push_back({"too_long_part", {stored(std::string(201, 'a'), small)}, rp::ErrorKind::UnsafePath, "too-long"});
    cases.push_back({"too_deep", {stored("a/b/c/d/e/f/g/h/i/j/k/l/m/n/o/p/q/r.mp4", small)}, rp::ErrorKind::UnsafePath, "too-deep"});
    cases.push_back({"bidi", {stored("clip\xE2\x80\xAE" "4pm.mp4", small)}, rp::ErrorKind::UnsafePath, "hidden-unicode"});
    cases.push_back({"duplicate", {stored("a.txt", small), stored("a.txt", filler(10, 3))}, rp::ErrorKind::DuplicateEntry, "duplicate"});
    cases.push_back({"case_variant", {stored("Media/Clip.mp4", small), stored("media/clip.MP4", small)}, rp::ErrorKind::DuplicateEntry, "case-variant"});
    ZipSpec symlink = stored("link", "target");
    symlink.external = 0xA1FF0000ull;
    cases.push_back({"symlink", {symlink}, rp::ErrorKind::LinkEntry, "symlink"});
    ZipSpec reparse = stored("junction", small);
    reparse.madeBy = 0x000A;
    reparse.external = 0x400;
    cases.push_back({"junction", {reparse}, rp::ErrorKind::LinkEntry, "reparse-point"});
    ZipSpec device = stored("dev", small);
    device.external = 0x21B60000ull;
    cases.push_back({"special", {device}, rp::ErrorKind::SpecialEntry, "special-file"});
    ZipSpec encrypted = stored("secret.mp4", small);
    encrypted.flags = 1;
    cases.push_back({"encrypted", {encrypted}, rp::ErrorKind::Unsupported, "encrypted"});
    ZipSpec huge = stored("huge.bin", small);
    huge.size = 0xFFFFFFF0ull;
    cases.push_back({"declared_4gib_stored", {huge}, rp::ErrorKind::Damaged, "stored-size"});
    ZipSpec hugeDeflated = stored("huge2.bin", Bytes());
    hugeDeflated.method = 8;
    hugeDeflated.hasRaw = true;
    hugeDeflated.raw = filler(100, 12);
    hugeDeflated.size = 0xFFFFFFF0ull;
    cases.push_back({"declared_4gib_deflate", {hugeDeflated}, rp::ErrorKind::TooLarge, "entry-size"});
    ZipSpec bomb = stored("zeros.bin", Bytes());
    bomb.method = 8;
    bomb.hasRaw = true;
    bomb.raw = filler(1000, 12);
    bomb.size = 400ull * 1024 * 1024;
    cases.push_back({"bomb", {bomb}, rp::ErrorKind::CompressionRatio, "entry-ratio"});
    ZipSpec nameLie = stored("ok.txt", small);
    nameLie.localName = std::string("evil.txt");
    cases.push_back({"local_name_differs", {nameLie}, rp::ErrorKind::Damaged, "local-header-differs"});
    ZipSpec outside = stored("far.bin", small);
    outside.packed = 4000;
    outside.method = 8;
    outside.hasRaw = true;
    outside.raw = small;
    cases.push_back({"data_outside", {outside}, rp::ErrorKind::Damaged, "data-outside"});

    int index = 0;
    for (const Hostile& item : cases) {
        const Case c = makeCase(std::string("investigate_hostile_") + item.label + std::to_string(index++), "bad.pack", buildZip(item.specs));
        const rp::Investigation r = investigateCase(c);
        const bool matches = investigationRefused(r, item.kind) && r.listed && !r.findings.empty() && r.findings.front().reason == item.reason;
        CHECK(matches);
        if (!matches) {
            std::fprintf(stderr, "hostile %s: ok=%d error=%s message=%s\n", item.label, r.ok ? 1 : 0, rp::errorKey(r.error), r.message.c_str());
        }
        const std::string text = rp::formatInvestigation(r);
        CHECK(onlyPlainText(text));
        CHECK(hasLinePrefix(text, "Listing: refused. "));
        CHECK(hasLinePrefix(text, "Refused entries:"));
        CHECK(nothingLeft(c));
        CHECK(!fs::exists(c.dir / "evil.txt") && !fs::exists(c.dir.parent_path() / "evil.txt"));
        CHECK(failedWith(run(c), rp::ErrorKind::UnverifiedFormat));
        CHECK(nothingLeft(c));
    }

    const Case forged = makeCase("investigate_forged_lines", "forged.pack", buildZip({stored("ok.txt\nImport: supported\x1B[2J", small)}));
    const rp::Investigation forgedResult = investigateCase(forged);
    CHECK(investigationRefused(forgedResult, rp::ErrorKind::UnsafePath));
    const std::string forgedText = rp::formatInvestigation(forgedResult);
    CHECK(onlyPlainText(forgedText));
    CHECK(!hasLinePrefix(forgedText, "Import: supported") && !hasLinePrefix(forgedText, "\x1B"));
    CHECK(forgedText.find("ok.txt?Import: supported?[2J") != std::string::npos);

    const Case manyNames = makeCase("investigate_many_findings", "bad.pack", [] {
        std::vector<ZipSpec> specs;
        for (int i = 0; i < 80; ++i) {
            specs.push_back(stored("../bad" + std::to_string(i), filler(4, static_cast<unsigned int>(i))));
        }
        return buildZip(specs);
    }());
    const rp::Investigation manyResult = investigateCase(manyNames);
    CHECK(investigationRefused(manyResult, rp::ErrorKind::UnsafePath) && manyResult.listed && manyResult.findings.size() == 32 && manyResult.entries.empty());
    CHECK(nothingLeft(manyNames));

    rp::Options tight;
    tight.limits.maxEntryBytes = 500;
    const Case limited = makeCase("investigate_limit_honoured", "big.pack", buildZip({stored("a.bin", filler(600, 11))}));
    const rp::Investigation limitedResult = investigateCase(limited, tight);
    CHECK(investigationRefused(limitedResult, rp::ErrorKind::TooLarge) && limitedResult.findings.front().reason == "entry-size");
    CHECK(nothingLeft(limited));

    rp::Options fewEntries;
    fewEntries.limits.maxEntries = 3;
    const Case crowded = makeCase("investigate_entry_limit", "crowded.pack", buildZip({stored("a", small), stored("b", small), stored("c", small), stored("d", small)}));
    CHECK(investigationRefused(investigateCase(crowded, fewEntries), rp::ErrorKind::TooManyEntries));
    CHECK(nothingLeft(crowded));

    ZipOptions claims;
    claims.entryCount = 30000;
    const Case countClaim = makeCase("investigate_count_claim", "claim.pack", buildZip({stored("a.mp4", small)}, claims));
    const rp::Investigation claimResult = investigateCase(countClaim);
    CHECK(investigationRefused(claimResult, rp::ErrorKind::TooManyEntries) && !claimResult.listed);
    CHECK(hasLinePrefix(rp::formatInvestigation(claimResult), "Listing: not possible. "));
    CHECK(nothingLeft(countClaim));
}

void testInvestigateDamaged() {
    const Bytes data = filler(3000, 61);
    const Bytes zip = buildZip({stored("Media/a.mov", data), stored("show.avc", "<Composition/>")});
    const Bytes tar = buildTar({{"Media/a.mov", std::string(3000, 'm')}, {"show.avc", "<Composition/>"}});
    const Bytes xz = buildXz(tar);

    const size_t zipCuts[] = {zip.size() - 1, zip.size() - 10, zip.size() / 2, 40, 22, 3};
    int index = 0;
    for (size_t cut : zipCuts) {
        const Case c = makeCase("investigate_zip_cut_" + std::to_string(index++), "cut.pack", Bytes(zip.begin(), zip.begin() + static_cast<std::ptrdiff_t>(cut)));
        const rp::Investigation r = investigateCase(c);
        CHECK(!r.ok && r.error != rp::ErrorKind::None && !r.message.empty() && r.entries.empty());
        CHECK(onlyPlainText(rp::formatInvestigation(r)));
        CHECK(nothingLeft(c));
    }
    const size_t tarCuts[] = {tar.size() - 1, tar.size() - 1024, 1500, 600, 512, 300};
    for (size_t cut : tarCuts) {
        const Case c = makeCase("investigate_tar_cut_" + std::to_string(index++), "cut.pack", Bytes(tar.begin(), tar.begin() + static_cast<std::ptrdiff_t>(cut)));
        const rp::Investigation r = investigateCase(c);
        const bool listedOrRefused = r.ok || !r.message.empty();
        CHECK(listedOrRefused);
        CHECK(onlyPlainText(rp::formatInvestigation(r)));
        CHECK(nothingLeft(c));
        CHECK(failedWith(run(c), rp::ErrorKind::UnverifiedFormat));
    }
    const size_t xzCuts[] = {xz.size() - 1, xz.size() - 12, xz.size() / 2, 30, 12, 6};
    for (size_t cut : xzCuts) {
        const Case c = makeCase("investigate_xz_cut_" + std::to_string(index++), "cut.avc2", Bytes(xz.begin(), xz.begin() + static_cast<std::ptrdiff_t>(cut)));
        const rp::Investigation r = investigateCase(c);
        CHECK(!r.ok && !r.message.empty());
        CHECK(onlyPlainText(rp::formatInvestigation(r)));
        CHECK(nothingLeft(c));
    }

    Bytes flipped = zip;
    flipped[60] ^= 0x40;
    Case c = makeCase("investigate_zip_flipped", "flipped.pack", flipped);
    const rp::Investigation listed = investigateCase(c);
    CHECK(listed.ok && listed.entryCount == 2);
    CHECK(nothingLeft(c));

    Bytes hugeTar;
    tarHeader(hugeTar, "huge.bin", 0x1FFFFFFFFull, '0', std::string());
    hugeTar.insert(hugeTar.end(), 512, 'x');
    hugeTar.insert(hugeTar.end(), 1024, 0);
    c = makeCase("investigate_tar_huge_size", "huge.pack", hugeTar);
    const rp::Investigation hugeResult = investigateCase(c);
    CHECK(!hugeResult.ok && hugeResult.error != rp::ErrorKind::None && !hugeResult.message.empty());
    CHECK(nothingLeft(c));

    c = makeCase("investigate_tar_links", "links.pack", buildTar({{"real", "data"}, {"link", "", '2', "real"}}));
    const rp::Investigation linkResult = investigateCase(c);
    CHECK(investigationRefused(linkResult, rp::ErrorKind::LinkEntry));
    CHECK(nothingLeft(c));
    c = makeCase("investigate_tar_traversal", "evil.pack", buildTar({{"ok.bin", "x"}, {"../../evil.bin", "evil"}}));
    const rp::Investigation tarTraversal = investigateCase(c);
    CHECK(investigationRefused(tarTraversal, rp::ErrorKind::UnsafePath));
    CHECK(!tarTraversal.findings.empty() && tarTraversal.findings.front().reason == "traversal");
    CHECK(nothingLeft(c) && !fs::exists(c.dir.parent_path() / "evil.bin") && !fs::exists(c.dir / "evil.bin"));
    c = makeCase("investigate_tar_device", "device.pack", buildTar({{"CON.mov", "x"}}));
    CHECK(investigationRefused(investigateCase(c), rp::ErrorKind::UnsafePath));
    CHECK(nothingLeft(c));
    c = makeCase("investigate_tar_duplicate", "dup.pack", buildTar({{"a.bin", "x"}, {"A.BIN", "y"}}));
    CHECK(investigationRefused(investigateCase(c), rp::ErrorKind::DuplicateEntry));
    CHECK(nothingLeft(c));
}

void testInvestigateNested() {
    const Bytes inner = buildZip({stored("deep.avc", "<Composition/>")});
    const Bytes middle = buildZip({stored("inner.zip", inner)});
    const Bytes outer = buildZip({stored("middle.zip", middle), stored("note.txt", "x")});
    Case c = makeCase("nested_zip", "nested.pack", outer);
    rp::Investigation r = investigateCase(c);
    CHECK(r.ok && r.entryCount == 2 && r.compositions.empty() && r.unpackedBytes == middle.size() + 1);
    CHECK(nothingLeft(c));

    c = makeCase("nested_zip_unpack", "nested.zip", outer);
    rp::Result unpacked = run(c);
    CHECK(unpacked.ok && unpacked.files.size() == 2 && unpacked.compositions.empty());
    CHECK(fs::file_size(unpacked.root() / "middle.zip") == middle.size());
    CHECK(!fs::exists(unpacked.root() / "inner.zip") && !fs::exists(unpacked.root() / "deep.avc"));
    size_t regular = 0;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(unpacked.root(), fs::directory_options::none, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file()) {
            ++regular;
        }
    }
    CHECK(regular == 2);
    unpacked.staging.reset();
    CHECK(nothingLeft(c));

    Bytes layered = buildZip({stored("show.avc", "<Composition/>")});
    for (int i = 0; i < 40; ++i) {
        layered = buildZip({stored("layer" + std::to_string(i) + ".zip", layered)});
    }
    c = makeCase("nested_zip_40", "layers.zip", layered);
    unpacked = run(c);
    CHECK(unpacked.ok && unpacked.files.size() == 1 && unpacked.files[0] == "layer39.zip" && unpacked.compositions.empty());
    unpacked.staging.reset();
    r = investigateCase(c);
    CHECK(r.ok && r.entryCount == 1 && r.compositions.empty());
    CHECK(nothingLeft(c));

    std::string deepName;
    for (int i = 0; i < 40; ++i) {
        deepName += "d/";
    }
    c = makeCase("nested_folders", "deep.pack", buildZip({stored(deepName + "x.avc", "<Composition/>")}));
    r = investigateCase(c);
    CHECK(investigationRefused(r, rp::ErrorKind::UnsafePath) && r.findings.front().reason == "too-deep");
    CHECK(nothingLeft(c));
    const Bytes innerTar = buildTar({{"deep.avc", "<Composition/>"}});
    c = makeCase("nested_tar_in_tar", "tars.pack", buildTar({{"inner.tar", std::string(innerTar.begin(), innerTar.end())}}));
    r = investigateCase(c);
    CHECK(r.ok && r.entryCount == 1 && r.compositions.empty() && r.entries[0].path == "inner.tar");
    CHECK(nothingLeft(c));
}

void testInvestigateCancel() {
    const Bytes bigTar = buildTar({{"a.bin", std::string(3 * 1024 * 1024, 'z')}, {"b.bin", "tail"}});
    Case c = makeCase("investigate_cancel_before", "x.pack", bigTar);
    std::atomic<bool> stop(true);
    rp::Options options;
    options.cancel = &stop;
    rp::Investigation r = investigateCase(c, options);
    CHECK(r.cancelled && !r.ok && r.error == rp::ErrorKind::Cancelled);
    CHECK(hasLinePrefix(rp::formatInvestigation(r), "Listing: cancelled."));
    CHECK(nothingLeft(c) && !fs::exists(c.staging));

    c = makeCase("investigate_cancel_unpacking", "x.pack", bigTar);
    int calls = 0;
    rp::Options progressOptions;
    progressOptions.progress = [&calls](rp::Stage stage, unsigned long long, unsigned long long) {
        if (stage == rp::Stage::Unpacking) {
            ++calls;
            return calls < 2;
        }
        return true;
    };
    r = investigateCase(c, progressOptions);
    CHECK(r.cancelled && !r.ok && r.error == rp::ErrorKind::Cancelled && calls >= 2);
    CHECK(nothingLeft(c));

    c = makeCase("investigate_cancel_scanning", "x.pack", buildZip({stored("a.bin", filler(500, 3))}));
    rp::Options scanOptions;
    scanOptions.progress = [](rp::Stage stage, unsigned long long, unsigned long long) { return stage != rp::Stage::Scanning; };
    r = investigateCase(c, scanOptions);
    CHECK(r.cancelled && !r.ok && r.error == rp::ErrorKind::Cancelled);
    CHECK(nothingLeft(c));

    c = makeCase("investigate_cancel_verifying", "x.pack", bigTar);
    rp::Options verifyOptions;
    verifyOptions.progress = [](rp::Stage stage, unsigned long long, unsigned long long) { return stage != rp::Stage::Verifying; };
    r = investigateCase(c, verifyOptions);
    CHECK(r.cancelled && !r.ok);
    CHECK(nothingLeft(c));

    c = makeCase("investigate_no_space", "x.pack", bigTar);
    rp::Options spaceOptions;
    spaceOptions.limits.minFreeBytes = ~0ull >> 1;
    r = investigateCase(c, spaceOptions);
    CHECK(investigationRefused(r, rp::ErrorKind::NoSpace));
    CHECK(nothingLeft(c));

    std::error_code removeEc;
    fs::remove_all(c.staging, removeEc);
    writeBytes(c.staging, Bytes{1, 2, 3});
    r = investigateCase(c);
    CHECK(investigationRefused(r, rp::ErrorKind::StagingFailed));
    CHECK(fs::is_regular_file(c.staging));
}

void testInvestigateFuzz() {
    const Bytes data = filler(2000, 71);
    const std::vector<Bytes> bases = {
        buildZip({folder("Media/"), stored("Media/a.mov", data), stored("show.avc", "<Composition/>")}),
        buildTar({{"Media/a.mov", std::string(1500, 'm')}, {"show.avc", "<Composition/>"}}),
        buildXz(buildTar({{"x/y.bin", std::string(700, 'y')}, {"show.avc", "<Composition/>"}})),
        readBytes(kData / "archive_sample.zip"),
        readBytes(kData / "archive_sample.tar"),
        readBytes(kData / "archive_traversal.zip"),
    };
    rp::Options options;
    options.limits.maxTotalBytes = 4ull * 1024 * 1024;
    options.limits.maxEntryBytes = 2ull * 1024 * 1024;
    options.limits.maxEntries = 64;
    std::mt19937 engine(20261204);
    const int runs = 900;
    int okCount = 0;
    int refusedCount = 0;
    for (int i = 0; i < runs; ++i) {
        const Bytes& base = bases[static_cast<size_t>(i) % bases.size()];
        const Bytes input = (i % 9 == 0) ? base : mutate(base, engine);
        const Case c = makeCase("investigate_fuzz/case", (i % 2 == 0) ? "f.pack" : "f.avc2", input);
        const rp::Investigation r = investigateCase(c, options);
        CHECK(r.ok == (r.error == rp::ErrorKind::None));
        CHECK(r.ok || !r.message.empty());
        CHECK(!r.ok || r.findings.empty());
        CHECK(onlyPlainText(rp::formatInvestigation(r)));
        CHECK(nothingLeft(c));
        CHECK(failedWith(rp::unpack(c.archive, c.staging, options), rp::ErrorKind::UnverifiedFormat));
        (r.ok ? okCount : refusedCount) += 1;
    }
    CHECK(okCount > 50 && refusedCount > 50);
    std::printf("investigation fuzz: %d inputs, %d listed, %d refused or not listable\n", runs, okCount, refusedCount);
}

void testKeys() {
    const rp::ErrorKind all[] = {rp::ErrorKind::None, rp::ErrorKind::Cancelled, rp::ErrorKind::Unreadable, rp::ErrorKind::UnverifiedFormat, rp::ErrorKind::NotAnArchive, rp::ErrorKind::Unsupported, rp::ErrorKind::Damaged, rp::ErrorKind::UnsafePath, rp::ErrorKind::LinkEntry, rp::ErrorKind::SpecialEntry, rp::ErrorKind::DuplicateEntry, rp::ErrorKind::TooManyEntries, rp::ErrorKind::TooLarge, rp::ErrorKind::CompressionRatio, rp::ErrorKind::NoSpace, rp::ErrorKind::StagingFailed, rp::ErrorKind::ExtractFailed, rp::ErrorKind::NoComposition, rp::ErrorKind::SeveralCompositions, rp::ErrorKind::Internal};
    std::set<std::string> keys;
    for (rp::ErrorKind kind : all) {
        keys.insert(rp::errorKey(kind));
        CHECK(kind == rp::ErrorKind::None || !rp::describe(kind).empty());
    }
    CHECK(keys.size() == sizeof(all) / sizeof(all[0]));
    CHECK(std::string(rp::containerKey(rp::Container::Zip)) == "zip" && std::string(rp::containerKey(rp::Container::TarXz)) == "tar.xz");
}

}

void testUnpackForImport() {
    const std::string xml = "<?xml version='1.0'?><Composition name=\"x\"/>";
    const Bytes clip = filler(2048, 7);
    const Bytes zip = buildZip({folder("Media/"), stored("Media/a.mov", clip), stored("show/comp.avc", xml)});
    Case c = makeCase("import_zip", "show.zip", zip);
    {
        rp::ArchiveImport imported = rp::unpackForImport(c.archive, c.staging, rp::Options());
        CHECK(imported.unpacked.ok);
        CHECK(imported.compositionName == "show/comp.avc");
        CHECK(fs::is_regular_file(imported.composition));
        CHECK(readBytes(imported.composition) == bytesOf(xml));
        CHECK(readBytes(imported.unpacked.root() / "Media/a.mov") == clip);
        CHECK(imported.composition.lexically_relative(imported.unpacked.root()).generic_string() == "show/comp.avc");
    }
    CHECK(nothingLeft(c));

    c = makeCase("import_tar", "show.tar", buildTar({{"Media/a.mov", "mov"}, {"show.avc", xml}}));
    {
        rp::ArchiveImport imported = rp::unpackForImport(c.archive, c.staging, rp::Options());
        CHECK(imported.unpacked.ok && imported.compositionName == "show.avc" && fs::is_regular_file(imported.composition));
    }
    CHECK(nothingLeft(c));

    c = makeCase("import_two", "two.zip", buildZip({stored("a.avc", xml), stored("b.avc", xml)}));
    rp::ArchiveImport two = rp::unpackForImport(c.archive, c.staging, rp::Options());
    CHECK(failedWith(two.unpacked, rp::ErrorKind::SeveralCompositions) && two.composition.empty());
    CHECK(nothingLeft(c));

    c = makeCase("import_none", "none.zip", buildZip({stored("Media/a.mov", clip)}));
    rp::ArchiveImport none = rp::unpackForImport(c.archive, c.staging, rp::Options());
    CHECK(failedWith(none.unpacked, rp::ErrorKind::NoComposition));
    CHECK(nothingLeft(c));

    c = makeCase("import_traversal", "bad.zip", buildZip({stored("../evil.avc", xml)}));
    rp::ArchiveImport bad = rp::unpackForImport(c.archive, c.staging, rp::Options());
    CHECK(failedWith(bad.unpacked, rp::ErrorKind::UnsafePath));
    CHECK(nothingLeft(c));

    c = makeCase("import_pack", "show.pack", zip);
    rp::ArchiveImport pack = rp::unpackForImport(c.archive, c.staging, rp::Options());
    CHECK(!pack.unpacked.ok && pack.unpacked.error == rp::ErrorKind::UnverifiedFormat && !pack.unpacked.staging);
    CHECK(nothingLeft(c));

    c = makeCase("import_avc2", "show.avc2", zip);
    CHECK(rp::unpackForImport(c.archive, c.staging, rp::Options()).unpacked.error == rp::ErrorKind::UnverifiedFormat);
    CHECK(nothingLeft(c));

    c = makeCase("import_gzip", "show.tar.gz", Bytes{0x1f, 0x8b, 0x08, 0x00, 0, 0, 0, 0, 0, 3});
    rp::ArchiveImport gzip = rp::unpackForImport(c.archive, c.staging, rp::Options());
    CHECK(!gzip.unpacked.ok && gzip.unpacked.error == rp::ErrorKind::Unsupported);
    CHECK(nothingLeft(c));

    c = makeCase("import_plain_avc", "show.avc", bytesOf(xml));
    CHECK(rp::unpackForImport(c.archive, c.staging, rp::Options()).unpacked.error == rp::ErrorKind::Unsupported);

    c = makeCase("import_zip_named_avc", "show.avc", zip);
    CHECK(rp::unpackForImport(c.archive, c.staging, rp::Options()).unpacked.error == rp::ErrorKind::Unsupported);
    CHECK(nothingLeft(c));

    CHECK(rp::importableContainer(rp::Container::Zip) && rp::importableContainer(rp::Container::Tar) && rp::importableContainer(rp::Container::TarXz));
    CHECK(!rp::importableContainer(rp::Container::Xml) && !rp::importableContainer(rp::Container::Unknown));
}

int main() {
    std::error_code ec;
    fs::remove_all(scratchRoot(), ec);
    fs::create_directories(scratchRoot(), ec);
    testKeys();
    testNames();
    testNamePropertyFuzz();
    testExtensionsAndFold();
    testNormalZip();
    testDeflateFixture();
    testHostileZips();
    testZipStructure();
    testLimits();
    testUnverifiedExtensions();
    testTarArchives();
    testXz();
    testCancel();
    testStaging();
    testUnpackBlockedParent();
    testFinderOnStaging();
    testUnpackForImport();
    testFuzz();
    testSignatures();
    testExamineFile();
    testInvestigateZip();
    testInvestigateTar();
    testInvestigateOtherContainers();
    testInvestigateHostile();
    testInvestigateDamaged();
    testInvestigateNested();
    testInvestigateCancel();
    testInvestigateFuzz();
    fs::remove_all(scratchRoot(), ec);
    return testing::finish();
}
