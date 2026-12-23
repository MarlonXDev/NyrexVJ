#include "check.hpp"

#include "core/i18n.hpp"
#include "core/ndi_sender.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

extern "C" {
void fake_ndi_set_connections(int value);
int fake_ndi_frames();
int fake_ndi_created();
int fake_ndi_destroyed();
int fake_ndi_width();
int fake_ndi_height();
int fake_ndi_stride();
uint32_t fake_ndi_fourcc();
int fake_ndi_format();
int fake_ndi_rate_n();
int fake_ndi_rate_d();
int64_t fake_ndi_timecode();
const char* fake_ndi_name();
const uint8_t* fake_ndi_last();
int fake_ndi_last_size();
}

namespace {

void testMissingLibrary() {
    nvj::NdiSender::setLibraryOverride("/nonexistent/path/libndi_missing.so");
    nvj::NdiSender sender;
    CHECK(!nvj::NdiSender::available());
    CHECK(!nvj::NdiSender::loadError().empty());
    CHECK(nvj::NdiSender::loadError().rfind("NDI runtime not found. Looked for: ", 0) == 0);
    CHECK(nvj::NdiSender::loadError().find("/nonexistent/path/libndi_missing.so") != std::string::npos);
    CHECK(!sender.start("Test"));
    CHECK(!sender.active());
    CHECK(!sender.error().empty());
    uint8_t pixel[4] = {1, 2, 3, 255};
    CHECK(!sender.sendRgbaBottomUp(pixel, 1, 1));
    CHECK(sender.connections() == 0);
    const std::string english = nvj::NdiSender::loadError();
    for (const nvj::Language language : {nvj::Language::German, nvj::Language::Spanish, nvj::Language::French, nvj::Language::Italian, nvj::Language::Portuguese, nvj::Language::Dutch, nvj::Language::Japanese, nvj::Language::Polish, nvj::Language::Russian, nvj::Language::Turkish, nvj::Language::Swedish, nvj::Language::Czech, nvj::Language::Danish, nvj::Language::Korean, nvj::Language::Chinese}) {
        nvj::setLanguage(language);
        const std::string shown = nvj::trMessage(english);
        CHECK(shown != english);
        CHECK(shown.find("NDI runtime not found") == std::string::npos);
        CHECK(shown.find("/nonexistent/path/libndi_missing.so") != std::string::npos);
    }
    nvj::setLanguage(nvj::Language::English);
    CHECK(nvj::trMessage(english) == english);
}

void testSending() {
    nvj::NdiSender::setLibraryOverride(NYREXVJ_FAKE_NDI_PATH);
    nvj::NdiSender::recheck();
    CHECK(nvj::NdiSender::available());
    CHECK(!nvj::NdiSender::loadedLibrary().empty());
    CHECK(nvj::NdiSender::loadError().empty());

    nvj::NdiSender sender;
    CHECK(sender.start("Nyrex Test"));
    CHECK(sender.active());
    CHECK(sender.name() == "Nyrex Test");
    CHECK(std::string(fake_ndi_name()) == "Nyrex Test");
    CHECK(fake_ndi_created() == 1);

    fake_ndi_set_connections(3);
    CHECK(sender.connections() == 3);
    fake_ndi_set_connections(0);
    CHECK(sender.connections() == 0);

    const int width = 4;
    const int height = 3;
    std::vector<uint8_t> rgba(static_cast<size_t>(width * height * 4));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t at = static_cast<size_t>((y * width + x) * 4);
            rgba[at] = static_cast<uint8_t>(x * 10);
            rgba[at + 1] = static_cast<uint8_t>(y * 20);
            rgba[at + 2] = static_cast<uint8_t>(100 + x + y);
            rgba[at + 3] = 255;
        }
    }
    CHECK(sender.sendRgbaBottomUp(rgba.data(), width, height));
    CHECK(fake_ndi_frames() == 1);
    CHECK(fake_ndi_width() == width && fake_ndi_height() == height);
    CHECK(fake_ndi_stride() == width * 4);
    CHECK(fake_ndi_fourcc() == (static_cast<uint32_t>('R') | (static_cast<uint32_t>('G') << 8) | (static_cast<uint32_t>('B') << 16) | (static_cast<uint32_t>('X') << 24)));
    CHECK(fake_ndi_format() == 1);
    CHECK(fake_ndi_rate_n() == 60 && fake_ndi_rate_d() == 1);
    CHECK(fake_ndi_timecode() == INT64_MAX);
    CHECK(fake_ndi_last_size() == width * height * 4);

    const uint8_t* sent = fake_ndi_last();
    bool flipped = true;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t out = static_cast<size_t>((y * width + x) * 4);
            const size_t in = static_cast<size_t>(((height - 1 - y) * width + x) * 4);
            for (size_t c = 0; c < 4; ++c) {
                flipped = flipped && sent[out + c] == rgba[in + c];
            }
        }
    }
    CHECK(flipped);

    CHECK(!sender.sendRgbaBottomUp(nullptr, width, height));
    CHECK(!sender.sendRgbaBottomUp(rgba.data(), 0, height));
    CHECK(fake_ndi_frames() == 1);

    CHECK(sender.start("Second"));
    CHECK(fake_ndi_destroyed() == 1);
    CHECK(fake_ndi_created() == 2);
    CHECK(std::string(fake_ndi_name()) == "Second");
    sender.stop();
    CHECK(!sender.active());
    CHECK(fake_ndi_destroyed() == 2);
    sender.stop();
    CHECK(fake_ndi_destroyed() == 2);
}

struct WideReference {
    std::vector<uint16_t> luma;
    std::vector<uint16_t> chroma;
    std::vector<uint16_t> alpha;
};

WideReference exactWide(const std::vector<uint16_t>& rgba, int width, int height) {
    const int even = width & ~1;
    WideReference out;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < even; x += 2) {
            double cb = 0.0;
            double cr = 0.0;
            for (int k = 0; k < 2; ++k) {
                const uint16_t* px = rgba.data() + static_cast<size_t>((height - 1 - y) * width + x + k) * 4u;
                const double r = px[0] / 65535.0;
                const double g = px[1] / 65535.0;
                const double b = px[2] / 65535.0;
                const double light = 0.2126 * r + 0.7152 * g + 0.0722 * b;
                out.luma.push_back(static_cast<uint16_t>(4096.0 + light * 56064.0 + 0.5));
                out.alpha.push_back(px[3]);
                cb += (b - light) / 1.8556;
                cr += (r - light) / 1.5748;
            }
            out.chroma.push_back(static_cast<uint16_t>(32768.0 + cb * 0.5 * 57344.0 + 0.5));
            out.chroma.push_back(static_cast<uint16_t>(32768.0 + cr * 0.5 * 57344.0 + 0.5));
        }
    }
    return out;
}

void testWideFrames() {
    nvj::NdiSender sender;
    CHECK(sender.start("Wide"));
    std::mt19937 noise(11);
    for (const auto& [width, height] : {std::pair<int, int>{2, 1}, std::pair<int, int>{7, 3}, std::pair<int, int>{64, 36}}) {
        const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
        std::vector<uint16_t> rgba(pixels * 4u);
        for (size_t i = 0; i < rgba.size(); ++i) {
            const unsigned pick = static_cast<unsigned>(noise());
            rgba[i] = pick % 3u == 0u ? static_cast<uint16_t>(pick & 0x10000u ? 65535u : 0u) : static_cast<uint16_t>(pick >> 16u);
        }
        const WideReference exact = exactWide(rgba, width, height);
        const size_t even = static_cast<size_t>(width & ~1);
        const size_t plane = even * static_cast<size_t>(height);
        for (const bool alpha : {false, true}) {
            CHECK(sender.sendRgba16BottomUp(rgba.data(), width, height, alpha));
            CHECK(fake_ndi_width() == static_cast<int>(even) && fake_ndi_height() == height);
            CHECK(fake_ndi_stride() == static_cast<int>(even) * 2);
            CHECK(fake_ndi_fourcc() == (static_cast<uint32_t>('P') | (static_cast<uint32_t>(alpha ? 'A' : '2') << 8) | (static_cast<uint32_t>('1') << 16) | (static_cast<uint32_t>('6') << 24)));
            const size_t values = plane * (alpha ? 3u : 2u);
            CHECK(fake_ndi_last_size() == static_cast<int>(values * 2u));
            std::vector<uint16_t> sent(values);
            std::memcpy(sent.data(), fake_ndi_last(), std::min(values * 2u, static_cast<size_t>(fake_ndi_last_size())));
            int most = 0;
            for (size_t i = 0; i < plane; ++i) {
                most = std::max({most, std::abs(sent[i] - exact.luma[i]), std::abs(sent[plane + i] - exact.chroma[i])});
            }
            CHECK(most <= 1);
            CHECK(!alpha || std::equal(exact.alpha.begin(), exact.alpha.end(), sent.begin() + static_cast<std::ptrdiff_t>(plane * 2u)));
        }
    }
    const auto solid = [&sender](uint16_t r, uint16_t g, uint16_t b) {
        std::vector<uint16_t> two;
        for (int i = 0; i < 2; ++i) {
            two.insert(two.end(), {r, g, b, 65535});
        }
        CHECK(sender.sendRgba16BottomUp(two.data(), 2, 1));
        std::vector<uint16_t> out(4);
        std::memcpy(out.data(), fake_ndi_last(), std::min<size_t>(8u, static_cast<size_t>(fake_ndi_last_size())));
        return out;
    };
    CHECK((solid(0, 0, 0) == std::vector<uint16_t>{4096, 4096, 32768, 32768}));
    CHECK((solid(65535, 65535, 65535) == std::vector<uint16_t>{60160, 60160, 32768, 32768}));
    CHECK((solid(30000, 30000, 30000) == std::vector<uint16_t>{29760, 29760, 32768, 32768}));
    CHECK(solid(0, 0, 65535)[2] == 61440);
    CHECK(solid(65535, 0, 0)[3] == 61440);
    CHECK(solid(65535, 65535, 0)[2] == 4096);
    CHECK(solid(0, 65535, 65535)[3] == 4096);
}

void testLongName() {
    nvj::NdiSender sender;
    CHECK(sender.start(std::string(200, 'x')));
    CHECK(sender.name().size() == 60);
    CHECK(sender.start(""));
    CHECK(sender.name() == "NyrexVJ");
}

}

void setSearchVariable(const char* value) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_NDI_LIB", value);
#else
    setenv("NYREXVJ_NDI_LIB", value, 1);
#endif
}

void testSearchNames() {
    nvj::NdiSender::setLibraryOverride("");
    setSearchVariable("");
    nvj::NdiSender::recheck();
    if (nvj::NdiSender::available()) {
        return;
    }
    const std::string standard = nvj::NdiSender::loadError();
    CHECK(standard.rfind("NDI runtime not found. Looked for: ", 0) == 0);
#ifdef _WIN32
    CHECK(standard.find("Processing.NDI.Lib.x64.dll") != std::string::npos);
#elif defined(__APPLE__)
    CHECK(standard.find("libndi.dylib") != std::string::npos);
#else
    CHECK(standard.find("libndi.so.6, libndi.so.5, libndi.so") != std::string::npos);
#endif

    setSearchVariable("/nonexistent/ndi_from_environment.so");
    nvj::NdiSender::recheck();
    CHECK(!nvj::NdiSender::available());
    const std::string chosen = nvj::NdiSender::loadError();
    CHECK(chosen.find("/nonexistent/ndi_from_environment.so") != std::string::npos);
    CHECK(chosen.find("libndi.so.6") == std::string::npos);

    nvj::NdiSender::setLibraryOverride("/nonexistent/ndi_from_setting.so");
    CHECK(!nvj::NdiSender::available());
    const std::string overridden = nvj::NdiSender::loadError();
    CHECK(overridden.find("/nonexistent/ndi_from_setting.so") != std::string::npos);
    CHECK(overridden.find("ndi_from_environment") == std::string::npos);

    setSearchVariable("");
    nvj::NdiSender::setLibraryOverride("");
}

int main() {
    testMissingLibrary();
    testSearchNames();
    testSending();
    testWideFrames();
    testLongName();
    return testing::finish();
}
