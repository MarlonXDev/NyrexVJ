#include "core/resoport_blend.hpp"

#include "core/composition.hpp"

#include <cctype>
#include <cstring>

namespace nvj::resoport {

namespace {

constexpr const char* kNameOnly =
    "the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; "
    "it is taken over by its name as it always was and the dialog and the report list it as approximate";

constexpr const char* kManualName =
    "the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; "
    "NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate";

const std::vector<BlendRow>& table() {
    static const std::vector<BlendRow> rows = {
        {"blend.alpha", "Alpha", "A006", BlendNormal, "Normal", MapAccuracy::Exact, "7.22.4:194",
         "the blend mixer of a layer group in the real 7.22.4 file, and the mixer of every layer transition; the name and the unique type id are in the file, the picture was not compared with Resolume"},
        {"blend.add", "Add", "A005", BlendAdd, "Add", MapAccuracy::Exact, "7.22.4:267",
         "the blend mixer of two layers in the real 7.22.4 file (one with the parameter Opacity at 0.5); the name and the unique type id are in the file, the picture was not compared with Resolume"},
        {"blend.normal", "Normal", "", BlendNormal, "Normal", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.over", "Over", "", BlendNormal, "Normal", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.screen", "Screen", "", BlendScreen, "Screen", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.multiply", "Multiply", "", BlendMultiply, "Multiply", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.subtract", "Subtract", "", BlendSubtract, "Subtract", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.difference", "Difference", "", BlendDifference, "Difference", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.exclusion", "Exclusion", "", BlendExclusion, "Exclusion", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.overlay", "Overlay", "", BlendOverlay, "Overlay", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.soft_light", "Soft Light", "", BlendSoftLight, "Soft Light", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.hard_light", "Hard Light", "", BlendHardLight, "Hard Light", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.lighten", "Lighten", "", BlendLighten, "Lighten", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.darken", "Darken", "", BlendDarken, "Darken", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.color_dodge", "Color Dodge", "", BlendColorDodge, "Color Dodge", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.linear_burn", "Linear Burn", "", BlendLinearBurn, "Linear Burn", MapAccuracy::Approximate, "none", kNameOnly},
        {"blend.burn", "Burn", "", BlendColorBurn, "Color Burn", MapAccuracy::Approximate, "none", kManualName},
        {"blend.difference_i", "Difference I", "", BlendDifferenceI, "Difference I", MapAccuracy::Approximate, "none", kManualName},
        {"blend.cut", "Cut", "", BlendCut, "Cut", MapAccuracy::Approximate, "none", kManualName},
        {"blend.luma_key", "Luma Key", "", BlendLumaKey, "Luma Key", MapAccuracy::Approximate, "none", kManualName},
        {"blend.luma_key_i", "Luma Key I", "", BlendLumaKeyI, "Luma Key I", MapAccuracy::Approximate, "none", kManualName},
        {"blend.luma_is_alpha", "Luma is Alpha", "", BlendLumaIsAlpha, "Luma is Alpha", MapAccuracy::Approximate, "none", kManualName},
        {"blend.displace", "Displace", "", BlendDisplace, "Displace", MapAccuracy::Approximate, "none", kManualName},
        {"blend.50mask", "50Mask", "", BlendMask50, "50 Mask", MapAccuracy::Approximate, "none", kManualName},
        {"blend.rgb", "RGB", "", BlendRgb, "RGB", MapAccuracy::Approximate, "none", kManualName},
        {"blend.video_bumper", "Video Bumper", "", BlendVideoBumper, "Video Bumper", MapAccuracy::Approximate, "none", kManualName},
    };
    return rows;
}

}

const std::vector<BlendRow>& blendRows() {
    return table();
}

const BlendRow& blendRow(const char* id) {
    for (const BlendRow& row : table()) {
        if (std::strcmp(row.id, id) == 0) {
            return row;
        }
    }
    return table().front();
}

std::string blendKey(const std::string& resolumeName) {
    std::string key;
    for (unsigned char c : resolumeName) {
        if (std::isalnum(c) != 0) {
            key.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return key;
}

const BlendRow* findBlendRow(const std::string& resolumeName) {
    const std::string key = blendKey(resolumeName);
    if (key.empty()) {
        return nullptr;
    }
    for (const BlendRow& row : table()) {
        if (blendKey(row.resolumeName) == key) {
            return &row;
        }
    }
    return nullptr;
}

bool blendSeenInRealFile(const BlendRow& row) {
    return std::strcmp(row.evidence, "none") != 0;
}

std::vector<std::string> blendTableLines() {
    std::vector<std::string> lines;
    for (const BlendRow& row : table()) {
        const std::string typeId = row.uniqueTypeId[0] == '\0' ? std::string("(not in any file)") : "`" + std::string(row.uniqueTypeId) + "`";
        lines.push_back("| `" + std::string(row.id) + "` | `" + row.resolumeName + "` | " + typeId + " | " + row.targetName + " | " + accuracyName(row.accuracy) + " | " + row.evidence + " | " + row.reason + " |");
    }
    return lines;
}

}
