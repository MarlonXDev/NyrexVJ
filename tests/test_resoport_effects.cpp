#include "check.hpp"

#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "core/resoport_effect_map.hpp"
#include "core/resoport_effects.hpp"
#include "core/resoport_mapping.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace nvj::resoport;
using json = nlohmann::json;

const char* kOld = "arena-7.22.4-groups-transform-text.avc";
const char* kMade = "arena-7.29.0-four-groups-ffgl.avc";

fs::path realFilesDir() {
    return fs::path(NYREXVJ_TEST_DATA) / "resoport";
}

fs::path goldenFile(const char* name) {
    return realFilesDir() / "golden" / name;
}

std::string readFile(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)) {
        while (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

std::vector<std::string> tableRows(const std::string& text, const std::string& begin, const std::string& end) {
    std::vector<std::string> rows;
    const size_t from = text.find(begin);
    const size_t to = text.find(end);
    if (from == std::string::npos || to == std::string::npos || to < from) {
        return rows;
    }
    std::istringstream stream(text.substr(from + begin.size(), to - from - begin.size()));
    std::string line;
    int skipped = 0;
    while (std::getline(stream, line)) {
        while (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] != '|') {
            continue;
        }
        if (skipped < 2) {
            ++skipped;
            continue;
        }
        rows.push_back(line);
    }
    return rows;
}

std::string pathText(const fs::path& path) {
    return path.generic_string();
}

bool nearF(float a, float b) {
    return std::fabs(a - b) < 1e-5f;
}

struct Built {
    Document doc;
    Report report;
    std::unique_ptr<nvj::Composition> comp;
};

Built buildFrom(Document doc, bool approximate, const std::vector<EffectRow>* rows = nullptr) {
    Built out;
    out.doc = std::move(doc);
    BuildOptions options;
    options.applyApproximate = approximate;
    options.effectRows = rows;
    options.placeholderFor = [](const std::string&) { return 9; };
    const std::vector<ResolvedClip> resolved(out.doc.clips.size());
    out.comp = std::make_unique<nvj::Composition>(buildComposition(out.doc, resolved, [](const std::string&) { return 2; }, out.report, options));
    return out;
}

Built buildXml(const std::string& xml, bool approximate, const std::vector<EffectRow>* rows = nullptr) {
    Document doc;
    std::string error;
    CHECK(parseDocument(xml, doc, error));
    return buildFrom(std::move(doc), approximate, rows);
}

Built buildFile(const char* name, bool approximate) {
    Document doc;
    std::string error;
    CHECK(loadDocument(pathText(realFilesDir() / name), doc, error));
    return buildFrom(std::move(doc), approximate);
}

struct P {
    std::string kind;
    std::string name;
    std::string value;
    std::string def;
    bool animated = false;
    bool noValue = false;
};

std::string paramsXml(const std::vector<P>& list) {
    std::string out = "<Params name=\"Params\">";
    for (const P& item : list) {
        out += "<" + item.kind + " name=\"" + item.name + "\" T=\"DOUBLE\" default=\"" + item.def + "\"" + (item.noValue ? std::string() : " value=\"" + item.value + "\"") + ">";
        out += item.animated ? "<PhaseSourceTimeline name=\"PhaseSourceTimeline\" />" : "<PhaseSourceStatic name=\"PhaseSourceStatic\" />";
        out += "</" + item.kind + ">";
    }
    return out + "</Params>";
}

std::string builtinTransform() {
    return "<RenderPass storage=\"0\" name=\"Transform\" type=\"TransformEffect\" uniqueTypeId=\"17122039101699797593\" baseType=\"Effect\"><Params name=\"Params\" /></RenderPass>";
}

std::string mixerXml(const std::string& type, const std::string& inner = std::string()) {
    return "<ChoosableMixer name=\"Mixer\"><VideoMixerStateID uniqueId=\"1\" /><RenderPass name=\"" + type + "\" type=\"" + type + "\" uniqueTypeId=\"A006\" baseType=\"Mixer\">" + inner + "</RenderPass></ChoosableMixer>";
}

std::string wrapped(const std::string& type, const std::string& uid, const std::vector<P>& list, const std::string& mixer = mixerXml("Alpha"), const std::string& extra = std::string()) {
    return "<RenderPass storage=\"0\" name=\"" + type + "\" type=\"DryWetEffect\" uniqueTypeId=\"" + uid + "\" baseType=\"DryWetEffect\">"
           "<RenderPass name=\"" + type + "\" type=\"" + type + "\" uniqueTypeId=\"" + uid + "\" baseType=\"Effect\" dwType=\"Effect\">" + paramsXml(list) + extra + "</RenderPass>" + mixer + "</RenderPass>";
}

std::string chain(const std::string& passes) {
    return "<RenderPass name=\"RenderPassChain\">" + passes + "</RenderPass>";
}

std::string compositionPass(const std::string& passes) {
    return "<VideoTrack name=\"VideoTrack\">" + chain(passes) + "</VideoTrack>";
}

std::string layerXml(int index, int group, const std::string& passes) {
    return "<Layer name=\"Layer\" layerIndex=\"" + std::to_string(index) + "\"" + (group >= 0 ? " layerGroup=\"" + std::to_string(group) + "\"" : std::string()) +
           "><VideoTrack name=\"VideoTrack\">" + (passes.empty() ? "" : chain(passes)) + "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>";
}

std::string groupXml(const std::string& passes) {
    return "<Group name=\"Group\" uniqueId=\"50\"><VideoTrack name=\"VideoTrack\">" + (passes.empty() ? "" : chain(passes)) +
           "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Group>";
}

std::string clipXml(int layer, int column, const std::string& name, const std::string& passes, bool generator = false) {
    const std::string source = generator ? "<VideoSource type=\"GeneratorVideoSource\" />" : "<VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\gone\\" + name + ".mp4\" />";
    return "<Clip name=\"Clip\" layerIndex=\"" + std::to_string(layer) + "\" columnIndex=\"" + std::to_string(column) + "\">"
           "<Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"" + name + "\" /></Params>"
           "<VideoTrack name=\"VideoTrack\"><PrimarySource>" + source + "</PrimarySource>" + (passes.empty() ? "" : chain(passes)) + "</VideoTrack></Clip>";
}

std::string deckXml(const std::string& name, const std::string& clips) {
    return "<Deck name=\"Deck\" uniqueId=\"10\"><Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"" + name + "\" /></Params>" + clips + "</Deck>";
}

std::string compositionXml(const std::string& body, int decks = 2) {
    return "<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"Synthetic\" numDecks=\"" + std::to_string(decks) + "\" numLayers=\"6\" numColumns=\"9\">"
           "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />"
           "<CompositionInfo name=\"Synthetic\" width=\"1000\" height=\"500\" />" + body + "</Composition>";
}

std::vector<EffectRow> syntheticRows(MapAccuracy accuracy) {
    std::vector<EffectRow> rows;
    rows.push_back({"test.frost", "SyntheticFrost", "", "Halftone", accuracy, false, "7.22.4:82", "made for the test, not a Resolume effect",
                    {{"Amount", "ParamRange", 0, 0.0, 10.0, true, 5.0, "7.22.4:90"},
                     {"Grain", "ParamRange", 1, -1.0, 1.0, false, 0.0, "7.22.4:90"},
                     {"Mode", "ParamChoice", 2, 0.0, 3.0, false, 0.0, "7.29.0:40"}}});
    rows.push_back({"test.tilt", "SyntheticTilt", "UID1", "Film Grain", accuracy, false, "7.22.4:82", "made for the test, not a Resolume effect",
                    {{"Blur", "ParamRange", 1, 0.0, 100.0, true, 50.0, "7.22.4:90"}}});
    rows.push_back({"test.gone", "SyntheticGone", "", "No Such NyrexVJ Effect", accuracy, false, "7.22.4:82", "made for the test, the target does not exist", {}});
    rows.push_back({"test.plugin", "FFGLEffect", "", "-", MapAccuracy::NotSupported, true, "7.29.0:40", "made for the test, a plugin that is not there", {}});
    rows.push_back({"test.other", "", "", "-", MapAccuracy::NotSupported, false, "none", "made for the test, everything else", {}});
    return rows;
}

const EffectResult* resultFor(const Built& built, size_t index) {
    return index < built.report.chainResults.size() ? &built.report.chainResults[index] : nullptr;
}

const nvj::EffectSlot& layerSlot(const nvj::Composition& comp, int deck, int layer, int slot) {
    return comp.decks[static_cast<size_t>(deck)].layers[static_cast<size_t>(layer)].fx[static_cast<size_t>(slot)];
}

bool slotsEmpty(const nvj::EffectChain& slots) {
    const nvj::EffectSlot none;
    for (const nvj::EffectSlot& slot : slots) {
        if (!(slot == none)) {
            return false;
        }
    }
    return true;
}

bool deckSlotsEmpty(const nvj::DeckData& deck) {
    if (!slotsEmpty(deck.master.fx)) {
        return false;
    }
    for (const nvj::LayerGroup& group : deck.groups) {
        if (!slotsEmpty(group.fx)) {
            return false;
        }
    }
    for (const nvj::Layer& layer : deck.layers) {
        if (!slotsEmpty(layer.fx)) {
            return false;
        }
    }
    return true;
}

bool allSlotsEmpty(const nvj::Composition& comp) {
    if (!slotsEmpty(comp.master.fx)) {
        return false;
    }
    for (const nvj::LayerGroup& group : comp.groups) {
        if (!slotsEmpty(group.fx)) {
            return false;
        }
    }
    for (const nvj::Layer& layer : comp.layers) {
        if (!slotsEmpty(layer.fx)) {
            return false;
        }
    }
    for (const nvj::DeckData& deck : comp.decks) {
        if (!deckSlotsEmpty(deck)) {
            return false;
        }
    }
    return true;
}

void testRows() {
    const std::vector<EffectRow>& rows = effectRows();
    CHECK(rows.size() == 5);
    CHECK(effectTableProblems(rows).empty());
    CHECK(effectTableMapsAnything(rows));
    int plugins = 0;
    int absent = 0;
    for (const EffectRow& row : rows) {
        const bool text = std::string(row.xmlType) == "TextEffect" || std::string(row.xmlType) == "TextBlock";
        CHECK(row.accuracy == (text ? MapAccuracy::Approximate : MapAccuracy::NotSupported));
        CHECK(std::string(row.target) == (text ? "Text" : "-"));
        CHECK(row.params.empty());
        plugins += row.plugin ? 1 : 0;
        absent += std::string(row.evidence) == "none" ? 1 : 0;
        if (std::string(row.evidence) != "none") {
            CHECK(parseEvidence(row.evidence).valid);
        }
    }
    CHECK(plugins == 1 && absent == 1);
    CHECK(std::string(effectRow("effect.ffgl").xmlType) == "FFGLEffect" && effectRow("effect.ffgl").plugin);

    const std::vector<MappingRow>& settings = effectSettingRows();
    CHECK(settings.size() == 8);
    std::set<std::string> ids;
    int none = 0;
    int approximate = 0;
    for (const MappingRow& row : settings) {
        CHECK(ids.insert(row.id).second);
        CHECK(row.reason[0] != '\0');
        none += std::string(row.evidence) == "none" ? 1 : 0;
        approximate += row.accuracy == MapAccuracy::Approximate ? 1 : 0;
        if (std::string(row.evidence) == "none") {
            CHECK(row.accuracy == MapAccuracy::NotSupported && row.xmlName[0] == '\0');
        } else {
            CHECK(parseEvidence(row.evidence).valid && row.xmlName[0] != '\0');
        }
        CHECK(row.accuracy != MapAccuracy::Exact);
    }
    CHECK(none == 2 && approximate == 4);
    CHECK(effectSettingRow("effect.bypass").accuracy == MapAccuracy::NotSupported);
    CHECK(effectSettingRow("param.color").accuracy == MapAccuracy::NotSupported);
    CHECK(effectSettingRow("param.range").accuracy == MapAccuracy::Approximate);
    CHECK(effectTableLines(rows).size() == rows.size() && effectSettingLines().size() == settings.size());

    CHECK(findEffectRow(rows, "TextEffect", "742517306102898930") == &effectRow("effect.text"));
    CHECK(findEffectRow(rows, "TextEffect", "1") == &effectRow("effect.builtin_other"));
    CHECK(findEffectRow(rows, "TextBlock", "920556808353999712") == &effectRow("effect.text_block"));
    CHECK(findEffectRow(rows, "FFGLEffect", "ANYTHING") == &effectRow("effect.ffgl"));
    CHECK(findEffectRow(rows, "FFGLEffect", "") == &effectRow("effect.ffgl"));
    CHECK(findEffectRow(rows, "Blur", "") == &effectRow("effect.builtin_other"));
    CHECK(findEffectRow(rows, "TransformEffect", "17122039101699797593") == &effectRow("effect.transform_inserted"));
    CHECK(findEffectRow({}, "Blur", "") == nullptr);

    std::vector<EffectRow> bad = syntheticRows(MapAccuracy::Exact);
    CHECK(effectTableProblems(bad).empty());
    bad.push_back(bad.front());
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].params[0].fileMax = bad[0].params[0].fileMin;
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].params[0].target = 4;
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].params[1].fileMin = std::nan("");
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].params[0].evidence = "somewhere";
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].target = "-";
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[4].accuracy = MapAccuracy::Approximate;
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[3].accuracy = MapAccuracy::Exact;
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[3].params.push_back({"X", "ParamRange", 0, 0.0, 1.0, false, 0.0, "7.22.4:90"});
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].params.push_back(bad[0].params[0]);
    CHECK(!effectTableProblems(bad).empty());
    bad = syntheticRows(MapAccuracy::Exact);
    bad[0].reason = "";
    CHECK(!effectTableProblems(bad).empty());

    CHECK(nvj::effectIndexByName("Halftone") >= 0 && nvj::effectIndexByName("Film Grain") >= 0);
    CHECK(nvj::effectIndexByName("No Such NyrexVJ Effect") < 0);
}

void testDocumentTables() {
    const std::string text = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT_EFFECTS.md");
    CHECK(!text.empty());
    const std::vector<std::string> typeRows = tableRows(text, "<!-- effects:begin -->", "<!-- effects:end -->");
    const std::vector<std::string> typeCode = effectTableLines(effectRows());
    CHECK(typeRows.size() == typeCode.size());
    for (size_t i = 0; i < typeCode.size() && i < typeRows.size(); ++i) {
        if (typeRows[i] != typeCode[i]) {
            std::fprintf(stderr, "effect row %zu differs:\n  page: %s\n  code: %s\n", i, typeRows[i].c_str(), typeCode[i].c_str());
        }
        CHECK(typeRows[i] == typeCode[i]);
    }
    const std::vector<std::string> settingRows = tableRows(text, "<!-- effect-settings:begin -->", "<!-- effect-settings:end -->");
    const std::vector<std::string> settingCode = effectSettingLines();
    CHECK(settingRows.size() == settingCode.size());
    for (size_t i = 0; i < settingCode.size() && i < settingRows.size(); ++i) {
        if (settingRows[i] != settingCode[i]) {
            std::fprintf(stderr, "effect setting row %zu differs:\n  page: %s\n  code: %s\n", i, settingRows[i].c_str(), settingCode[i].c_str());
        }
        CHECK(settingRows[i] == settingCode[i]);
    }
    CHECK(text.find("6 effects in the list of effects") != std::string::npos);
    CHECK(text.find("2 effects in the list of effects") != std::string::npos);
    CHECK(text.find("No built-in Resolume effect is in either file") != std::string::npos);
}

std::map<std::string, std::vector<std::string>> fixtureLines() {
    std::map<std::string, std::vector<std::string>> out;
    out["7.22.4"] = linesOf(readFile(realFilesDir() / kOld));
    out["7.29.0"] = linesOf(readFile(realFilesDir() / kMade));
    return out;
}

std::string lastTag(const std::string& path) {
    if (path.find('@') != std::string::npos) {
        return "";
    }
    const size_t slash = path.rfind('/');
    std::string token = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t bracket = token.find('[');
    if (bracket != std::string::npos) {
        token = token.substr(0, bracket);
    }
    return token == "-" ? "" : token;
}

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

void testEvidenceGuard() {
    const std::map<std::string, std::vector<std::string>> files = fixtureLines();
    int checkedTypes = 0;
    for (const EffectRow& row : effectRows()) {
        if (std::string(row.evidence) == "none") {
            continue;
        }
        const EvidenceSpot spot = parseEvidence(row.evidence);
        const auto found = files.find(spot.file);
        CHECK(spot.valid && found != files.end());
        if (!spot.valid || found == files.end() || spot.line < 1 || static_cast<size_t>(spot.line) > found->second.size()) {
            continue;
        }
        const std::string& line = found->second[static_cast<size_t>(spot.line - 1)];
        const bool hasType = line.find("type=\"" + std::string(row.xmlType) + "\"") != std::string::npos;
        if (!hasType) {
            std::fprintf(stderr, "row %s cites %s:%d, which holds no type \"%s\":\n  %s\n", row.id, spot.file.c_str(), spot.line, row.xmlType, line.c_str());
        }
        CHECK(hasType);
        if (row.uniqueTypeId[0] != '\0') {
            CHECK(line.find("uniqueTypeId=\"" + std::string(row.uniqueTypeId) + "\"") != std::string::npos);
        }
        CHECK(line.find("baseType=\"Effect\"") != std::string::npos);
        ++checkedTypes;
    }
    CHECK(checkedTypes == 4);

    int checkedSettings = 0;
    for (const MappingRow& row : effectSettingRows()) {
        if (std::string(row.evidence) == "none") {
            continue;
        }
        const EvidenceSpot spot = parseEvidence(row.evidence);
        const auto found = files.find(spot.file);
        CHECK(spot.valid && found != files.end());
        if (!spot.valid || found == files.end() || spot.line < 1 || static_cast<size_t>(spot.line) > found->second.size()) {
            continue;
        }
        const std::string& line = found->second[static_cast<size_t>(spot.line - 1)];
        const std::string name = row.xmlName;
        const bool holdsName = line.find("name=\"" + name + "\"") != std::string::npos || line.find("<" + name + " ") != std::string::npos;
        if (!holdsName) {
            std::fprintf(stderr, "row %s cites %s:%d, which does not hold \"%s\":\n  %s\n", row.id, spot.file.c_str(), spot.line, name.c_str(), line.c_str());
        }
        CHECK(holdsName);
        const std::string tag = lastTag(row.xmlPath);
        if (!tag.empty()) {
            CHECK(line.find("<" + tag + " ") != std::string::npos);
        }
        ++checkedSettings;
    }
    CHECK(checkedSettings == 6);

    std::set<std::string> typesInFiles;
    int effectPasses = 0;
    int wrappers = 0;
    int plainMixers = 0;
    for (const char* file : {kOld, kMade}) {
        XmlDocument xml;
        std::string error;
        CHECK(parseXml(readFile(realFilesDir() / file), xml, error));
        for (size_t i = 0; i < xml.nodes.size(); ++i) {
            const XmlNode& node = xml.nodes[i];
            const std::string* baseType = node.attribute("baseType");
            if (node.tag != "RenderPass" || baseType == nullptr) {
                continue;
            }
            if (*baseType == "Effect") {
                ++effectPasses;
                typesInFiles.insert(*node.attribute("type"));
                for (const auto& attribute : node.attributes) {
                    const std::string name = lowerText(attribute.first);
                    CHECK(name.find("bypass") == std::string::npos && name.find("enabled") == std::string::npos && name.find("mute") == std::string::npos && name.find("active") == std::string::npos);
                }
                std::vector<int> pending = node.children;
                while (!pending.empty()) {
                    const XmlNode& inner = xml.nodes[static_cast<size_t>(pending.back())];
                    pending.pop_back();
                    const std::string* name = inner.attribute("name");
                    if (name != nullptr && (inner.tag == "Param" || inner.tag == "ParamRange" || inner.tag == "ParamChoice" || inner.tag == "ParamColor" || inner.tag == "ParamText")) {
                        const std::string lower = lowerText(*name);
                        CHECK(lower.find("bypass") == std::string::npos && lower.find("enable") == std::string::npos && lower.find("mute") == std::string::npos && lower != "active");
                    }
                    for (int child : inner.children) {
                        pending.push_back(child);
                    }
                }
            } else if (*baseType == "DryWetEffect") {
                ++wrappers;
                for (int child : node.children) {
                    const XmlNode& mixer = xml.nodes[static_cast<size_t>(child)];
                    if (mixer.tag != "ChoosableMixer") {
                        continue;
                    }
                    for (int pass : mixer.children) {
                        const XmlNode& inner = xml.nodes[static_cast<size_t>(pass)];
                        if (inner.tag == "RenderPass") {
                            const bool plain = inner.attribute("type") != nullptr && *inner.attribute("type") == "Alpha" && inner.children.empty();
                            plainMixers += plain ? 1 : 0;
                        }
                    }
                }
            }
        }
    }
    CHECK(typesInFiles == std::set<std::string>({"TransformEffect", "TextEffect", "TextBlock", "FFGLEffect"}));
    int views = 0;
    int viewsOnTransforms = 0;
    for (const char* file : {kOld, kMade}) {
        XmlDocument xml;
        std::string error;
        CHECK(parseXml(readFile(realFilesDir() / file), xml, error));
        for (const XmlNode& node : xml.nodes) {
            if (node.tag != "View") {
                continue;
            }
            ++views;
            const std::string* disabled = node.attribute("bCanBeDisabled");
            CHECK(disabled != nullptr && *disabled == "0");
            const XmlNode& owner = xml.nodes[static_cast<size_t>(node.parent)];
            const std::string* type = owner.attribute("type");
            viewsOnTransforms += type != nullptr && *type == "TransformEffect" ? 1 : 0;
        }
    }
    CHECK(views == 31 && viewsOnTransforms == 31);
    CHECK(effectPasses == 35 && wrappers == 8 && plainMixers == 8);
    for (const std::string& type : typesInFiles) {
        const EffectRow* row = findEffectRow(effectRows(), type, type == "FFGLEffect" ? "KZLK" : (type == "TextEffect" ? "742517306102898930" : (type == "TextBlock" ? "920556808353999712" : "17122039101699797593")));
        CHECK(row != nullptr && std::string(row->evidence) != "none");
    }
}

const ChainEffect* findChain(const Document& doc, unsigned scope, int layer, int group, int column, int position) {
    for (const ChainEffect& effect : doc.chain) {
        if (effect.scope == scope && effect.layer == layer && effect.group == group && effect.column == column && effect.chainIndex == position) {
            return &effect;
        }
    }
    return nullptr;
}

void testRealFileOld() {
    const Built built = buildFile(kOld, true);
    const Document& doc = built.doc;
    CHECK(doc.chainTotal == 6 && doc.chain.size() == 6 && doc.chainDropped == 0);
    int transforms = 0;
    int text = 0;
    int wrappedCount = 0;
    for (const ChainEffect& effect : doc.chain) {
        transforms += effect.type == "TransformEffect" ? 1 : 0;
        text += effect.type == "TextEffect" || effect.type == "TextBlock" ? 1 : 0;
        wrappedCount += effect.wrapped ? 1 : 0;
        CHECK(effect.hasMixer && effect.mixerType == "Alpha" && effect.mixerParams == 0);
        CHECK(effect.chainIndex >= 1);
    }
    CHECK(transforms == 4 && text == 2 && wrappedCount == 6);

    const ChainEffect* compositionText = findChain(doc, kScopeComposition, -1, -1, -1, 2);
    CHECK(compositionText != nullptr);
    if (compositionText != nullptr) {
        CHECK(compositionText->type == "TextEffect" && compositionText->uniqueTypeId == "742517306102898930" && compositionText->wrapped);
        CHECK(compositionText->params.size() == 6 && compositionText->paramsTotal == 7);
        CHECK(compositionText->params[0].kind == "ParamText" && compositionText->params[0].name == "Text" && compositionText->params[0].value == "Resolume" && compositionText->params[0].nested == 1);
        CHECK(compositionText->params[1].kind == "ParamColor" && compositionText->params[1].value == "4294967295" && compositionText->params[1].type == "COLOR");
        CHECK(compositionText->params[2].kind == "ParamRange" && compositionText->params[2].name == "Size" && compositionText->params[2].value == "4.0" && compositionText->params[2].defaultValue == "1");
        CHECK(compositionText->params[5].name == "Outline Color" && compositionText->params[5].defaultValue == "4278190335");
        for (const EffectParam& param : compositionText->params) {
            CHECK(!param.animated);
        }
    }
    const ChainEffect* groupText = findChain(doc, kScopeGroup, -1, 0, -1, 2);
    CHECK(groupText != nullptr && groupText->type == "TextBlock" && groupText->paramsTotal == 7);
    const ChainEffect* compositionTransform = findChain(doc, kScopeComposition, -1, -1, -1, 1);
    CHECK(compositionTransform != nullptr && compositionTransform->type == "TransformEffect" && compositionTransform->paramsTotal == 4);
    const ChainEffect* layerTransform = findChain(doc, kScopeLayer, 0, -1, -1, 1);
    CHECK(layerTransform != nullptr && layerTransform->animationSettings.size() == 1 && layerTransform->animationSettings[0] == "Position Y (flags 8)");
    const ChainEffect* clipTransform = findChain(doc, kScopeClip, 0, -1, 0, 1);
    CHECK(clipTransform != nullptr && clipTransform->deck == 0 && clipTransform->clipOrdinal >= 0);

    const ChainCounts& counts = built.report.chainCounts;
    CHECK(built.report.chainResults.size() == doc.chain.size());
    CHECK(counts.transformsInserted == 4 && counts.transformsInserted == built.report.fieldCounts.passesInserted);
    CHECK(counts.applied == 2 && counts.unsupported == 0 && counts.pluginMissing == 0 && counts.notApplied == 0 && counts.noSlot == 0 && counts.discarded == 0);
    CHECK(counts.parametersTaken == 0);
    int textApplied = 0;
    for (const EffectResult& result : built.report.chainResults) {
        const bool text = result.rowId == "effect.text" || result.rowId == "effect.text_block";
        CHECK(result.outcome == (text ? EffectOutcome::Applied : EffectOutcome::Unsupported));
        textApplied += text && result.target == "Text" ? 1 : 0;
        CHECK(!result.rowId.empty());
    }
    CHECK(textApplied == 2);
    CHECK(!allSlotsEmpty(*built.comp));
    const int textIndex = nvj::effectIndexByName("Text");
    CHECK(textIndex >= 0 && built.comp->master.fx[0].effect == textIndex);

    const std::vector<Classification> classes = classify(doc, built.report);
    int effectsLine = 0;
    for (const Classification& item : classes) {
        if (item.object == "effects" && item.fidelity == Fidelity::NotSupported) {
            effectsLine = item.count;
        }
        CHECK(item.count > 0);
    }
    CHECK(effectsLine == 0);

    const json parsed = json::parse(reportJson(doc, built.report, ReportContext{}));
    CHECK(parsed["version"] == 1 && parsed.contains("effectMapping") && parsed.contains("fields") && parsed.contains("notMigrated"));
    CHECK(parsed["effects"].size() == 19 && parsed["effectsTotal"] == 2 && parsed["transformsTotal"] == 17);
    const json& map = parsed["effectMapping"];
    CHECK(map["total"] == 6 && map["listed"] == 6 && map["beyondLimit"] == 0 && map["entries"].size() == 6);
    CHECK(map["counts"]["unsupported"] == 0 && map["counts"]["applied"] == 2 && map["counts"]["transformsInserted"] == 4);
    CHECK(map["notInFiles"].size() == 3);
    bool sawText = false;
    for (const auto& entry : map["entries"]) {
        const bool textEntry = entry["type"] == "TextEffect" || entry["type"] == "TextBlock";
        CHECK(entry.contains("outcome") && (entry["outcome"] == "taken over") == textEntry);
        if (entry["type"] == "TextEffect") {
            sawText = true;
            CHECK(entry["scope"] == "composition" && entry["position"] == 3 && entry["parametersTotal"] == 7 && entry["parametersListed"] == 6);
            CHECK(entry["row"] == "effect.text" && entry["mixer"]["type"] == "Alpha" && entry["mixer"]["parameters"] == 0);
            CHECK(entry["parameters"][0]["kind"] == "ParamText" && entry["parameters"][1]["kind"] == "ParamColor");
        }
    }
    CHECK(sawText);
    const std::string plain = reportText(doc, built.report, ReportContext{});
    CHECK(plain.find("Effect chains (6 found, 6 listed") != std::string::npos);
    CHECK(plain.find("TextEffect (TextEffect, id 742517306102898930, in the effect list), mixer Alpha, 7 parameters: taken over") != std::string::npos);
    CHECK(plain.find("No field in the files, so nothing was read or guessed: effect.mixer_params, effect.bypass, effect.builtin_other") != std::string::npos);
    CHECK(doc.inventory.unreadNodes == 704 && doc.inventory.nodes == 786);
}

void testRealFileMade() {
    const Built built = buildFile(kMade, true);
    const Document& doc = built.doc;
    CHECK(doc.chainTotal == 2 && doc.chain.size() == 2);
    const ChainEffect* router = findChain(doc, kScopeComposition, -1, -1, -1, 1);
    CHECK(router != nullptr && router->type == "FFGLEffect" && router->uniqueTypeId == "KZRT" && router->plugin == "KZRT" && router->params.empty() && router->paramsTotal == 0);
    const ChainEffect* look = findChain(doc, kScopeClip, 0, -1, 5, 1);
    CHECK(look != nullptr && look->uniqueTypeId == "KZLK" && look->plugin == "KZLK" && look->params.size() == 2);
    if (look != nullptr && look->params.size() == 2) {
        CHECK(look->params[0].kind == "ParamChoice" && look->params[0].name == "Style" && look->params[0].type == "FLOAT" && look->params[0].value == "3");
        CHECK(look->params[1].kind == "ParamRange" && look->params[1].name == "Amount" && look->params[1].value == "0.5" && look->params[1].defaultValue == "0.3");
    }
    CHECK(built.report.chainResults.size() == 2);
    const EffectResult* routerResult = resultFor(built, 0);
    CHECK(routerResult != nullptr && routerResult->outcome == EffectOutcome::PluginMissing && routerResult->rowId == "effect.ffgl");
    const EffectResult* lookResult = resultFor(built, 1);
    CHECK(lookResult != nullptr && lookResult->outcome == EffectOutcome::Discarded);
    CHECK(built.report.chainCounts.pluginMissing == 1 && built.report.chainCounts.discarded == 1 && built.report.chainCounts.applied == 0);
    CHECK(allSlotsEmpty(*built.comp));
    bool pluginLine = false;
    for (const Classification& item : classify(doc, built.report)) {
        pluginLine = pluginLine || (item.object == "effects that need an FFGL plugin" && item.count == 1);
    }
    CHECK(pluginLine);
}

void testSyntheticApplied() {
    const std::vector<EffectRow> rows = syntheticRows(MapAccuracy::Exact);
    CHECK(effectTableProblems(rows).empty());
    const std::string layerZero = chain(builtinTransform() +
        wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "7.5", "5"}, {"ParamRange", "Grain", "2", "0"}, {"ParamChoice", "Mode", "abc", "0"}}) +
        wrapped("SyntheticOther", "12", {{"ParamRange", "X", "1", "0"}}) +
        wrapped("SyntheticTilt", "UID1", {}));
    std::string groupZero;
    for (int i = 0; i < 5; ++i) {
        groupZero += wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", std::to_string(i * 2), "5"}});
    }
    const std::string compositionChain = builtinTransform() + wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "9", "5", true}, {"ParamRange", "Grain", "-1", "0"}}) + wrapped("FFGLEffect", "KZ", {});
    const std::string body = compositionPass(compositionChain) +
        groupXml(chain(groupZero)) + groupXml("") + groupXml("") + groupXml("") + groupXml("") + groupXml("") + groupXml("") + groupXml("") + groupXml(chain(wrapped("SyntheticFrost", "11", {}))) +
        "<Layer name=\"Layer\" layerIndex=\"0\" layerGroup=\"0\"><VideoTrack name=\"VideoTrack\">" + layerZero + "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>" +
        layerXml(1, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "1", "5"}}, mixerXml("Add")) +
                              wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "1", "5"}}, mixerXml("Alpha", "<Params name=\"Params\"><ParamRange name=\"Opacity\" T=\"DOUBLE\" default=\"1\" value=\"0.5\" /></Params>")))) +
        layerXml(2, -1, chain(wrapped("SyntheticGone", "13", {{"ParamRange", "Amount", "1", "5"}}))) +
        layerXml(16, -1, chain(wrapped("SyntheticFrost", "11", {}))) +
        deckXml("One", clipXml(0, 0, "placed", chain(builtinTransform() + wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "1", "5"}}))) +
                       clipXml(1, 1, "gen", chain(wrapped("SyntheticFrost", "11", {})), true));
    const Built built = buildXml(compositionXml(body), false, &rows);
    const Document& doc = built.doc;
    CHECK(doc.chain.size() == 2 + 5 + 1 + 3 + 2 + 1 + 1 + 1 + 1 && doc.chainTotal == doc.chain.size());
    const ChainCounts& c = built.report.chainCounts;
    CHECK(built.report.chainResults.size() == doc.chain.size());
    CHECK(c.applied == 1 + 5 + 2 + 1 && c.appliedApproximate == 0);
    CHECK(c.unsupported == 2 && c.pluginMissing == 1 && c.notApplied == 2 && c.mixersNotPlain == 2);
    CHECK(c.noSlot == 0 && c.discarded == 1 + 1 + 1);

    const nvj::Composition& comp = *built.comp;
    const int frost = nvj::effectIndexByName("Halftone");
    const int tilt = nvj::effectIndexByName("Film Grain");
    const std::array<float, nvj::kParamCount> frostDefaults = nvj::effectLibrary()[static_cast<size_t>(frost)].defaults;
    const std::array<float, nvj::kParamCount> tiltDefaults = nvj::effectLibrary()[static_cast<size_t>(tilt)].defaults;
    for (int deck = 0; deck < 2; ++deck) {
        const nvj::EffectSlot& first = layerSlot(comp, deck, 0, 0);
        CHECK(first.effect == frost && first.enabled && nearF(first.opacity, 1.0f) && first.blend == nvj::BlendNormal);
        CHECK(nearF(first.params[0], 0.75f) && nearF(first.params[1], 1.0f) && nearF(first.params[2], frostDefaults[2]) && nearF(first.params[3], frostDefaults[3]));
        const nvj::EffectSlot& second = layerSlot(comp, deck, 0, 1);
        CHECK(second.effect == tilt && nearF(second.params[0], tiltDefaults[0]) && nearF(second.params[1], 0.5f) && nearF(second.params[2], tiltDefaults[2]));
        CHECK(layerSlot(comp, deck, 0, 2).effect == -1 && layerSlot(comp, deck, 0, 3).effect == -1);
        CHECK(layerSlot(comp, deck, 1, 0).effect == -1 && layerSlot(comp, deck, 2, 0).effect == -1 && layerSlot(comp, deck, 3, 0).effect == -1);
        const nvj::DeckData& data = comp.decks[static_cast<size_t>(deck)];
        for (int slot = 0; slot < 4; ++slot) {
            CHECK(data.groups[0].fx[static_cast<size_t>(slot)].effect == frost);
            CHECK(nearF(data.groups[0].fx[static_cast<size_t>(slot)].params[0], static_cast<float>(slot * 2) / 10.0f));
        }
        CHECK(data.groups[0].fx[4].effect == frost);
        CHECK(data.groups[1].fx[0].effect == -1);
        CHECK(data.master.fx[0].effect == frost && data.master.fx[1].effect == -1);
        CHECK(nearF(data.master.fx[0].params[0], frostDefaults[0]) && nearF(data.master.fx[0].params[1], 0.0f));
    }

    const std::vector<ChainEffect>& list = doc.chain;
    size_t index = 0;
    const EffectResult* r = resultFor(built, index);
    CHECK(list[index].scope == kScopeComposition && list[index].chainIndex == 1 && r != nullptr && r->outcome == EffectOutcome::Applied && r->slot == 0 && r->target == "Halftone" && r->rowId == "test.frost");
    CHECK(r != nullptr && r->params.size() == 2 && r->params[0].outcome == ParamOutcome::Default && r->params[0].reason.find("animated") != std::string::npos);
    CHECK(r != nullptr && r->params[1].outcome == ParamOutcome::Taken && r->params[1].target == "parameter 2 = 0");
    CHECK(r != nullptr && r->notes.size() == 1 && r->notes[0].find("Mode is not in the file, the NyrexVJ default is kept") != std::string::npos);
    index = 1;
    r = resultFor(built, index);
    CHECK(list[index].type == "FFGLEffect" && list[index].chainIndex == 2 && r != nullptr && r->outcome == EffectOutcome::PluginMissing && r->rowId == "test.plugin");

    bool sawClamp = false;
    bool sawInvalid = false;
    bool sawGone = false;
    bool sawNoSlot = false;
    int mixerHeld = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        const EffectResult& item = built.report.chainResults[i];
        if (list[i].scope == kScopeLayer && list[i].layer == 0 && list[i].chainIndex == 1) {
            CHECK(item.outcome == EffectOutcome::Applied && item.slot == 0 && item.params.size() == 3);
            CHECK(item.params[0].outcome == ParamOutcome::Taken && item.params[0].target == "parameter 1 = 0.75");
            CHECK(item.params[1].outcome == ParamOutcome::Clamped && item.params[1].target == "parameter 2 = 1" && item.params[1].reason.find("clamped") != std::string::npos);
            CHECK(item.params[2].outcome == ParamOutcome::Default && item.params[2].reason.find("not a number") != std::string::npos);
            sawClamp = sawInvalid = true;
        }
        if (list[i].scope == kScopeLayer && list[i].layer == 0 && list[i].chainIndex == 2) {
            CHECK(item.outcome == EffectOutcome::Unsupported && item.rowId == "test.other");
        }
        if (list[i].scope == kScopeLayer && list[i].layer == 0 && list[i].chainIndex == 3) {
            CHECK(item.outcome == EffectOutcome::Applied && item.slot == 1 && item.rowId == "test.tilt" && item.notes.size() == 1);
        }
        if (list[i].scope == kScopeLayer && list[i].layer == 1) {
            CHECK(item.outcome == EffectOutcome::NotApplied && item.reason.find("plain Alpha mixer") != std::string::npos);
            ++mixerHeld;
        }
        if (list[i].scope == kScopeLayer && list[i].layer == 2) {
            CHECK(item.outcome == EffectOutcome::Unsupported && item.reason.find("no effect named No Such NyrexVJ Effect") != std::string::npos);
            sawGone = true;
        }
        if (list[i].scope == kScopeLayer && list[i].layer == 16) {
            CHECK(item.outcome == EffectOutcome::Discarded && item.reason.find("16 layers") != std::string::npos);
        }
        if (list[i].scope == kScopeGroup && list[i].group == 0 && list[i].chainIndex == 4) {
            CHECK(item.outcome == EffectOutcome::Applied && item.slot == 4);
            sawNoSlot = true;
        }
        if (list[i].scope == kScopeGroup && list[i].group == 8) {
            CHECK(item.outcome == EffectOutcome::Discarded && item.reason.find("not one of the groups") != std::string::npos);
        }
        if (list[i].scope == kScopeClip && list[i].column == 0) {
            CHECK(item.outcome == EffectOutcome::Applied && item.slot == 0);
        }
        if (list[i].scope == kScopeClip && list[i].column == 1) {
            CHECK(item.outcome == EffectOutcome::Discarded && item.reason.find("not in the composition") != std::string::npos);
        }
    }
    CHECK(sawClamp && sawInvalid && sawGone && sawNoSlot && mixerHeld == 2);
    CHECK(comp.decks[0].layers[0].clipFx[0].size() == 1 && comp.decks[0].layers[0].clipFx[0][0].effect == frost);
    CHECK(comp.decks[1].layers[0].clipFx[0].empty());
    CHECK(c.parametersTaken == 9 && c.parametersClamped == 1 && c.parametersInvalid == 1 && c.parametersAnimated == 1 && c.parametersLeft == 2);

    const json parsed = json::parse(reportJson(doc, built.report, ReportContext{}));
    const json& map = parsed["effectMapping"];
    CHECK(map["entries"].size() == doc.chain.size() && map["counts"]["applied"] == c.applied);
    bool jsonApplied = false;
    for (const auto& entry : map["entries"]) {
        if (entry["outcome"] == "taken over" && entry["scope"] == "layer" && entry["position"] == 2) {
            jsonApplied = entry["target"] == "Halftone" && entry["slot"] == 1 && entry["accuracy"] == "exact" && entry["parameterResults"].size() == 3;
        }
    }
    CHECK(jsonApplied);
    const std::string plain = reportText(doc, built.report, ReportContext{});
    CHECK(plain.find("SyntheticFrost (SyntheticFrost, id 11, in the effect list), mixer Alpha, 3 parameters: taken over as Halftone in slot 1") != std::string::npos);
    CHECK(plain.find("Grain: taken over, clamped as parameter 2 = 1 (the value lies outside -1 to 1 and was clamped)") != std::string::npos);

    const auto target = std::make_unique<nvj::Composition>();
    const MergeResult merged = mergeDecks(*target, comp, usedDecks(comp));
    CHECK(merged.decksPlaced == 2 && merged.slots.size() == 2);
    CHECK(target->decks[static_cast<size_t>(merged.slots[0])].layers[0].fx[0].effect == frost);
    CHECK(target->decks[static_cast<size_t>(merged.slots[1])].groups[0].fx[3].effect == frost);
    CHECK(target->master.fx[0].effect == -1 && target->layers[0].fx[0].effect == -1);

    std::string error;
    const auto loaded = std::make_unique<nvj::Composition>();
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(comp), *loaded, error));
    CHECK(loaded->activeDeck == 0 && loaded->layers[0].fx[0].effect == frost && loaded->layers[0].fx[1].effect == tilt);
    CHECK(nearF(loaded->layers[0].fx[0].params[0], 0.75f) && nearF(loaded->layers[0].fx[1].params[1], 0.5f));
    CHECK(loaded->groups[0].fx[3].effect == frost && loaded->master.fx[0].effect == frost);
    CHECK(loaded->deckUsed[1] && loaded->decks[1].layers[0].fx[0] == comp.decks[1].layers[0].fx[0] && loaded->decks[1].groups[0].fx[3] == comp.decks[1].groups[0].fx[3]);
    CHECK(nvj::compositionToJson(*loaded) == nvj::compositionToJson(comp));
}

void testApproximateOption() {
    const std::vector<EffectRow> rows = syntheticRows(MapAccuracy::Approximate);
    const std::string body = compositionPass(chain(builtinTransform() + wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "5", "5"}}))) +
        layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "10", "5"}})));
    const Built off = buildXml(compositionXml(body), false, &rows);
    CHECK(off.report.chainCounts.applied == 0 && off.report.chainCounts.notApplied == 2);
    CHECK(allSlotsEmpty(*off.comp));
    for (const EffectResult& result : off.report.chainResults) {
        CHECK(result.outcome == EffectOutcome::NotApplied && result.reason == "approximate values are switched off" && result.accuracy == MapAccuracy::Approximate);
    }
    const Built on = buildXml(compositionXml(body), true, &rows);
    CHECK(on.report.chainCounts.applied == 2 && on.report.chainCounts.appliedApproximate == 2 && on.report.chainCounts.notApplied == 0);
    CHECK(nearF(on.comp->decks[0].master.fx[0].params[0], 0.5f) && nearF(on.comp->decks[0].layers[0].fx[0].params[0], 1.0f));
    bool approximateLine = false;
    bool exactLine = false;
    for (const Classification& item : classify(on.doc, on.report)) {
        approximateLine = approximateLine || (item.object == "effects taken over into effect slots" && item.fidelity == Fidelity::Approximate && item.count == 2);
        exactLine = exactLine || (item.object == "effects taken over into effect slots" && item.fidelity == Fidelity::Exact);
    }
    CHECK(approximateLine && !exactLine);
    const Built exact = buildXml(compositionXml(body), false, nullptr);
    CHECK(exact.report.chainCounts.applied == 0 && allSlotsEmpty(*exact.comp));
}

void testBoundariesAndBadValues() {
    const std::vector<EffectRow> rows = syntheticRows(MapAccuracy::Exact);
    const struct {
        const char* value;
        double expected;
        bool valid;
        bool clamped;
    } cases[] = {
        {"0", 0.0, true, false},
        {"10", 1.0, true, false},
        {"5", 0.5, true, false},
        {"-0.0000001", 0.0, true, true},
        {"10.0000001", 1.0, true, true},
        {"-1e308", 0.0, true, true},
        {"1e308", 1.0, true, true},
        {"1e999", 0.0, false, false},
        {"nan", 0.0, false, false},
        {"inf", 0.0, false, false},
        {"-inf", 0.0, false, false},
        {"abc", 0.0, false, false},
        {"", 0.0, false, false},
        {"1,5", 0.0, false, false},
        {"0x10", 0.0, false, false},
        {" 5", 0.0, false, false},
        {"5 ", 0.0, false, false},
    };
    const float defaultValue = nvj::effectLibrary()[static_cast<size_t>(nvj::effectIndexByName("Halftone"))].defaults[0];
    int index = 0;
    for (const auto& item : cases) {
        const Built built = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", item.value, "5"}})))), false, &rows);
        const EffectResult* result = resultFor(built, 0);
        CHECK(result != nullptr && result->outcome == EffectOutcome::Applied && result->params.size() == 1);
        if (result == nullptr || result->params.size() != 1) {
            continue;
        }
        const nvj::EffectSlot& slot = layerSlot(*built.comp, 0, 0, 0);
        if (item.valid) {
            CHECK(slot.params[0] >= 0.0f && slot.params[0] <= 1.0f);
            CHECK(std::fabs(slot.params[0] - static_cast<float>(item.expected)) < 1e-5f);
            CHECK((result->params[0].outcome == ParamOutcome::Clamped) == item.clamped);
            CHECK(built.report.chainCounts.parametersInvalid == 0);
        } else {
            CHECK(nearF(slot.params[0], defaultValue));
            CHECK(result->params[0].outcome == ParamOutcome::Default && built.report.chainCounts.parametersInvalid == 1);
        }
        CHECK(std::isfinite(slot.params[0]) && std::isfinite(slot.params[1]) && std::isfinite(slot.params[2]) && std::isfinite(slot.params[3]));
        ++index;
    }
    CHECK(index == 17);

    const Built kindMismatch = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamChoice", "Amount", "7", "5"}})))), false, &rows);
    const EffectResult* mismatch = resultFor(kindMismatch, 0);
    CHECK(mismatch != nullptr && mismatch->outcome == EffectOutcome::Applied && mismatch->params.size() == 1 && mismatch->params[0].reason.find("no counterpart") != std::string::npos);
    CHECK(kindMismatch.report.chainCounts.parametersLeft == 1 && mismatch->notes.size() == 3);

    const Built noValue = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "", "5", false, true}})))), false, &rows);
    const EffectResult* absentValue = resultFor(noValue, 0);
    CHECK(absentValue != nullptr && absentValue->params.empty() && nearF(layerSlot(*noValue.comp, 0, 0, 0).params[0], 0.5f));

    std::vector<EffectRow> broken = syntheticRows(MapAccuracy::Exact);
    broken[0].params[0].fileMax = broken[0].params[0].fileMin;
    const Built unusable = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {{"ParamRange", "Amount", "5", "5"}})))), false, &broken);
    const EffectResult* unusableResult = resultFor(unusable, 0);
    CHECK(unusableResult != nullptr && unusableResult->outcome == EffectOutcome::Applied && unusableResult->params.size() == 1 && unusableResult->params[0].outcome == ParamOutcome::Default);
    CHECK(nearF(layerSlot(*unusable.comp, 0, 0, 0).params[0], defaultValue));

    const Built shipped = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {})))), false, nullptr);
    CHECK(shipped.report.chainCounts.unsupported == 1 && allSlotsEmpty(*shipped.comp));
    const std::vector<EffectRow> none;
    const Built noRows = buildXml(compositionXml(layerXml(0, -1, chain(wrapped("SyntheticFrost", "11", {})))), false, &none);
    const EffectResult* noRow = resultFor(noRows, 0);
    CHECK(noRow != nullptr && noRow->outcome == EffectOutcome::Unsupported && noRow->reason == "the table has no row for this effect" && allSlotsEmpty(*noRows.comp));
}

void testOrderAcrossOwners() {
    const std::vector<EffectRow> rows = syntheticRows(MapAccuracy::Exact);
    std::string passes = builtinTransform();
    for (int i = 0; i < 4; ++i) {
        passes += wrapped(i % 2 == 0 ? "SyntheticFrost" : "SyntheticTilt", i % 2 == 0 ? "11" : "UID1", {{"ParamRange", i % 2 == 0 ? "Amount" : "Blur", std::to_string(i * 3), "0"}});
    }
    const Built built = buildXml(compositionXml(layerXml(3, -1, chain(passes))), false, &rows);
    const int frost = nvj::effectIndexByName("Halftone");
    const int tilt = nvj::effectIndexByName("Film Grain");
    for (int i = 0; i < 4; ++i) {
        const nvj::EffectSlot& slot = layerSlot(*built.comp, 0, 3, i);
        CHECK(slot.effect == (i % 2 == 0 ? frost : tilt));
        CHECK(built.doc.chain[static_cast<size_t>(i)].chainIndex == i + 1);
        CHECK(built.report.chainResults[static_cast<size_t>(i)].slot == i);
    }
    CHECK(nearF(layerSlot(*built.comp, 0, 3, 0).params[0], 0.0f) && nearF(layerSlot(*built.comp, 0, 3, 2).params[0], 0.6f));
    CHECK(nearF(layerSlot(*built.comp, 0, 3, 1).params[1], 0.03f) && nearF(layerSlot(*built.comp, 0, 3, 3).params[1], 0.09f));
    for (int d = 0; d < 2; ++d) {
        for (int i = 0; i < 4; ++i) {
            CHECK(layerSlot(*built.comp, d, 3, i) == layerSlot(*built.comp, 0, 3, i));
        }
    }
}

void testCapsAndHostileInput() {
    std::string crowd = "<Composition>";
    for (int i = 0; i < 5000; ++i) {
        crowd += "<RenderPass name=\"e" + std::to_string(i) + "\" type=\"T\" baseType=\"Effect\"/>";
    }
    crowd += "</Composition>";
    Built many = buildXml(crowd, false);
    CHECK(many.doc.chainTotal == 5000 && many.doc.chain.size() == kMaxChainEffects && many.doc.chainDropped == 5000 - kMaxChainEffects);
    CHECK(many.doc.inventory.effectsTotal == 5000);
    CHECK(many.report.chainResults.size() == kMaxChainEffects);
    bool beyond = false;
    for (const Classification& item : classify(many.doc, many.report)) {
        beyond = beyond || (item.object == "effects beyond the limit of the report" && item.count == 904);
    }
    CHECK(beyond);
    const json parsed = json::parse(reportJson(many.doc, many.report, ReportContext{}));
    CHECK(parsed["effectMapping"]["total"] == 5000 && parsed["effectMapping"]["listed"] == 4096 && parsed["effectMapping"]["beyondLimit"] == 904);
    CHECK(reportText(many.doc, many.report, ReportContext{}).find("904 more effects beyond the limit of 4096 are counted and not listed") != std::string::npos);

    std::string params = "<Composition><RenderPass name=\"e\" type=\"T\" baseType=\"Effect\"><Params>";
    for (int i = 0; i < 200; ++i) {
        params += "<ParamRange name=\"p" + std::to_string(i) + "\" value=\"" + std::to_string(i) + "\"/>";
    }
    params += "</Params></RenderPass></Composition>";
    Built wide = buildXml(params, false);
    CHECK(wide.doc.chain.size() == 1 && wide.doc.chain[0].paramsTotal == 200 && wide.doc.chain[0].params.size() == kMaxChainParameters);
    CHECK(wide.doc.inventory.effects.size() == 1 && wide.doc.inventory.effects[0].parameters.size() == kMaxEffectParameters);
    const json wideJson = json::parse(reportJson(wide.doc, wide.report, ReportContext{}));
    CHECK(wideJson["effectMapping"]["entries"][0]["parametersTotal"] == 200 && wideJson["effectMapping"]["entries"][0]["parametersListed"] == 64);
    CHECK(reportText(wide.doc, wide.report, ReportContext{}).find("200 parameters in total, 12 shown here, the report file lists 64") != std::string::npos);

    Document cut;
    std::string error;
    CHECK(!parseDocument("<Composition><RenderPass name=\"e\" type=\"T\" baseType=\"Effect\"><Params><ParamRange name=\"a\" value=", cut, error));
    CHECK(cut.chain.empty() && cut.chainTotal == 0);
    Document notResolume;
    CHECK(!parseDocument("<Other><RenderPass baseType=\"Effect\" type=\"T\"/></Other>", notResolume, error));
    CHECK(notResolume.chain.empty());
    Built empty = buildXml("<Composition/>", false);
    CHECK(empty.doc.chain.empty() && empty.report.chainResults.empty() && empty.report.chainCounts.applied == 0);
    const json emptyJson = json::parse(reportJson(empty.doc, empty.report, ReportContext{}));
    CHECK(emptyJson["effectMapping"]["total"] == 0 && emptyJson["effectMapping"]["entries"].empty());

    Built odd = buildXml("<Composition><Deck><Clip layerIndex=\"0\" columnIndex=\"0\"><VideoTrack><RenderPass name=\"c\"><RenderPass name=\"x\" type=\"Y\" baseType=\"Effect\"/></RenderPass></VideoTrack></Clip></Deck>"
                         "<RenderPass name=\"top\" type=\"Z\" baseType=\"Effect\" dwType=\"Effect\"/></Composition>", false);
    CHECK(odd.doc.chain.size() == 2);
    CHECK(odd.doc.chain[0].scope == kScopeClip && odd.doc.chain[0].clipOrdinal == -1 && !odd.doc.chain[0].wrapped);
    CHECK(odd.doc.chain[1].scope == kScopeComposition && odd.doc.chain[1].wrapped && !odd.doc.chain[1].hasMixer);
    CHECK(odd.report.chainResults[0].outcome == EffectOutcome::Discarded && odd.report.chainResults[1].outcome == EffectOutcome::Unsupported);
    CHECK(chainEffectLine(odd.doc.chain[0], &odd.report.chainResults[0]).find("not in the composition") != std::string::npos);
    CHECK(std::string(effectOutcomeName(EffectOutcome::NoSlot)) == "no effect slot" && std::string(effectOutcomeName(EffectOutcome::PluginMissing)) == "plugin missing");
    CHECK(std::string(paramOutcomeName(ParamOutcome::Clamped)) == "taken over, clamped");
}

void testOldProjectsAndDeterminism() {
    for (const char* name : {kOld, kMade}) {
        const Built plain = buildFile(name, false);
        const Built approximate = buildFile(name, true);
        CHECK(allSlotsEmpty(*plain.comp));
        std::vector<EffectRow> empty;
        Document doc;
        std::string error;
        CHECK(loadDocument(pathText(realFilesDir() / name), doc, error));
        const Built withEmptyTable = buildFrom(std::move(doc), false, &empty);
        CHECK(nvj::compositionToJson(*withEmptyTable.comp) == nvj::compositionToJson(*plain.comp));
        CHECK(withEmptyTable.report.chainCounts.applied == 0);

        ReportContext context;
        context.stamp = "2026-12-03 10:00:00";
        context.sourceFile = "fixed";
        const Built again = buildFile(name, false);
        CHECK(reportJson(plain.doc, plain.report, context) == reportJson(again.doc, again.report, context));
        CHECK(reportText(plain.doc, plain.report, context) == reportText(again.doc, again.report, context));
        const json first = json::parse(reportJson(plain.doc, plain.report, context));
        for (const char* key : {"format", "version", "created", "source", "counts", "classification", "cells", "cellsTotal", "effects", "effectsTotal", "transformsTotal", "fields", "sourceTypes", "notMigrated", "media"}) {
            CHECK(first.contains(key));
        }
        CHECK(first["version"] == 1);
    }
    const Built old = buildFile(kOld, false);
    CHECK(old.report.chainCounts.transformsInserted == old.report.fieldCounts.passesInserted);
    CHECK(old.report.fieldCounts.passesInserted == 4);
    const Built made = buildFile(kMade, false);
    CHECK(made.report.chainCounts.transformsInserted == 0 && made.report.fieldCounts.passesInserted == 0);
}

json goldenJson(const char* name) {
    const Built built = buildFile(name, true);
    return effectsJson(built.doc, built.report);
}

const char* goldenName(const char* file) {
    return std::strcmp(file, kOld) == 0 ? "arena-7.22.4-effects.json" : "arena-7.29.0-effects.json";
}

void testGolden(bool write) {
    for (const char* file : {kOld, kMade}) {
        const json current = goldenJson(file);
        const fs::path golden = goldenFile(goldenName(file));
        if (write) {
            std::error_code ec;
            fs::create_directories(golden.parent_path(), ec);
            std::ofstream out(golden, std::ios::binary);
            out << current.dump(1) << "\n";
            std::printf("golden file written: %s\n", pathText(golden).c_str());
            continue;
        }
        const std::string stored = readFile(golden);
        CHECK(!stored.empty());
        if (stored.empty()) {
            continue;
        }
        json expected;
        try {
            expected = json::parse(stored);
        } catch (const std::exception&) {
            CHECK(false);
            continue;
        }
        if (expected != current) {
            std::fprintf(stderr, "golden file %s differs (run with --write-golden after checking the change):\n%.2000s\n", goldenName(file), json::diff(expected, current).dump(1).c_str());
        }
        CHECK(expected == current);
        for (const auto& entry : expected["entries"]) {
            const bool textEntry = entry["type"] == "TextEffect" || entry["type"] == "TextBlock";
            CHECK(entry["outcome"] != "taken over" || textEntry);
        }
    }
}

}

int main(int argc, char** argv) {
    bool write = false;
    bool print = false;
    for (int i = 1; i < argc; ++i) {
        write = write || std::strcmp(argv[i], "--write-golden") == 0;
        print = print || std::strcmp(argv[i], "--print-tables") == 0;
    }
    if (print) {
        for (const std::string& line : effectTableLines(effectRows())) {
            std::printf("%s\n", line.c_str());
        }
        std::printf("--\n");
        for (const std::string& line : effectSettingLines()) {
            std::printf("%s\n", line.c_str());
        }
        return 0;
    }
    if (write) {
        testGolden(true);
        return 0;
    }
    testRows();
    testDocumentTables();
    testEvidenceGuard();
    testRealFileOld();
    testRealFileMade();
    testSyntheticApplied();
    testApproximateOption();
    testBoundariesAndBadValues();
    testOrderAcrossOwners();
    testCapsAndHostileInput();
    testOldProjectsAndDeterminism();
    testGolden(false);
    return testing::finish();
}
