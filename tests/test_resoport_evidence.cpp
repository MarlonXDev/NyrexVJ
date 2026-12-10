#include "check.hpp"

#include "core/composition.hpp"
#include "core/resoport.hpp"
#include "core/resoport_automation.hpp"
#include "core/resoport_blend.hpp"
#include "core/resoport_conflicts.hpp"
#include "core/resoport_effect_map.hpp"
#include "core/resoport_evidence.hpp"
#include "core/resoport_mapping.hpp"
#include "core/sha256.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace nvj::resoport;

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
    int skipped = 0;
    for (const std::string& line : linesOf(text.substr(from + begin.size(), to - from - begin.size()))) {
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

std::map<std::string, std::vector<std::string>> fixtureLines() {
    std::map<std::string, std::vector<std::string>> out;
    for (const EvidenceFile& file : evidenceFiles()) {
        out[file.shortName] = linesOf(readFile(realFilesDir() / file.fileName));
    }
    return out;
}

void testFiles() {
    const std::vector<EvidenceFile>& files = evidenceFiles();
    CHECK(files.size() == 2);
    const std::string readme = readFile(realFilesDir() / "README.md");
    CHECK(!readme.empty());
    std::set<std::string> shorts;
    for (const EvidenceFile& file : files) {
        CHECK(shorts.insert(file.shortName).second);
        const fs::path path = realFilesDir() / file.fileName;
        CHECK(fs::exists(path));
        std::string hex;
        CHECK(nvj::sha256FileHex(path, hex));
        if (hex != file.sha256) {
            std::fprintf(stderr, "%s has the SHA-256 %s, the table says %s\n", file.fileName, hex.c_str(), file.sha256);
        }
        CHECK(hex == file.sha256);
        CHECK(readme.find(file.fileName) != std::string::npos);
        CHECK(readme.find(file.sha256) != std::string::npos);
        CHECK(fs::exists(realFilesDir() / file.licenseFile));
        CHECK(readme.find(file.licenseFile) != std::string::npos);
        CHECK(std::string(file.origin).find("MIT") != std::string::npos);
        const std::string licence = readFile(realFilesDir() / file.licenseFile);
        CHECK(licence.find("MIT License") != std::string::npos || licence.find("Permission is hereby granted") != std::string::npos);
    }
    CHECK(files[0].shortName == std::string("7.22.4") && files[1].shortName == std::string("7.29.0"));
    const std::string attributes = readFile(fs::path(NYREXVJ_TEST_DATA) / ".." / ".." / ".gitattributes");
    CHECK(attributes.find("tests/data/resoport") != std::string::npos);
}

void testEveryEntryAgainstItsLine() {
    const std::map<std::string, std::vector<std::string>> files = fixtureLines();
    const std::vector<EvidenceEntry> entries = evidenceEntries();
    const size_t expected = mappingRows().size() + blendRows().size() + effectRows().size() + effectSettingRows().size() + automationRows().size();
    CHECK(entries.size() == expected);
    CHECK(entries.size() == 23 + 25 + 5 + 8 + 30);

    std::set<std::string> ids;
    int cited = 0;
    int none = 0;
    for (const EvidenceEntry& entry : entries) {
        CHECK(!entry.id.empty());
        if (!ids.insert(entry.id).second) {
            std::fprintf(stderr, "the id %s is used by two entries\n", entry.id.c_str());
        }
        CHECK(ids.count(entry.id) == 1);
        CHECK(!entry.table.empty());
        if (entry.evidence == "none") {
            ++none;
            continue;
        }
        ++cited;
        const EvidenceSpot spot = parseEvidence(entry.evidence);
        CHECK(spot.valid);
        const auto found = files.find(spot.file);
        CHECK(found != files.end());
        if (!spot.valid || found == files.end()) {
            continue;
        }
        CHECK(spot.line >= 1 && static_cast<size_t>(spot.line) <= found->second.size());
        if (spot.line < 1 || static_cast<size_t>(spot.line) > found->second.size()) {
            continue;
        }
        const std::string& line = found->second[static_cast<size_t>(spot.line - 1)];
        const bool holds = evidenceLineHolds(line, entry);
        if (!holds) {
            std::fprintf(stderr, "%s (%s) cites %s, which does not hold it:\n  %.300s\n", entry.id.c_str(), entry.table.c_str(), entry.evidence.c_str(), line.c_str());
        }
        CHECK(holds);
    }
    std::printf("%zu entries, %d cite a line of a real file, %d cite none\n", entries.size(), cited, none);
    CHECK(cited + none == static_cast<int>(entries.size()));
    CHECK(cited > 40);
}

void testNothingWithoutALineIsMapped() {
    int nameOnly = 0;
    for (const EvidenceEntry& entry : evidenceEntries()) {
        if (entry.evidence != "none") {
            continue;
        }
        CHECK(entry.accuracy != MapAccuracy::Exact);
        if (entry.table == "blend mode") {
            CHECK(entry.accuracy == MapAccuracy::Approximate);
            ++nameOnly;
            continue;
        }
        if (entry.accuracy != MapAccuracy::NotSupported) {
            std::fprintf(stderr, "%s has no line in a real file and is %s\n", entry.id.c_str(), accuracyName(entry.accuracy));
        }
        CHECK(entry.accuracy == MapAccuracy::NotSupported);
    }
    CHECK(nameOnly == 23);
    CHECK(effectTableMapsAnything(effectRows()));
    for (const EffectRow& row : effectRows()) {
        const bool text = std::string(row.target) == "Text";
        CHECK(row.accuracy == (text ? MapAccuracy::Approximate : MapAccuracy::NotSupported) && row.params.empty());
    }
    for (const EvidenceEntry& entry : evidenceEntries()) {
        if (entry.table == "effect type" || entry.table == "automation, generator and composition setting") {
            CHECK(entry.accuracy == MapAccuracy::NotSupported || entry.evidence != "none");
        }
    }
    int exactWithLine = 0;
    for (const EvidenceEntry& entry : evidenceEntries()) {
        if (entry.accuracy == MapAccuracy::Exact) {
            CHECK(entry.evidence != "none");
            ++exactWithLine;
        }
    }
    CHECK(exactWithLine >= 6);
}

void testBlendTable() {
    const std::vector<BlendRow>& rows = blendRows();
    CHECK(rows.size() == 25);
    std::set<std::string> keys;
    std::set<int> targets;
    int seen = 0;
    for (const BlendRow& row : rows) {
        CHECK(keys.insert(blendKey(row.resolumeName)).second);
        bool known = false;
        CHECK(blendModeFor(row.resolumeName, known) == row.target && known);
        CHECK(std::string(row.targetName) == nvj::blendName(row.target));
        targets.insert(row.target);
        CHECK(findBlendRow(row.resolumeName) == &row);
        CHECK(std::string(row.reason).size() > 20);
        if (blendSeenInRealFile(row)) {
            ++seen;
            CHECK(row.accuracy == MapAccuracy::Exact);
            CHECK(std::string(row.uniqueTypeId).size() == 4);
        } else {
            CHECK(row.accuracy == MapAccuracy::Approximate);
            CHECK(std::string(row.uniqueTypeId).empty());
            CHECK(std::string(row.reason).find("no real Resolume file") != std::string::npos);
        }
    }
    CHECK(seen == 2);
    CHECK(targets.size() == static_cast<size_t>(nvj::BlendModeCount));

    for (const char* spelling : {"soft light", "Soft_Light", "SOFTLIGHT", "softlight"}) {
        bool known = false;
        CHECK(blendModeFor(spelling, known) == nvj::BlendSoftLight && known);
        CHECK(findBlendRow(spelling) == &blendRow("blend.soft_light"));
    }
    bool known = true;
    CHECK(blendModeFor("Plasma Mix", known) == nvj::BlendNormal && !known);
    CHECK(findBlendRow("Plasma Mix") == nullptr);
    known = false;
    CHECK(blendModeFor("", known) == nvj::BlendNormal && known);
    CHECK(findBlendRow("") == nullptr);
    CHECK(blendModeFor(" - ", known) == nvj::BlendNormal && known);

    const std::map<std::string, std::vector<std::string>> files = fixtureLines();
    std::set<std::string> realBlendNames;
    for (const auto& entry : files) {
        const std::vector<std::string>& lines = entry.second;
        for (size_t i = 0; i + 1 < lines.size(); ++i) {
            if (lines[i].find("<ChoosableMixer name=\"Blend\">") == std::string::npos) {
                continue;
            }
            for (size_t k = i + 1; k < lines.size() && k < i + 4; ++k) {
                const size_t at = lines[k].find("baseType=\"Mixer\"");
                if (at == std::string::npos) {
                    continue;
                }
                const size_t typeAt = lines[k].find(" type=\"");
                CHECK(typeAt != std::string::npos);
                if (typeAt == std::string::npos) {
                    break;
                }
                const size_t end = lines[k].find('"', typeAt + 7);
                const std::string type = lines[k].substr(typeAt + 7, end - typeAt - 7);
                realBlendNames.insert(type);
                const BlendRow* row = findBlendRow(type);
                CHECK(row != nullptr);
                if (row != nullptr) {
                    CHECK(blendSeenInRealFile(*row));
                    const EvidenceSpot spot = parseEvidence(row->evidence);
                    CHECK(spot.valid);
                    CHECK(lines[k].find("uniqueTypeId=\"" + std::string(row->uniqueTypeId) + "\"") != std::string::npos);
                }
                break;
            }
        }
    }
    CHECK(realBlendNames == std::set<std::string>({"Alpha", "Add"}));
}

void testBlendReportIsNotSilent() {
    const std::string xml =
        "<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"Blends\" numDecks=\"1\" numLayers=\"4\" numColumns=\"2\">"
        "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />"
        "<CompositionInfo name=\"Blends\" width=\"1920\" height=\"1080\" />"
        "<Layer layerIndex=\"0\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Add\" type=\"Add\" uniqueTypeId=\"A005\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>"
        "<Layer layerIndex=\"1\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Multiply\" type=\"Multiply\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>"
        "<Layer layerIndex=\"2\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Plasma\" type=\"PlasmaMix\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>"
        "<Layer layerIndex=\"3\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Alpha\" type=\"Alpha\" uniqueTypeId=\"A006\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>"
        "<Deck><Params name=\"Params\"><Param name=\"Name\" value=\"Deck\" /></Params></Deck></Composition>";
    Document doc;
    std::string error;
    CHECK(parseDocument(xml, doc, error));
    Report report;
    const nvj::Composition comp = buildComposition(doc, {}, [](const std::string&) { return 0; }, report);
    CHECK(comp.layers[0].blend == nvj::BlendAdd && comp.layers[1].blend == nvj::BlendMultiply && comp.layers[2].blend == nvj::BlendNormal && comp.layers[3].blend == nvj::BlendNormal);
    CHECK(report.layerBlendsMapped == 3 && report.layerBlendsNameOnly == 1);
    CHECK(report.blendsNameOnly == std::vector<std::string>({"Multiply"}));
    CHECK(report.unknownBlends == std::vector<std::string>({"PlasmaMix"}));

    const std::vector<Classification> classes = classify(doc, report);
    int exact = 0;
    int nameOnly = 0;
    int unknown = 0;
    for (const Classification& item : classes) {
        if (item.object == "layer blend mode" && item.fidelity == Fidelity::Exact) {
            exact += item.count;
        }
        if (item.object == "layer blend mode (name only)" && item.fidelity == Fidelity::Approximate) {
            nameOnly += item.count;
            CHECK(!item.reason.empty());
        }
        if (item.object == "layer blend mode" && item.fidelity == Fidelity::Approximate) {
            unknown += item.count;
        }
    }
    CHECK(exact == 2 && nameOnly == 1 && unknown == 1);

    const std::vector<std::string> lines = conflictLines(doc, report);
    int multiply = 0;
    int plasma = 0;
    int add = 0;
    for (const std::string& line : lines) {
        multiply += line.find("Layer 2: the blend mode Multiply is taken over by its name") != std::string::npos ? 1 : 0;
        plasma += line.find("Layer 3: the blend mode PlasmaMix has no counterpart") != std::string::npos ? 1 : 0;
        add += line.find("Add") != std::string::npos && line.find("Layer 1") != std::string::npos ? 1 : 0;
    }
    CHECK(multiply == 1 && plasma == 1 && add == 0);
    CHECK(lines.size() == 2);

    ReportContext context;
    context.stamp = "2026-12-04 10-00-00";
    const std::string json = reportJson(doc, report, context);
    const nlohmann::json parsed = nlohmann::json::parse(json);
    CHECK(parsed["counts"]["layerBlendsNameOnly"].get<int>() == 1 && parsed["counts"]["layerBlendsMapped"].get<int>() == 3);
    CHECK(parsed["media"]["blendsNameOnly"] == nlohmann::json::array({"Multiply"}));
    CHECK(parsed["media"]["unknownBlends"] == nlohmann::json::array({"PlasmaMix"}));
    const std::string text = reportText(doc, report, context);
    CHECK(text.find("Blend modes taken over by their name only") != std::string::npos);
}

void testDocumentPage() {
    const std::string page = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT_EVIDENCE.md");
    CHECK(!page.empty());
    const std::vector<std::string> files = tableRows(page, "<!-- evidence-files:begin -->", "<!-- evidence-files:end -->");
    CHECK(files == evidenceFileLines());
    const std::vector<std::string> entries = tableRows(page, "<!-- evidence-entries:begin -->", "<!-- evidence-entries:end -->");
    if (entries != evidenceEntryLines()) {
        std::fprintf(stderr, "docs/RESOPORT_EVIDENCE.md differs from the code, the rows it should hold are:\n");
        for (const std::string& line : evidenceEntryLines()) {
            std::fprintf(stderr, "%s\n", line.c_str());
        }
    }
    CHECK(entries == evidenceEntryLines());
    const std::vector<std::string> counts = tableRows(page, "<!-- evidence-counts:begin -->", "<!-- evidence-counts:end -->");
    CHECK(counts == evidenceCountLines());
    const std::vector<std::string> blends = tableRows(page, "<!-- blend:begin -->", "<!-- blend:end -->");
    CHECK(blends == blendTableLines());
    CHECK(page.find("RESOPORT_MAPPING.md") != std::string::npos && page.find("RESOPORT_EFFECTS.md") != std::string::npos && page.find("RESOPORT_AUTOMATION.md") != std::string::npos);

    const std::string mapping = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT_MAPPING.md");
    CHECK(mapping.find("RESOPORT_EVIDENCE.md") != std::string::npos);
    const std::string main = readFile(fs::path(NYREXVJ_DOCS_DIR) / "RESOPORT.md");
    CHECK(main.find("RESOPORT_EVIDENCE.md") != std::string::npos);
    CHECK(main.find("approximate for unknown ones (Normal)") == std::string::npos);
}

}

void printBlock(const char* name, const std::vector<std::string>& lines) {
    std::printf("<!-- %s:begin -->\n", name);
    for (const std::string& line : lines) {
        std::printf("%s\n", line.c_str());
    }
    std::printf("<!-- %s:end -->\n", name);
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--print-doc") {
        printBlock("evidence-files", evidenceFileLines());
        printBlock("evidence-counts", evidenceCountLines());
        printBlock("evidence-entries", evidenceEntryLines());
        printBlock("blend", blendTableLines());
        return 0;
    }
    testFiles();
    testEveryEntryAgainstItsLine();
    testNothingWithoutALineIsMapped();
    testBlendTable();
    testBlendReportIsNotSilent();
    testDocumentPage();
    return testing::finish();
}
