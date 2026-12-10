#include "check.hpp"
#include "media/tiff_decode.hpp"
#include "scene3d/image_decode.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace nvj;

namespace {

std::vector<std::uint8_t> readAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int largestDifference(const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b) {
    if (a.size() != b.size()) {
        return 999;
    }
    int largest = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const int d = a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
        largest = d > largest ? d : largest;
    }
    return largest;
}

void testFixtures() {
    const fs::path folder = fs::path(NYREXVJ_TEST_DATA) / "tiff";
    int compared = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() != ".tif") {
            continue;
        }
        const std::vector<std::uint8_t> tiff = readAll(entry.path());
        fs::path pngPath = entry.path();
        pngPath.replace_extension(".png");
        const std::vector<std::uint8_t> png = readAll(pngPath);
        CHECK(isTiff(tiff.data(), tiff.size()));
        SceneImage decoded;
        SceneImage reference;
        std::string error;
        const bool ok = decodeMediaImage(tiff.data(), tiff.size(), 8192, 256u << 20, decoded, error);
        std::string referenceError;
        const bool refOk = decodeMediaImage(png.data(), png.size(), 8192, 256u << 20, reference, referenceError);
        const int difference = ok && refOk ? largestDifference(decoded.rgba, reference.rgba) : 999;
        if (!ok || !refOk || decoded.width != reference.width || decoded.height != reference.height || difference > 1) {
            std::fprintf(stderr, "%s: ok %d (%s), %dx%d vs %dx%d, largest difference %d\n", entry.path().filename().string().c_str(), ok ? 1 : 0, error.c_str(), decoded.width, decoded.height, reference.width, reference.height, difference);
        }
        CHECK(ok && refOk);
        CHECK(decoded.width == reference.width && decoded.height == reference.height);
        CHECK(difference <= 1);
        ++compared;
    }
    CHECK(compared >= 24);
}

void testDamaged() {
    const std::vector<std::uint8_t> good = readAll(fs::path(NYREXVJ_TEST_DATA) / "tiff" / "rgb_tiff_lzw.tif");
    CHECK(!good.empty());
    for (size_t cut : {size_t(8), size_t(20), good.size() / 2, good.size() - 3}) {
        std::vector<std::uint8_t> part(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(cut));
        TiffImage image;
        std::string error;
        decodeTiff(part.data(), part.size(), 8192, 256u << 20, image, error);
        CHECK(image.rgba.size() == static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4u);
    }
    std::vector<std::uint8_t> noise = good;
    for (size_t i = 8; i < noise.size(); i += 7) {
        noise[i] = static_cast<std::uint8_t>(noise[i] * 31u + 17u);
    }
    TiffImage image;
    std::string error;
    decodeTiff(noise.data(), noise.size(), 8192, 256u << 20, image, error);
    CHECK(image.rgba.size() == static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4u);

    TiffImage small;
    CHECK(!decodeTiff(good.data(), good.size(), 16, 256u << 20, small, error));
    CHECK(error == "image dimensions exceed the limit");
    CHECK(!decodeTiff(good.data(), good.size(), 8192, 64, small, error));
    CHECK(error == "image memory budget exceeded");
    const std::uint8_t notTiff[8] = {'I', 'I', 43, 0, 8, 0, 0, 0};
    CHECK(!isTiff(notTiff, sizeof(notTiff)));
}

}

int main() {
    testFixtures();
    testDamaged();
    return testing::finish();
}
