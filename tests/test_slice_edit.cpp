#include "check.hpp"

#include "core/composition.hpp"
#include "core/output_map.hpp"
#include "core/output_map_json.hpp"
#include "core/slice_edit.hpp"
#include "core/slice_layout.hpp"
#include "core/slice_mask.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace edit = nvj::sliceedit;
using edit::Grip;
using edit::Rect;

namespace {

bool near(float a, float b, float tolerance = 1.0e-4f) {
    return std::fabs(a - b) <= tolerance;
}

bool same(const Rect& a, const Rect& b, float tolerance = 1.0e-4f) {
    return near(a[0], b[0], tolerance) && near(a[1], b[1], tolerance) && near(a[2], b[2], tolerance) && near(a[3], b[3], tolerance);
}

void testPixels() {
    for (const auto& [width, height] : {std::pair{1920, 1080}, std::pair{7680, 540}, std::pair{1080, 1920}, std::pair{16384, 256}}) {
        for (const int x : {0, 1, 7, 333}) {
            const edit::PixelRect wanted{static_cast<double>(x), static_cast<double>(x % 256), 12.0, 34.0};
            const edit::PixelRect back = edit::toPixels(edit::fromPixels(wanted, width, height), width, height);
            CHECK(std::fabs(back.x - wanted.x) < 0.01 && std::fabs(back.y - wanted.y) < 0.01 && std::fabs(back.width - 12.0) < 0.01 && std::fabs(back.height - 34.0) < 0.01);
        }
    }
    CHECK(same(edit::fitted({-1.0f, 2.0f, 5.0f, 0.0f}), {0.0f, 1.0f - edit::kSmallestSide, 1.0f, edit::kSmallestSide}));
}

void testMove() {
    const std::vector<Rect> rects{{0.1f, 0.1f, 0.2f, 0.2f}, {0.5f, 0.4f, 0.4f, 0.5f}};
    std::vector<Rect> result = edit::moved(rects, 0.05f, -0.05f);
    CHECK(same(result[0], {0.15f, 0.05f, 0.2f, 0.2f}) && same(result[1], {0.55f, 0.35f, 0.4f, 0.5f}));
    result = edit::moved(rects, 5.0f, 5.0f);
    CHECK(near(result[1][0] + result[1][2], 1.0f) && near(result[1][0] - result[0][0], 0.4f) && near(result[1][1] + result[1][3], 1.0f));
    result = edit::moved(rects, -5.0f, -5.0f);
    CHECK(near(result[0][0], 0.0f) && near(result[0][1], 0.0f) && near(result[1][0] - result[0][0], 0.4f));
}

void testDrag() {
    const Rect start{0.2f, 0.2f, 0.4f, 0.2f};
    CHECK(same(edit::dragged(start, Grip::Right, 0.1f, 9.0f, false), {0.2f, 0.2f, 0.5f, 0.2f}));
    CHECK(same(edit::dragged(start, Grip::TopLeft, 0.1f, 0.1f, false), {0.3f, 0.3f, 0.3f, 0.1f}));
    const Rect kept = edit::dragged(start, Grip::BottomRight, 0.2f, 0.0f, true);
    CHECK(near(kept[2] / kept[3], 2.0f, 0.001f) && near(kept[2], 0.6f));
    const Rect flat = edit::dragged(start, Grip::Left, 3.0f, 0.0f, false);
    CHECK(flat[2] >= edit::kSmallestSide * 0.99f && near(flat[0] + flat[2], 0.6f));
    CHECK(same(edit::dragged(start, Grip::Right, 9.0f, 0.0f, false), {0.2f, 0.2f, 0.8f, 0.2f}));
    const std::vector<Rect> pair{{0.0f, 0.0f, 0.2f, 0.2f}, {0.2f, 0.2f, 0.2f, 0.2f}};
    const std::vector<Rect> wide = edit::stretched(pair, edit::boundsOf(pair), {0.0f, 0.0f, 0.8f, 0.4f});
    CHECK(same(wide[0], {0.0f, 0.0f, 0.4f, 0.2f}) && same(wide[1], {0.4f, 0.2f, 0.4f, 0.2f}));
}

void testAlign() {
    std::vector<Rect> rects{{0.1f, 0.3f, 0.1f, 0.1f}, {0.4f, 0.1f, 0.2f, 0.2f}, {0.5f, 0.5f, 0.3f, 0.3f}};
    std::vector<Rect> work = rects;
    edit::align(work, edit::Align::Left);
    CHECK(near(work[0][0], 0.1f) && near(work[1][0], 0.1f) && near(work[2][0], 0.1f) && near(work[1][1], 0.1f));
    work = rects;
    edit::align(work, edit::Align::Bottom);
    CHECK(near(work[0][1] + work[0][3], 0.8f) && near(work[1][1] + work[1][3], 0.8f));
    work = rects;
    edit::distribute(work, true);
    CHECK(near(work[0][0], 0.1f) && near(work[2][0] + work[2][2], 0.8f));
    CHECK(near(work[1][0] - (work[0][0] + work[0][2]), work[2][0] - (work[1][0] + work[1][2])));
}

void testSnap() {
    const std::vector<float> lines = edit::snapLines({{0.25f, 0.1f, 0.25f, 0.4f}}, true);
    const edit::Snap snap = edit::snapEdges(lines, edit::movingEdges({0.505f, 0.0f, 0.2f, 0.2f}, Grip::Move, true), 0.01f);
    CHECK(snap.hit && near(snap.line, 0.5f) && near(snap.shift, -0.005f));
    CHECK(!edit::snapEdges(lines, {0.33f}, 0.01f).hit);
    CHECK(edit::movingEdges({0.1f, 0.2f, 0.3f, 0.4f}, Grip::Top, true).empty());
}

void testPick() {
    const std::vector<Rect> rects{{0.0f, 0.0f, 1.0f, 1.0f}, {0.2f, 0.2f, 0.3f, 0.3f}};
    CHECK(edit::pick(rects, {true, true}, 0.3f, 0.3f) == 1 && edit::pick(rects, {true, false}, 0.3f, 0.3f) == 0 && edit::pick(rects, {false, true}, 0.9f, 0.9f) == -1);
    CHECK(edit::gripAt(rects[1], 0.2f, 0.2f, 0.01f, 0.01f) == Grip::TopLeft && edit::gripAt(rects[1], 0.5f, 0.35f, 0.01f, 0.01f) == Grip::Right && edit::gripAt(rects[1], 0.35f, 0.35f, 0.01f, 0.01f) == Grip::Move && edit::gripAt(rects[1], 0.7f, 0.35f, 0.01f, 0.01f) == Grip::None);
}

void testFreeShape() {
    nvj::OutputMapping map;
    map.slice = {0.2f, 0.2f, 0.4f, 0.4f};
    nvj::makePolySlice(map, 5, false);
    const std::vector<nvj::Vec2f> before = map.polyIn;
    const std::vector<nvj::Vec2f> shown = map.polyOut;
    edit::place(map, {0.5f, 0.1f, 0.2f, 0.8f});
    CHECK(same(map.slice, {0.5f, 0.1f, 0.2f, 0.8f}) && map.polyOut == shown && map.polyIn.size() == before.size());
    for (size_t i = 0; i < before.size(); ++i) {
        CHECK(near(map.polyIn[i].x, 0.5f + (before[i].x - 0.2f) * 0.5f) && near(map.polyIn[i].y, 0.1f + (before[i].y - 0.2f) * 2.0f));
    }
    nvj::OutputSpec spec = nvj::defaultOutputs()[0];
    CHECK(nvj::addSlice(spec));
    spec.slices[0].map = map;
    spec.slices[0].map.slice = {0.0f, 0.0f, 0.25f, 0.5f};
    edit::setCornersFrom(spec.slices[0].map, {0.1f, 0.2f, 0.3f, 0.4f});
    nvj::makePolySlice(spec.slices[0].map, 4, false);
    const nvj::OutputMapping first = spec.slices[0].map;
    CHECK(nvj::repeatSlice(spec, 1));
    const nvj::OutputMapping& second = spec.slices[1].map;
    CHECK(nvj::applySliceLayout(spec, {"Halves", {{"", {0.0f, 0.0f, 0.5f, 1.0f}, true}, {"Right", {0.5f, 0.0f, 0.5f, 1.0f}, true}}}, nvj::SliceApplyMode::KeepOthers).ok);
    const nvj::OutputMapping& right = spec.slices[0].map;
    float widest = 0.0f;
    for (size_t i = 0; i < first.polyOut.size(); ++i) {
        for (size_t k = 0; k < first.polyOut.size(); ++k) {
            widest = std::max(widest, first.polyOut[i].x - first.polyOut[k].x);
        }
    }
    for (size_t i = 0; i < first.polyIn.size(); ++i) {
        CHECK(near(second.polyIn[i].x, first.polyIn[i].x + 0.25f) && near(second.polyIn[i].y, first.polyIn[i].y) && near(second.polyOut[i].x, first.polyOut[i].x + widest) && near(second.polyOut[i].y, first.polyOut[i].y));
        CHECK(near(right.polyIn[i].x, 0.5f + first.polyIn[i].x * 2.0f) && near(right.polyIn[i].y, first.polyIn[i].y * 2.0f) && right.polyOut[i] == first.polyOut[i]);
    }
    nvj::OutputMapping plain;
    edit::place(plain, {0.25f, 0.0f, 0.5f, 1.0f});
    CHECK(same(plain.slice, {0.25f, 0.0f, 0.5f, 1.0f}) && plain.polyIn.empty());
}

void testCorners() {
    nvj::OutputMapping map;
    Rect rect{};
    CHECK(edit::uprightRectangle(map, rect) && same(rect, {0.0f, 0.0f, 1.0f, 1.0f}));
    edit::setCornersFrom(map, {0.25f, 0.1f, 0.5f, 0.3f});
    CHECK(edit::uprightRectangle(map, rect) && same(rect, {0.25f, 0.1f, 0.5f, 0.3f}));
    map.corners[0].x += 0.05f;
    CHECK(!edit::uprightRectangle(map, rect));
}

void testSwitch() {
    nvj::OutputSpec spec;
    CHECK(nvj::addSlice(spec) && nvj::sliceShown(spec, 0) && nvj::sliceShown(spec, 1) && !nvj::sliceShown(spec, 2));
    nvj::showSlice(spec, 0, false);
    nvj::showSlice(spec, 9, false);
    CHECK(!nvj::sliceShown(spec, 0) && nvj::sliceShown(spec, 1));
    nvj::OutputSpec back;
    CHECK(nvj::outputFromJson(nvj::outputToJson(spec), back) && !back.firstSliceShown);
    CHECK(nvj::removeSlice(spec, 0) && nvj::sliceShown(spec, 0));
}

float at(const std::vector<std::uint8_t>& image, int width, int height, float x, float y) {
    const int column = std::min(static_cast<int>(x * static_cast<float>(width)), width - 1);
    const int row = std::min(static_cast<int>(y * static_cast<float>(height)), height - 1);
    return static_cast<float>(image[static_cast<size_t>(row * width + column)]) / 255.0f;
}

void testMask() {
    constexpr int kWidth = 160;
    constexpr int kHeight = 90;
    std::vector<std::uint8_t> leftHalf(static_cast<size_t>(kWidth * kHeight), 0);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth / 2; ++x) {
            leftHalf[static_cast<size_t>(y * kWidth + x)] = 255;
        }
    }
    nvj::OutputMapping map;
    std::vector<std::uint8_t> image = nvj::maskOverInput(map, leftHalf, kWidth, kHeight, kWidth, kHeight, 16.0f / 9.0f);
    CHECK(at(image, kWidth, kHeight, 0.25f, 0.5f) == 1.0f && at(image, kWidth, kHeight, 0.75f, 0.5f) == 0.0f);
    map.flipX = true;
    image = nvj::maskOverInput(map, leftHalf, kWidth, kHeight, kWidth, kHeight, 16.0f / 9.0f);
    CHECK(at(image, kWidth, kHeight, 0.25f, 0.5f) == 0.0f && at(image, kWidth, kHeight, 0.75f, 0.5f) == 1.0f);
    map.flipX = false;
    edit::setCornersFrom(map, {0.5f, 0.0f, 0.5f, 1.0f});
    image = nvj::maskOverInput(map, leftHalf, kWidth, kHeight, kWidth, kHeight, 16.0f / 9.0f);
    CHECK(at(image, kWidth, kHeight, 0.3f, 0.5f) == 0.0f);
    edit::setCornersFrom(map, {0.25f, 0.0f, 0.5f, 1.0f});
    map.slice = {0.1f, 0.6f, 0.3f, 0.2f};
    image = nvj::maskOverInput(map, leftHalf, kWidth, kHeight, kWidth, kHeight, 16.0f / 9.0f);
    CHECK(at(image, kWidth, kHeight, 0.25f, 0.5f) == 1.0f && at(image, kWidth, kHeight, 0.75f, 0.5f) == 0.0f);
    CHECK(nvj::usableMasks(map).empty());
    map.mask = nvj::maskRectangle(0.1f, 0.1f, 0.4f, 0.4f);
    map.extraMasks.push_back(nvj::maskEllipse(0.5f, 0.5f, 0.2f, 0.2f));
    CHECK(nvj::usableMasks(map).size() == 2);
}

void testPixelsOnTheWindow() {
    nvj::OutputMapping map;
    const edit::Rect whole = edit::viewArea(map, 1920, 1080, 1920, 540);
    CHECK(near(whole[0], 0.25f) && near(whole[1], 0.0f) && near(whole[2], 0.5f) && near(whole[3], 1.0f));
    edit::Rect corners{};
    CHECK(edit::uprightRectangle(map, corners));
    edit::PixelRect pixels = edit::toPixels(edit::areaToWindow(corners, whole), 1920, 540);
    CHECK(std::fabs(pixels.x - 480.0) < 0.01 && std::fabs(pixels.y) < 0.01 && std::fabs(pixels.width - 960.0) < 0.01 && std::fabs(pixels.height - 540.0) < 0.01);
    pixels = {500.0, 100.0, 400.0, 200.0};
    edit::setCornersFrom(map, edit::windowToArea(edit::fromPixels(pixels, 1920, 540), whole));
    CHECK(near(map.corners[0].x, 20.0f / 960.0f) && near(map.corners[2].x, 420.0f / 960.0f) && near(map.corners[0].y, 100.0f / 540.0f));
    CHECK(edit::uprightRectangle(map, corners));
    pixels = edit::toPixels(edit::areaToWindow(corners, whole), 1920, 540);
    CHECK(std::fabs(pixels.x - 500.0) < 0.01 && std::fabs(pixels.y - 100.0) < 0.01 && std::fabs(pixels.width - 400.0) < 0.01 && std::fabs(pixels.height - 200.0) < 0.01);
    map.slice = {0.0f, 0.0f, 0.5f, 1.0f};
    const edit::Rect upright = edit::viewArea(map, 1920, 1080, 1920, 1080);
    CHECK(near(upright[0], 0.25f) && near(upright[2], 0.5f) && near(upright[3], 1.0f));
    map.fill = true;
    CHECK(edit::viewArea(map, 1920, 1080, 1920, 540) == (edit::Rect{0.0f, 0.0f, 1.0f, 1.0f}));
    map.fill = false;
    map.slice = {0.0f, 0.0f, 1.0f, nvj::kMinSliceSide};
    const edit::Rect thin = edit::viewArea(map, 1920, 1080, 1920, 1080);
    CHECK(thin[3] > 0.0f && std::isfinite(edit::windowToArea({0.0f, 0.0f, 1.0f, 1.0f}, thin)[3]));
}

void testPictureSizes() {
    CHECK(nvj::resolutionFor(1920, 1080) == 2 && nvj::pictureSizeOf(2) == (nvj::PictureSize{1920, 1080}));
    for (const auto& [width, height] : {std::pair{1080, 1920}, std::pair{4096, 4096}, std::pair{16384, 16}, std::pair{1919, 1081}}) {
        const int resolution = nvj::resolutionFor(width, height);
        CHECK(nvj::ownPictureSize(resolution) && nvj::checkedResolution(resolution) == resolution && nvj::pictureSizeOf(resolution) == (nvj::PictureSize{width, height}));
    }
    CHECK(nvj::resolutionFor(0, 0) == nvj::kDefaultResolution && nvj::resolutionFor(20000, 1080) == nvj::kDefaultResolution);
    CHECK(nvj::checkedResolution(77) == nvj::kDefaultResolution && nvj::checkedResolution(-5) == nvj::kDefaultResolution && nvj::checkedResolution(1 << 30) == nvj::kDefaultResolution);
    CHECK(nvj::pictureSizeLabel(nvj::resolutionFor(640, 360)) == "640 x 360");
}

}

int main() {
    testPixels();
    testMove();
    testDrag();
    testAlign();
    testSnap();
    testPick();
    testFreeShape();
    testCorners();
    testSwitch();
    testMask();
    testPixelsOnTheWindow();
    testPictureSizes();
    return testing::finish();
}
