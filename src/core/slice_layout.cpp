#include "core/slice_layout.hpp"

#include "core/json_field.hpp"
#include "core/log.hpp"
#include "core/recovery.hpp"
#include "core/slice_edit.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

float clampRange(float value, float low, float high, float fallback) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, low, high);
}

std::string trimmed(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string cleanText(const std::string& text, size_t limit) {
    std::string clean;
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        clean.push_back(u < 0x20 || u == 0x7f ? ' ' : c);
    }
    clean = trimmed(clean);
    if (clean.size() > limit) {
        size_t end = limit;
        while (end > 0 && (static_cast<unsigned char>(clean[end]) & 0xC0) == 0x80) {
            --end;
        }
        clean.resize(end);
    }
    return trimmed(clean);
}

SliceCell cell(const char* name, float x, float y, float w, float h) {
    SliceCell result;
    result.name = name;
    result.rect = {x, y, w, h};
    return result;
}

SliceLayout layout(const char* name, std::vector<SliceCell> cells) {
    SliceLayout result;
    result.name = name;
    result.cells = std::move(cells);
    return result;
}

std::vector<SliceLayout> buildBuiltins() {
    std::vector<SliceLayout> list;
    list.push_back(layout("Whole picture", {cell("Slice 1", 0.0f, 0.0f, 1.0f, 1.0f)}));
    list.push_back(layout("Left and right", {cell("Left", 0.0f, 0.0f, 0.5f, 1.0f), cell("Right", 0.5f, 0.0f, 0.5f, 1.0f)}));
    list.push_back(layout("Top and bottom", {cell("Top", 0.0f, 0.0f, 1.0f, 0.5f), cell("Bottom", 0.0f, 0.5f, 1.0f, 0.5f)}));
    list.push_back(layout("Three columns", {cell("Left", 0.0f, 0.0f, 1.0f / 3.0f, 1.0f), cell("Middle", 1.0f / 3.0f, 0.0f, 1.0f / 3.0f, 1.0f), cell("Right", 2.0f / 3.0f, 0.0f, 1.0f / 3.0f, 1.0f)}));
    list.push_back(layout("Three rows", {cell("Top", 0.0f, 0.0f, 1.0f, 1.0f / 3.0f), cell("Middle", 0.0f, 1.0f / 3.0f, 1.0f, 1.0f / 3.0f), cell("Bottom", 0.0f, 2.0f / 3.0f, 1.0f, 1.0f / 3.0f)}));
    list.push_back(layout("Four quarters", {cell("Top left", 0.0f, 0.0f, 0.5f, 0.5f), cell("Top right", 0.5f, 0.0f, 0.5f, 0.5f), cell("Bottom left", 0.0f, 0.5f, 0.5f, 0.5f), cell("Bottom right", 0.5f, 0.5f, 0.5f, 0.5f)}));
    list.push_back(layout("Middle and two sides", {cell("Left side", 0.0f, 0.0f, 0.25f, 1.0f), cell("Middle", 0.25f, 0.0f, 0.5f, 1.0f), cell("Right side", 0.75f, 0.0f, 0.25f, 1.0f)}));
    return list;
}

bool nameTaken(const std::vector<SliceLayout>& list, const std::string& name) {
    return std::any_of(list.begin(), list.end(), [&](const SliceLayout& entry) { return entry.name == name; });
}

Json cellToJson(const SliceCell& value) {
    Json item;
    item["name"] = value.name;
    item["rect"] = {value.rect[0], value.rect[1], value.rect[2], value.rect[3]};
    if (!value.enabled) {
        item["enabled"] = false;
    }
    return item;
}

bool cellFromJson(const Json& item, SliceCell& value) {
    if (!item.is_object()) {
        return false;
    }
    const auto rect = item.find("rect");
    if (rect == item.end() || !rect->is_array() || rect->size() != 4) {
        return false;
    }
    SliceCell parsed;
    for (size_t i = 0; i < 4; ++i) {
        if (!(*rect)[i].is_number()) {
            return false;
        }
        const double number = (*rect)[i].get<double>();
        if (!std::isfinite(number)) {
            return false;
        }
        parsed.rect[i] = static_cast<float>(number);
    }
    const auto name = item.find("name");
    if (name != item.end()) {
        if (!name->is_string()) {
            return false;
        }
        parsed.name = name->get<std::string>();
    }
    const auto enabled = item.find("enabled");
    if (enabled != item.end()) {
        if (!enabled->is_boolean()) {
            return false;
        }
        parsed.enabled = enabled->get<bool>();
    }
    normalizeSliceCell(parsed);
    value = std::move(parsed);
    return true;
}

Json layoutToJson(const SliceLayout& value) {
    Json item;
    item["name"] = value.name;
    Json cells = Json::array();
    for (const SliceCell& entry : value.cells) {
        cells.push_back(cellToJson(entry));
    }
    item["cells"] = std::move(cells);
    return item;
}

bool layoutFromJson(const Json& item, SliceLayout& value) {
    if (!item.is_object()) {
        return false;
    }
    const auto name = item.find("name");
    const auto cells = item.find("cells");
    if (name == item.end() || !name->is_string() || cells == item.end() || !cells->is_array()) {
        return false;
    }
    if (cells->empty() || cells->size() > static_cast<size_t>(kMaxSlices)) {
        return false;
    }
    SliceLayout parsed;
    parsed.name = name->get<std::string>();
    for (const Json& entry : *cells) {
        SliceCell parsedCell;
        if (!cellFromJson(entry, parsedCell)) {
            return false;
        }
        parsed.cells.push_back(std::move(parsedCell));
    }
    std::string why;
    if (!sliceLayoutValid(parsed, why)) {
        return false;
    }
    value = std::move(parsed);
    return true;
}

}

bool sliceLayoutNameValid(const std::string& name) {
    if (name.empty() || name.size() > kSliceLayoutMaxName || name != trimmed(name)) {
        return false;
    }
    return std::none_of(name.begin(), name.end(), [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return u < 0x20 || u == 0x7f;
    });
}

void normalizeSliceCell(SliceCell& value) {
    value.name = cleanText(value.name, kSliceCellMaxName);
    value.rect[2] = clampRange(value.rect[2], kMinSliceSide, 1.0f, 1.0f);
    value.rect[3] = clampRange(value.rect[3], kMinSliceSide, 1.0f, 1.0f);
    value.rect[0] = clampRange(value.rect[0], 0.0f, 1.0f - value.rect[2], 0.0f);
    value.rect[1] = clampRange(value.rect[1], 0.0f, 1.0f - value.rect[3], 0.0f);
}

void normalizeSliceLayout(SliceLayout& value) {
    value.name = cleanText(value.name, kSliceLayoutMaxName);
    if (value.cells.size() > static_cast<size_t>(kMaxSlices)) {
        value.cells.resize(static_cast<size_t>(kMaxSlices));
    }
    for (SliceCell& entry : value.cells) {
        normalizeSliceCell(entry);
    }
}

bool sliceLayoutValid(const SliceLayout& value, std::string& why) {
    if (!sliceLayoutNameValid(value.name)) {
        why = "This is not a usable name";
        return false;
    }
    if (value.cells.empty() || value.cells.size() > static_cast<size_t>(kMaxSlices)) {
        why = "A slice layout has 1 to 8 slices";
        return false;
    }
    for (const SliceCell& entry : value.cells) {
        if (entry.name.size() > kSliceCellMaxName) {
            why = "A slice has a name that is too long";
            return false;
        }
        for (const float number : entry.rect) {
            if (!std::isfinite(number)) {
                why = "A slice has a picture area that is not allowed";
                return false;
            }
        }
        if (entry.rect[2] < kMinSliceSide - 1e-6f || entry.rect[3] < kMinSliceSide - 1e-6f || entry.rect[0] < -1e-6f || entry.rect[1] < -1e-6f || entry.rect[0] + entry.rect[2] > 1.0f + 1e-5f || entry.rect[1] + entry.rect[3] > 1.0f + 1e-5f) {
            why = "A slice has a picture area that is not allowed";
            return false;
        }
    }
    return true;
}

SliceCoverage sliceLayoutCoverage(const SliceLayout& value) {
    constexpr int kSteps = 64;
    int covered = 0;
    int overlapped = 0;
    for (int row = 0; row < kSteps; ++row) {
        const float y = (static_cast<float>(row) + 0.5f) / static_cast<float>(kSteps);
        for (int column = 0; column < kSteps; ++column) {
            const float x = (static_cast<float>(column) + 0.5f) / static_cast<float>(kSteps);
            int hits = 0;
            for (const SliceCell& entry : value.cells) {
                if (entry.enabled && x >= entry.rect[0] && x < entry.rect[0] + entry.rect[2] && y >= entry.rect[1] && y < entry.rect[1] + entry.rect[3]) {
                    ++hits;
                }
            }
            covered += hits > 0 ? 1 : 0;
            overlapped += hits > 1 ? 1 : 0;
        }
    }
    const float total = static_cast<float>(kSteps * kSteps);
    SliceCoverage result;
    result.covered = static_cast<float>(covered) / total;
    result.overlapped = static_cast<float>(overlapped) / total;
    return result;
}

const std::vector<SliceLayout>& builtinSliceLayouts() {
    static const std::vector<SliceLayout> list = buildBuiltins();
    return list;
}

const SliceLayout* findBuiltinSliceLayout(const std::string& name) {
    for (const SliceLayout& entry : builtinSliceLayouts()) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

std::string uniqueSliceLayoutName(const std::vector<SliceLayout>& existing, const std::string& wanted) {
    std::string base = cleanText(wanted, kSliceLayoutMaxName - 6);
    if (base.empty()) {
        base = "Slice layout";
    }
    const auto taken = [&](const std::string& name) { return nameTaken(existing, name) || findBuiltinSliceLayout(name) != nullptr; };
    if (!taken(base)) {
        return base;
    }
    for (int n = 2; n < 1000; ++n) {
        const std::string candidate = base + " " + std::to_string(n);
        if (!taken(candidate)) {
            return candidate;
        }
    }
    return base;
}

SliceLayout sliceLayoutFromOutput(const OutputSpec& spec, const std::string& name) {
    SliceLayout result;
    result.name = name;
    for (int i = 0; i < sliceCount(spec) && i < kMaxSlices; ++i) {
        SliceCell entry;
        entry.name = sliceName(spec, i);
        entry.rect = sliceMapping(spec, i).slice;
        entry.enabled = i == 0 ? true : spec.slices[static_cast<size_t>(i - 1)].enabled;
        result.cells.push_back(std::move(entry));
    }
    normalizeSliceLayout(result);
    return result;
}

SliceApplyResult applySliceLayout(OutputSpec& spec, const SliceLayout& source, SliceApplyMode mode) {
    SliceApplyResult result;
    SliceLayout value = source;
    normalizeSliceLayout(value);
    std::string why;
    if (!sliceLayoutValid(value, why)) {
        return result;
    }
    const int wanted = static_cast<int>(value.cells.size());
    while (sliceCount(spec) < wanted) {
        if (!addSlice(spec)) {
            return result;
        }
        ++result.added;
    }
    for (int i = 0; i < wanted; ++i) {
        const SliceCell& entry = value.cells[static_cast<size_t>(i)];
        OutputMapping& map = sliceMapping(spec, i);
        sliceedit::place(map, entry.rect);
        normalizeMapping(map);
        if (i > 0) {
            OutputSlice& slice = spec.slices[static_cast<size_t>(i - 1)];
            if (!entry.name.empty()) {
                slice.name = entry.name;
            }
            slice.enabled = entry.enabled;
        }
        ++result.set;
    }
    if (mode == SliceApplyMode::RemoveOthers) {
        while (sliceCount(spec) > wanted) {
            if (!removeSlice(spec, sliceCount(spec) - 1)) {
                break;
            }
            ++result.removed;
        }
    }
    result.ok = true;
    return result;
}

std::string sliceLayoutsToJson(const std::vector<SliceLayout>& layouts) {
    Json doc;
    doc["format"] = kSliceLayoutFormat;
    doc["version"] = kSliceLayoutVersion;
    Json list = Json::array();
    for (const SliceLayout& entry : layouts) {
        list.push_back(layoutToJson(entry));
    }
    doc["layouts"] = std::move(list);
    return doc.dump(2, ' ', false, Json::error_handler_t::replace);
}

bool sliceLayoutsFromJson(const std::string& text, std::vector<SliceLayout>& layouts, int& skipped, std::string& error) {
    skipped = 0;
    if (text.size() > kSliceLayoutMaxFileBytes) {
        error = "The slice layout file is too large";
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || field::text(doc, "format") != kSliceLayoutFormat) {
        error = "This is not a slice layout file";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<int>() < 1) {
        error = "The slice layout file has no valid version";
        return false;
    }
    if (version->get<int>() > kSliceLayoutVersion) {
        error = "The slice layout file was written by a newer version of NyrexVJ";
        return false;
    }
    const auto list = doc.find("layouts");
    if (list == doc.end() || !list->is_array()) {
        error = "The slice layout file has no list of layouts";
        return false;
    }
    if (list->size() > kSliceLayoutMaxLibrary) {
        error = "The slice layout file has too many layouts";
        return false;
    }
    std::vector<SliceLayout> result;
    for (const Json& item : *list) {
        SliceLayout parsed;
        if (!layoutFromJson(item, parsed) || nameTaken(result, parsed.name) || findBuiltinSliceLayout(parsed.name) != nullptr) {
            ++skipped;
            continue;
        }
        result.push_back(std::move(parsed));
    }
    layouts = std::move(result);
    return true;
}

std::filesystem::path sliceLayoutLibraryPath() {
    return std::filesystem::path(userDataDir()) / "slicelayouts.json";
}

bool loadSliceLayoutLibrary(std::vector<SliceLayout>& layouts, int& skipped, bool& damaged) {
    damaged = false;
    skipped = 0;
    std::error_code ec;
    const auto size = std::filesystem::file_size(sliceLayoutLibraryPath(), ec);
    if (ec) {
        return false;
    }
    std::string text;
    std::string error;
    std::vector<SliceLayout> parsed;
    const bool readable = size <= kSliceLayoutMaxFileBytes && readWholeFile(sliceLayoutLibraryPath(), text);
    if (!readable || !sliceLayoutsFromJson(text, parsed, skipped, error)) {
        damaged = true;
        std::filesystem::path copy = sliceLayoutLibraryPath();
        copy += ".damaged";
        std::filesystem::copy_file(sliceLayoutLibraryPath(), copy, std::filesystem::copy_options::overwrite_existing, ec);
        return false;
    }
    layouts = std::move(parsed);
    return true;
}

bool saveSliceLayoutLibrary(const std::vector<SliceLayout>& layouts) {
    return writeFileAtomic(sliceLayoutLibraryPath(), sliceLayoutsToJson(layouts));
}

}
