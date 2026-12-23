#include "check.hpp"

#include "core/video_transition.hpp"

#include <cmath>
#include <filesystem>
#include <limits>
#include <string>

namespace wipe = nvj::videotrans;

namespace {

void testFile() {
    wipe::Doc doc;
    doc.kind = wipe::Kind::Matte;
    doc.clip = "Video: ink";
    doc.reveal = wipe::Reveal::Picture;
    doc.edge = 0.2f;
    doc.invert = true;
    doc.fit = nvj::FitMode::Stretch;
    doc.ownLength = false;
    doc.sound = true;
    doc.soundDb = -6.0f;
    wipe::Doc back;
    std::string error;
    CHECK(wipe::fromJson(wipe::toJson(doc), back, error));
    CHECK(back.kind == doc.kind && back.clip == doc.clip && back.reveal == doc.reveal && back.edge == doc.edge && back.invert && back.fit == doc.fit && !back.ownLength && back.sound && back.soundDb == doc.soundDb);
    doc = wipe::Doc{};
    doc.clip = "Video: logo";
    doc.cut = 0.4f;
    doc.softCut = 0.1f;
    doc.blackIsClear = true;
    CHECK(wipe::fromJson(wipe::toJson(doc), back, error) && back == doc);
}

void testBrokenFiles() {
    wipe::Doc doc;
    std::string error;
    CHECK(!wipe::fromJson("", doc, error) && !error.empty());
    CHECK(!wipe::fromJson("[]", doc, error));
    CHECK(!wipe::fromJson("{\"format\": \"other\", \"version\": 1, \"clip\": \"x\"}", doc, error));
    CHECK(!wipe::fromJson("{\"format\": \"nyrexvj-video-transition\", \"version\": 1}", doc, error));
    CHECK(!wipe::fromJson("{\"format\": \"nyrexvj-video-transition\", \"version\": 99, \"clip\": \"x\"}", doc, error) && error.find("newer") != std::string::npos);
    CHECK(wipe::fromJson("{\"format\": \"nyrexvj-video-transition\", \"version\": 1, \"clip\": \"x\", \"cut\": 7, \"edge\": \"no\", \"soundDb\": 900}", doc, error));
    CHECK(doc.cut == 1.0f && doc.soundDb == wipe::kMaxSoundDb);
    doc.cut = std::numeric_limits<float>::quiet_NaN();
    doc.edge = std::numeric_limits<float>::infinity();
    wipe::clampDoc(doc);
    CHECK(std::isfinite(doc.cut) && std::isfinite(doc.edge));
}

void testLength() {
    wipe::Doc doc;
    CHECK(wipe::lengthOf(doc, 2.5, 1.0) == 2.5 && wipe::playSpeed(doc, 2.5, 1.0) == 1.0);
    doc.ownLength = false;
    CHECK(wipe::lengthOf(doc, 2.5, 1.0) == 1.0 && wipe::playSpeed(doc, 2.5, 1.0) == 2.5);
    doc.ownLength = true;
    CHECK(wipe::lengthOf(doc, 0.0, 1.0) == 1.0 && wipe::lengthOf(doc, 1.0e9, 1.0) == wipe::kMaxLength);
    CHECK(wipe::lengthOf(doc, 0.0, std::numeric_limits<double>::quiet_NaN()) == wipe::kMinLength);
}

void testShares() {
    wipe::Doc doc;
    doc.cut = 0.5f;
    CHECK(wipe::shareOfNew(doc, 0.0f) == 0.0f && wipe::shareOfNew(doc, 0.49f) == 0.0f && wipe::shareOfNew(doc, 0.5f) == 1.0f && wipe::shareOfNew(doc, 1.0f) == 1.0f);
    doc.cut = 0.0f;
    CHECK(wipe::shareOfNew(doc, 0.0f) == 0.0f && wipe::shareOfNew(doc, 0.01f) == 1.0f);
    doc.cut = 1.0f;
    CHECK(wipe::shareOfNew(doc, 0.99f) == 0.0f && wipe::shareOfNew(doc, 1.0f) == 1.0f);
    doc.cut = 0.5f;
    doc.softCut = 0.2f;
    CHECK(wipe::shareOfNew(doc, 0.39f) == 0.0f && std::fabs(wipe::shareOfNew(doc, 0.5f) - 0.5f) < 0.01f && wipe::shareOfNew(doc, 0.61f) == 1.0f);
}

void testMatte() {
    wipe::Doc doc;
    doc.kind = wipe::Kind::Matte;
    for (const float light : {0.0f, 0.3f, 1.0f}) {
        CHECK(wipe::matteShare(doc, light, 0.0f) == 0.0f && wipe::matteShare(doc, light, 1.0f) == 1.0f);
        float before = 0.0f;
        for (int i = 0; i <= 100; ++i) {
            const float share = wipe::matteShare(doc, light, static_cast<float>(i) / 100.0f);
            CHECK(share >= before - 1.0e-6f && share <= 1.0f);
            before = share;
        }
    }
    CHECK(wipe::matteShare(doc, 1.0f, 0.4f) > wipe::matteShare(doc, 0.2f, 0.4f));
    doc.invert = true;
    CHECK(wipe::matteShare(doc, 1.0f, 0.4f) < wipe::matteShare(doc, 0.2f, 0.4f));
    doc.invert = false;
    doc.reveal = wipe::Reveal::Picture;
    CHECK(wipe::matteShare(doc, 0.7f, 0.5f) == 0.7f);
}

void testSave() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nvj_video_transition_test";
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    wipe::Doc doc;
    doc.clip = "Video: logo";
    std::string error;
    CHECK(wipe::saveDoc(folder, "My logo", doc, error) && std::filesystem::exists(folder / "My logo.nyxwipe"));
    CHECK(!wipe::saveDoc(folder, "../up", doc, error) && !error.empty());
    std::filesystem::remove_all(folder, ec);
}

}

int main() {
    testFile();
    testBrokenFiles();
    testLength();
    testShares();
    testMatte();
    testSave();
    return testing::finish();
}
