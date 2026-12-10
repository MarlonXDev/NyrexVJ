#include "check.hpp"

#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "core/resoport_fields.hpp"
#include "core/resoport_mapping.hpp"
#include "core/transform.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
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

fs::path goldenFile() {
    return realFilesDir() / "golden" / "arena-7.22.4-transform-transport.json";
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

struct Built {
    Document doc;
    Report report;
    std::unique_ptr<nvj::Composition> comp;
};

Built buildFrom(Document doc, bool approximate, bool placeholders) {
    Built out;
    out.doc = std::move(doc);
    BuildOptions options;
    options.applyApproximate = approximate;
    if (placeholders) {
        options.placeholderFor = [](const std::string&) { return 9; };
    }
    const std::vector<ResolvedClip> resolved(out.doc.clips.size());
    out.comp = std::make_unique<nvj::Composition>(buildComposition(out.doc, resolved, [](const std::string&) { return 2; }, out.report, options));
    return out;
}

Built buildXml(const std::string& xml, bool approximate, bool placeholders = true) {
    Document doc;
    std::string error;
    CHECK(parseDocument(xml, doc, error));
    return buildFrom(std::move(doc), approximate, placeholders);
}

Built buildFile(const char* name, bool approximate, bool placeholders = true) {
    Document doc;
    std::string error;
    CHECK(loadDocument(pathText(realFilesDir() / name), doc, error));
    return buildFrom(std::move(doc), approximate, placeholders);
}

struct Value {
    std::string name;
    std::string value;
    bool animated = false;
};

std::string paramXml(const Value& item) {
    const std::string fallback = item.name == "Scale" ? "100" : "0";
    return "<ParamRange name=\"" + item.name + "\" T=\"DOUBLE\" default=\"" + fallback + "\" value=\"" + item.value + "\">" +
           (item.animated ? "<PhaseSourceTimeline name=\"PhaseSourceTimeline\" />" : "<PhaseSourceStatic name=\"PhaseSourceStatic\" />") + "</ParamRange>";
}

std::string paramsXml(const std::vector<Value>& values) {
    std::string out = "<Params name=\"Params\">";
    for (const Value& item : values) {
        out += paramXml(item);
    }
    return out + "</Params>";
}

std::string builtIn(const std::vector<Value>& values) {
    return "<RenderPass name=\"Transform\" type=\"TransformEffect\" baseType=\"Effect\">" + paramsXml(values) + "</RenderPass>";
}

std::string inserted(const std::vector<Value>& values) {
    return "<RenderPass name=\"Transform\" type=\"DryWetEffect\" baseType=\"DryWetEffect\"><RenderPass name=\"Transform\" type=\"TransformEffect\" baseType=\"Effect\" dwType=\"Effect\">" +
           paramsXml(values) + "</RenderPass></RenderPass>";
}

std::string chain(const std::string& passes) {
    return "<RenderPass name=\"RenderPassChain\">" + passes + "</RenderPass>";
}

std::string transportXml(bool tempoSynced, const std::string& startStop) {
    std::string out = "<Transport name=\"Transport\"><Params name=\"Params\"><ParamRange name=\"Position\" T=\"DOUBLE\" default=\"0\" value=\"5\">"
                      "<DurationSource name=\"DurationSource\" defaultDuration=\"8b\" />"
                      "<PhaseSourceTransportTimeline name=\"PhaseSourceTransportTimeline\"><Params name=\"Params\">"
                      "<ParamRange name=\"Max Distance\" T=\"DOUBLE\" default=\"8\" value=\"2\"><PhaseSourceStatic name=\"PhaseSourceStatic\" /></ParamRange>";
    out += std::string("<Param name=\"DurationIsScalable\" T=\"BOOL\" default=\"1\" value=\"1\" /><Param name=\"TempoSynced\" T=\"BOOL\" default=\"0\" value=\"") + (tempoSynced ? "1" : "0") + "\" />";
    out += "</Params></PhaseSourceTransportTimeline><ValueRange name=\"minMax\" min=\"0\" max=\"4000\" />" + startStop + "</ParamRange></Params></Transport>";
    return out;
}

std::string clipXml(int layer, int column, const std::string& name, const std::string& passes, const std::string& transport = "", const std::string& type = "0") {
    return "<Clip name=\"Clip\" layerIndex=\"" + std::to_string(layer) + "\" columnIndex=\"" + std::to_string(column) + "\">"
           "<Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"" + name + "\" /><ParamChoice name=\"TransportType\" default=\"0\" value=\"" + type + "\" storeChoices=\"0\" /></Params>" +
           transport +
           "<VideoTrack name=\"VideoTrack\"><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\gone\\" + name + ".mp4\" /></PrimarySource>" + (passes.empty() ? "" : chain(passes)) + "</VideoTrack></Clip>";
}

std::string layerXml(int index, int group, const std::string& passes) {
    return "<Layer name=\"Layer\" layerIndex=\"" + std::to_string(index) + "\"" + (group >= 0 ? " layerGroup=\"" + std::to_string(group) + "\"" : std::string()) +
           "><VideoTrack name=\"VideoTrack\">" + (passes.empty() ? "" : chain(passes)) + "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>";
}

std::string groupXml(const std::string& passes) {
    return "<Group name=\"Group\" uniqueId=\"50\"><VideoTrack name=\"VideoTrack\">" + (passes.empty() ? "" : chain(passes)) +
           "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Group>";
}

std::string deckXml(const std::string& name, const std::string& clips) {
    return "<Deck name=\"Deck\" uniqueId=\"10\"><Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"" + name + "\" /></Params>" + clips + "</Deck>";
}

std::string compositionXml(const std::string& body, int width = 1000, int decks = 2) {
    return "<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"Synthetic\" numDecks=\"" + std::to_string(decks) + "\" numLayers=\"5\" numColumns=\"9\">"
           "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />"
           "<CompositionInfo name=\"Synthetic\" width=\"" + std::to_string(width) + "\" height=\"500\" />" + body + "</Composition>";
}

std::string compositionPass(const std::string& passes) {
    return "<VideoTrack name=\"VideoTrack\">" + chain(passes) + "</VideoTrack>";
}

const FieldResult* findField(const Report& report, unsigned scope, const std::string& id, int layer = -2, int column = -2) {
    for (const FieldResult& item : report.fields) {
        if (item.scope == scope && item.id == id && (layer == -2 || item.layer == layer) && (column == -2 || item.column == column)) {
            return &item;
        }
    }
    return nullptr;
}

const ScopeFields* findScope(const Document& doc, unsigned scope, int layer = -1, int column = -1, int group = -1) {
    for (const ScopeFields& item : doc.fields) {
        if (item.scope == scope && item.layer == layer && item.column == column && item.group == group) {
            return &item;
        }
    }
    return nullptr;
}

bool near(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

bool nearF(float a, float b) {
    return std::fabs(a - b) < 1e-6f;
}

void testMappingRules() {
    const std::vector<MappingRow>& rows = mappingRows();
    CHECK(rows.size() == 23);
    std::set<std::string> ids;
    int approximate = 0;
    int exact = 0;
    int absent = 0;
    for (const MappingRow& row : rows) {
        CHECK(ids.insert(row.id).second);
        CHECK(row.reason[0] != '\0');
        CHECK(row.unit[0] != '\0' && row.target[0] != '\0' && row.xmlPath[0] != '\0');
        CHECK(row.scopes != 0 && (row.scopes & ~kScopeAll) == 0);
        const std::string evidence = row.evidence;
        const bool none = evidence == "none";
        if (none) {
            ++absent;
            CHECK(row.xmlName[0] == '\0');
            CHECK(row.accuracy == MapAccuracy::NotSupported);
        } else {
            CHECK(row.xmlName[0] != '\0');
            CHECK(parseEvidence(evidence).valid);
        }
        approximate += row.accuracy == MapAccuracy::Approximate ? 1 : 0;
        exact += row.accuracy == MapAccuracy::Exact ? 1 : 0;
    }
    CHECK(approximate == 3 && exact == 1 && absent == 8);
    CHECK(mappingRow("transform.position_x").accuracy == MapAccuracy::Approximate);
    CHECK(mappingRow("transform.scale").accuracy == MapAccuracy::Approximate);
    CHECK(mappingRow("mixer.opacity").accuracy == MapAccuracy::Exact);
    CHECK(mappingRow("mixer.blend").accuracy == MapAccuracy::Approximate);

    const char* unverified[] = {"transform.position_y", "transform.rotation_z", "transform.anchor_x", "transform.anchor_y", "transform.anchor_z", "transform.inserted", "transform.fit",
                                "transport.type", "transport.start_stop", "transport.range", "transport.tempo_synced", "transport.duration_scalable", "transport.loop", "transport.speed",
                                "transport.reverse", "transport.quantize", "transport.trigger", "clip.opacity", "clip.blend"};
    for (const char* id : unverified) {
        const MappingRow& row = mappingRow(id);
        CHECK(std::strcmp(row.id, id) == 0);
        CHECK(row.accuracy == MapAccuracy::NotSupported);
    }
    CHECK(std::string(accuracyName(MapAccuracy::Exact)) == "exact");
    CHECK(std::string(accuracyName(MapAccuracy::Approximate)) == "approximate");
    CHECK(std::string(accuracyName(MapAccuracy::NotSupported)) == "not supported");
    CHECK(scopeNames(kScopeClip) == "clip");
    CHECK(scopeNames(kScopeLayer | kScopeGroup) == "layer group, layer");
    CHECK(scopeNames(kScopeAll) == "composition, layer group, layer, clip");

    CHECK(parseEvidence("7.22.4:40").valid && parseEvidence("7.22.4:40").line == 40 && parseEvidence("7.22.4:40").file == "7.22.4");
    CHECK(!parseEvidence("7.22.4").valid && !parseEvidence("7.22.4:0").valid && !parseEvidence("7.22.4:12x").valid && !parseEvidence(":5").valid && !parseEvidence("none").valid && !parseEvidence("7.22.4:").valid);
    CHECK(std::string(evidenceFileName("7.22.4")) == kOld);
    CHECK(std::string(evidenceFileName("7.29.0")) == kMade);
    CHECK(std::string(evidenceFileName("9.9.9")).empty());
    CHECK(mappingTableLines().size() == rows.size());
}

void testDocumentTable() {
    const std::string text = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT_MAPPING.md");
    CHECK(!text.empty());
    const std::vector<std::string> pageRows = tableRows(text, "<!-- mapping:begin -->", "<!-- mapping:end -->");
    const std::vector<std::string> codeRows = mappingTableLines();
    CHECK(pageRows.size() == codeRows.size());
    for (size_t i = 0; i < codeRows.size() && i < pageRows.size(); ++i) {
        if (pageRows[i] != codeRows[i]) {
            std::fprintf(stderr, "mapping row %zu differs:\n  page: %s\n  code: %s\n", i, pageRows[i].c_str(), codeRows[i].c_str());
        }
        CHECK(pageRows[i] == codeRows[i]);
    }
    CHECK(text.find("17 transform passes. 13 are built in, 4 are inserted into an effect list. 11 of the built-in passes have values; 2 have none. 54 values are listed, 7 more equal their default.") != std::string::npos);
    CHECK(text.find("14 transform passes, all built in, none with a value.") != std::string::npos);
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

void collectClipNames(const XmlDocument& xml, int node, std::vector<std::string>& names, int& mixersWithMode) {
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        const XmlNode& item = xml.nodes[static_cast<size_t>(child)];
        if (item.tag == "PrimarySource" || item.tag == "PreloadData" || item.tag == "RenderPass" || item.tag == "ClipView") {
            continue;
        }
        const std::string* name = item.attribute("name");
        if (name != nullptr) {
            names.push_back(*name);
        }
        if (item.tag == "ChoosableMixer") {
            for (int inner : item.children) {
                mixersWithMode += xml.nodes[static_cast<size_t>(inner)].tag == "RenderPass" ? 1 : 0;
            }
        }
        collectClipNames(xml, child, names, mixersWithMode);
    }
}

void testEvidenceGuard() {
    const std::map<std::string, std::vector<std::string>> files = fixtureLines();
    CHECK(files.at("7.22.4").size() > 1000 && files.at("7.29.0").size() > 30);
    int checked = 0;
    for (const MappingRow& row : mappingRows()) {
        const std::string evidence = row.evidence;
        if (evidence == "none") {
            continue;
        }
        const EvidenceSpot spot = parseEvidence(evidence);
        CHECK(spot.valid);
        const auto found = files.find(spot.file);
        CHECK(found != files.end());
        if (found == files.end() || !spot.valid) {
            continue;
        }
        CHECK(spot.line >= 1 && static_cast<size_t>(spot.line) <= found->second.size());
        if (spot.line < 1 || static_cast<size_t>(spot.line) > found->second.size()) {
            continue;
        }
        const std::string& line = found->second[static_cast<size_t>(spot.line - 1)];
        const std::string name = row.xmlName;
        const bool asValue = line.find("name=\"" + name + "\"") != std::string::npos;
        const bool asAttribute = line.find(" " + name + "=\"") != std::string::npos;
        if (!asValue && !asAttribute) {
            std::fprintf(stderr, "row %s cites %s:%d, which does not hold the name \"%s\":\n  %s\n", row.id, spot.file.c_str(), spot.line, name.c_str(), line.c_str());
        }
        CHECK(asValue || asAttribute);
        const std::string tag = lastTag(row.xmlPath);
        if (!tag.empty()) {
            const bool hasTag = line.find("<" + tag + " ") != std::string::npos;
            if (!hasTag) {
                std::fprintf(stderr, "row %s cites %s:%d, which holds no <%s> element:\n  %s\n", row.id, spot.file.c_str(), spot.line, tag.c_str(), line.c_str());
            }
            CHECK(hasTag);
        }
        ++checked;
    }
    CHECK(checked == 15);

    const std::map<std::string, std::vector<std::string>> forbidden = {
        {"transport.loop", {"Loop", "Looping", "Loop Mode"}},
        {"transport.speed", {"Speed"}},
        {"transport.reverse", {"Reverse", "Direction"}},
        {"transport.quantize", {"Quantize", "Launch Quantize"}},
        {"transport.trigger", {"Trigger", "Trigger Style"}},
        {"transform.fit", {"Fit", "Fit Mode"}},
        {"clip.opacity", {"Opacity"}},
        {"clip.blend", {"Blend Mode"}},
    };
    int absentRows = 0;
    for (const MappingRow& row : mappingRows()) {
        absentRows += std::string(row.evidence) == "none" ? 1 : 0;
        if (std::string(row.evidence) == "none") {
            CHECK(forbidden.count(row.id) == 1);
        }
    }
    CHECK(static_cast<size_t>(absentRows) == forbidden.size());

    int clipsLooked = 0;
    for (const char* file : {kOld, kMade}) {
        XmlDocument xml;
        std::string error;
        CHECK(parseXml(readFile(realFilesDir() / file), xml, error));
        for (size_t i = 0; i < xml.nodes.size(); ++i) {
            if (xml.nodes[i].tag != "Clip") {
                continue;
            }
            std::vector<std::string> names;
            int mixersWithMode = 0;
            collectClipNames(xml, static_cast<int>(i), names, mixersWithMode);
            ++clipsLooked;
            CHECK(mixersWithMode == 0);
            for (const auto& entry : forbidden) {
                for (const std::string& bad : entry.second) {
                    const bool present = std::find(names.begin(), names.end(), bad) != names.end();
                    if (present) {
                        std::fprintf(stderr, "row %s says the files have no field, but a clip in %s holds \"%s\"\n", entry.first.c_str(), file, bad.c_str());
                    }
                    CHECK(!present);
                }
            }
        }
    }
    CHECK(clipsLooked == 27 + 13);
}

void testRealFileOld() {
    Built off = buildFile(kOld, false);
    const Document& doc = off.doc;
    const Report& report = off.report;
    CHECK(doc.inventory.unreadNodes == 704 && doc.inventory.nodes == 786);
    CHECK(doc.inventory.transformsTotal == 17);
    CHECK(doc.fields.size() == 13);

    const ScopeFields* master = findScope(doc, kScopeComposition);
    CHECK(master != nullptr);
    if (master != nullptr) {
        CHECK(master->builtinPasses == 1 && master->insertedPasses == 1);
        CHECK(master->transform.positionX.present && near(master->transform.positionX.value, 96.0078125));
        CHECK(master->transform.positionY.present && near(master->transform.positionY.value, 101.921875));
        CHECK(master->transform.anchorX.present && near(master->transform.anchorX.value, -36.75390625));
        CHECK(master->transform.anchorY.present && near(master->transform.anchorY.value, -62.01171875));
        CHECK(master->transform.anchorZ.present && near(master->transform.anchorZ.value, -22.0078125));
        CHECK(!master->transform.scale.present && !master->transform.rotationZ.present);
    }
    const ScopeFields* group = findScope(doc, kScopeGroup, -1, -1, 0);
    CHECK(group != nullptr);
    if (group != nullptr) {
        CHECK(near(group->transform.positionX.value, 100.0) && near(group->transform.positionY.value, 100.0));
        CHECK(near(group->transform.anchorX.value, -100.0) && near(group->transform.anchorY.value, -100.0));
        CHECK(group->insertedPasses == 1);
    }
    const ScopeFields* layer = findScope(doc, kScopeLayer, 0);
    CHECK(layer != nullptr);
    if (layer != nullptr) {
        CHECK(near(layer->transform.positionX.value, -98.296875) && !layer->transform.positionY.present);
        CHECK(near(layer->transform.anchorX.value, -100.0) && near(layer->transform.anchorZ.value, -100.0));
    }
    const ScopeFields* first = nullptr;
    const ScopeFields* second = nullptr;
    for (const ScopeFields& item : doc.fields) {
        if (item.scope == kScopeClip && item.deck == 0 && item.layer == 0 && item.column == 0) {
            first = &item;
        }
        if (item.scope == kScopeClip && item.deck == 0 && item.layer == 0 && item.column == 1) {
            second = &item;
        }
    }
    CHECK(first != nullptr && second != nullptr);
    if (first != nullptr) {
        CHECK(near(first->transform.positionX.value, 600.0) && near(first->transform.scale.value, 50.0));
        CHECK(near(first->transform.anchorX.value, -600.0) && near(first->transform.anchorY.value, -600.0));
        CHECK(first->transport.present && first->transport.type.present && near(first->transport.type.value, 1.0));
        CHECK(near(first->transport.tempoSynced.value, 1.0) && near(first->transport.durationScalable.value, 0.0));
        CHECK(first->transport.rangeMin.present && near(first->transport.rangeMax.value, 4000.0));
        CHECK(!first->transport.startMin.present);
    }
    if (second != nullptr) {
        CHECK(near(second->transform.positionX.value, -1000.0) && near(second->transform.positionY.value, 300.0) && near(second->transform.scale.value, 75.0));
        CHECK(second->transport.startMin.present && near(second->transport.startMin.value, 2022.0959595959600392) && near(second->transport.startMax.value, 4000.0));
        CHECK(!second->transport.tempoSynced.present);
    }
    int transportScopes = 0;
    int withType = 0;
    int withRange = 0;
    int withStart = 0;
    int withTempo = 0;
    int withDuration = 0;
    for (const ScopeFields& item : doc.fields) {
        if (item.scope == kScopeClip && item.transport.present) {
            ++transportScopes;
            withType += item.transport.type.present ? 1 : 0;
            withRange += item.transport.rangeMin.present ? 1 : 0;
            withStart += item.transport.startMin.present ? 1 : 0;
            withTempo += item.transport.tempoSynced.present ? 1 : 0;
            withDuration += item.transport.durationScalable.present ? 1 : 0;
        }
        CHECK(item.invalid.empty());
    }
    CHECK(transportScopes == 8 && withType == 8 && withRange == 8 && withStart == 1 && withTempo == 1 && withDuration == 1);

    const FieldCounts& c = report.fieldCounts;
    CHECK(c.passesBuiltin == 13 && c.passesInserted == 4 && c.passesEmpty == 2 && c.passesUnattached == 0);
    CHECK(c.neutral == 7 && c.invalid == 0 && c.animated == 0 && c.clamped == 0);
    CHECK(report.fieldsTotal == 54 && report.fields.size() == 54);
    CHECK(c.applied == 0 && !report.approximateRequested);
    CHECK(c.switchedOff > 0 && c.heldBack == 0);
    CHECK(c.unsupportedTransform + c.unsupportedTransport + c.notApplied + c.discarded + c.applied + c.invalid == 50);
    CHECK(c.unsupportedTransform == 22 && c.unsupportedTransport == 4 && c.notApplied == 10 && c.discarded == 14);
    CHECK(report.clipsMissing == 4 && report.placeholders == 4);

    const FieldResult* positionX = findField(report, kScopeComposition, "transform.position_x");
    CHECK(positionX != nullptr && positionX->outcome == FieldOutcome::NotApplied && positionX->accuracy == MapAccuracy::Approximate);
    CHECK(positionX != nullptr && positionX->reason == "approximate values are switched off");
    const FieldResult* positionY = findField(report, kScopeComposition, "transform.position_y");
    CHECK(positionY != nullptr && positionY->outcome == FieldOutcome::Unsupported && positionY->accuracy == MapAccuracy::NotSupported);
    const FieldResult* insertedPass = findField(report, kScopeComposition, "transform.inserted");
    CHECK(insertedPass != nullptr && insertedPass->value == "1 pass" && insertedPass->outcome == FieldOutcome::Unsupported);
    const FieldResult* tempo = findField(report, kScopeClip, "transport.tempo_synced");
    CHECK(tempo != nullptr && tempo->outcome == FieldOutcome::Unsupported && tempo->value == "1");
    const FieldResult* placedType = findField(report, kScopeClip, "transport.type", 0, 0);
    CHECK(placedType != nullptr && placedType->value == "1" && placedType->outcome == FieldOutcome::Unsupported);
    const FieldResult* startStop = findField(report, kScopeClip, "transport.start_stop");
    CHECK(startStop != nullptr && startStop->value == "start 2022.09596, stop 4000, range 0 to 4000" && startStop->outcome == FieldOutcome::Unsupported);

    for (int d = 0; d < nvj::kDeckCount; ++d) {
        const nvj::DeckData& deck = off.comp->decks[static_cast<size_t>(d)];
        CHECK(nvj::transformIsDefault(deck.master.transform));
        for (const nvj::LayerGroup& item : deck.groups) {
            CHECK(nvj::transformIsDefault(item.transform));
        }
        for (const nvj::Layer& item : deck.layers) {
            CHECK(nvj::transformIsDefault(item.transform));
            for (const nvj::Transform& cell : item.clipTransform) {
                CHECK(nvj::transformIsDefault(cell));
            }
        }
    }

    Built on = buildFile(kOld, true);
    CHECK(on.report.approximateRequested && on.report.fieldCounts.applied == 0);
    CHECK(on.report.fieldCounts.switchedOff == 0 && on.report.fieldCounts.heldBack == off.report.fieldCounts.switchedOff);
    CHECK(on.report.fieldCounts.notApplied > off.report.fieldCounts.notApplied - 1);
    const auto withoutEffects = [](const nvj::Composition& source) {
        auto copy = std::make_unique<nvj::Composition>(source);
        const auto clear = [](std::array<nvj::EffectSlot, nvj::kEffectSlots>& fx) { fx = {}; };
        clear(copy->master.fx);
        for (nvj::LayerGroup& group : copy->groups) {
            clear(group.fx);
        }
        for (nvj::Layer& layer : copy->layers) {
            clear(layer.fx);
        }
        for (nvj::DeckData& deck : copy->decks) {
            clear(deck.master.fx);
            for (nvj::LayerGroup& group : deck.groups) {
                clear(group.fx);
            }
            for (nvj::Layer& layer : deck.layers) {
                clear(layer.fx);
            }
        }
        return nvj::compositionToJson(*copy);
    };
    CHECK(withoutEffects(*on.comp) == withoutEffects(*off.comp));
    const FieldResult* blockedX = findField(on.report, kScopeComposition, "transform.position_x");
    CHECK(blockedX != nullptr && blockedX->outcome == FieldOutcome::NotApplied && blockedX->reason.find("Position Y, rotation or an anchor") != std::string::npos);

    const Built none = buildFile(kOld, false, false);
    CHECK(none.report.placeholders == 0 && none.report.fieldsTotal == 54);
    CHECK(none.report.fieldCounts.discarded == 37);
    const FieldResult* lostTempo = findField(none.report, kScopeClip, "transport.tempo_synced");
    CHECK(lostTempo != nullptr && lostTempo->outcome == FieldOutcome::Discarded && lostTempo->reason == "the clip is not in the composition, so its values have nothing to act on");
    CHECK(withoutEffects(*none.comp) == withoutEffects(*buildFile(kOld, true, false).comp));

    const std::vector<Classification> classes = classify(doc, report);
    int noField = 0;
    int insertedClass = 0;
    int unsupported = 0;
    for (const Classification& item : classes) {
        if (item.object.rfind("settings that have no field", 0) == 0) {
            noField = item.count;
        }
        if (item.object == "transform passes inserted into the effect list") {
            insertedClass = item.count;
            CHECK(item.fidelity == Fidelity::NotSupported);
        }
        if (item.object == "transform values (Position Y, rotation, anchor)") {
            unsupported = item.count;
        }
        CHECK(item.object != "transform values (Position X and scale)" || item.fidelity != Fidelity::Approximate);
    }
    CHECK(noField == 8 && insertedClass == 4 && unsupported == report.fieldCounts.unsupportedTransform);

    const std::string text = reportText(doc, report, ReportContext{});
    CHECK(text.find("Transform and transport values (54 found, 54 listed, approximate values switched off)") != std::string::npos);
    CHECK(text.find("composition: Position X = 96.0078125 px, approximate, not taken over (approximate values are switched off)") != std::string::npos);
    CHECK(text.find("Neutral values (equal to the default of the file): 7. Transform passes: 13 built in, 4 inserted into the effect list, 2 without values") != std::string::npos);
    CHECK(text.find("No field in the files, so nothing was read or guessed: transform.fit, transport.loop, transport.speed, transport.reverse, transport.quantize, transport.trigger, clip.opacity, clip.blend") != std::string::npos);

    const json parsed = json::parse(reportJson(doc, report, ReportContext{}));
    CHECK(parsed["version"] == 1);
    CHECK(parsed.contains("fields") && parsed["fields"]["total"] == 54 && parsed["fields"]["counts"]["passesInserted"] == 4);
    CHECK(parsed["fields"]["notInFiles"].size() == 8);
    CHECK(parsed["fields"]["counts"]["switchedOff"] == report.fieldCounts.switchedOff && parsed["fields"]["counts"]["heldBack"] == 0);
    for (const FieldResult& item : report.fields) {
        CHECK(text.find("- " + fieldLine(item) + "\n") != std::string::npos);
    }
    CHECK(parsed.contains("counts") && parsed.contains("classification") && parsed.contains("cells") && parsed.contains("effects"));
}

void testRealFileMade() {
    const Built built = buildFile(kMade, true);
    CHECK(built.doc.inventory.transformsTotal == 14);
    CHECK(built.report.fieldsTotal == 0 && built.report.fields.empty());
    CHECK(built.report.fieldCounts.passesBuiltin == 14 && built.report.fieldCounts.passesInserted == 0 && built.report.fieldCounts.passesEmpty == 14);
    CHECK(built.report.fieldCounts.applied == 0 && built.report.fieldCounts.neutral == 0);
    for (const ScopeFields& item : built.doc.fields) {
        CHECK(!item.transport.present && !item.transform.positionX.present && !item.transform.scale.present);
    }
    const std::vector<Classification> classes = classify(built.doc, built.report);
    for (const Classification& item : classes) {
        CHECK(item.object.rfind("transform values", 0) != 0);
        CHECK(item.object.rfind("clip transport values", 0) != 0);
    }
}

void testSyntheticApplied() {
    const std::string xml = compositionXml(
        compositionPass(builtIn({{"Position X", "250"}}) + inserted({{"Position X", "999"}, {"Rotation Z", "30"}})) +
        groupXml(builtIn({{"Scale", "50"}})) +
        layerXml(0, 0, builtIn({{"Position X", "100"}, {"Scale", "200"}})) +
        layerXml(1, -1, builtIn({{"Position X", "100"}, {"Position Y", "10"}})) +
        layerXml(2, -1, builtIn({{"Scale", "150", true}}) + builtIn({{"Scale", "300"}})) +
        layerXml(3, -1, builtIn({{"Position X", "abc"}, {"Scale", "nan"}})) +
        layerXml(8, -1, builtIn({{"Position X", "300"}})) +
        deckXml("One",
                clipXml(1, 2, "mid", builtIn({{"Position X", "-500"}, {"Scale", "1000"}}), transportXml(true, "<ValueRange name=\"startStop\" min=\"100\" max=\"3000\" />"), "1") +
                clipXml(0, 0, "edge", builtIn({{"Position X", "100000"}, {"Scale", "1"}})) +
                clipXml(2, 1, "zero", builtIn({{"Scale", "0"}})) +
                clipXml(3, 17, "beyond", builtIn({{"Position X", "400"}}))) +
        deckXml("Two", clipXml(2, 3, "other", builtIn({{"Scale", "400"}}))));

    Built off = buildXml(xml, false);
    CHECK(off.report.fieldsTotal > 0 && off.report.fieldCounts.applied == 0);
    CHECK(off.report.fieldCounts.switchedOff == 11 && off.report.fieldCounts.heldBack == 0);
    CHECK(nvj::compositionToJson(*off.comp) == nvj::compositionToJson(*buildXml(xml, false, true).comp));
    for (int d = 0; d < 2; ++d) {
        CHECK(nvj::transformIsDefault(off.comp->decks[static_cast<size_t>(d)].master.transform));
        CHECK(nvj::transformIsDefault(off.comp->decks[static_cast<size_t>(d)].layers[0].transform));
        CHECK(nvj::transformIsDefault(off.comp->decks[static_cast<size_t>(d)].layers[0].clipTransform[0]));
    }
    CHECK(nvj::transformIsDefault(off.comp->decks[0].layers[1].clipTransform[2]));

    Built on = buildXml(xml, true);
    const Report& report = on.report;
    const FieldCounts& c = report.fieldCounts;
    CHECK(report.approximateRequested);

    for (int d = 0; d < 2; ++d) {
        const nvj::DeckData& deck = on.comp->decks[static_cast<size_t>(d)];
        CHECK(nearF(deck.master.transform.x, 0.25f) && nearF(deck.master.transform.scaleX, 1.0f) && deck.master.transform.y == 0.0f && deck.master.transform.rotation == 0.0f);
        CHECK(nearF(deck.groups[0].transform.scaleX, 0.5f) && nearF(deck.groups[0].transform.scaleY, 0.5f) && deck.groups[0].transform.x == 0.0f);
        CHECK(nvj::transformIsDefault(deck.groups[1].transform));
        CHECK(nearF(deck.layers[0].transform.x, 0.1f) && nearF(deck.layers[0].transform.scaleX, 2.0f) && nearF(deck.layers[0].transform.scaleY, 2.0f));
        CHECK(nvj::transformIsDefault(deck.layers[1].transform));
        CHECK(nvj::transformIsDefault(deck.layers[2].transform));
        CHECK(nvj::transformIsDefault(deck.layers[3].transform));
    }
    CHECK(nearF(on.comp->master.transform.x, 0.25f) && nearF(on.comp->layers[0].transform.x, 0.1f));

    const nvj::Layer& clipLayer = on.comp->decks[0].layers[1];
    CHECK(nearF(clipLayer.clipTransform[2].x, -0.5f) && nearF(clipLayer.clipTransform[2].scaleX, 8.0f) && nearF(clipLayer.clipTransform[2].scaleY, 8.0f));
    const nvj::Layer& edgeLayer = on.comp->decks[0].layers[0];
    CHECK(nearF(edgeLayer.clipTransform[0].x, nvj::kTransformMaxShift) && nearF(edgeLayer.clipTransform[0].scaleX, nvj::kTransformMinScale));
    CHECK(nvj::transformIsDefault(on.comp->decks[0].layers[2].clipTransform[1]));
    CHECK(nearF(on.comp->decks[1].layers[2].clipTransform[3].scaleX, 4.0f));
    CHECK(nvj::transformIsDefault(on.comp->decks[0].layers[3].clipTransform[7]));
    for (int column = 0; column < nvj::kColumnCount; ++column) {
        if (column != 2) {
            CHECK(nvj::transformIsDefault(clipLayer.clipTransform[static_cast<size_t>(column)]));
        }
    }

    CHECK(c.applied == 9);
    CHECK(c.heldBack == 1 && c.switchedOff == 0);
    CHECK(c.clamped == 3);
    CHECK(c.animated == 1);
    CHECK(c.invalid == 2);
    CHECK(c.passesInserted == 1);
    CHECK(c.passesBuiltin == 13);

    const FieldResult* master = findField(report, kScopeComposition, "transform.position_x");
    CHECK(master != nullptr && master->outcome == FieldOutcome::Applied && master->target == "x = 0.25" && master->value == "250 px" && master->accuracy == MapAccuracy::Approximate);
    const FieldResult* clamped = findField(report, kScopeClip, "transform.position_x", 0, 0);
    CHECK(clamped != nullptr && clamped->outcome == FieldOutcome::Applied && clamped->target == "x = 2" && clamped->reason.find("clamped") != std::string::npos);
    const FieldResult* bigScale = findField(report, kScopeClip, "transform.scale", 1, 2);
    CHECK(bigScale != nullptr && bigScale->target == "scale = 8" && bigScale->reason.find("clamped") != std::string::npos);
    const FieldResult* zero = findField(report, kScopeClip, "transform.scale", 2, 1);
    CHECK(zero != nullptr && zero->outcome == FieldOutcome::NotApplied && zero->reason == "a scale of zero or below is not taken over");
    const FieldResult* blocked = findField(report, kScopeLayer, "transform.position_x", 1);
    CHECK(blocked != nullptr && blocked->outcome == FieldOutcome::NotApplied && blocked->reason.find("Position Y, rotation or an anchor") != std::string::npos);
    const FieldResult* sign = findField(report, kScopeLayer, "transform.position_y", 1);
    CHECK(sign != nullptr && sign->outcome == FieldOutcome::Unsupported);
    const FieldResult* animated = findField(report, kScopeLayer, "transform.scale", 2);
    CHECK(animated != nullptr && animated->outcome == FieldOutcome::NotApplied && animated->reason.find("animated") != std::string::npos);
    const FieldResult* invalid = findField(report, kScopeLayer, "transform.position_x", 3);
    CHECK(invalid != nullptr && invalid->outcome == FieldOutcome::NotApplied && invalid->value == "not a number");
    const FieldResult* outsideLayer = findField(report, kScopeLayer, "transform.position_x", 8);
    CHECK(outsideLayer != nullptr && outsideLayer->outcome == FieldOutcome::Discarded);
    const FieldResult* outsideClip = findField(report, kScopeClip, "transform.position_x", 3, 17);
    CHECK(outsideClip != nullptr && outsideClip->outcome == FieldOutcome::Discarded);
    const FieldResult* rotation = findField(report, kScopeComposition, "transform.rotation_z");
    CHECK(rotation == nullptr);
    const FieldResult* insertedPass = findField(report, kScopeComposition, "transform.inserted");
    CHECK(insertedPass != nullptr && insertedPass->outcome == FieldOutcome::Unsupported);
    const FieldResult* transportType = findField(report, kScopeClip, "transport.type", 1, 2);
    CHECK(transportType != nullptr && transportType->outcome == FieldOutcome::Unsupported && transportType->value == "1");
    const FieldResult* transportStart = findField(report, kScopeClip, "transport.start_stop", 1, 2);
    CHECK(transportStart != nullptr && transportStart->outcome == FieldOutcome::Unsupported && transportStart->value == "start 100, stop 3000, range 0 to 4000");
    const FieldResult* sync = findField(report, kScopeClip, "transport.tempo_synced", 1, 2);
    CHECK(sync != nullptr && sync->outcome == FieldOutcome::Unsupported && sync->value == "1");
    CHECK(findField(report, kScopeClip, "transport.duration_scalable", 1, 2) == nullptr);

    const ScopeFields* second = findScope(on.doc, kScopeLayer, 2);
    CHECK(second != nullptr && second->builtinPasses == 2 && near(second->transform.scale.value, 150.0) && second->transform.scale.animated);

    const ScopeFields* master2 = findScope(on.doc, kScopeComposition);
    CHECK(master2 != nullptr && near(master2->transform.positionX.value, 250.0) && !master2->transform.rotationZ.present);

    const std::vector<Classification> classes = classify(on.doc, report);
    bool takenNote = false;
    bool heldNote = false;
    for (const Classification& item : classes) {
        if (item.object == "transform values (Position X and scale)" && item.fidelity == Fidelity::Approximate) {
            takenNote = item.count == c.applied;
        }
        if (item.object == "transform values (Position X and scale)" && item.fidelity == Fidelity::NotSupported) {
            heldNote = item.count == c.notApplied;
        }
    }
    CHECK(takenNote && heldNote);

    std::string error;
    const auto loaded = std::make_unique<nvj::Composition>();
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(*on.comp), *loaded, error));
    CHECK(nearF(loaded->master.transform.x, 0.25f) && nearF(loaded->layers[0].transform.scaleX, 2.0f));
    CHECK(nearF(loaded->decks[1].layers[2].clipTransform[3].scaleX, 4.0f));
}

void testTransportOnlyAndNeutral() {
    const std::string xml = compositionXml(
        layerXml(0, -1, builtIn({{"Position X", "0"}, {"Scale", "100"}, {"Rotation Z", "0"}})) +
        deckXml("One",
                clipXml(0, 0, "plain", builtIn({{"Position X", "0"}}), transportXml(false, "<ValueRange name=\"startStop\" min=\"0\" max=\"4000\" />")) +
                clipXml(0, 1, "synced", "", transportXml(true, ""))));
    const Built built = buildXml(xml, true);
    const FieldCounts& c = built.report.fieldCounts;
    CHECK(c.applied == 0 && c.notApplied == 0 && c.unsupportedTransform == 0);
    CHECK(c.neutral == 10);
    CHECK(c.unsupportedTransport == 1);
    CHECK(built.report.fieldsTotal == 1);
    const FieldResult* sync = findField(built.report, kScopeClip, "transport.tempo_synced", 0, 1);
    CHECK(sync != nullptr && sync->outcome == FieldOutcome::Unsupported);
    CHECK(c.passesBuiltin == 2 && c.passesEmpty == 0);
}

void testInventedNamesAreNotRead() {
    const std::string xml = compositionXml(
        layerXml(0, -1, builtIn({{"Position Z", "50"}, {"Rotation X", "20"}, {"Rotation Y", "10"}, {"Opacity", "0.5"}, {"Scale X", "300"}, {"Position x", "70"}, {"Anchor", "9"}, {"Scale", "250"}})) +
        deckXml("One", clipXml(0, 0, "loops", "", "<Transport name=\"Transport\"><Params name=\"Params\"><ParamRange name=\"Position\" T=\"DOUBLE\" default=\"0\" value=\"1\">"
                                                 "<PhaseSourceTransportTimeline name=\"PhaseSourceTransportTimeline\"><Params name=\"Params\">"
                                                 "<Param name=\"Loop\" T=\"BOOL\" default=\"0\" value=\"1\" /><Param name=\"Speed\" T=\"DOUBLE\" default=\"1\" value=\"2\" /><Param name=\"Reverse\" T=\"BOOL\" default=\"0\" value=\"1\" />"
                                                 "<Param name=\"Quantize\" T=\"BOOL\" default=\"0\" value=\"1\" /><Param name=\"Trigger\" T=\"BOOL\" default=\"0\" value=\"1\" />"
                                                 "</Params></PhaseSourceTransportTimeline></ParamRange></Params></Transport>")));
    const Built built = buildXml(xml, true);
    const ScopeFields* layer = findScope(built.doc, kScopeLayer, 0);
    CHECK(layer != nullptr);
    if (layer != nullptr) {
        CHECK(layer->transform.scale.present && near(layer->transform.scale.value, 250.0));
        CHECK(!layer->transform.positionX.present && !layer->transform.positionY.present && !layer->transform.rotationZ.present);
        CHECK(!layer->transform.anchorX.present && !layer->transform.anchorY.present && !layer->transform.anchorZ.present);
    }
    CHECK(built.report.fieldsTotal == 1);
    CHECK(built.report.fieldCounts.applied == 1);
    CHECK(nearF(built.comp->layers[0].transform.scaleX, 2.5f) && built.comp->layers[0].transform.x == 0.0f);
    for (const FieldResult& item : built.report.fields) {
        CHECK(item.id != "transport.loop" && item.id != "transport.speed" && item.id != "transport.reverse" && item.id != "transport.quantize" && item.id != "transport.trigger");
    }
    const ScopeFields* clip = nullptr;
    for (const ScopeFields& item : built.doc.fields) {
        clip = item.scope == kScopeClip ? &item : clip;
    }
    CHECK(clip != nullptr);
    if (clip != nullptr) {
        CHECK(clip->transport.type.present && clip->transport.present);
        CHECK(!clip->transport.tempoSynced.present && !clip->transport.durationScalable.present && !clip->transport.rangeMin.present && !clip->transport.startMin.present);
    }
}

void testCapsAndHostileInput() {
    std::string many;
    for (int i = 0; i < 40; ++i) {
        many += layerXml(i % 4, -1, builtIn({{"Position X", "10"}, {"Scale", "50"}, {"Anchor X", "5"}}));
    }
    const Built built = buildXml(compositionXml(many), true);
    CHECK(built.report.fieldsTotal == built.report.fields.size());
    CHECK(built.doc.fields.size() == 40);
    CHECK(built.report.fieldCounts.applied == 0);

    std::string clips;
    for (int d = 0; d < 16; ++d) {
        std::string inner;
        for (int c = 0; c < 8; ++c) {
            inner += clipXml(d % 4, c, "n" + std::to_string(d) + "_" + std::to_string(c), builtIn({{"Position X", std::to_string(10 + c)}, {"Scale", std::to_string(100 + d + c + 1)}}));
        }
        clips += deckXml("D" + std::to_string(d), inner);
    }
    const Built large = buildXml(compositionXml(clips, 1000, 16), true);
    CHECK(large.doc.fields.size() == 16 * 8);
    CHECK(large.report.fieldCounts.applied == 16 * 8 * 2);
    CHECK(large.report.fieldsTotal == 16 * 8 * 2);
    CHECK(large.report.fields.size() == 16 * 8 * 2);

    const std::string hostile = compositionXml(layerXml(0, -1, builtIn({{"Position X", std::string("1\x01\x02") + std::string(200, 'x')}, {"Scale", "1e999"}, {"Position Y", "inf"}, {"Rotation Z", "-nan"}, {"Anchor X", ""}})));
    const Built bad = buildXml(hostile, true);
    CHECK(bad.report.fieldCounts.invalid == 5 || bad.report.fieldCounts.invalid == 4);
    CHECK(bad.report.fieldCounts.applied == 0);
    for (const FieldResult& item : bad.report.fields) {
        CHECK(item.value.size() <= 43);
        for (unsigned char ch : item.value) {
            CHECK(ch >= 0x20 && ch != 0x7F);
        }
    }
    CHECK(nvj::transformIsDefault(bad.comp->layers[0].transform));
    const json parsed = json::parse(reportJson(bad.doc, bad.report, ReportContext{}));
    CHECK(parsed["fields"]["counts"]["invalid"] == bad.report.fieldCounts.invalid);
}

void testScopeCap() {
    std::string decks;
    int made = 0;
    for (int d = 0; d < 16; ++d) {
        std::string inner;
        for (int l = 0; l < 4; ++l) {
            for (int c = 0; c < 266; ++c) {
                inner += clipXml(l, c, "k", builtIn({{"Position X", "5"}}));
                ++made;
            }
        }
        decks += deckXml("D", inner);
    }
    const Built built = buildXml(compositionXml(decks, 1000, 16), false);
    const size_t expectedDropped = static_cast<size_t>(made) - kMaxFieldScopes;
    CHECK(made == 17024);
    CHECK(built.doc.fields.size() == kMaxFieldScopes);
    CHECK(built.doc.fieldScopesDropped == expectedDropped);
    CHECK(built.doc.fieldPassesUnattached == 0);
    CHECK(built.report.fieldsTotal > built.report.fields.size());
    CHECK(built.report.fields.size() == kMaxFieldEntries);
    int counted = 0;
    for (const Classification& item : classify(built.doc, built.report)) {
        if (item.object.rfind("transform passes that could not be attached", 0) == 0) {
            counted = item.count;
        }
    }
    CHECK(counted == static_cast<int>(expectedDropped));
    const json parsed = json::parse(reportJson(built.doc, built.report, ReportContext{}));
    CHECK(parsed["fields"]["listed"] == kMaxFieldEntries && parsed["fields"]["total"] == built.report.fieldsTotal && parsed["fields"]["counts"]["scopesDropped"] == expectedDropped);
}

void compareTransforms(const nvj::Composition& a, const nvj::Composition& b) {
    const auto same = [](const nvj::Transform& x, const nvj::Transform& y) {
        return nearF(x.x, y.x) && nearF(x.y, y.y) && nearF(x.scaleX, y.scaleX) && nearF(x.scaleY, y.scaleY) && nearF(x.rotation, y.rotation) && nearF(x.anchorX, y.anchorX) && nearF(x.anchorY, y.anchorY) && x.fit == y.fit;
    };
    for (int d = 0; d < nvj::kDeckCount; ++d) {
        const size_t di = static_cast<size_t>(d);
        const bool active = d == a.activeDeck;
        const nvj::Master& masterA = active ? a.master : a.decks[di].master;
        const nvj::Master& masterB = active ? b.master : b.decks[di].master;
        CHECK(same(masterA.transform, masterB.transform));
        for (int g = 0; g < nvj::kGroupCount; ++g) {
            const auto& groupA = active ? a.groups[static_cast<size_t>(g)] : a.decks[di].groups[static_cast<size_t>(g)];
            const auto& groupB = active ? b.groups[static_cast<size_t>(g)] : b.decks[di].groups[static_cast<size_t>(g)];
            CHECK(same(groupA.transform, groupB.transform));
        }
        for (int l = 0; l < nvj::kLayerCount; ++l) {
            const nvj::Layer& layerA = active ? a.layers[static_cast<size_t>(l)] : a.decks[di].layers[static_cast<size_t>(l)];
            const nvj::Layer& layerB = active ? b.layers[static_cast<size_t>(l)] : b.decks[di].layers[static_cast<size_t>(l)];
            CHECK(same(layerA.transform, layerB.transform));
            for (int c = 0; c < nvj::kColumnCount; ++c) {
                CHECK(same(layerA.clipTransform[static_cast<size_t>(c)], layerB.clipTransform[static_cast<size_t>(c)]));
            }
        }
    }
}

void testRoundtripOverSixteenDecks() {
    std::string clips;
    for (int d = 0; d < 16; ++d) {
        const int layer = d % nvj::kLayerCount;
        const int column = d % nvj::kColumnCount;
        clips += deckXml("D" + std::to_string(d), clipXml(layer, column, "r" + std::to_string(d), builtIn({{"Position X", std::to_string((d + 1) * 10)}, {"Scale", std::to_string(100 + d * 10)}})));
    }
    const std::string xml = compositionXml(compositionPass(builtIn({{"Position X", "100"}})) + groupXml(builtIn({{"Scale", "80"}})) + layerXml(0, 0, builtIn({{"Position X", "-300"}, {"Scale", "300"}})) + clips, 1000, 16);
    const Built built = buildXml(xml, true);
    CHECK(built.report.fieldCounts.applied == 3 + 16 * 2 - 1 + 1);
    int placedClips = 0;
    for (int d = 0; d < 16; ++d) {
        const size_t di = static_cast<size_t>(d);
        CHECK(built.comp->deckUsed[di]);
        const nvj::DeckData& deck = built.comp->decks[di];
        CHECK(nearF(deck.master.transform.x, 0.1f));
        CHECK(nearF(deck.groups[0].transform.scaleX, 0.8f));
        CHECK(nearF(deck.layers[0].transform.x, -0.3f) && nearF(deck.layers[0].transform.scaleX, 3.0f));
        const nvj::Transform& cell = deck.layers[static_cast<size_t>(d % nvj::kLayerCount)].clipTransform[static_cast<size_t>(d % nvj::kColumnCount)];
        CHECK(nearF(cell.x, static_cast<float>((d + 1) * 10) / 1000.0f) && nearF(cell.scaleX, static_cast<float>(100 + d * 10) / 100.0f));
        placedClips += nvj::transformIsDefault(cell) ? 0 : 1;
    }
    CHECK(placedClips == 16);

    std::string error;
    const auto loaded = std::make_unique<nvj::Composition>();
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(*built.comp), *loaded, error));
    compareTransforms(*built.comp, *loaded);
    CHECK(nvj::compositionToJson(*loaded) == nvj::compositionToJson(*built.comp));

    const auto again = std::make_unique<nvj::Composition>();
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(*loaded), *again, error));
    compareTransforms(*loaded, *again);
}

void testMergeKeepsTransforms() {
    const std::string xml = compositionXml(
        compositionPass(builtIn({{"Position X", "100"}})) +
        deckXml("One", clipXml(0, 0, "a", builtIn({{"Scale", "200"}}))) +
        deckXml("Two", clipXml(1, 1, "b", builtIn({{"Scale", "300"}}))));
    const Built built = buildXml(xml, true);
    nvj::Composition target;
    target.deckUsed[0] = true;
    const MergeResult merged = mergeDecks(target, *built.comp, usedDecks(*built.comp));
    CHECK(merged.decksPlaced == 2 && merged.slots.size() == 2);
    CHECK(nearF(target.decks[static_cast<size_t>(merged.slots[0])].master.transform.x, 0.1f));
    CHECK(nearF(target.decks[static_cast<size_t>(merged.slots[0])].layers[0].clipTransform[0].scaleX, 2.0f));
    CHECK(nearF(target.decks[static_cast<size_t>(merged.slots[1])].layers[1].clipTransform[1].scaleX, 3.0f));
    CHECK(nvj::transformIsDefault(target.master.transform));
}

json goldenJson() {
    const Built built = buildFile(kOld, true);
    return fieldsJson(built.doc, built.report);
}

void testGolden(bool write) {
    const json current = goldenJson();
    if (write) {
        std::error_code ec;
        fs::create_directories(goldenFile().parent_path(), ec);
        std::ofstream out(goldenFile(), std::ios::binary);
        out << current.dump(1) << "\n";
        std::printf("golden file written: %s\n", pathText(goldenFile()).c_str());
        return;
    }
    const std::string stored = readFile(goldenFile());
    CHECK(!stored.empty());
    if (stored.empty()) {
        return;
    }
    json expected;
    try {
        expected = json::parse(stored);
    } catch (const std::exception&) {
        CHECK(false);
        return;
    }
    if (expected != current) {
        const std::string difference = json::diff(expected, current).dump(1);
        std::fprintf(stderr, "golden file differs (run with --write-golden after checking the change):\n%.2000s\n", difference.c_str());
    }
    CHECK(expected == current);
    CHECK(expected["total"] == 54 && expected["approximateRequested"] == true && expected["entries"].size() == 54);
    CHECK(expected["counts"]["applied"] == 0 && expected["counts"]["neutral"] == 7 && expected["counts"]["passesInserted"] == 4);
    for (const auto& entry : expected["entries"]) {
        CHECK(entry["outcome"] != "taken over");
    }
}

}

int main(int argc, char** argv) {
    bool write = false;
    for (int i = 1; i < argc; ++i) {
        write = write || std::strcmp(argv[i], "--write-golden") == 0;
    }
    if (write) {
        testGolden(true);
        return 0;
    }
    testMappingRules();
    testDocumentTable();
    testEvidenceGuard();
    testRealFileOld();
    testRealFileMade();
    testSyntheticApplied();
    testTransportOnlyAndNeutral();
    testInventedNamesAreNotRead();
    testCapsAndHostileInput();
    testScopeCap();
    testRoundtripOverSixteenDecks();
    testMergeKeepsTransforms();
    testGolden(false);
    return testing::finish();
}
