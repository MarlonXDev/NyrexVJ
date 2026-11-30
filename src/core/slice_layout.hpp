#pragma once

#include "core/output_map.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kSliceLayoutMaxName = 48;
constexpr size_t kSliceCellMaxName = 40;
constexpr size_t kSliceLayoutMaxLibrary = 64;
constexpr size_t kSliceLayoutMaxFileBytes = 128u * 1024u;
constexpr int kSliceLayoutVersion = 1;
constexpr const char* kSliceLayoutFormat = "nyrexvj-slices";

struct SliceCell {
    std::string name;
    std::array<float, 4> rect{0.0f, 0.0f, 1.0f, 1.0f};
    bool enabled = true;
    bool operator==(const SliceCell&) const = default;
};

struct SliceLayout {
    std::string name;
    std::vector<SliceCell> cells;
    bool operator==(const SliceLayout&) const = default;
};

enum class SliceApplyMode { KeepOthers = 0, RemoveOthers };

struct SliceApplyResult {
    bool ok = false;
    int set = 0;
    int added = 0;
    int removed = 0;
};

struct SliceCoverage {
    float covered = 0.0f;
    float overlapped = 0.0f;
};

bool sliceLayoutNameValid(const std::string& name);
void normalizeSliceCell(SliceCell& cell);
void normalizeSliceLayout(SliceLayout& layout);
bool sliceLayoutValid(const SliceLayout& layout, std::string& why);
SliceCoverage sliceLayoutCoverage(const SliceLayout& layout);

const std::vector<SliceLayout>& builtinSliceLayouts();
const SliceLayout* findBuiltinSliceLayout(const std::string& name);
std::string uniqueSliceLayoutName(const std::vector<SliceLayout>& existing, const std::string& wanted);

SliceLayout sliceLayoutFromOutput(const OutputSpec& spec, const std::string& name);
SliceApplyResult applySliceLayout(OutputSpec& spec, const SliceLayout& layout, SliceApplyMode mode);

std::string sliceLayoutsToJson(const std::vector<SliceLayout>& layouts);
bool sliceLayoutsFromJson(const std::string& text, std::vector<SliceLayout>& layouts, int& skipped, std::string& error);

std::filesystem::path sliceLayoutLibraryPath();
bool loadSliceLayoutLibrary(std::vector<SliceLayout>& layouts, int& skipped, bool& damaged);
bool saveSliceLayoutLibrary(const std::vector<SliceLayout>& layouts);

}
