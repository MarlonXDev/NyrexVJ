#include "check.hpp"

#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "core/resoport_automation.hpp"
#include "core/resoport_mapping.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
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

Built buildFrom(Document doc, bool approximate) {
    Built out;
    out.doc = std::move(doc);
    BuildOptions options;
    options.applyApproximate = approximate;
    options.placeholderFor = [](const std::string&) { return 9; };
    const std::vector<ResolvedClip> resolved(out.doc.clips.size());
    out.comp = std::make_unique<nvj::Composition>(buildComposition(out.doc, resolved, [](const std::string&) { return 2; }, out.report, options));
    return out;
}

Built buildFile(const char* name) {
    Document doc;
    std::string error;
    CHECK(loadDocument(pathText(realFilesDir() / name), doc, error));
    return buildFrom(std::move(doc), false);
}

Built buildXml(const std::string& xml) {
    Document doc;
    std::string error;
    CHECK(parseDocument(xml, doc, error));
    return buildFrom(std::move(doc), false);
}

std::string fixedContext(const Built& built) {
    ReportContext context;
    context.stamp = "2026-12-03 10:00:00";
    context.sourceFile = "fixed";
    return reportJson(built.doc, built.report, context);
}

const Classification* findClass(const std::vector<Classification>& classes, const std::string& object) {
    for (const Classification& item : classes) {
        if (item.object == object) {
            return &item;
        }
    }
    return nullptr;
}

std::string points(int count, const std::string& curve = "1") {
    std::string out;
    for (int i = 0; i < count; ++i) {
        out += "<point x=\"" + std::to_string(i) + "\" y=\"0.5\" curve=\"" + curve + "\"/>";
    }
    return out;
}

std::string envelopeParam(const std::string& name, const std::string& pointXml, const std::string& duration = "<DurationSource name=\"DurationSource\" defaultDuration=\"4b\" userDuration=\"8\"/>") {
    return "<ParamRange name=\"" + name + "\" T=\"DOUBLE\" default=\"0\" value=\"0.5\">" + duration +
           "<PhaseSourceTimeline name=\"PhaseSourceTimeline\" phase=\"0\" defaultBeatsDuration=\"8\"><Params name=\"Params\"><ParamChoice name=\"PlayMode\" T=\"INT32\" default=\"0\" value=\"1\" storeChoices=\"0\"/></Params>"
           "<Beats_d name=\"Beats_d\" numDetectedBeats=\"-1\" numManualBeats=\"2\" detectedTempo=\"-1\"/></PhaseSourceTimeline>"
           "<BehaviourDouble name=\"BehaviourDouble\"><Modifier><ModifierEnvelope name=\"ModifierEnvelope\" altName=\"Envelope\" uniqueId=\"7\"><points>" + pointXml + "</points></ModifierEnvelope></Modifier></BehaviourDouble></ParamRange>";
}

std::string generatorPass(const std::string& type, const std::string& id, const std::string& inner) {
    return "<RenderPass name=\"" + type + "\" type=\"" + type + "\" uniqueTypeId=\"" + id + "\" uniqueId=\"1\" baseType=\"Generator\">" + inner + "</RenderPass>";
}

std::string clipWith(int layer, int column, const std::string& source) {
    return "<Clip name=\"Clip\" layerIndex=\"" + std::to_string(layer) + "\" columnIndex=\"" + std::to_string(column) + "\">"
           "<Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"g\"/></Params>"
           "<VideoTrack name=\"VideoTrack\"><PrimarySource><VideoSource type=\"GeneratorVideoSource\">" + source + "</VideoSource></PrimarySource></VideoTrack></Clip>";
}

std::string deckWith(const std::string& clips) {
    return "<Deck name=\"Deck\" uniqueId=\"10\"><Params name=\"Params\"><Param name=\"Name\" T=\"STRING\" value=\"d\"/></Params>" + clips + "</Deck>";
}

std::string compositionWith(const std::string& body) {
    return "<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"Synthetic\" numDecks=\"1\" numLayers=\"4\" numColumns=\"9\">"
           "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />"
           "<CompositionInfo name=\"Synthetic\" width=\"1000\" height=\"500\" />" + body + "</Composition>";
}

std::string layerWith(int index, const std::string& passes, const std::string& params = std::string()) {
    return "<Layer name=\"Layer\" layerIndex=\"" + std::to_string(index) + "\"><VideoTrack name=\"VideoTrack\">" + params +
           (passes.empty() ? "" : "<RenderPass name=\"RenderPassChain\">" + passes + "</RenderPass>") +
           "<ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\"/></ChoosableMixer></VideoTrack></Layer>";
}

std::string effectPass(const std::string& type, const std::string& id, const std::string& paramInner, bool wrapped) {
    const std::string inner = "<RenderPass name=\"" + type + "\" type=\"" + type + "\" uniqueTypeId=\"" + id + "\" baseType=\"Effect\"" + (wrapped ? " dwType=\"Effect\"" : "") +
                              "><Params name=\"Params\">" + paramInner + "</Params></RenderPass>";
    if (!wrapped) {
        return inner;
    }
    return "<RenderPass name=\"" + type + "\" type=\"DryWetEffect\" uniqueTypeId=\"" + id + "\" baseType=\"DryWetEffect\">" + inner +
           "<ChoosableMixer name=\"Mixer\"><VideoMixerStateID uniqueId=\"1\"/><RenderPass name=\"Alpha\" type=\"Alpha\" baseType=\"Mixer\"/></ChoosableMixer></RenderPass>";
}

std::map<std::string, std::vector<std::string>> fixtureLines() {
    std::map<std::string, std::vector<std::string>> out;
    out["7.22.4"] = linesOf(readFile(realFilesDir() / kOld));
    out["7.29.0"] = linesOf(readFile(realFilesDir() / kMade));
    return out;
}

std::vector<std::string> noneRowIds() {
    std::vector<std::string> ids;
    for (const AutomationRow& row : automationRows()) {
        if (std::string(row.evidence) == "none") {
            ids.push_back(row.id);
        }
    }
    return ids;
}

void testRows() {
    const std::vector<AutomationRow>& rows = automationRows();
    CHECK(rows.size() == 30);
    CHECK(automationTableProblems(rows).empty());

    std::map<std::string, int> states;
    std::set<std::string> exact;
    for (const AutomationRow& row : rows) {
        ++states[row.state];
        if (row.accuracy == MapAccuracy::Exact) {
            exact.insert(row.id);
        }
        CHECK(row.accuracy != MapAccuracy::Approximate || std::string(row.state) == "text taken over when approximate values are on");
    }
    CHECK(states["imported"] == 3 && states["read, not taken over"] == 13 && states["read, not converted"] == 2 && states["not in either file"] == 10 && states["text taken over when approximate values are on"] == 2);
    CHECK(exact == std::set<std::string>({"clip.trigger_cell", "composition.identity", "composition.layer_groups"}));
    CHECK(noneRowIds().size() == 10);

    for (const char* id : {"generator.text_block", "generator.text"}) {
        CHECK(automationRow(id).accuracy == MapAccuracy::Approximate);
    }
    CHECK(std::string(automationRow("generator.text_block").evidence) == "7.22.4:712");
    CHECK(std::string(automationRow("generator.text").evidence) == "7.22.4:1058");
    for (const char* id : {"envelope.points", "envelope.duration", "envelope.phase", "envelope.play_mode", "generator.wire", "generator.ffgl"}) {
        CHECK(automationRow(id).accuracy == MapAccuracy::NotSupported);
        CHECK(std::string(automationRow(id).id) == id);
    }
    CHECK(std::string(automationRow("envelope.points").evidence) == "7.22.4:828");
    CHECK(std::string(automationRow("generator.ffgl").evidence) == "7.29.0:28");
    CHECK(automationTableLines().size() == rows.size());

    const auto problemsAfter = [&](const std::function<void(std::vector<AutomationRow>&)>& change) {
        std::vector<AutomationRow> copy = rows;
        change(copy);
        return automationTableProblems(copy);
    };
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[1].id = r[0].id; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].reason = ""; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].state = "done"; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].evidence = "somewhere"; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].evidence = "none"; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r.back().accuracy = MapAccuracy::Exact; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r.back().probes = ""; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].probes = "envelope"; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].xmlName = ""; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].accuracy = MapAccuracy::Exact; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r.back().evidence = "7.22.4:5"; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[8].accuracy = MapAccuracy::NotSupported; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[0].accuracy = MapAccuracy::Approximate; }).empty());
    CHECK(!problemsAfter([](std::vector<AutomationRow>& r) { r[6].accuracy = MapAccuracy::NotSupported; }).empty());
    CHECK(problemsAfter([](std::vector<AutomationRow>&) {}).empty());
}

void testDocumentTable() {
    const std::string text = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT_AUTOMATION.md");
    CHECK(!text.empty());
    const std::vector<std::string> pageRows = tableRows(text, "<!-- automation:begin -->", "<!-- automation:end -->");
    const std::vector<std::string> codeRows = automationTableLines();
    CHECK(pageRows.size() == codeRows.size());
    for (size_t i = 0; i < codeRows.size() && i < pageRows.size(); ++i) {
        if (pageRows[i] != codeRows[i]) {
            std::fprintf(stderr, "automation row %zu differs:\n  page: %s\n  code: %s\n", i, pageRows[i].c_str(), codeRows[i].c_str());
        }
        CHECK(pageRows[i] == codeRows[i]);
    }
    CHECK(text.find("2 parameter envelopes with 8 and 15 points") != std::string::npos);
    CHECK(text.find("the tempo controller is empty in both files") != std::string::npos);
    CHECK(text.find("171 kinds of unread elements") != std::string::npos);
    CHECK(text.find("No row of this page adds a conversion") != std::string::npos);
}

void testDocumentsAgree() {
    const fs::path docs(NYREXVJ_DOCS_DIR);
    const std::string page = readFile(docs / "RESOPORT.md");
    CHECK(!page.empty());
    CHECK(page.find("no real file with these elements was available to read") == std::string::npos);
    CHECK(page.find("RESOPORT_AUTOMATION.md") != std::string::npos);
    CHECK(page.find("Triggers, autopilot, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices, fixtures") == std::string::npos);

    std::string adr;
    for (const auto& entry : fs::directory_iterator(docs / "adr")) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("0094-", 0) == 0) {
            adr = readFile(entry.path());
        }
    }
    CHECK(!adr.empty());
    CHECK(adr.find("## Addendum (ADR 0110)") != std::string::npos);
    CHECK(adr.find("two parameter envelopes") != std::string::npos);

    const std::string issues = readFile(docs / "KNOWN_ISSUES.md");
    CHECK(issues.find("two parameter envelopes") != std::string::npos);
    CHECK(issues.find("envelopes are in none of the files") == std::string::npos);

    bool decisions = false;
    for (const std::string& line : linesOf(readFile(docs / "DECISIONS.md"))) {
        decisions = decisions || line.find("0110") != std::string::npos;
    }
    CHECK(decisions);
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

void testEvidenceGuard() {
    const std::map<std::string, std::vector<std::string>> files = fixtureLines();
    int checked = 0;
    for (const AutomationRow& row : automationRows()) {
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
        const bool holdsName = line.find("name=\"" + name + "\"") != std::string::npos || line.find("type=\"" + name + "\"") != std::string::npos ||
                               line.find("<" + name + " ") != std::string::npos || line.find("<" + name + ">") != std::string::npos ||
                               line.find(" " + name + "=\"") != std::string::npos;
        if (!holdsName) {
            std::fprintf(stderr, "row %s cites %s:%d, which does not hold \"%s\":\n  %.300s\n", row.id, spot.file.c_str(), spot.line, name.c_str(), line.c_str());
        }
        CHECK(holdsName);
        const std::string tag = lastTag(row.xmlPath);
        if (!tag.empty() && tag.find(' ') == std::string::npos && tag.find('(') == std::string::npos && tag.find(',') == std::string::npos) {
            CHECK(line.find("<" + tag) != std::string::npos);
        }
        ++checked;
    }
    CHECK(checked == 20);

    for (const AutomationRow& row : automationRows()) {
        if (std::string(row.evidence) != "none") {
            continue;
        }
        const std::string probes = row.probes;
        CHECK(!probes.empty());
        for (char c : probes) {
            CHECK(c == ' ' || c == '+' || (c >= 'a' && c <= 'z'));
        }
        CHECK(std::string(row.state) == "not in either file" && row.accuracy == MapAccuracy::NotSupported);
    }

    for (const char* file : {kOld, kMade}) {
        XmlDocument xml;
        std::string error;
        CHECK(parseXml(readFile(realFilesDir() / file), xml, error));
        std::set<std::string> envelopeTags;
        std::set<std::string> generatorTypes;
        for (const XmlNode& node : xml.nodes) {
            if (node.tag == "ModifierEnvelope") {
                CHECK(node.parent >= 0 && xml.nodes[static_cast<size_t>(node.parent)].tag == "Modifier");
                envelopeTags.insert(xml.nodes[static_cast<size_t>(xml.nodes[static_cast<size_t>(node.parent)].parent)].tag);
            }
            const std::string* base = node.attribute("baseType");
            if (node.tag == "RenderPass" && base != nullptr && *base == "Generator") {
                generatorTypes.insert(*node.attribute("type"));
                for (int child : node.children) {
                    const std::string& tag = xml.nodes[static_cast<size_t>(child)].tag;
                    const std::string* type = node.attribute("type");
                    if (*type == "WireGenerator") {
                        CHECK(tag == "Params" || tag == "AnimationSettings");
                    }
                }
            }
        }
        int tracks = 0;
        for (const XmlNode& node : xml.nodes) {
            if (node.tag != "AudioTrack") {
                continue;
            }
            ++tracks;
            CHECK(node.attributes.size() == 1 && node.children.size() == 1);
            if (node.children.size() == 1) {
                const XmlNode& chain = xml.nodes[static_cast<size_t>(node.children[0])];
                CHECK(chain.tag == "AudioEffectChain" && chain.children.empty());
            }
        }
        CHECK(tracks == (std::string(file) == kOld ? 6 : 1));
        if (std::string(file) == kOld) {
            CHECK(envelopeTags == std::set<std::string>({"BehaviourDouble"}));
            CHECK(generatorTypes == std::set<std::string>({"BlockTextGenerator", "WireGenerator", "TextGenerator"}));
        } else {
            CHECK(envelopeTags.empty());
            CHECK(generatorTypes == std::set<std::string>({"FFGLGenerator"}));
        }
    }
}

void testTokensAndProbes() {
    using Tokens = std::vector<std::string>;
    CHECK(nameTokens("AdvancedOutput") == Tokens({"advanced", "output"}));
    CHECK(nameTokens("OutputSlice") == Tokens({"output", "slice"}));
    CHECK(nameTokens("numDecks") == Tokens({"num", "decks"}));
    CHECK(nameTokens("MIDIShortcut") == Tokens({"midi", "shortcut"}));
    CHECK(nameTokens("PhaseSourceTimeline") == Tokens({"phase", "source", "timeline"}));
    CHECK(nameTokens("Blend mode") == Tokens({"blend", "mode"}));
    CHECK(nameTokens("layer_group-1") == Tokens({"layer", "group", "1"}));
    CHECK(nameTokens("x2y") == Tokens({"x", "2", "y"}));
    CHECK(nameTokens("DMXOut") == Tokens({"dmx", "out"}));
    CHECK(nameTokens("").empty() && nameTokens("___").empty() && nameTokens("  ").empty());
    CHECK(nameTokens("\xC3\xA4\xC3\xB6").empty());

    CHECK(probeMatches("slice", nameTokens("OutputSlice")));
    CHECK(!probeMatches("slice", nameTokens("Slicer")));
    CHECK(probeMatches("mask", nameTokens("SliceMask")));
    CHECK(probeMatches("advanced+output output+device screen", nameTokens("AdvancedOutput")));
    CHECK(!probeMatches("advanced+output output+device screen", nameTokens("Output")));
    CHECK(probeMatches("advanced+output output+device screen", nameTokens("OutputDevice")));
    CHECK(probeMatches("advanced+output output+device screen", nameTokens("Screen")));
    CHECK(!probeMatches("", nameTokens("Anything")));
    CHECK(!probeMatches("slice", Tokens()));
}

AutomationInventory synthetic(const std::string& body) {
    Document doc;
    std::string error;
    CHECK(parseDocument(compositionWith(body), doc, error));
    return doc.automation;
}

const AreaFinding* area(const AutomationInventory& inventory, const std::string& id) {
    for (const AreaFinding& item : inventory.areas) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
}

void testAreaProbes() {
    const std::vector<std::string> ids = noneRowIds();
    {
        const AutomationInventory none = synthetic("");
        CHECK(none.areas.size() == ids.size());
        for (size_t i = 0; i < ids.size() && i < none.areas.size(); ++i) {
            CHECK(none.areas[i].id == ids[i] && none.areas[i].count == 0 && none.areas[i].examples.empty());
        }
    }
    const AutomationInventory found = synthetic(
        "<OutputSlice name=\"s\"/><OutputMapping/><SliceMask/><Warper meshPoints=\"4\"/><Params><Param name=\"BezierHandle\"/></Params><Dashboard><Knob/></Dashboard>"
        "<MidiBinding/><OscAddress/><DmxFixture/><CueList><Cue time=\"1\"/></CueList><AdvancedOutput/><OutputDevice/>");
    for (const std::string& id : ids) {
        const AreaFinding* item = area(found, id);
        CHECK(item != nullptr && item->count > 0 && !item->examples.empty());
        if (item != nullptr && !item->examples.empty()) {
            CHECK(item->examples[0].rfind("Composition/", 0) == 0);
        }
    }
    CHECK(area(found, "output.warping") != nullptr && area(found, "output.warping")->count == 2);
    CHECK(area(found, "timeline.show") != nullptr && area(found, "timeline.show")->count == 2);
    CHECK(area(found, "output.advanced")->count == 2);

    Built built = buildXml(compositionWith("<OutputSlice/><Dashboard/>"));
    CHECK(areasFound(built.doc) == 2 && areasNotFound(built.doc) == 8);
    const std::vector<Classification> classes = classify(built.doc, built.report);
    CHECK(findClass(classes, "areas") == nullptr);

    const AutomationInventory skipped = synthetic(
        "<Params><Param name=\"MidiShortcutPreset\" value=\"midi slice mapping\"/><Param name=\"OscShortcutPreset\" value=\"x\"/><Param name=\"Name\" value=\"slice mapping dashboard\"/></Params>"
        "<CompositionView><FoldParams><FoldState component=\"/dashboard\" folded=\"0\"/></FoldParams></CompositionView>"
        "<Layer layerIndex=\"0\"><VideoTrack><ParamRange name=\"Opacity\"><PhaseSourceTimeline phase=\"0\"/><PhaseSourceTransportTimeline phase=\"0\"/></ParamRange></VideoTrack></Layer>");
    for (const AreaFinding& item : skipped.areas) {
        CHECK(item.count == 0);
    }

    std::string crowd;
    for (int i = 0; i < 20; ++i) {
        crowd += "<Slice id=\"" + std::to_string(i) + "\"/>";
    }
    const AutomationInventory many = synthetic(crowd);
    CHECK(area(many, "output.slices")->count == 20 && area(many, "output.slices")->examples.size() == kMaxAreaExamples);

    std::string deepOpen;
    std::string deepClose;
    for (int i = 0; i < 14; ++i) {
        deepOpen += "<Level" + std::to_string(i) + ">";
        deepClose = "</Level" + std::to_string(i) + ">" + deepClose;
    }
    const AutomationInventory deep = synthetic(deepOpen + "<Slice/>" + deepClose);
    CHECK(area(deep, "output.slices")->count == 1 && area(deep, "output.slices")->examples.size() == 1);
    CHECK(area(deep, "output.slices")->examples[0].rfind(".../", 0) == 0 && area(deep, "output.slices")->examples[0].find("/Slice") != std::string::npos);

    const AutomationInventory attributes = synthetic("<Thing midiChannel=\"1\" tag=\"x\"/><Param name=\"DmxUniverse\"/>");
    CHECK(area(attributes, "midi.mapping")->count == 1 && area(attributes, "dmx.mapping")->count == 1);
}

void testRealOld() {
    const Built built = buildFile(kOld);
    const Document& doc = built.doc;
    const AutomationInventory& a = doc.automation;
    CHECK(a.envelopesTotal == 2 && a.envelopes.size() == 2 && a.envelopesDropped == 0 && a.pointsTotal == 23);
    if (a.envelopes.size() == 2) {
        const EnvelopeEntry& phase = a.envelopes[0];
        CHECK(phase.param == "Phase" && phase.paramKind == "ParamRange" && phase.paramKey == "40");
        CHECK(phase.ownerBase == "Generator" && phase.ownerType == "WireGenerator" && phase.ownerName == "NeonLinesbytijn" && phase.chainIndex == -1);
        CHECK(phase.scope == kScopeClip && phase.deck == 0 && phase.layer == 0 && phase.column == 2 && phase.clipOrdinal >= 0);
        CHECK(phase.pointsTotal == 8 && phase.points.size() == 8 && phase.pointsInvalid == 0);
        CHECK(phase.curves == std::vector<std::string>({"33", "1"}));
        CHECK(phase.durationDefault == "4b" && phase.durationUser == "8" && phase.phase == "0" && phase.beatsDuration == "8" && phase.manualBeats == "8" && phase.detectedBeats == "-1");
        CHECK(phase.altName == "Envelope" && phase.uniqueId == "1634992711885");
        CHECK(phase.points[0].x == "0" && phase.points[0].y == "1" && phase.points[0].curve == "33" && phase.points[0].valid);
        CHECK(phase.points[1].x == "0.24999999999999997224" && phase.points[7].x == "1" && phase.points[7].y == "0" && phase.points[7].curve == "1");

        const EnvelopeEntry& opacity = a.envelopes[1];
        CHECK(opacity.param == "Opacity" && opacity.ownerBase == "Generator" && opacity.ownerType == "TextGenerator");
        CHECK(opacity.scope == kScopeClip && opacity.deck == 0 && opacity.layer == 1 && opacity.column == 3);
        CHECK(opacity.pointsTotal == 15 && opacity.points.size() == 15 && opacity.pointsInvalid == 0);
        CHECK(opacity.curves == std::vector<std::string>({"33", "4", "12", "1", "9", "8"}));
        CHECK(opacity.durationDefault == "4b" && opacity.durationUser.empty() && opacity.beatsDuration.empty() && opacity.manualBeats == "4" && opacity.playMode == "2");
        CHECK(opacity.points[14].x == "1" && opacity.points[14].y == "0" && opacity.points[14].curve == "8");
        std::set<std::string> codes;
        for (const EnvelopeEntry& entry : a.envelopes) {
            codes.insert(entry.curves.begin(), entry.curves.end());
        }
        CHECK(codes == std::set<std::string>({"1", "4", "8", "9", "12", "33"}));
    }

    CHECK(a.generatorsTotal == 3 && a.generators.size() == 3 && a.wireGenerators == 1 && a.ffglGenerators == 0 && a.otherGenerators == 2 && a.generatorsDropped == 0);
    if (a.generators.size() == 3) {
        CHECK(a.generators[0].type == "BlockTextGenerator" && a.generators[0].kind == GeneratorKind::Other && a.generators[0].paramsTotal == 8 && a.generators[0].envelopes == 0);
        CHECK(a.generators[1].type == "WireGenerator" && a.generators[1].kind == GeneratorKind::Wire && a.generators[1].paramsTotal == 6 && a.generators[1].envelopes == 1);
        CHECK(a.generators[1].uniqueTypeId == "5550bdb1-7645-4cc8-b1a2-62bce6516c24" && a.generators[1].otherChildren.empty() && a.generators[1].plugin.empty());
        CHECK(a.generators[2].type == "TextGenerator" && a.generators[2].kind == GeneratorKind::Other && a.generators[2].paramsTotal == 20 && a.generators[2].envelopes == 1);
        for (const GeneratorEntry& entry : a.generators) {
            CHECK(entry.scope == kScopeClip && entry.deck == 0);
        }
    }

    const CompositionSettings& c = a.composition;
    CHECK(c.hasSpeed && c.speed == "0.9999999999999741318" && c.speedDefault == "1");
    CHECK(c.presets.size() == 4);
    if (c.presets.size() == 4) {
        CHECK(c.presets[0].name == "KeyboardShortcutPreset" && c.presets[0].value == "Default");
        CHECK(c.presets[1].name == "MidiShortcutPreset" && c.presets[1].value == "Default");
        CHECK(c.presets[2].name == "OscShortcutPreset" && c.presets[2].value == "OutputAllMessages");
        CHECK(c.presets[3].name == "DmxShortcutPreset" && c.presets[3].value == "Default");
    }
    CHECK(c.notesTotal == 1 && c.notesWithText == 0 && c.notes.size() == 1);
    CHECK(c.hasRelative && c.relative == "0");
    CHECK(c.tempoPresent && c.tempoChildren == 0 && doc.tempoControllerEmpty);
    CHECK(c.crossfaderPresent && c.crossfaderMixer == "Alpha");
    CHECK(c.columnsWithGroup == 9 && c.audioTracks == 6 && c.audioTracksWithEffects == 0 && c.foldStates == 15 && c.foldDashboard == 1);
    CHECK(settingsFound(doc) == 8);

    CHECK(a.areas.size() == 10 && areasNotFound(doc) == 10 && areasFound(doc) == 0);
    for (const AreaFinding& item : a.areas) {
        CHECK(item.count == 0 && item.examples.empty());
    }

    const std::vector<Classification> classes = classify(doc, built.report);
    const Classification* envelopes = findClass(classes, "parameter envelopes");
    CHECK(envelopes != nullptr && envelopes->fidelity == Fidelity::NotSupported && envelopes->count == 2);
    const Classification* wire = findClass(classes, "Wire generators (patches)");
    CHECK(wire != nullptr && wire->fidelity == Fidelity::NotSupported && wire->count == 1);
    CHECK(findClass(classes, "FFGL generators") == nullptr);
    const Classification* settings = findClass(classes, "settings of the composition that are read and not taken over");
    CHECK(settings != nullptr && settings->fidelity == Fidelity::NotSupported && settings->count == 8);
    const Classification* other = findClass(classes, "other content of the file");
    CHECK(other != nullptr && other->reason.find("section on automation") != std::string::npos && other->reason.find("not verified with real files") == std::string::npos);

    const json parsed = json::parse(fixedContext(built));
    CHECK(parsed["version"] == 1);
    CHECK(parsed.contains("automation") && parsed["automation"]["envelopes"]["total"] == 2 && parsed["automation"]["envelopes"]["listed"] == 2 && parsed["automation"]["envelopes"]["points"] == 23);
    CHECK(parsed["automation"]["envelopes"]["entries"][0]["outcome"] == "not supported");
    CHECK(parsed["automation"]["envelopes"]["entries"][0]["pointList"].size() == 8 && parsed["automation"]["envelopes"]["entries"][1]["pointList"].size() == 15);
    const std::string reason = parsed["automation"]["envelopes"]["entries"][0]["reason"].get<std::string>();
    CHECK(reason.find("tempo controller of the file is empty") != std::string::npos && reason.find("curve codes 33, 1 are not documented") != std::string::npos);
    CHECK(parsed["automation"]["generators"]["wire"] == 1 && parsed["automation"]["generators"]["other"] == 2 && parsed["automation"]["generators"]["ffgl"] == 0);
    CHECK(parsed["automation"]["generators"]["entries"][1]["outcome"] == "not converted");
    CHECK(parsed["automation"]["areas"].size() == 10 && parsed["automation"]["notInFile"].size() == 10);
    CHECK(parsed["automation"]["composition"]["tempoController"]["empty"] == true && parsed["automation"]["composition"]["settingsFound"] == 8);
    for (const char* key : {"format", "version", "created", "source", "counts", "classification", "cells", "cellsTotal", "effects", "effectsTotal", "transformsTotal", "fields", "effectMapping", "sourceTypes", "notMigrated", "media"}) {
        CHECK(parsed.contains(key));
    }

    const std::string text = reportText(doc, built.report, ReportContext{});
    CHECK(text.find("Automation, generators and settings (2 envelopes with 23 points, 3 generators)") != std::string::npos);
    CHECK(text.find("WireGenerator \"NeonLinesbytijn\"") != std::string::npos && text.find("Wire patch, not converted") != std::string::npos);
    CHECK(text.find("points of Phase (x, y, curve): (0, 1, 33) (0.24999999999999997224, 0, 1)") != std::string::npos);
    CHECK(text.find("output.advanced: looked for and not found in the file") != std::string::npos && text.find("timeline.show: looked for and not found in the file") != std::string::npos);
    CHECK(text.find("Tempo controller: empty, the file holds no tempo") != std::string::npos);
    CHECK(text.find("Note without text: nothing to take") != std::string::npos);
}

void testRealMade() {
    const Built built = buildFile(kMade);
    const Document& doc = built.doc;
    const AutomationInventory& a = doc.automation;
    CHECK(a.envelopesTotal == 0 && a.envelopes.empty() && a.pointsTotal == 0);
    CHECK(a.generatorsTotal == 13 && a.generators.size() == 13 && a.ffglGenerators == 13 && a.wireGenerators == 0 && a.otherGenerators == 0);
    int placed = 0;
    for (const GeneratorEntry& entry : a.generators) {
        CHECK(entry.kind == GeneratorKind::Ffgl && entry.type == "FFGLGenerator" && entry.uniqueTypeId == "KZMK" && entry.plugin == "KZMK" && entry.paramsTotal == 2);
        CHECK(entry.scope == kScopeClip && entry.deck == 0);
        placed += entry.clipOrdinal >= 0 ? 1 : 0;
    }
    CHECK(placed == 13);
    CHECK(a.generators[0].layer == 0 && a.generators[0].column == 0 && a.generators[5].layer == 1 && a.generators[5].column == 4);

    const CompositionSettings& c = a.composition;
    CHECK(!c.hasSpeed && c.presets.empty() && c.notesTotal == 0 && c.hasRelative && c.relative == "0");
    CHECK(c.tempoPresent && c.tempoChildren == 0 && doc.tempoControllerEmpty && !c.crossfaderPresent);
    CHECK(c.columnsWithGroup == 0 && c.audioTracks == 1 && c.foldStates == 0);
    CHECK(settingsFound(doc) == 1);
    CHECK(a.areas.size() == 10 && areasNotFound(doc) == 10);

    const std::vector<Classification> classes = classify(doc, built.report);
    const Classification* ffgl = findClass(classes, "FFGL generators");
    CHECK(ffgl != nullptr && ffgl->fidelity == Fidelity::NotSupported && ffgl->count == 13);
    CHECK(findClass(classes, "parameter envelopes") == nullptr && findClass(classes, "Wire generators (patches)") == nullptr);
    const json parsed = json::parse(fixedContext(built));
    CHECK(parsed["automation"]["envelopes"]["total"] == 0 && parsed["automation"]["envelopes"]["entries"].empty());
    CHECK(parsed["automation"]["generators"]["ffgl"] == 13 && parsed["automation"]["generators"]["entries"].size() == 13);
    CHECK(parsed["automation"]["generators"]["entries"][0]["plugin"] == "KZMK");
    CHECK(reportText(doc, built.report, ReportContext{}).find("plugin KZMK, 2 parameters: FFGL plugin, not converted (NyrexVJ loads only FFGL effects)") != std::string::npos);
}

void testUnreadPathList() {
    const Built old = buildFile(kOld);
    const Inventory& inv = old.doc.inventory;
    CHECK(inv.unreadNodes == 704 && inv.nodes == 786);
    CHECK(inv.readNodes == 82 && inv.readNodes + inv.unreadNodes == inv.nodes);
    CHECK(inv.unreadPaths == 171 && inv.unread.size() == 171 && !inv.pathsCapped);
    size_t sum = 0;
    for (const PathSummary& item : inv.unread) {
        sum += static_cast<size_t>(item.count);
    }
    CHECK(sum == inv.unreadNodes);
    bool envelopePoints = false;
    for (const PathSummary& item : inv.unread) {
        envelopePoints = envelopePoints || (item.path.find("ModifierEnvelope/points/point") != std::string::npos && item.count == 23);
    }
    CHECK(envelopePoints);

    const json parsed = json::parse(fixedContext(old));
    CHECK(parsed["notMigrated"]["paths"] == 171 && parsed["notMigrated"]["pathsListed"] == 171 && parsed["notMigrated"]["listed"].size() == 171);
    CHECK(parsed["notMigrated"]["pathsCapped"] == false && parsed["notMigrated"]["nodes"] == 704 && parsed["notMigrated"]["totalNodes"] == 786);
    CHECK(reportText(old.doc, old.report, ReportContext{}).find("Content that was not read (704 of 786 elements, 171 kinds, 171 listed)") != std::string::npos);

    const Built made = buildFile(kMade);
    CHECK(made.doc.inventory.unreadNodes == 267 && made.doc.inventory.nodes == 371 && made.doc.inventory.readNodes + made.doc.inventory.unreadNodes == made.doc.inventory.nodes);
    CHECK(made.doc.inventory.unreadPaths == 48 && made.doc.inventory.unread.size() == 48);

    std::string wide = "<Composition>";
    for (int i = 0; i < 3000; ++i) {
        wide += "<Kind" + std::to_string(i) + " a=\"1\"/>";
    }
    wide += "</Composition>";
    const Built spread = buildXml(wide);
    CHECK(spread.doc.inventory.unreadPaths == 3000 && spread.doc.inventory.unread.size() == 3000 && !spread.doc.inventory.pathsCapped);

    std::string capped = "<Composition>";
    for (int i = 0; i < 6000; ++i) {
        capped += "<Tag" + std::to_string(i) + " a=\"1\"/>";
    }
    capped += "</Composition>";
    const Built over = buildXml(capped);
    const Inventory& cap = over.doc.inventory;
    CHECK(cap.pathsCapped && cap.unread.size() > 4000 && cap.unread.size() <= kMaxInventoryPaths && cap.unreadPaths == cap.unread.size() && cap.unreadNodes == 6000);
    size_t capSum = 0;
    bool otherPaths = false;
    for (const PathSummary& item : cap.unread) {
        capSum += static_cast<size_t>(item.count);
        otherPaths = otherPaths || item.path == "(other paths)";
    }
    CHECK(capSum == 6000 && otherPaths);
    const json capJson = json::parse(fixedContext(over));
    CHECK(capJson["notMigrated"]["pathsCapped"] == true && capJson["notMigrated"]["pathsListed"] == cap.unread.size());
    CHECK(reportText(over.doc, over.report, ReportContext{}).find("the kinds beyond the limit are summed up as other paths") != std::string::npos);
}

void testSyntheticEnvelopes() {
    {
        const Built built = buildXml(compositionWith(deckWith(clipWith(1, 2, generatorPass("WireGenerator", "w-1", "<Params name=\"Params\">" + envelopeParam("Amount", points(3)) + "</Params>")))));
        const AutomationInventory& a = built.doc.automation;
        CHECK(a.envelopesTotal == 1 && a.envelopes.size() == 1 && a.wireGenerators == 1 && a.generators[0].envelopes == 1);
        const EnvelopeEntry& entry = a.envelopes[0];
        CHECK(entry.param == "Amount" && entry.pointsTotal == 3 && entry.playMode == "1" && entry.scope == kScopeClip && entry.layer == 1 && entry.column == 2 && entry.clipOrdinal == 0);
        CHECK(envelopeLine(built.doc, built.report, entry).find("clip deck 1, layer 2, column 3: parameter Amount of WireGenerator, 3 points: not supported (") != std::string::npos);
    }
    {
        const Built built = buildXml(compositionWith(layerWith(0, effectPass("MadeUpEffect", "x-1", envelopeParam("Level", points(2)), true))));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(built.doc.chain.size() == 1 && entry.ownerBase == "Effect" && entry.chainIndex == 0 && entry.scope == kScopeLayer && entry.layer == 0);
        CHECK(envelopeReason(built.doc, built.report, entry).find("of the effect list (") != std::string::npos);
        CHECK(json::parse(fixedContext(built))["automation"]["envelopes"]["entries"][0]["effect"] == 1);
    }
    {
        const Built built = buildXml(compositionWith(layerWith(0, effectPass("TransformEffect", "17122039101699797593", envelopeParam("Scale", points(2)), false))));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(entry.ownerBase == "Effect" && entry.chainIndex == -1);
        CHECK(envelopeReason(built.doc, built.report, entry).find("built-in TransformEffect") != std::string::npos);
    }
    {
        const Built built = buildXml(compositionWith(layerWith(0, "", "<Params name=\"Params\">" + envelopeParam("Opacity", points(2)) + "</Params>")));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(entry.ownerBase.empty() && entry.ownerTag == "VideoTrack" && entry.scope == kScopeLayer && entry.param == "Opacity");
        CHECK(envelopeReason(built.doc, built.report, entry).find("the element VideoTrack") != std::string::npos);
    }
    {
        const Built built = buildXml(compositionWith("<ModifierEnvelope><points><point x=\"0\" y=\"0\" curve=\"1\"/></points></ModifierEnvelope>"));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(entry.param.empty() && entry.pointsTotal == 1 && entry.scope == kScopeComposition);
        CHECK(envelopeLine(built.doc, built.report, entry).find("a parameter that was not found, 1 point:") != std::string::npos);
    }
    {
        const Built built = buildXml(compositionWith("<ModifierEnvelope/>"));
        CHECK(built.doc.automation.envelopesTotal == 1 && built.doc.automation.envelopes[0].pointsTotal == 0 && built.doc.automation.pointsTotal == 0);
        CHECK(envelopeLine(built.doc, built.report, built.doc.automation.envelopes[0]).find("0 points") != std::string::npos);
        CHECK(reportText(built.doc, built.report, ReportContext{}).find("(parameter") == std::string::npos);
    }
    {
        const std::string bad = "<point x=\"abc\" y=\"1\" curve=\"1\"/><point x=\"1\" y=\"\" curve=\"4\"/><point x=\"2\" y=\"1\"/><point x=\"3\" y=\"nan\" curve=\"9\"/><point x=\"4\" y=\"2\" curve=\"x\"/><point x=\"5\" y=\"2\" curve=\"8\"/>";
        const Built built = buildXml(compositionWith(layerWith(0, "", "<Params name=\"Params\">" + envelopeParam("Opacity", bad) + "</Params>")));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(entry.pointsTotal == 6 && entry.points.size() == 6 && entry.pointsInvalid == 5);
        CHECK(entry.curves == std::vector<std::string>({"8"}));
        CHECK(!entry.points[0].valid && entry.points[0].x == "abc" && entry.points[5].valid);
        CHECK(envelopeLine(built.doc, built.report, entry).find("6 points (5 not numbers)") != std::string::npos);
        const json parsed = json::parse(fixedContext(built));
        CHECK(parsed["automation"]["envelopes"]["entries"][0]["pointsInvalid"] == 5);
    }
    {
        const Built built = buildXml(compositionWith(layerWith(0, "", "<Params name=\"Params\">" + envelopeParam("Opacity", points(1100)) + "</Params>")));
        const EnvelopeEntry& entry = built.doc.automation.envelopes.at(0);
        CHECK(entry.pointsTotal == 1100 && entry.points.size() == kMaxEnvelopePoints && built.doc.automation.pointsTotal == 1100);
        const json parsed = json::parse(fixedContext(built));
        CHECK(parsed["automation"]["envelopes"]["entries"][0]["pointsTotal"] == 1100 && parsed["automation"]["envelopes"]["entries"][0]["pointsListed"] == 1024);
        CHECK(reportText(built.doc, built.report, ReportContext{}).find("and 1084 more, the report file lists up to 1024 points") != std::string::npos);
    }
    {
        std::string crowd;
        for (int i = 0; i < 300; ++i) {
            crowd += layerWith(i % 4, "", "<Params name=\"Params\">" + envelopeParam("Opacity", points(2)) + "</Params>");
        }
        const Built built = buildXml(compositionWith(crowd));
        const AutomationInventory& a = built.doc.automation;
        CHECK(a.envelopesTotal == 300 && a.envelopes.size() == kMaxEnvelopes && a.envelopesDropped == 44 && a.pointsTotal == 600);
        const std::vector<Classification> envelopesClasses = classify(built.doc, built.report);
        const Classification* envelopes = findClass(envelopesClasses, "parameter envelopes");
        CHECK(envelopes != nullptr && envelopes->count == 300);
        const json parsed = json::parse(fixedContext(built));
        CHECK(parsed["automation"]["envelopes"]["total"] == 300 && parsed["automation"]["envelopes"]["listed"] == 256 && parsed["automation"]["envelopes"]["beyondLimit"] == 44);
        CHECK(reportText(built.doc, built.report, ReportContext{}).find("44 more envelopes beyond the limit of 256 are counted and not listed") != std::string::npos);
    }
    {
        std::string crowd;
        for (int i = 0; i < 600; ++i) {
            crowd += clipWith(i % 4, i % 9, generatorPass("FFGLGenerator", "KZMK", "<FFGLPlugin name=\"FFGLPlugin\" uniqueId=\"KZMK\"/>"));
        }
        const Built built = buildXml(compositionWith(deckWith(crowd)));
        const AutomationInventory& a = built.doc.automation;
        CHECK(a.generatorsTotal == 600 && a.generators.size() == kMaxGeneratorEntries && a.generatorsDropped == 88 && a.ffglGenerators == 600);
        const std::vector<Classification> ffglClasses = classify(built.doc, built.report);
        const Classification* ffgl = findClass(ffglClasses, "FFGL generators");
        CHECK(ffgl != nullptr && ffgl->count == 600);
        CHECK(reportText(built.doc, built.report, ReportContext{}).find("88 more generators beyond the limit of 512 are counted and not listed") != std::string::npos);
    }
    {
        std::string notes = "<Notes>";
        for (int i = 0; i < 40; ++i) {
            notes += "<Note text=\"note " + std::to_string(i) + "\"/>";
        }
        notes += "</Notes>";
        const Built built = buildXml(compositionWith(notes));
        const CompositionSettings& c = built.doc.automation.composition;
        CHECK(c.notesTotal == 40 && c.notesWithText == 40 && c.notes.size() == kMaxSettingEntries && settingsFound(built.doc) == 40);
        CHECK(reportText(built.doc, built.report, ReportContext{}).find("24 more notes are counted and not listed") != std::string::npos);
    }
}

void testBrokenAndEmpty() {
    Document cut;
    std::string error;
    CHECK(!parseDocument("<Composition><RenderPass baseType=\"Generator\" type=\"WireGenerator\"><Params><ParamRange name=\"a\"><ModifierEnvelope><points><point x=", cut, error));
    CHECK(cut.automation.envelopesTotal == 0 && cut.automation.generatorsTotal == 0 && cut.automation.areas.empty());
    Document notResolume;
    CHECK(!parseDocument("<Other><ModifierEnvelope/></Other>", notResolume, error));
    CHECK(notResolume.automation.envelopesTotal == 0);

    const Built empty = buildXml("<Composition/>");
    const AutomationInventory& a = empty.doc.automation;
    CHECK(a.envelopes.empty() && a.generators.empty() && a.areas.size() == 10 && settingsFound(empty.doc) == 0 && !a.composition.tempoPresent);
    CHECK(classify(empty.doc, empty.report).size() > 0);
    const std::vector<Classification> classes = classify(empty.doc, empty.report);
    CHECK(findClass(classes, "parameter envelopes") == nullptr && findClass(classes, "FFGL generators") == nullptr && findClass(classes, "Wire generators (patches)") == nullptr);
    CHECK(findClass(classes, "settings of the composition that are read and not taken over") == nullptr);
    CHECK(reportText(empty.doc, empty.report, ReportContext{}).find("Tempo controller: not in the file") != std::string::npos);
    const json parsed = json::parse(fixedContext(empty));
    CHECK(parsed["automation"]["envelopes"]["total"] == 0 && parsed["automation"]["composition"]["speed"].is_null() && parsed["automation"]["composition"]["relative"].is_null());

    std::string nested = "<Composition>";
    for (int i = 0; i < 90; ++i) {
        nested += "<ModifierEnvelope>";
    }
    for (int i = 0; i < 90; ++i) {
        nested += "</ModifierEnvelope>";
    }
    nested += "</Composition>";
    const Built deep = buildXml(nested);
    CHECK(deep.doc.automation.envelopesTotal == 90);
}

void testBuildUnchangedAndDeterministic() {
    for (const char* name : {kOld, kMade}) {
        const Built plain = buildFile(name);
        Document doc;
        std::string error;
        CHECK(loadDocument(pathText(realFilesDir() / name), doc, error));
        doc.automation = AutomationInventory{};
        const Built cleared = buildFrom(std::move(doc), false);
        CHECK(nvj::compositionToJson(*cleared.comp) == nvj::compositionToJson(*plain.comp));
        CHECK(cleared.report.clipsImported == plain.report.clipsImported && cleared.report.clipsGenerator == plain.report.clipsGenerator);

        const Built again = buildFile(name);
        CHECK(fixedContext(plain) == fixedContext(again));
        CHECK(reportText(plain.doc, plain.report, ReportContext{}) == reportText(again.doc, again.report, ReportContext{}));
        CHECK(automationJson(plain.doc, plain.report) == automationJson(again.doc, again.report));
        CHECK(automationText(plain.doc, plain.report) == automationText(again.doc, again.report));
    }
    const Built old = buildFile(kOld);
    CHECK(old.report.clipsGenerator == 1 && old.report.textClipsHeldBack == 2);
    const Built made = buildFile(kMade);
    CHECK(made.report.clipsGenerator == 13);

    const std::string project =
        "<Composition name=\"Old\"><Deck name=\"D\"><Clip layerIndex=\"0\" columnIndex=\"0\"><Params name=\"Params\"><Param name=\"Name\" value=\"a\"/></Params>"
        "<VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\a.mp4\"/></PrimarySource></VideoTrack></Clip></Deck></Composition>";
    const Built simple = buildXml(project);
    CHECK(simple.doc.automation.envelopes.empty() && simple.doc.automation.generators.empty() && settingsFound(simple.doc) == 0);
    const std::vector<Classification> classes = classify(simple.doc, simple.report);
    for (const Classification& item : classes) {
        CHECK(item.object.find("envelope") == std::string::npos && item.object.find("generators") == std::string::npos);
    }
}

json goldenJson(const char* name) {
    const Built built = buildFile(name);
    return automationJson(built.doc, built.report);
}

const char* goldenName(const char* file) {
    return std::strcmp(file, kOld) == 0 ? "arena-7.22.4-automation.json" : "arena-7.29.0-automation.json";
}

void testGolden(bool write) {
    for (const char* file : {kOld, kMade}) {
        const json current = goldenJson(file);
        const fs::path golden = realFilesDir() / "golden" / goldenName(file);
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
        for (const auto& entry : expected["envelopes"]["entries"]) {
            CHECK(entry["outcome"] == "not supported");
        }
        for (const auto& entry : expected["generators"]["entries"]) {
            CHECK(entry["outcome"] == "not converted");
        }
        CHECK(expected["notInFile"].size() == 10);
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
        for (const std::string& line : automationTableLines()) {
            std::printf("%s\n", line.c_str());
        }
        return 0;
    }
    if (write) {
        testGolden(true);
        return 0;
    }
    testRows();
    testDocumentTable();
    testDocumentsAgree();
    testEvidenceGuard();
    testTokensAndProbes();
    testAreaProbes();
    testRealOld();
    testRealMade();
    testUnreadPathList();
    testSyntheticEnvelopes();
    testBrokenAndEmpty();
    testBuildUnchangedAndDeterministic();
    testGolden(false);
    return testing::finish();
}
