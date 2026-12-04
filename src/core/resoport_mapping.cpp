#include "core/resoport_mapping.hpp"

#include <charconv>
#include <cstring>

namespace nvj::resoport {

namespace {

constexpr const char* kPaths = "RenderPassChain/RenderPass[TransformEffect]/Params/ParamRange";

const std::vector<MappingRow>& table() {
    static const std::vector<MappingRow> rows = {
        {"transform.position_x", kScopeAll, "Position X", kPaths, "px", "Transform::x = value / width of the Resolume composition", MapAccuracy::Approximate, "7.22.4:40",
         "the unit is pixels, but the length it is measured against is not verified; taken over only when the option for approximate values is on and Position Y, rotation and anchor of the same transform are not set"},
        {"transform.position_y", kScopeAll, "Position Y", kPaths, "px", "Transform::y", MapAccuracy::NotSupported, "7.22.4:43",
         "the direction is not verified (NyrexVJ moves up for a positive value), and a wrong sign looks right in a short test"},
        {"transform.scale", kScopeAll, "Scale", kPaths, "percent", "Transform::scaleX and scaleY = value / 100", MapAccuracy::Approximate, "7.22.4:441",
         "100 is the default; what the scale is measured against (autosize, fit) is not verified; values outside 5 to 800 are clamped; taken over only when the option for approximate values is on and Position Y, rotation and anchor of the same transform are not set"},
        {"transform.rotation_z", kScopeAll, "Rotation Z", kPaths, "unverified", "Transform::rotation", MapAccuracy::NotSupported, "7.22.4:67",
         "the unit and the direction of the turn are not verified"},
        {"transform.anchor_x", kScopeAll, "Anchor X", kPaths, "px", "Transform::anchorX", MapAccuracy::NotSupported, "7.22.4:46",
         "the anchor model is not verified; in the files the anchor often equals minus the position"},
        {"transform.anchor_y", kScopeAll, "Anchor Y", kPaths, "px", "Transform::anchorY", MapAccuracy::NotSupported, "7.22.4:49",
         "the anchor model is not verified; in the files the anchor often equals minus the position"},
        {"transform.anchor_z", kScopeAll, "Anchor Z", kPaths, "px", "-", MapAccuracy::NotSupported, "7.22.4:52",
         "NyrexVJ draws in two dimensions, there is nothing to put it into"},
        {"transform.inserted", kScopeAll, "dwType", "RenderPassChain/RenderPass[DryWetEffect]/RenderPass[TransformEffect]", "-", "an effect slot of type Transform", MapAccuracy::NotSupported, "7.22.4:59",
         "a transform that was inserted into the effect list is an effect, not the transform of the clip or layer; it is counted and listed and never added to the built-in one"},
        {"transform.fit", kScopeClip, "", "-", "-", "Transform::fit", MapAccuracy::NotSupported, "none",
         "the transform in the files holds no fit setting"},
        {"transport.type", kScopeClip, "TransportType", "Clip/Params/ParamChoice", "choice", "-", MapAccuracy::NotSupported, "7.22.4:395",
         "the values 0 and 1 occur and the choices are not stored (storeChoices=0), so what they mean is not known; the transport mode of NyrexVJ is a different thing"},
        {"transport.start_stop", kScopeClip, "startStop", "Clip/Transport/Params/ParamRange[Position]/ValueRange", "position axis", "ClipPlayback::in and out in seconds", MapAccuracy::NotSupported, "7.22.4:592",
         "the axis is not in seconds, converting it needs the length of the medium, which the import does not read, and only one clip in the files has it"},
        {"transport.range", kScopeClip, "minMax", "Clip/Transport/Params/ParamRange[Position]/ValueRange", "position axis", "-", MapAccuracy::NotSupported, "7.22.4:411",
         "the range of the position axis, it only says what start and stop are measured against"},
        {"transport.tempo_synced", kScopeClip, "TempoSynced", "Clip/Transport/Params/ParamRange[Position]/PhaseSourceTransportTimeline/Params/Param", "on or off", "ClipPlayback::syncBeats", MapAccuracy::NotSupported, "7.22.4:407",
         "one clip in the files has it and the number of beats that goes with it is not verified"},
        {"transport.duration_scalable", kScopeClip, "DurationIsScalable", "Clip/Transport/Params/ParamRange[Position]/PhaseSourceTransportTimeline/Params/Param", "on or off", "-", MapAccuracy::NotSupported, "7.22.4:406",
         "NyrexVJ has no setting that ties the duration to the in and out points"},
        {"transport.loop", kScopeClip, "", "-", "-", "ClipPlayback::loop", MapAccuracy::NotSupported, "none",
         "the transport of a clip holds no loop mode; a PlayMode in the files belongs to the animation of a parameter"},
        {"transport.speed", kScopeClip, "", "-", "-", "ClipPlayback::speed", MapAccuracy::NotSupported, "none",
         "the transport of a clip holds no speed; the only Speed in the files is a parameter of the composition"},
        {"transport.reverse", kScopeClip, "", "-", "-", "a negative ClipPlayback::speed", MapAccuracy::NotSupported, "none",
         "the transport of a clip holds no direction; a Reverse in the files belongs to the animation of a parameter"},
        {"transport.quantize", kScopeClip, "", "-", "-", "ClipTransport::quantize", MapAccuracy::NotSupported, "none",
         "the clip in the files holds no launch quantize setting"},
        {"transport.trigger", kScopeClip, "", "-", "-", "ClipTransport::mode", MapAccuracy::NotSupported, "none",
         "the clip holds no trigger setting; a Trigger in the files belongs to the animation settings of a source"},
        {"clip.opacity", kScopeClip, "", "-", "-", "-", MapAccuracy::NotSupported, "none",
         "the clip holds no opacity value, only the flags RScale, GScale, BScale and AScale of type BOOL, and NyrexVJ has no opacity per clip"},
        {"clip.blend", kScopeClip, "", "-", "-", "-", MapAccuracy::NotSupported, "none",
         "the blend mixer of a clip holds only an id and no mode, and NyrexVJ has no blend mode per clip"},
        {"mixer.opacity", kScopeLayer | kScopeGroup, "Opacity", "VideoTrack/ChoosableMixer[Blend]/RenderPass/Params/ParamRange", "0 to 1", "Layer::opacity, LayerGroup::opacity", MapAccuracy::Exact, "7.22.4:301",
         "read before this table existed and kept as it is"},
        {"mixer.blend", kScopeLayer | kScopeGroup, "Blend", "VideoTrack/ChoosableMixer/RenderPass@type", "name", "Layer::blend, LayerGroup::blend", MapAccuracy::Approximate, "7.22.4:265",
         "Alpha and Add are the only two blend mixers in the real files and are exact; the 14 spellings NyrexVJ knows besides them (and the names Normal and Over) are taken over by their name only and are approximate, see the table of blend modes in RESOPORT_EVIDENCE.md; any other name is listed and uses Normal"},
    };
    return rows;
}

}

const std::vector<MappingRow>& mappingRows() {
    return table();
}

const MappingRow& mappingRow(const char* id) {
    for (const MappingRow& row : table()) {
        if (std::strcmp(row.id, id) == 0) {
            return row;
        }
    }
    return table().front();
}

const char* accuracyName(MapAccuracy accuracy) {
    switch (accuracy) {
    case MapAccuracy::Exact:
        return "exact";
    case MapAccuracy::Approximate:
        return "approximate";
    case MapAccuracy::NotSupported:
        return "not supported";
    }
    return "not supported";
}

std::string scopeNames(unsigned scopes) {
    if ((scopes & kScopeAll) == kScopeAll) {
        return "composition, layer group, layer, clip";
    }
    std::string out;
    const auto add = [&out](const char* name) {
        if (!out.empty()) {
            out += ", ";
        }
        out += name;
    };
    if ((scopes & kScopeComposition) != 0) {
        add("composition");
    }
    if ((scopes & kScopeGroup) != 0) {
        add("layer group");
    }
    if ((scopes & kScopeLayer) != 0) {
        add("layer");
    }
    if ((scopes & kScopeClip) != 0) {
        add("clip");
    }
    return out;
}

std::vector<std::string> mappingTableLines() {
    std::vector<std::string> lines;
    for (const MappingRow& row : table()) {
        const std::string name = row.xmlName[0] == '\0' ? std::string("(none in the files)") : "`" + std::string(row.xmlName) + "`";
        lines.push_back("| `" + std::string(row.id) + "` | " + scopeNames(row.scopes) + " | " + name + " | " + row.xmlPath + " | " + row.unit + " | " + row.target + " | " + accuracyName(row.accuracy) + " | " + row.evidence + " | " + row.reason + " |");
    }
    return lines;
}

EvidenceSpot parseEvidence(const std::string& evidence) {
    EvidenceSpot spot;
    const size_t colon = evidence.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= evidence.size()) {
        return spot;
    }
    int line = 0;
    const char* first = evidence.data() + colon + 1;
    const char* last = evidence.data() + evidence.size();
    const auto parsed = std::from_chars(first, last, line);
    if (parsed.ec != std::errc() || parsed.ptr != last || line <= 0) {
        return spot;
    }
    spot.file = evidence.substr(0, colon);
    spot.line = line;
    spot.valid = true;
    return spot;
}

const char* evidenceFileName(const std::string& shortName) {
    if (shortName == "7.22.4") {
        return "arena-7.22.4-groups-transform-text.avc";
    }
    if (shortName == "7.29.0") {
        return "arena-7.29.0-four-groups-ffgl.avc";
    }
    return "";
}

}
