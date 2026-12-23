#include "check.hpp"

#include "core/log.hpp"
#include "core/output_map.hpp"
#include "core/slice_layout.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

bool near(double a, double b, double tolerance = 0.0005) {
    return std::fabs(a - b) <= tolerance;
}

bool sameRect(const std::array<float, 4>& rect, float x, float y, float w, float h) {
    return near(rect[0], x) && near(rect[1], y) && near(rect[2], w) && near(rect[3], h);
}

SliceCell cellAt(const std::string& name, float x, float y, float w, float h, bool enabled = true) {
    SliceCell cell;
    cell.name = name;
    cell.rect = {x, y, w, h};
    cell.enabled = enabled;
    return cell;
}

SliceLayout layoutOf(const std::string& name, std::vector<SliceCell> cells) {
    SliceLayout layout;
    layout.name = name;
    layout.cells = std::move(cells);
    return layout;
}

void testBuiltins() {
    const std::vector<SliceLayout>& list = builtinSliceLayouts();
    CHECK(list.size() == 7);
    for (size_t i = 0; i < list.size(); ++i) {
        std::string why;
        CHECK(sliceLayoutValid(list[i], why));
        const SliceCoverage coverage = sliceLayoutCoverage(list[i]);
        CHECK(near(coverage.covered, 1.0) && near(coverage.overlapped, 0.0));
        CHECK(findBuiltinSliceLayout(list[i].name) == &list[i]);
        for (size_t j = i + 1; j < list.size(); ++j) {
            CHECK(list[i].name != list[j].name);
        }
    }
    CHECK(findBuiltinSliceLayout("Nothing") == nullptr);
    CHECK(findBuiltinSliceLayout("Four quarters")->cells.size() == 4);
    CHECK(sameRect(findBuiltinSliceLayout("Middle and two sides")->cells[1].rect, 0.25f, 0.0f, 0.5f, 1.0f));
}

void testValidation() {
    std::string why;
    CHECK(sliceLayoutNameValid("Stage wall"));
    CHECK(!sliceLayoutNameValid(""));
    CHECK(!sliceLayoutNameValid(" x"));
    CHECK(!sliceLayoutNameValid("x "));
    CHECK(!sliceLayoutNameValid(std::string("a\nb")));
    CHECK(!sliceLayoutNameValid(std::string(49, 'x')));
    CHECK(sliceLayoutNameValid(std::string(48, 'x')));

    CHECK(sliceLayoutValid(layoutOf("A", {cellAt("x", 0, 0, 1, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {}), why));
    CHECK(!sliceLayoutValid(layoutOf("", {cellAt("x", 0, 0, 1, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", std::vector<SliceCell>(kMaxSlices + 1, cellAt("x", 0, 0, 1, 1))), why));
    CHECK(sliceLayoutValid(layoutOf("A", std::vector<SliceCell>(kMaxSlices, cellAt("x", 0, 0, 1, 1))), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {cellAt("x", 0.5f, 0, 0.6f, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {cellAt("x", 0, 0, 0.0001f, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {cellAt("x", -0.1f, 0, 0.5f, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {cellAt("x", std::numeric_limits<float>::quiet_NaN(), 0, 0.5f, 1)}), why));
    CHECK(!sliceLayoutValid(layoutOf("A", {cellAt(std::string(41, 'n'), 0, 0, 1, 1)}), why));

    SliceLayout dirty = layoutOf("  Wall\t1  ", {cellAt(" a\tb ", 0.9f, 0.9f, 0.5f, 0.0f), cellAt(std::string(60, 'x'), -1, 5, 3, 3)});
    normalizeSliceLayout(dirty);
    CHECK(dirty.name == "Wall 1");
    CHECK(dirty.cells[0].name == "a b");
    CHECK(sameRect(dirty.cells[0].rect, 0.5f, 0.9f, 0.5f, 0.1f) || (near(dirty.cells[0].rect[2], 0.5) && near(dirty.cells[0].rect[3], nvj::kMinSliceSide)));
    CHECK(dirty.cells[1].name.size() == kSliceCellMaxName);
    CHECK(sameRect(dirty.cells[1].rect, 0.0f, 0.0f, 1.0f, 1.0f));
    std::string why2;
    CHECK(sliceLayoutValid(dirty, why2));

    SliceLayout many = layoutOf("M", std::vector<SliceCell>(kMaxSlices + 4, cellAt("x", 0, 0, 1, 1)));
    normalizeSliceLayout(many);
    CHECK(many.cells.size() == static_cast<size_t>(kMaxSlices));

    CHECK(uniqueSliceLayoutName({}, "Wall") == "Wall");
    CHECK(uniqueSliceLayoutName({layoutOf("Wall", {cellAt("x", 0, 0, 1, 1)})}, "Wall") == "Wall 2");
    CHECK(uniqueSliceLayoutName({}, "Four quarters") == "Four quarters 2");
    CHECK(uniqueSliceLayoutName({}, "   ") == "Slice layout");

    const SliceCoverage gap = sliceLayoutCoverage(layoutOf("G", {cellAt("a", 0, 0, 0.5f, 1)}));
    CHECK(near(gap.covered, 0.5) && near(gap.overlapped, 0.0));
    const SliceCoverage overlap = sliceLayoutCoverage(layoutOf("O", {cellAt("a", 0, 0, 0.6f, 1), cellAt("b", 0.4f, 0, 0.6f, 1)}));
    CHECK(near(overlap.covered, 1.0) && overlap.overlapped > 0.15f && overlap.overlapped < 0.25f);
    const SliceCoverage hidden = sliceLayoutCoverage(layoutOf("H", {cellAt("a", 0, 0, 1, 1, false)}));
    CHECK(near(hidden.covered, 0.0));
}

void testApply() {
    OutputSpec spec = defaultOutputSpec(0);
    spec.map.fill = true;
    spec.map.corners[0] = {0.1f, 0.1f};
    spec.map.blend.left = 0.1f;
    spec.map.brightness = 0.8f;
    CHECK(sliceCount(spec) == 1);

    SliceApplyResult result = applySliceLayout(spec, *findBuiltinSliceLayout("Left and right"), SliceApplyMode::KeepOthers);
    CHECK(result.ok && result.set == 2 && result.added == 1 && result.removed == 0);
    CHECK(sliceCount(spec) == 2);
    CHECK(sameRect(spec.map.slice, 0.0f, 0.0f, 0.5f, 1.0f));
    CHECK(sameRect(sliceMapping(spec, 1).slice, 0.5f, 0.0f, 0.5f, 1.0f));
    CHECK(spec.slices[0].name == "Right" && spec.slices[0].enabled);
    CHECK(spec.map.fill && near(spec.map.corners[0].x, 0.1) && near(spec.map.blend.left, 0.1) && near(spec.map.brightness, 0.8));
    CHECK(spec.slices[0].id == kFirstExtraSliceId);

    result = applySliceLayout(spec, *findBuiltinSliceLayout("Four quarters"), SliceApplyMode::KeepOthers);
    CHECK(result.ok && result.added == 2 && sliceCount(spec) == 4);
    CHECK(spec.slices[1].id == kFirstExtraSliceId + 1 && spec.slices[2].id == kFirstExtraSliceId + 2);
    CHECK(sameRect(sliceMapping(spec, 3).slice, 0.5f, 0.5f, 0.5f, 0.5f));
    CHECK(spec.slices[2].name == "Bottom right");

    spec.slices[1].map.brightness = 0.5f;
    result = applySliceLayout(spec, *findBuiltinSliceLayout("Whole picture"), SliceApplyMode::KeepOthers);
    CHECK(result.ok && result.set == 1 && result.added == 0 && result.removed == 0);
    CHECK(sliceCount(spec) == 4);
    CHECK(sameRect(spec.map.slice, 0.0f, 0.0f, 1.0f, 1.0f));
    CHECK(sameRect(sliceMapping(spec, 3).slice, 0.5f, 0.5f, 0.5f, 0.5f));
    CHECK(near(spec.slices[1].map.brightness, 0.5));

    result = applySliceLayout(spec, *findBuiltinSliceLayout("Three columns"), SliceApplyMode::RemoveOthers);
    CHECK(result.ok && result.set == 3 && result.removed == 1 && sliceCount(spec) == 3);
    CHECK(near(spec.slices[1].map.brightness, 0.5));

    result = applySliceLayout(spec, *findBuiltinSliceLayout("Whole picture"), SliceApplyMode::RemoveOthers);
    CHECK(result.ok && result.removed == 2 && sliceCount(spec) == 1 && spec.slices.empty());
    CHECK(spec.map.fill);
    CHECK(addSlice(spec));
    CHECK(spec.slices[0].id == spec.nextSliceId - 1);
    CHECK(spec.slices[0].id > kFirstExtraSliceId + 2);

    OutputSpec hiding = defaultOutputSpec(1);
    const SliceLayout withHidden = layoutOf("Hidden", {cellAt("a", 0, 0, 0.5f, 1, false), cellAt("b", 0.5f, 0, 0.5f, 1, false)});
    CHECK(applySliceLayout(hiding, withHidden, SliceApplyMode::KeepOthers).ok);
    CHECK(sliceCount(hiding) == 2 && !hiding.slices[0].enabled);

    OutputSpec full = defaultOutputSpec(2);
    const SliceLayout eight = layoutOf("Eight", std::vector<SliceCell>(8, cellAt("s", 0, 0, 0.5f, 0.5f)));
    result = applySliceLayout(full, eight, SliceApplyMode::KeepOthers);
    CHECK(result.ok && sliceCount(full) == 8 && result.added == 7);

    const OutputSpec before = full;
    CHECK(!applySliceLayout(full, layoutOf("", {cellAt("a", 0, 0, 1, 1)}), SliceApplyMode::KeepOthers).ok);
    CHECK(!applySliceLayout(full, layoutOf("Empty", {}), SliceApplyMode::RemoveOthers).ok);
    CHECK(full == before);

    OutputSpec source = defaultOutputSpec(3);
    applySliceLayout(source, *findBuiltinSliceLayout("Middle and two sides"), SliceApplyMode::KeepOthers);
    source.slices[0].enabled = false;
    const SliceLayout captured = sliceLayoutFromOutput(source, "Mine");
    CHECK(captured.name == "Mine" && captured.cells.size() == 3);
    CHECK(captured.cells[0].enabled && !captured.cells[1].enabled && captured.cells[2].enabled);
    CHECK(sameRect(captured.cells[1].rect, 0.25f, 0.0f, 0.5f, 1.0f));
    OutputSpec target = defaultOutputSpec(0);
    CHECK(applySliceLayout(target, captured, SliceApplyMode::RemoveOthers).ok);
    CHECK(sliceCount(target) == 3 && !target.slices[0].enabled);
    CHECK(sameRect(sliceMapping(target, 2).slice, 0.75f, 0.0f, 0.25f, 1.0f));
    CHECK(target.slices[1].name == source.slices[1].name);
}

void testJson() {
    std::vector<SliceLayout> list = {
        layoutOf("Wall", {cellAt("Left", 0, 0, 0.5f, 1), cellAt("Right", 0.5f, 0, 0.5f, 1, false)}),
        layoutOf("Single", {cellAt("", 0.25f, 0.25f, 0.5f, 0.5f)}),
    };
    const std::string text = sliceLayoutsToJson(list);
    CHECK(text.find("\"enabled\"") != std::string::npos);
    std::vector<SliceLayout> back;
    int skipped = 0;
    std::string error;
    CHECK(sliceLayoutsFromJson(text, back, skipped, error));
    CHECK(skipped == 0 && back == list);
    CHECK(sliceLayoutsToJson(back) == text);

    CHECK(!sliceLayoutsFromJson("", back, skipped, error));
    CHECK(!sliceLayoutsFromJson("[]", back, skipped, error));
    CHECK(!sliceLayoutsFromJson("{\"format\":\"x\",\"version\":1,\"layouts\":[]}", back, skipped, error));
    CHECK(!sliceLayoutsFromJson("{\"format\":\"nyrexvj-slices\",\"version\":2,\"layouts\":[]}", back, skipped, error));
    CHECK(!sliceLayoutsFromJson("{\"format\":\"nyrexvj-slices\",\"layouts\":[]}", back, skipped, error));
    CHECK(!sliceLayoutsFromJson("{\"format\":\"nyrexvj-slices\",\"version\":1}", back, skipped, error));
    CHECK(back == list);

    const std::string mixed =
        "{\"format\":\"nyrexvj-slices\",\"version\":1,\"layouts\":["
        "{\"name\":\"Good\",\"cells\":[{\"name\":\"a\",\"rect\":[0,0,0.5,1]}]},"
        "{\"name\":\"Good\",\"cells\":[{\"rect\":[0,0,1,1]}]},"
        "{\"name\":\"Four quarters\",\"cells\":[{\"rect\":[0,0,1,1]}]},"
        "{\"name\":\"NoCells\",\"cells\":[]},"
        "{\"name\":\"BadRect\",\"cells\":[{\"rect\":[0,0,1]}]},"
        "{\"name\":\"BadNumber\",\"cells\":[{\"rect\":[0,0,\"a\",1]}]},"
        "{\"name\":\"BadEnabled\",\"cells\":[{\"rect\":[0,0,1,1],\"enabled\":3}]},"
        "{\"name\":5,\"cells\":[{\"rect\":[0,0,1,1]}]},"
        "3,"
        "{\"name\":\"Clamped\",\"cells\":[{\"rect\":[0.8,0.8,0.9,0.9]}]}]}";
    CHECK(sliceLayoutsFromJson(mixed, back, skipped, error));
    CHECK(back.size() == 2 && skipped == 8);
    CHECK(back.size() == 2 && back[0].name == "Good" && back[1].name == "Clamped");
    CHECK(back.size() == 2 && sameRect(back[1].cells[0].rect, 0.1f, 0.1f, 0.9f, 0.9f));

    std::string tooMany = "{\"format\":\"nyrexvj-slices\",\"version\":1,\"layouts\":[";
    for (size_t i = 0; i <= kSliceLayoutMaxLibrary; ++i) {
        tooMany += std::string(i == 0 ? "" : ",") + "{\"name\":\"L" + std::to_string(i) + "\",\"cells\":[{\"rect\":[0,0,1,1]}]}";
    }
    tooMany += "]}";
    CHECK(!sliceLayoutsFromJson(tooMany, back, skipped, error));
    CHECK(!sliceLayoutsFromJson(std::string(kSliceLayoutMaxFileBytes + 1, ' '), back, skipped, error));

    std::string nine = "{\"format\":\"nyrexvj-slices\",\"version\":1,\"layouts\":[{\"name\":\"Nine\",\"cells\":[";
    for (int i = 0; i < kMaxSlices + 1; ++i) {
        nine += std::string(i == 0 ? "" : ",") + "{\"rect\":[0,0,1,1]}";
    }
    nine += "]}]}";
    CHECK(sliceLayoutsFromJson(nine, back, skipped, error));
    CHECK(back.empty() && skipped == 1);
}

void testFile() {
    const fs::path dir = fs::temp_directory_path() / ("nvj_slice_layout_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
    std::vector<SliceLayout> loaded;
    int skipped = 0;
    bool damaged = false;
    CHECK(!loadSliceLayoutLibrary(loaded, skipped, damaged));
    CHECK(!damaged);

    const std::vector<SliceLayout> list = {layoutOf("Wall", {cellAt("Left", 0, 0, 0.5f, 1), cellAt("Right", 0.5f, 0, 0.5f, 1)})};
    CHECK(saveSliceLayoutLibrary(list));
    CHECK(fs::exists(sliceLayoutLibraryPath()));
    CHECK(loadSliceLayoutLibrary(loaded, skipped, damaged));
    CHECK(loaded == list && !damaged);

    {
        std::ofstream out(sliceLayoutLibraryPath(), std::ios::binary | std::ios::trunc);
        out << "not json at all";
    }
    loaded.clear();
    CHECK(!loadSliceLayoutLibrary(loaded, skipped, damaged));
    CHECK(damaged && loaded.empty());
    fs::path copy = sliceLayoutLibraryPath();
    copy += ".damaged";
    CHECK(fs::exists(copy));

    std::error_code ec;
    fs::remove_all(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

}

int main() {
    testBuiltins();
    testValidation();
    testApply();
    testJson();
    testFile();
    return testing::finish();
}
