#include "core/resoport_automation.hpp"

#include "core/resoport.hpp"
#include "core/resoport_xml_util.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>
#include <sstream>
#include <unordered_map>

namespace nvj::resoport {

using namespace xmlutil;

namespace {

const char* const kStateImported = "imported";
const char* const kStateRead = "read, not taken over";
const char* const kStateConverted = "read, not converted";
const char* const kStateAbsent = "not in either file";
const char* const kStateText = "text taken over when approximate values are on";

const std::vector<AutomationRow>& table() {
    static const std::vector<AutomationRow> rows = {
        {"envelope.points", "ModifierEnvelope", "Param/BehaviourDouble/Modifier/ModifierEnvelope/points/point@x,y,curve", "a lane of the show timeline", MapAccuracy::NotSupported, kStateRead, "7.22.4:828",
         "an envelope lies on a parameter of a generator or an effect, which has no control id, and the lanes of the show timeline address control ids only; the points are read with their curve codes and every one is listed", ""},
        {"envelope.duration", "DurationSource", "Param/DurationSource@defaultDuration,userDuration", "seconds of a lane", MapAccuracy::NotSupported, kStateRead, "7.22.4:816",
         "the length is a number with a unit letter (4b) or a number alone, the unit of which is not verified, and the tempo controller of the file is empty, so no length in seconds can be made", ""},
        {"envelope.phase", "PhaseSourceTimeline", "Param/PhaseSourceTimeline@phase,defaultBeatsDuration", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:817",
         "the start phase and the length in beats of the timeline of a parameter; Beats_d beside it holds the number of beats that was counted by hand or detected", ""},
        {"envelope.play_mode", "PlayMode", "Param/PhaseSourceTimeline/Params/ParamChoice", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:1111",
         "the choices are not stored (storeChoices=0), so the number has no name in the file", ""},
        {"generator.wire", "WireGenerator", "VideoSource/RenderPass[WireGenerator]@type,uniqueTypeId", "-", MapAccuracy::NotSupported, kStateConverted, "7.22.4:811",
         "a Wire patch has no documented format and the file holds the parameters of the generator (some with a key) and its animation settings and no patch, so there is nothing to convert; the clip is a generator clip and is not imported", ""},
        {"generator.ffgl", "FFGLGenerator", "VideoSource/RenderPass[FFGLGenerator]@type,uniqueTypeId and FFGLPlugin@uniqueId", "-", MapAccuracy::NotSupported, kStateConverted, "7.29.0:28",
         "an FFGL plugin from another program; NyrexVJ loads only FFGL effects, not generators, so the plugin is named and nothing runs in its place; the clip is a generator clip and is not imported", ""},
        {"generator.text_block", "BlockTextGenerator", "VideoSource/RenderPass[BlockTextGenerator]/Params/ParamText[Text]@value", "a text clip with the same text", MapAccuracy::Approximate, kStateText, "7.22.4:712",
         "the text is a string in the file and is taken over as it is; the font, size, position, rotation, colour and outline of Resolume text are not verified and are listed, the text clip uses the defaults of NyrexVJ; only with the option for approximate values, otherwise the clip is a generator clip and is not imported", ""},
        {"generator.text", "TextGenerator", "VideoSource/RenderPass[TextGenerator]/Params/ParamText[Text]@value", "a text clip with the same text", MapAccuracy::Approximate, kStateText, "7.22.4:1058",
         "the text is a string in the file and is taken over as it is; the size, position, spacing, colours, glow and opacity of the Resolume text animator are not verified and are listed, the text clip uses the defaults of NyrexVJ; only with the option for approximate values, otherwise the clip is a generator clip and is not imported", ""},
        {"clip.trigger_cell", "Clip", "Deck/Clip@layerIndex,columnIndex", "the cell of the same deck, layer and column", MapAccuracy::Exact, kStateImported, "7.22.4:389",
         "the place of a clip is its trigger cell; the trigger mode and the launch quantize have no field in the files (RESOPORT_MAPPING.md)", ""},
        {"composition.identity", "Composition", "Composition@name,numDecks,numLayers,numColumns and CompositionInfo@width,height", "name, decks and picture size", MapAccuracy::Exact, kStateImported, "7.22.4:2",
         "a picture size that NyrexVJ does not offer takes 1920 x 1080 and the dialog says so", ""},
        {"composition.layer_groups", "layerGroup", "Layer@layerGroup to Group", "LayerGroup, 2 groups", MapAccuracy::Exact, kStateImported, "7.22.4:198",
         "membership, blend mode and opacity of up to 2 groups; further groups are not imported (ADR 0094)", ""},
        {"composition.speed", "Speed", "Params/ParamRange", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:11",
         "NyrexVJ has a speed for each layer and none for the whole composition, and the unit of the Resolume value is not verified", ""},
        {"composition.shortcut_presets", "MidiShortcutPreset", "Params/Param (KeyboardShortcutPreset, MidiShortcutPreset, OscShortcutPreset, DmxShortcutPreset)", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:15",
         "only the name of the preset is in the file; the keyboard, MIDI, OSC and DMX mappings it stands for are not, and where Resolume keeps them is not verified; the MIDI, OSC and DMX bindings of NyrexVJ stay as they are", ""},
        {"composition.notes", "Note", "Notes/Note@text", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:1172",
         "free text of the composition; NyrexVJ has no notes field", ""},
        {"composition.relative", "compositionIsRelative", "Composition@compositionIsRelative", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:2",
         "what a relative composition means for the media paths is not verified; the media are searched as always", ""},
        {"composition.tempo", "TempoController", "Composition/TempoController", "Composition::bpm", MapAccuracy::NotSupported, kStateRead, "7.22.4:365",
         "the element is empty in both files, so the file holds no tempo and the tempo of the open composition is kept; ResoPort takes a parameter named Tempo or BPM inside it when it lies between 40 and 240, names that no file shows", ""},
        {"composition.crossfader", "Blend mode", "CrossFader/VideoTrack/ChoosableMixer[Blend mode]/RenderPass@type", "Crossfader", MapAccuracy::NotSupported, kStateRead, "7.22.4:359",
         "only the name of the mixer is in the file, no position and no side", ""},
        {"composition.column_groups", "groupIndex", "Deck/Column@groupIndex", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:380",
         "a column of a layer group; NyrexVJ triggers a column on all layers and has no column per group", ""},
        {"audio.track", "AudioTrack", "AudioTrack with its AudioEffectChain (composition, layers, layer groups, crossfader)", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:25",
         "every audio track of both files holds an empty effect chain and there is no volume, pan or assignment field, so there is nothing to take", ""},
        {"dashboard.fold_state", "FoldState", "CompositionView/FoldParams/FoldState@component,folded", "-", MapAccuracy::NotSupported, kStateRead, "7.22.4:21",
         "only which panels of the Resolume window were folded; no dashboard control is in the file", ""},
        {"output.advanced", "", "-", "OutputSpec", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no element for an advanced output (screens, devices) is in either real file; where Resolume keeps its output setup is not verified (ADR 0093, open question 4); nothing can be converted", "advanced+output output+device output+devices screen screens"},
        {"output.slices", "", "-", "OutputSlice", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no slice element is in either real file; the word occurs only inside the values of a clip name and a recorded file path, and values are not searched", "slice slices"},
        {"output.mapping", "", "-", "OutputMapping", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no mapping element is in either real file", "mapping mappings"},
        {"output.masks", "", "-", "SliceMask", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no mask element is in either real file", "mask masks"},
        {"output.warping", "", "-", "the warp of an output slice", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no warp, bezier or mesh element is in either real file", "warp warper warping bezier mesh"},
        {"dashboard.content", "", "-", "Knob and KnobBinding", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no dashboard element other than the fold state is in either real file", "dashboard"},
        {"midi.mapping", "", "-", "MidiBinding", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no MIDI element other than the name of the shortcut preset is in either real file", "midi"},
        {"osc.mapping", "", "-", "the OSC addresses /nyrex/<control id>", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no OSC element other than the name of the shortcut preset is in either real file", "osc"},
        {"dmx.mapping", "", "-", "DmxBinding", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no DMX element other than the name of the shortcut preset is in either real file", "dmx"},
        {"timeline.show", "", "-", "ShowTimeline and its cues", MapAccuracy::NotSupported, kStateAbsent, "none",
         "no cue or timeline element of the composition is in either real file; PhaseSourceTimeline and PhaseSourceTransportTimeline belong to the animation of a parameter and of a clip", "timeline cue cues"},
    };
    return rows;
}

std::string pipeSafe(const std::string& text) {
    std::string out;
    for (char c : text) {
        out += c == '|' ? '/' : c;
    }
    return out;
}

bool isUpper(unsigned char c) {
    return std::isupper(c) != 0;
}

bool isLower(unsigned char c) {
    return std::islower(c) != 0;
}

bool isDigit(unsigned char c) {
    return std::isdigit(c) != 0;
}

bool isAlnum(unsigned char c) {
    return std::isalnum(c) != 0;
}

std::vector<std::string> splitGroups(const std::string& probes) {
    std::vector<std::string> out;
    std::istringstream stream(probes);
    std::string item;
    while (stream >> item) {
        out.push_back(item);
    }
    return out;
}

std::vector<std::string> splitTokens(const std::string& group) {
    std::vector<std::string> out;
    std::string current;
    for (char c : group) {
        if (c == '+') {
            if (!current.empty()) {
                out.push_back(current);
            }
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

bool hasToken(const std::vector<std::string>& tokens, const std::string& word) {
    return std::find(tokens.begin(), tokens.end(), word) != tokens.end();
}

struct AreaProbe {
    size_t row = 0;
    std::vector<std::vector<std::string>> groups;
};

std::vector<AreaProbe> probeList() {
    std::vector<AreaProbe> out;
    const std::vector<AutomationRow>& rows = table();
    for (size_t i = 0; i < rows.size(); ++i) {
        const std::string probes = rows[i].probes;
        if (probes.empty()) {
            continue;
        }
        AreaProbe probe;
        probe.row = i;
        for (const std::string& group : splitGroups(probes)) {
            probe.groups.push_back(splitTokens(group));
        }
        out.push_back(std::move(probe));
    }
    return out;
}

std::string pathOf(const XmlDocument& xml, int node) {
    std::vector<std::string> parts;
    int current = node;
    while (current >= 0 && parts.size() < 10) {
        parts.push_back(shortText(xml.nodes[static_cast<size_t>(current)].tag, 40));
        current = xml.nodes[static_cast<size_t>(current)].parent;
    }
    std::string joined;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!joined.empty()) {
            joined += '/';
        }
        joined += *it;
    }
    return current >= 0 ? ".../" + joined : joined;
}

bool uiStateTag(const std::string& tag) {
    return tag == "CompositionView" || tag == "FoldParams" || tag == "FoldState";
}

bool paramLike(const std::string& tag) {
    return paramTag(tag) || tag == "Setting";
}

std::string numberText(size_t value) {
    return std::to_string(value);
}

const char* kindName(GeneratorKind kind) {
    switch (kind) {
    case GeneratorKind::Wire:
        return "Wire patch";
    case GeneratorKind::Ffgl:
        return "FFGL plugin";
    case GeneratorKind::Other:
        break;
    }
    return "generator of another kind";
}

std::string whereText(unsigned scope, int deck, int layer, int column, int group, int clipOrdinal) {
    std::string out = scopeNames(scope);
    if (scope == kScopeGroup) {
        out += " " + std::to_string(group + 1);
    } else if (scope == kScopeLayer) {
        out += " " + std::to_string(layer + 1);
    } else if (scope == kScopeClip) {
        if (clipOrdinal >= 0) {
            out += " deck " + std::to_string(deck + 1) + ", layer " + std::to_string(layer + 1) + ", column " + std::to_string(column + 1);
        } else {
            out += " (not in the composition)";
        }
    }
    return out;
}

int descendantOf(const XmlDocument& xml, int node, const char* tag, int depth) {
    if (node < 0 || depth <= 0) {
        return -1;
    }
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        if (xml.nodes[static_cast<size_t>(child)].tag == tag) {
            return child;
        }
    }
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        const int found = descendantOf(xml, child, tag, depth - 1);
        if (found >= 0) {
            return found;
        }
    }
    return -1;
}

int namedParamBelow(const XmlDocument& xml, int node, const char* name, int depth) {
    if (node < 0 || depth <= 0) {
        return -1;
    }
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        const XmlNode& item = xml.nodes[static_cast<size_t>(child)];
        if (paramTag(item.tag) && attrOf(xml, child, "name") == name) {
            return child;
        }
    }
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        const int found = namedParamBelow(xml, child, name, depth - 1);
        if (found >= 0) {
            return found;
        }
    }
    return -1;
}

void readEnvelope(const XmlDocument& xml, const Document& doc, const OwnerIndex& index, const std::unordered_map<int, int>& chainOfNode, std::unordered_map<int, size_t>& generatorOfNode, int node, AutomationInventory& out) {
    ++out.envelopesTotal;
    const int pointsNode = childOf(xml, node, "points");
    size_t pointCount = 0;
    if (pointsNode >= 0) {
        for (int item : xml.nodes[static_cast<size_t>(pointsNode)].children) {
            pointCount += xml.nodes[static_cast<size_t>(item)].tag == "point" ? 1 : 0;
        }
    }
    out.pointsTotal += pointCount;
    int paramNode = -1;
    {
        int current = xml.nodes[static_cast<size_t>(node)].parent;
        for (int depth = 0; current >= 0 && depth < 8; ++depth) {
            if (paramTag(xml.nodes[static_cast<size_t>(current)].tag)) {
                paramNode = current;
                break;
            }
            current = xml.nodes[static_cast<size_t>(current)].parent;
        }
    }
    int passNode = -1;
    {
        int current = paramNode >= 0 ? xml.nodes[static_cast<size_t>(paramNode)].parent : xml.nodes[static_cast<size_t>(node)].parent;
        while (current > 0) {
            const XmlNode& item = xml.nodes[static_cast<size_t>(current)];
            if (item.tag == "RenderPass" && item.attribute("baseType") != nullptr) {
                passNode = current;
                break;
            }
            if (item.tag == "Clip" || item.tag == "Layer" || item.tag == "Group") {
                break;
            }
            current = item.parent;
        }
    }
    const auto generator = passNode >= 0 ? generatorOfNode.find(passNode) : generatorOfNode.end();
    if (generator != generatorOfNode.end()) {
        ++out.generators[generator->second].envelopes;
    }
    if (out.envelopes.size() >= kMaxEnvelopes) {
        ++out.envelopesDropped;
        return;
    }
    EnvelopeEntry entry;
    const OwnerSpot spot = ownerSpotOf(xml, doc, index, xml.nodes[static_cast<size_t>(node)].parent);
    entry.scope = spot.scope;
    entry.deck = spot.deck;
    entry.layer = spot.layer;
    entry.column = spot.column;
    entry.group = spot.group;
    entry.clipOrdinal = spot.clipOrdinal;
    if (passNode >= 0) {
        entry.ownerTag = "RenderPass";
        entry.ownerBase = shortText(attrOf(xml, passNode, "baseType"), 32);
        entry.ownerType = shortText(attrOf(xml, passNode, "type"), 48);
        entry.ownerName = shortText(attrOf(xml, passNode, "name"), 48);
        entry.ownerTypeId = shortText(attrOf(xml, passNode, "uniqueTypeId"), 48);
        const auto chain = chainOfNode.find(passNode);
        entry.chainIndex = chain == chainOfNode.end() ? -1 : chain->second;
    } else if (paramNode >= 0 && xml.nodes[static_cast<size_t>(paramNode)].parent >= 0) {
        int holder = xml.nodes[static_cast<size_t>(paramNode)].parent;
        if (xml.nodes[static_cast<size_t>(holder)].tag == "Params" && xml.nodes[static_cast<size_t>(holder)].parent >= 0) {
            holder = xml.nodes[static_cast<size_t>(holder)].parent;
        }
        entry.ownerTag = shortText(xml.nodes[static_cast<size_t>(holder)].tag, 40);
    }
    if (paramNode >= 0) {
        entry.paramKind = xml.nodes[static_cast<size_t>(paramNode)].tag;
        entry.param = shortText(attrOf(xml, paramNode, "name"), 48);
        entry.paramKey = shortText(attrOf(xml, paramNode, "key"), 16);
        entry.paramValue = shortText(attrOf(xml, paramNode, "value"), 40);
        entry.paramDefault = shortText(attrOf(xml, paramNode, "default"), 40);
        const int duration = childOf(xml, paramNode, "DurationSource");
        entry.durationDefault = shortText(attrOf(xml, duration, "defaultDuration"), 24);
        entry.durationUser = shortText(attrOf(xml, duration, "userDuration"), 24);
        const int phase = childOf(xml, paramNode, "PhaseSourceTimeline");
        entry.phase = shortText(attrOf(xml, phase, "phase"), 24);
        entry.beatsDuration = shortText(attrOf(xml, phase, "defaultBeatsDuration"), 24);
        const int beats = childOf(xml, phase, "Beats_d");
        entry.manualBeats = shortText(attrOf(xml, beats, "numManualBeats"), 24);
        entry.detectedBeats = shortText(attrOf(xml, beats, "numDetectedBeats"), 24);
        const int mode = namedParamBelow(xml, phase, "PlayMode", 3);
        entry.playMode = shortText(attrOf(xml, mode, "value"), 24);
    }
    entry.altName = shortText(attrOf(xml, node, "altName"), 48);
    entry.uniqueId = shortText(attrOf(xml, node, "uniqueId"), 32);
    entry.pointsTotal = pointCount;
    if (pointsNode >= 0) {
        for (int item : xml.nodes[static_cast<size_t>(pointsNode)].children) {
            if (xml.nodes[static_cast<size_t>(item)].tag != "point") {
                continue;
            }
            EnvelopePoint point;
            point.x = shortText(attrOf(xml, item, "x"), 40);
            point.y = shortText(attrOf(xml, item, "y"), 40);
            point.curve = shortText(attrOf(xml, item, "curve"), 16);
            double number = 0.0;
            long long code = 0;
            point.valid = parseNumber(attrOf(xml, item, "x"), number) && parseNumber(attrOf(xml, item, "y"), number) && parseWhole(attrOf(xml, item, "curve"), code);
            if (!point.valid) {
                ++entry.pointsInvalid;
            } else if (entry.curves.size() < 32 && std::find(entry.curves.begin(), entry.curves.end(), point.curve) == entry.curves.end()) {
                entry.curves.push_back(point.curve);
            }
            if (entry.points.size() < kMaxEnvelopePoints) {
                entry.points.push_back(std::move(point));
            }
        }
    }
    out.envelopes.push_back(std::move(entry));
}

void readGenerator(const XmlDocument& xml, const Document& doc, const OwnerIndex& index, std::unordered_map<int, size_t>& generatorOfNode, int node, AutomationInventory& out) {
    ++out.generatorsTotal;
    const std::string& type = attrOf(xml, node, "type");
    GeneratorKind kind = GeneratorKind::Other;
    if (type == "WireGenerator") {
        kind = GeneratorKind::Wire;
        ++out.wireGenerators;
    } else if (type == "FFGLGenerator") {
        kind = GeneratorKind::Ffgl;
        ++out.ffglGenerators;
    } else {
        ++out.otherGenerators;
    }
    if (out.generators.size() >= kMaxGeneratorEntries) {
        ++out.generatorsDropped;
        return;
    }
    GeneratorEntry entry;
    entry.kind = kind;
    const OwnerSpot spot = ownerSpotOf(xml, doc, index, xml.nodes[static_cast<size_t>(node)].parent);
    entry.scope = spot.scope;
    entry.deck = spot.deck;
    entry.layer = spot.layer;
    entry.column = spot.column;
    entry.group = spot.group;
    entry.clipOrdinal = spot.clipOrdinal;
    entry.type = shortText(type, 48);
    entry.name = shortText(attrOf(xml, node, "name"), 48);
    entry.uniqueTypeId = shortText(attrOf(xml, node, "uniqueTypeId"), 48);
    entry.plugin = shortText(attrOf(xml, childOf(xml, node, "FFGLPlugin"), "uniqueId"), 48);
    entry.paramsTotal = static_cast<size_t>(paramsBelow(xml, node));
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        const std::string& tag = xml.nodes[static_cast<size_t>(child)].tag;
        if (tag != "Params" && tag != "AnimationSettings" && tag != "FFGLPlugin" && entry.otherChildren.size() < 8 && std::find(entry.otherChildren.begin(), entry.otherChildren.end(), tag) == entry.otherChildren.end()) {
            entry.otherChildren.push_back(shortText(tag, 40));
        }
    }
    generatorOfNode[node] = out.generators.size();
    out.generators.push_back(std::move(entry));
}

void readCompositionSettings(const XmlDocument& xml, CompositionSettings& out) {
    out.hasRelative = hasAttr(xml, 0, "compositionIsRelative");
    out.relative = shortText(attrOf(xml, 0, "compositionIsRelative"), 16);
    for (int child : xml.nodes[0].children) {
        const XmlNode& item = xml.nodes[static_cast<size_t>(child)];
        if (item.tag == "Params") {
            for (int param : item.children) {
                if (!paramTag(xml.nodes[static_cast<size_t>(param)].tag)) {
                    continue;
                }
                const std::string& name = attrOf(xml, param, "name");
                if (name == "Speed") {
                    out.hasSpeed = true;
                    out.speed = shortText(attrOf(xml, param, "value"), 40);
                    out.speedDefault = shortText(attrOf(xml, param, "default"), 40);
                    continue;
                }
                const std::vector<std::string> tokens = nameTokens(name);
                if (hasToken(tokens, "shortcut") && hasToken(tokens, "preset") && out.presets.size() < kMaxSettingEntries) {
                    out.presets.push_back({shortText(name, 48), shortText(attrOf(xml, param, "value"), 80), shortText(attrOf(xml, param, "default"), 80)});
                }
            }
        } else if (item.tag == "Notes") {
            for (int note : item.children) {
                if (xml.nodes[static_cast<size_t>(note)].tag != "Note") {
                    continue;
                }
                ++out.notesTotal;
                out.notesWithText += attrOf(xml, note, "text").empty() ? 0 : 1;
                if (out.notes.size() < kMaxSettingEntries) {
                    out.notes.push_back(shortText(attrOf(xml, note, "text"), 160));
                }
            }
        } else if (item.tag == "TempoController") {
            out.tempoPresent = true;
            out.tempoChildren = static_cast<int>(item.children.size());
        } else if (item.tag == "CrossFader") {
            const int track = childOf(xml, child, "VideoTrack");
            const int mixer = childOf(xml, track, "ChoosableMixer");
            const int pass = childOf(xml, mixer, "RenderPass");
            if (mixer >= 0) {
                out.crossfaderPresent = true;
                out.crossfaderMixer = shortText(attrOf(xml, pass, "type"), 48);
            }
        }
    }
}

}

std::vector<std::string> nameTokens(const std::string& name) {
    std::vector<std::string> out;
    std::string current;
    const auto flush = [&]() {
        if (!current.empty()) {
            out.push_back(current);
            current.clear();
        }
    };
    for (size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (!isAlnum(c)) {
            flush();
            continue;
        }
        if (!current.empty()) {
            const unsigned char previous = static_cast<unsigned char>(name[i - 1]);
            const unsigned char following = i + 1 < name.size() ? static_cast<unsigned char>(name[i + 1]) : 0;
            const bool lowerToUpper = isLower(previous) && isUpper(c);
            const bool upperRun = isUpper(previous) && isUpper(c) && isLower(following);
            const bool digitEdge = (isDigit(previous) != isDigit(c));
            if (lowerToUpper || upperRun || digitEdge) {
                flush();
            }
        }
        current.push_back(static_cast<char>(std::tolower(c)));
    }
    flush();
    return out;
}

bool probeMatches(const std::string& probes, const std::vector<std::string>& tokens) {
    for (const std::string& group : splitGroups(probes)) {
        const std::vector<std::string> need = splitTokens(group);
        bool all = !need.empty();
        for (const std::string& word : need) {
            all = all && hasToken(tokens, word);
        }
        if (all) {
            return true;
        }
    }
    return false;
}

const std::vector<AutomationRow>& automationRows() {
    return table();
}

const AutomationRow& automationRow(const char* id) {
    for (const AutomationRow& row : table()) {
        if (std::string(row.id) == id) {
            return row;
        }
    }
    return table().front();
}

namespace {

std::string probeCell(const std::string& probes) {
    if (probes.empty()) {
        return "-";
    }
    std::string out;
    for (const std::string& group : splitGroups(probes)) {
        std::string shown;
        for (char c : group) {
            shown += c == '+' ? std::string(" + ") : std::string(1, c);
        }
        out += (out.empty() ? "`" : " `") + shown + "`";
    }
    return out;
}

}

std::vector<std::string> automationTableLines() {
    std::vector<std::string> lines;
    for (const AutomationRow& row : table()) {
        const std::string name = row.xmlName[0] == '\0' ? std::string("(none in the files)") : "`" + std::string(row.xmlName) + "`";
        lines.push_back("| `" + std::string(row.id) + "` | " + name + " | " + pipeSafe(row.xmlPath) + " | " + pipeSafe(row.target) + " | " + accuracyName(row.accuracy) + " | " + row.state + " | " + row.evidence + " | " + probeCell(row.probes) + " | " + pipeSafe(row.reason) + " |");
    }
    return lines;
}

std::vector<std::string> automationTableProblems(const std::vector<AutomationRow>& rows) {
    std::vector<std::string> problems;
    std::set<std::string> ids;
    const std::set<std::string> states = {kStateImported, kStateRead, kStateConverted, kStateAbsent, kStateText};
    for (const AutomationRow& row : rows) {
        const std::string id = row.id;
        const std::string evidence = row.evidence;
        const std::string state = row.state;
        if (!ids.insert(id).second) {
            problems.push_back(id + ": the id is used twice");
        }
        if (std::string(row.reason).empty()) {
            problems.push_back(id + ": no reason");
        }
        if (states.count(state) == 0) {
            problems.push_back(id + ": the state is not one of the five");
        }
        const bool none = evidence == "none";
        if (!none && !parseEvidence(evidence).valid) {
            problems.push_back(id + ": the evidence is not file:line");
        }
        if (none != (state == kStateAbsent)) {
            problems.push_back(id + ": evidence none and the state not in either file belong together");
        }
        if (none && row.accuracy != MapAccuracy::NotSupported) {
            problems.push_back(id + ": no evidence but not marked as not supported");
        }
        if (none && std::string(row.probes).empty()) {
            problems.push_back(id + ": a row without evidence needs probes that look for it in the file");
        }
        if (!none && !std::string(row.probes).empty()) {
            problems.push_back(id + ": probes belong to rows without evidence");
        }
        if (!none && std::string(row.xmlName).empty()) {
            problems.push_back(id + ": evidence without an XML name");
        }
        if (row.accuracy == MapAccuracy::Exact && state != kStateImported) {
            problems.push_back(id + ": exact is only for what is imported");
        }
        if (state == kStateImported && row.accuracy == MapAccuracy::NotSupported) {
            problems.push_back(id + ": imported and not supported contradict each other");
        }
        if ((state == kStateText) != (row.accuracy == MapAccuracy::Approximate)) {
            problems.push_back(id + ": approximate belongs to the text that is taken over with approximate values only");
        }
    }
    return problems;
}

void readAutomation(const XmlDocument& xml, Document& doc) {
    AutomationInventory out;
    const OwnerIndex index = buildOwnerIndex(doc);
    std::unordered_map<int, int> chainOfNode;
    for (size_t i = 0; i < doc.chain.size(); ++i) {
        if (doc.chain[i].xmlNode >= 0) {
            chainOfNode[doc.chain[i].xmlNode] = static_cast<int>(i);
        }
    }
    std::unordered_map<int, size_t> generatorOfNode;
    std::unordered_map<std::string, uint32_t> maskCache;
    const std::vector<AreaProbe> probes = probeList();
    std::vector<AreaFinding> findings(probes.size());
    for (size_t k = 0; k < probes.size(); ++k) {
        findings[k].id = table()[probes[k].row].id;
    }
    const auto maskOf = [&](const std::string& identifier) {
        const auto cached = maskCache.find(identifier);
        if (cached != maskCache.end()) {
            return cached->second;
        }
        uint32_t mask = 0;
        const std::vector<std::string> tokens = nameTokens(identifier);
        if (!(hasToken(tokens, "shortcut") && hasToken(tokens, "preset"))) {
            for (size_t k = 0; k < probes.size() && k < 32; ++k) {
                for (const std::vector<std::string>& group : probes[k].groups) {
                    bool all = !group.empty();
                    for (const std::string& word : group) {
                        all = all && hasToken(tokens, word);
                    }
                    if (all) {
                        mask |= 1u << k;
                        break;
                    }
                }
            }
        }
        maskCache.emplace(identifier, mask);
        return mask;
    };

    for (size_t i = 0; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        const int self = static_cast<int>(i);
        if (node.tag == "AudioTrack") {
            ++out.composition.audioTracks;
            const int chain = childOf(xml, self, "AudioEffectChain");
            if (chain >= 0 && !xml.nodes[static_cast<size_t>(chain)].children.empty()) {
                ++out.composition.audioTracksWithEffects;
            }
        } else if (node.tag == "FoldState") {
            ++out.composition.foldStates;
            const std::string& component = attrOf(xml, self, "component");
            std::string lower;
            for (unsigned char c : component) {
                lower.push_back(static_cast<char>(std::tolower(c)));
            }
            out.composition.foldDashboard += lower.find("dashboard") != std::string::npos ? 1 : 0;
        } else if (node.tag == "Column" && hasAttr(xml, self, "groupIndex")) {
            ++out.composition.columnsWithGroup;
        } else if (node.tag == "RenderPass" && attrOf(xml, self, "baseType") == "Generator") {
            readGenerator(xml, doc, index, generatorOfNode, self, out);
        } else if (node.tag == "ModifierEnvelope") {
            readEnvelope(xml, doc, index, chainOfNode, generatorOfNode, self, out);
        }
        if (probes.empty() || uiStateTag(node.tag)) {
            continue;
        }
        uint32_t found = 0;
        if (node.tag.rfind("PhaseSource", 0) != 0) {
            found |= maskOf(node.tag);
        }
        for (const auto& attribute : node.attributes) {
            found |= maskOf(attribute.first);
        }
        if (paramLike(node.tag)) {
            found |= maskOf(attrOf(xml, self, "name"));
        }
        if (found == 0) {
            continue;
        }
        for (size_t k = 0; k < probes.size() && k < 32; ++k) {
            if ((found & (1u << k)) == 0) {
                continue;
            }
            ++findings[k].count;
            if (findings[k].examples.size() < kMaxAreaExamples) {
                findings[k].examples.push_back(pathOf(xml, self));
            }
        }
    }
    readCompositionSettings(xml, out.composition);
    out.areas = std::move(findings);
    doc.automation = std::move(out);
}

int settingsFound(const Document& doc) {
    const CompositionSettings& c = doc.automation.composition;
    return (c.hasSpeed ? 1 : 0) + static_cast<int>(c.presets.size()) + c.notesWithText + (c.hasRelative ? 1 : 0) + (c.crossfaderPresent ? 1 : 0) + (c.columnsWithGroup > 0 ? 1 : 0);
}

int areasNotFound(const Document& doc) {
    int count = 0;
    for (const AreaFinding& area : doc.automation.areas) {
        count += area.count == 0 ? 1 : 0;
    }
    return count;
}

int areasFound(const Document& doc) {
    int count = 0;
    for (const AreaFinding& area : doc.automation.areas) {
        count += area.count > 0 ? 1 : 0;
    }
    return count;
}

std::string envelopeReason(const Document& doc, const Report& report, const EnvelopeEntry& entry) {
    std::string out;
    if (entry.ownerBase == "Generator") {
        out = "the parameter belongs to the generator " + entry.ownerType + " (" + entry.ownerName + "), which has no control id, and the lanes of the show timeline address control ids only";
    } else if (entry.ownerBase == "Effect" && entry.chainIndex >= 0) {
        const bool known = static_cast<size_t>(entry.chainIndex) < report.chainResults.size();
        out = "the parameter belongs to the effect " + entry.ownerType + " of the effect list (" + (known ? std::string(effectOutcomeName(report.chainResults[static_cast<size_t>(entry.chainIndex)].outcome)) : std::string("not evaluated")) + "), and no control id of an effect parameter is verified";
    } else if (entry.ownerBase == "Effect") {
        out = "the parameter belongs to the built-in " + entry.ownerType + " of its owner, and an envelope on it is not taken over";
    } else if (!entry.ownerType.empty()) {
        out = "the parameter belongs to the render pass " + entry.ownerType + (entry.ownerBase.empty() ? std::string() : " (" + entry.ownerBase + ")") + ", which has no control id that is verified";
    } else {
        out = "the parameter belongs to " + (entry.ownerTag.empty() ? std::string("an element of the file") : "the element " + entry.ownerTag);
    }
    std::vector<std::string> lengths;
    if (!entry.durationDefault.empty()) {
        lengths.push_back("defaultDuration \"" + entry.durationDefault + "\"");
    }
    if (!entry.durationUser.empty()) {
        lengths.push_back("userDuration \"" + entry.durationUser + "\"");
    }
    if (!entry.beatsDuration.empty()) {
        lengths.push_back("defaultBeatsDuration \"" + entry.beatsDuration + "\"");
    }
    if (!entry.manualBeats.empty()) {
        lengths.push_back("numManualBeats \"" + entry.manualBeats + "\"");
    }
    out += "; the length is written as ";
    if (lengths.empty()) {
        out += "nothing in the file";
    }
    for (size_t i = 0; i < lengths.size(); ++i) {
        out += (i == 0 ? "" : ", ") + lengths[i];
    }
    out += ", and the unit of defaultDuration and userDuration is not documented";
    if (doc.tempoControllerEmpty) {
        out += "; the tempo controller of the file is empty, so no length in seconds can be made";
    }
    if (!entry.curves.empty()) {
        out += "; the curve codes ";
        for (size_t i = 0; i < entry.curves.size(); ++i) {
            out += (i == 0 ? "" : ", ") + entry.curves[i];
        }
        out += " are not documented";
    }
    return out;
}

std::string envelopeLine(const Document& doc, const Report& report, const EnvelopeEntry& entry) {
    std::string out = whereText(entry.scope, entry.deck, entry.layer, entry.column, entry.group, entry.clipOrdinal) + ": ";
    out += entry.param.empty() ? std::string("a parameter that was not found") : "parameter " + entry.param;
    if (!entry.ownerType.empty()) {
        out += " of " + entry.ownerType;
    } else if (!entry.ownerTag.empty()) {
        out += " of " + entry.ownerTag;
    }
    out += ", " + numberText(entry.pointsTotal) + (entry.pointsTotal == 1 ? " point" : " points");
    if (entry.pointsInvalid > 0) {
        out += " (" + std::to_string(entry.pointsInvalid) + " not numbers)";
    }
    out += ": not supported (" + envelopeReason(doc, report, entry) + ")";
    return out;
}

std::string generatorLine(const GeneratorEntry& entry) {
    std::string out = whereText(entry.scope, entry.deck, entry.layer, entry.column, entry.group, entry.clipOrdinal) + ": " + entry.type + " \"" + entry.name + "\"";
    if (!entry.uniqueTypeId.empty()) {
        out += ", id " + entry.uniqueTypeId;
    }
    if (!entry.plugin.empty()) {
        out += ", plugin " + entry.plugin;
    }
    out += ", " + numberText(entry.paramsTotal) + (entry.paramsTotal == 1 ? " parameter" : " parameters");
    if (entry.envelopes > 0) {
        out += ", " + std::to_string(entry.envelopes) + (entry.envelopes == 1 ? " envelope" : " envelopes");
    }
    out += std::string(": ") + kindName(entry.kind) + ", not converted";
    if (entry.kind == GeneratorKind::Wire) {
        out += entry.otherChildren.empty() ? " (the file holds the parameters and no patch, and the format of a patch is not documented)" : " (the format of a patch is not documented)";
    } else if (entry.kind == GeneratorKind::Ffgl) {
        out += " (NyrexVJ loads only FFGL effects)";
    } else {
        out += " (no verified counterpart)";
    }
    return out;
}

void appendAutomationClasses(const Document& doc, const Report&, std::vector<Classification>& out) {
    const AutomationInventory& a = doc.automation;
    const auto add = [&out](const char* object, int count, const char* reason) {
        if (count > 0) {
            out.push_back(Classification{object, Fidelity::NotSupported, count, reason});
        }
    };
    add("parameter envelopes", static_cast<int>(std::min<size_t>(a.envelopesTotal, 2000000000u)), "an envelope lies on a parameter that has no control id in NyrexVJ (a generator or an effect parameter), its time is in beats and its curve codes are not documented; every point is in the report");
    add("Wire generators (patches)", a.wireGenerators, "Wire has no documented format and the file holds the parameters of the patch and no patch, so nothing is converted; the clip is a generator clip and is not imported");
    add("FFGL generators", a.ffglGenerators, "the plugin comes from another program and NyrexVJ loads only FFGL effects, not generators; it is named in the report and the clip is not imported");
    add("settings of the composition that are read and not taken over", settingsFound(doc), "speed, the names of the shortcut presets, notes, the relative flag, the crossfader mixer and the columns of layer groups have no counterpart or no verified one; they are listed in the report");
}

std::vector<std::string> automationLines(const Document& doc, const Report& report) {
    std::vector<std::string> lines;
    const AutomationInventory& a = doc.automation;
    for (const EnvelopeEntry& entry : a.envelopes) {
        lines.push_back("Envelope, " + envelopeLine(doc, report, entry));
    }
    if (a.envelopesDropped > 0) {
        lines.push_back(std::to_string(a.envelopesDropped) + " more envelopes beyond the limit of " + std::to_string(kMaxEnvelopes) + " are counted and not listed");
    }
    for (const GeneratorEntry& entry : a.generators) {
        lines.push_back("Generator, " + generatorLine(entry));
    }
    if (a.generatorsDropped > 0) {
        lines.push_back(std::to_string(a.generatorsDropped) + " more generators beyond the limit of " + std::to_string(kMaxGeneratorEntries) + " are counted and not listed");
    }
    const CompositionSettings& c = a.composition;
    if (c.hasSpeed) {
        lines.push_back("Composition speed " + c.speed + " (default " + c.speedDefault + "): not taken over");
    }
    for (const SettingEntry& preset : c.presets) {
        lines.push_back(preset.name + " \"" + preset.value + "\" (default \"" + preset.defaultValue + "\"): only the name is in the file, not taken over");
    }
    for (const std::string& note : c.notes) {
        lines.push_back(note.empty() ? std::string("Note without text: nothing to take") : "Note \"" + note + "\": not taken over");
    }
    if (c.notesTotal > static_cast<int>(c.notes.size())) {
        lines.push_back(std::to_string(c.notesTotal - static_cast<int>(c.notes.size())) + " more notes are counted and not listed");
    }
    if (c.hasRelative) {
        lines.push_back("compositionIsRelative " + c.relative + ": not taken over");
    }
    lines.push_back(std::string("Tempo controller: ") + (!c.tempoPresent ? "not in the file" : (c.tempoChildren == 0 ? "empty, the file holds no tempo" : std::to_string(c.tempoChildren) + " elements inside, read for a tempo")));
    if (c.crossfaderPresent) {
        lines.push_back("Crossfader mixer " + (c.crossfaderMixer.empty() ? std::string("(no type)") : c.crossfaderMixer) + ": only the mixer is in the file, not taken over");
    }
    if (c.columnsWithGroup > 0) {
        lines.push_back(std::to_string(c.columnsWithGroup) + " columns of layer groups: not taken over");
    }
    if (c.audioTracks > 0) {
        lines.push_back(std::to_string(c.audioTracks) + " audio tracks, " + std::to_string(c.audioTracksWithEffects) + " with an effect chain that is not empty: nothing to take");
    }
    if (c.foldStates > 0) {
        lines.push_back(std::to_string(c.foldStates) + " fold states of the Resolume window (" + std::to_string(c.foldDashboard) + " of the dashboard): no control in them");
    }
    const std::vector<AutomationRow>& rows = table();
    size_t probe = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (std::string(rows[i].probes).empty()) {
            continue;
        }
        if (probe >= a.areas.size()) {
            break;
        }
        const AreaFinding& area = a.areas[probe++];
        std::string line = std::string(rows[i].id) + ": ";
        if (area.count == 0) {
            line += "looked for and not found in the file";
        } else {
            line += std::to_string(area.count) + " elements found, not converted (no format is known)";
            for (const std::string& example : area.examples) {
                line += "; " + example;
            }
        }
        lines.push_back(line);
    }
    return lines;
}

nlohmann::json automationJson(const Document& doc, const Report& report) {
    const AutomationInventory& a = doc.automation;
    nlohmann::json root;
    root["mappingVersion"] = 1;
    const auto one = [](int value) { return value < 0 ? -1 : value + 1; };

    nlohmann::json envelopes;
    envelopes["total"] = a.envelopesTotal;
    envelopes["listed"] = a.envelopes.size();
    envelopes["beyondLimit"] = a.envelopesDropped;
    envelopes["points"] = a.pointsTotal;
    nlohmann::json entries = nlohmann::json::array();
    for (const EnvelopeEntry& entry : a.envelopes) {
        nlohmann::json item;
        item["scope"] = scopeNames(entry.scope);
        item["deck"] = one(entry.deck);
        item["layer"] = one(entry.layer);
        item["column"] = one(entry.column);
        item["group"] = one(entry.group);
        item["ownerTag"] = entry.ownerTag;
        item["ownerBase"] = entry.ownerBase;
        item["ownerType"] = entry.ownerType;
        item["ownerName"] = entry.ownerName;
        item["ownerTypeId"] = entry.ownerTypeId;
        item["effect"] = one(entry.chainIndex);
        item["parameter"] = entry.param;
        item["parameterKind"] = entry.paramKind;
        item["key"] = entry.paramKey;
        item["value"] = entry.paramValue;
        item["default"] = entry.paramDefault;
        item["altName"] = entry.altName;
        item["uniqueId"] = entry.uniqueId;
        item["duration"] = {{"default", entry.durationDefault}, {"user", entry.durationUser}};
        item["phase"] = entry.phase;
        item["beatsDuration"] = entry.beatsDuration;
        item["manualBeats"] = entry.manualBeats;
        item["detectedBeats"] = entry.detectedBeats;
        item["playMode"] = entry.playMode;
        item["pointsTotal"] = entry.pointsTotal;
        item["pointsListed"] = entry.points.size();
        item["pointsInvalid"] = entry.pointsInvalid;
        item["curves"] = entry.curves;
        nlohmann::json points = nlohmann::json::array();
        for (const EnvelopePoint& point : entry.points) {
            points.push_back({{"x", point.x}, {"y", point.y}, {"curve", point.curve}, {"valid", point.valid}});
        }
        item["pointList"] = std::move(points);
        item["outcome"] = "not supported";
        item["reason"] = envelopeReason(doc, report, entry);
        entries.push_back(std::move(item));
    }
    envelopes["entries"] = std::move(entries);
    root["envelopes"] = std::move(envelopes);

    nlohmann::json generators;
    generators["total"] = a.generatorsTotal;
    generators["listed"] = a.generators.size();
    generators["beyondLimit"] = a.generatorsDropped;
    generators["wire"] = a.wireGenerators;
    generators["ffgl"] = a.ffglGenerators;
    generators["other"] = a.otherGenerators;
    nlohmann::json genEntries = nlohmann::json::array();
    for (const GeneratorEntry& entry : a.generators) {
        nlohmann::json item;
        item["scope"] = scopeNames(entry.scope);
        item["deck"] = one(entry.deck);
        item["layer"] = one(entry.layer);
        item["column"] = one(entry.column);
        item["group"] = one(entry.group);
        item["kind"] = kindName(entry.kind);
        item["type"] = entry.type;
        item["name"] = entry.name;
        item["uniqueTypeId"] = entry.uniqueTypeId;
        item["plugin"] = entry.plugin;
        item["parametersTotal"] = entry.paramsTotal;
        item["envelopes"] = entry.envelopes;
        item["otherChildren"] = entry.otherChildren;
        item["outcome"] = "not converted";
        item["line"] = generatorLine(entry);
        genEntries.push_back(std::move(item));
    }
    generators["entries"] = std::move(genEntries);
    root["generators"] = std::move(generators);

    const CompositionSettings& c = a.composition;
    nlohmann::json composition;
    composition["speed"] = c.hasSpeed ? nlohmann::json({{"value", c.speed}, {"default", c.speedDefault}}) : nlohmann::json(nullptr);
    nlohmann::json presets = nlohmann::json::array();
    for (const SettingEntry& preset : c.presets) {
        presets.push_back({{"name", preset.name}, {"value", preset.value}, {"default", preset.defaultValue}});
    }
    composition["shortcutPresets"] = std::move(presets);
    composition["notes"] = {{"total", c.notesTotal}, {"withText", c.notesWithText}, {"texts", c.notes}};
    composition["relative"] = c.hasRelative ? nlohmann::json(c.relative) : nlohmann::json(nullptr);
    composition["tempoController"] = {{"present", c.tempoPresent}, {"children", c.tempoChildren}, {"empty", doc.tempoControllerEmpty}};
    composition["crossfaderMixer"] = c.crossfaderPresent ? nlohmann::json(c.crossfaderMixer) : nlohmann::json(nullptr);
    composition["columnsWithGroup"] = c.columnsWithGroup;
    composition["audioTracks"] = {{"total", c.audioTracks}, {"withEffects", c.audioTracksWithEffects}};
    composition["foldStates"] = {{"total", c.foldStates}, {"dashboard", c.foldDashboard}};
    composition["settingsFound"] = settingsFound(doc);
    root["composition"] = std::move(composition);

    nlohmann::json areas = nlohmann::json::array();
    nlohmann::json absent = nlohmann::json::array();
    const std::vector<AutomationRow>& rows = table();
    size_t probe = 0;
    for (const AutomationRow& row : rows) {
        if (std::string(row.probes).empty() || probe >= a.areas.size()) {
            continue;
        }
        const AreaFinding& area = a.areas[probe++];
        areas.push_back({{"id", row.id}, {"target", row.target}, {"found", area.count > 0}, {"count", area.count}, {"examples", area.examples}, {"state", area.count > 0 ? "found, not converted" : "not found in the file"}, {"reason", row.reason}});
        if (area.count == 0) {
            absent.push_back(row.id);
        }
    }
    root["areas"] = std::move(areas);
    root["notInFile"] = std::move(absent);
    return root;
}

std::string automationText(const Document& doc, const Report& report) {
    const AutomationInventory& a = doc.automation;
    std::string out;
    out += "\nAutomation, generators and settings (" + std::to_string(a.envelopesTotal) + " envelopes with " + std::to_string(a.pointsTotal) + " points, " + std::to_string(a.generatorsTotal) + " generators)\n";
    for (const std::string& line : automationLines(doc, report)) {
        out += "- " + line + "\n";
    }
    for (const EnvelopeEntry& entry : a.envelopes) {
        out += "  points of " + (entry.param.empty() ? std::string("an envelope") : entry.param) + " (x, y, curve):";
        size_t shown = 0;
        for (const EnvelopePoint& point : entry.points) {
            if (shown++ >= 16) {
                break;
            }
            out += " (" + point.x + ", " + point.y + ", " + point.curve + ")";
        }
        if (entry.pointsTotal > 16) {
            out += " and " + std::to_string(entry.pointsTotal - 16) + " more, the report file lists up to " + std::to_string(kMaxEnvelopePoints) + " points";
        }
        out += "\n";
    }
    return out;
}

}
