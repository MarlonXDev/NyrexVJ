#include "check.hpp"

#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/resoport.hpp"
#include "core/resoport_check.hpp"
#include "core/resoport_conflicts.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace rp = nvj::resoport;

void setDataDir(const fs::path& path) {
    const std::string text = path.string();
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", text.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", text.c_str(), 1);
#endif
}

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void writeBytes(const fs::path& file, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << bytes;
}

std::string readFile(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::string utf8(const fs::path& path) {
    return nvj::pathToUtf8(path);
}

std::string listing(const fs::path& folder) {
    std::error_code ec;
    std::vector<std::string> names;
    for (const auto& entry : fs::recursive_directory_iterator(folder, ec)) {
        std::string line = fs::relative(entry.path(), folder, ec).generic_string();
        if (!entry.is_directory(ec)) {
            line += ":" + nvj::sha256Hex(readFile(entry.path()));
        }
        names.push_back(line);
    }
    std::sort(names.begin(), names.end());
    std::string out;
    for (const std::string& name : names) {
        out += name + "\n";
    }
    return out;
}

fs::path realFile(const char* name) {
    return fs::path(NYREXVJ_TEST_DATA) / "resoport" / name;
}

fs::path prepareShow(const char* fixture, const std::string& tag, bool withMedia) {
    const fs::path folder = scratch("resoport_check_show_" + tag);
    std::error_code ec;
    fs::copy_file(realFile(fixture), folder / "show.avc", fs::copy_options::overwrite_existing, ec);
    if (withMedia) {
        rp::Document doc;
        std::string error;
        CHECK(rp::loadDocument(utf8(folder / "show.avc"), doc, error));
        for (const rp::ClipInfo& clip : doc.clips) {
            if (clip.source == rp::SourceKind::Media && !clip.path.empty()) {
                const std::string name = rp::parseRecordedPath(clip.path).name;
                writeBytes(folder / "Media" / nvj::pathFromUtf8(name), "stub media " + name);
            }
        }
    }
    return folder;
}

nlohmann::json withoutStamp(nlohmann::json value) {
    if (value.is_object()) {
        for (const char* key : {"stamp", "generated", "time"}) {
            value.erase(key);
        }
        if (value.contains("source") && value["source"].is_object()) {
            value["source"].erase("file");
        }
    }
    return value;
}

void testTheCheckCommandOverTheRealFiles() {
    const fs::path data = scratch("resoport_check_data");
    setDataDir(data);
    const std::string dataBefore = listing(data);
    for (const char* fixture : {"arena-7.22.4-groups-transform-text.avc", "arena-7.29.0-four-groups-ffgl.avc"}) {
        const fs::path show = prepareShow(fixture, std::string(fixture).substr(6, 6), true);
        const std::string showBefore = listing(show);
        const fs::path out = scratch("resoport_check_out");

        rp::CheckRequest request;
        request.file = utf8(show / "show.avc");
        request.reportFolder = utf8(out);
        const rp::CheckResult one = rp::runCheck(request);
        CHECK(one.ok && one.exitCode == 0 && one.error.empty());
        CHECK(fs::exists(nvj::pathFromUtf8(one.jsonFile)) && fs::exists(nvj::pathFromUtf8(one.textFile)));
        CHECK(!one.lines.empty());
        std::string all;
        for (const std::string& line : one.lines) {
            all += line + "\n";
        }
        CHECK(all.find("Nothing was imported") != std::string::npos);
        CHECK(all.find("SHA-256: " + nvj::sha256Hex(readFile(realFile(fixture)))) != std::string::npos);
        CHECK(all.find("Conflicts:") != std::string::npos);
        CHECK(all.find("a version that was checked against a real file") != std::string::npos);

        const nlohmann::json json = nlohmann::json::parse(readFile(nvj::pathFromUtf8(one.jsonFile)));
        CHECK(json.contains("classification") && json.contains("counts") && json.contains("effectMapping") && json.contains("automation") && json.contains("fields"));
        CHECK(json["source"]["sha256"] == nvj::sha256Hex(readFile(realFile(fixture))));
        const std::string text = readFile(nvj::pathFromUtf8(one.textFile));
        CHECK(text.find("check only from the command line, nothing imported") != std::string::npos);

        CHECK(listing(show) == showBefore);
        CHECK(listing(data) == dataBefore);

        rp::CheckRequest again = request;
        again.reportFolder = utf8(scratch("resoport_check_out2"));
        const rp::CheckResult two = rp::runCheck(again);
        CHECK(two.ok);
        CHECK(two.lines.size() == one.lines.size());
        for (size_t i = 0; i + 3 < one.lines.size() && i + 3 < two.lines.size(); ++i) {
            CHECK(one.lines[i] == two.lines[i]);
        }
        const nlohmann::json second = nlohmann::json::parse(readFile(nvj::pathFromUtf8(two.jsonFile)));
        CHECK(withoutStamp(json["classification"]) == withoutStamp(second["classification"]));
        CHECK(json["counts"] == second["counts"]);
        CHECK(json["cells"] == second["cells"]);
        CHECK(json["fields"] == second["fields"]);
        CHECK(json["effectMapping"] == second["effectMapping"]);
        CHECK(json["automation"] == second["automation"]);
        CHECK(json["notMigrated"] == second["notMigrated"]);
        std::printf("%s: check wrote %s, a second run gave the same lines and the same report content\n", fixture, fs::path(nvj::pathFromUtf8(one.textFile)).filename().string().c_str());
    }
    CHECK(listing(data) == dataBefore);
}

void testTheCheckWithAndWithoutMedia() {
    setDataDir(scratch("resoport_check_data2"));
    const fs::path with = prepareShow("arena-7.22.4-groups-transform-text.avc", "with", true);
    const fs::path without = prepareShow("arena-7.22.4-groups-transform-text.avc", "without", false);
    rp::CheckRequest request;
    request.reportFolder = utf8(scratch("resoport_check_out3"));
    request.file = utf8(with / "show.avc");
    const rp::CheckResult found = rp::runCheck(request);
    request.file = utf8(without / "show.avc");
    request.reportFolder = utf8(scratch("resoport_check_out3b"));
    const rp::CheckResult missing = rp::runCheck(request);
    CHECK(found.ok && missing.ok);
    const nlohmann::json a = nlohmann::json::parse(readFile(nvj::pathFromUtf8(found.jsonFile)));
    const nlohmann::json b = nlohmann::json::parse(readFile(nvj::pathFromUtf8(missing.jsonFile)));
    CHECK(a["counts"]["clipsImported"].get<int>() == 4 && a["counts"]["clipsMissing"].get<int>() == 0);
    CHECK(b["counts"]["clipsImported"].get<int>() == 0 && b["counts"]["clipsMissing"].get<int>() == 4);
    CHECK(b["counts"]["placeholders"].get<int>() > 0);

    request.mediaFolders = {utf8(with / "Media")};
    request.reportFolder = utf8(scratch("resoport_check_out3c"));
    const rp::CheckResult viaFolder = rp::runCheck(request);
    CHECK(viaFolder.ok);
    const nlohmann::json c = nlohmann::json::parse(readFile(nvj::pathFromUtf8(viaFolder.jsonFile)));
    CHECK(c["counts"]["clipsImported"].get<int>() == 4);
    CHECK(c["counts"]["clipsExternal"].get<int>() == 0);
}

void testTheCheckSaysWhyItFailed() {
    setDataDir(scratch("resoport_check_data3"));
    const fs::path folder = scratch("resoport_check_bad");
    rp::CheckRequest request;
    request.reportFolder = utf8(scratch("resoport_check_out4"));

    request.file = std::string();
    rp::CheckResult result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1 && !result.error.empty());

    request.file = utf8(folder / "missing.avc");
    result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1 && !result.error.empty() && result.jsonFile.empty());

    writeBytes(folder / "garbage.avc", "this is not xml at all");
    request.file = utf8(folder / "garbage.avc");
    result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1 && !result.error.empty());

    writeBytes(folder / "doctype.avc", "<?xml version='1.0'?><!DOCTYPE x [<!ENTITY a \"b\">]><Composition/>");
    request.file = utf8(folder / "doctype.avc");
    result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1 && !result.error.empty());

    request.file = utf8(folder);
    result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1);

    const fs::path show = prepareShow("arena-7.22.4-groups-transform-text.avc", "blocked", true);
    writeBytes(folder / "not a folder", "a regular file");
    request.file = utf8(show / "show.avc");
    request.reportFolder = utf8(folder / "not a folder");
    result = rp::runCheck(request);
    CHECK(!result.ok && result.exitCode == 1 && !result.error.empty() && result.jsonFile.empty());
    CHECK(readFile(folder / "not a folder") == "a regular file");
}

std::string conflictXml(const std::string& tempo, const std::string& secondDeckName) {
    return "<?xml version='1.0' encoding='utf-8'?>\n<Composition name=\"Conflicts\" numDecks=\"2\" numLayers=\"10\" numColumns=\"18\">"
           "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" microVersion=\"4\" />"
           "<CompositionInfo name=\"Conflicts\" width=\"1920\" height=\"1080\" />" +
           (tempo.empty() ? std::string() : "<TempoController name=\"TempoController\"><ParamRange name=\"Tempo\" T=\"DOUBLE\" default=\"120\" value=\"" + tempo + "\"><PhaseSourceStatic /></ParamRange></TempoController>") +
           "<Group name=\"Group\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Screen\" type=\"Screen\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Group>"
           "<Layer layerIndex=\"0\" layerGroup=\"0\"><VideoTrack><ChoosableMixer name=\"Blend\"><RenderPass name=\"Overlay\" type=\"Overlay\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>"
           "<Deck><Params name=\"Params\"><Param name=\"Name\" value=\"First\" /></Params>"
           "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"0\"><Params name=\"Params\"><Param name=\"Name\" value=\"One\" /></Params><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\one.mp4\" /></PrimarySource></VideoTrack></Clip>"
           "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"0\"><Params name=\"Params\"><Param name=\"Name\" value=\"Twin\" /></Params><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\twin.mp4\" /></PrimarySource></VideoTrack></Clip>"
           "<Clip name=\"Clip\" layerIndex=\"17\" columnIndex=\"0\"><Params name=\"Params\"><Param name=\"Name\" value=\"Low\" /></Params><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\low.mp4\" /></PrimarySource></VideoTrack></Clip>"
           "<Clip name=\"Clip\" layerIndex=\"1\" columnIndex=\"33\"><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\wide.mp4\" /></PrimarySource></VideoTrack></Clip>"
           "</Deck><Deck><Params name=\"Params\"><Param name=\"Name\" value=\"" + secondDeckName + "\" /></Params></Deck></Composition>";
}

std::vector<std::string> conflictsOf(const std::string& xml, bool merged, rp::Document& doc, rp::Report& report) {
    std::string error;
    CHECK(rp::parseDocument(xml, doc, error));
    const std::vector<rp::ResolvedClip> resolved(doc.clips.size());
    rp::BuildOptions options;
    options.placeholderFor = [](const std::string&) { return 0; };
    rp::buildComposition(doc, resolved, [](const std::string&) { return 0; }, report, options);
    report.merged = merged;
    return rp::conflictLines(doc, report);
}

bool anyLine(const std::vector<std::string>& lines, const std::string& part) {
    return std::any_of(lines.begin(), lines.end(), [&part](const std::string& line) { return line.find(part) != std::string::npos; });
}

void testConflictList() {
    rp::Document doc;
    rp::Report report;
    const std::string longName(50, 'n');
    const std::vector<std::string> lines = conflictsOf(conflictXml("300", longName), false, doc, report);
    CHECK(doc.tempoOutOfRange && doc.bpm == 0.0f && doc.tempoRejected == 300.0f);
    CHECK(anyLine(lines, "Layer 1: the blend mode Overlay is taken over by its name as Overlay"));
    CHECK(anyLine(lines, "Layer group 1: the blend mode Screen is taken over by its name as Screen"));
    CHECK(anyLine(lines, "Deck 1, layer 1, column 1: the clip 'Twin' shares its cell with an earlier clip and is not placed"));
    CHECK(anyLine(lines, "Deck 1, layer 18, column 1: the clip 'Low' lies outside the 16 layers and 32 columns of NyrexVJ and is not placed"));
    CHECK(anyLine(lines, "Deck 1, layer 2, column 34: a clip lies outside the 16 layers and 32 columns of NyrexVJ and is not placed"));
    CHECK(anyLine(lines, "The tempo of the file, 300.00 BPM, is outside 40 to 240 BPM"));
    CHECK(anyLine(lines, "1 deck names are longer than 40 bytes and are cut"));
    CHECK(report.deckNamesCut == 1 && report.clipsSkippedPosition == 2 && report.cellsCollided == 1);
    CHECK(lines.size() == 7);
    CHECK(!anyLine(lines, "'One'"));

    const std::vector<rp::Classification> classes = rp::classify(doc, report);
    bool tempo = false;
    for (const rp::Classification& item : classes) {
        tempo = tempo || (item.object == "tempo" && item.fidelity == rp::Fidelity::NotSupported && item.reason.find("300.00 BPM") != std::string::npos);
        CHECK(!(item.object == "tempo" && item.reason.find("tempo controller is empty") != std::string::npos));
    }
    CHECK(tempo);

    rp::Document mergedDoc;
    rp::Report mergedReport;
    const std::vector<std::string> mergedLines = conflictsOf(conflictXml("300", "Short"), true, mergedDoc, mergedReport);
    CHECK(!anyLine(mergedLines, "The tempo of the file"));
    CHECK(!anyLine(mergedLines, "deck names are longer"));
    CHECK(mergedLines.size() == 5);

    rp::Document taken;
    rp::Report takenReport;
    const std::vector<std::string> takenLines = conflictsOf(conflictXml("128", "Short"), false, taken, takenReport);
    CHECK(taken.bpm == 128.0f && !taken.tempoOutOfRange && takenReport.tempoTaken);
    CHECK(!anyLine(takenLines, "tempo"));

    rp::Document calm;
    rp::Report calmReport;
    const std::vector<std::string> calmLines = conflictsOf("<Composition name=\"Calm\" numDecks=\"1\"><Deck><Params name=\"Params\"><Param name=\"Name\" value=\"Only\" /></Params></Deck></Composition>", false, calm, calmReport);
    CHECK(calmLines.empty());

    std::string many = "<?xml version='1.0'?><Composition name=\"Many\" numDecks=\"1\" numLayers=\"1\" numColumns=\"1\"><Deck><Params name=\"Params\"><Param name=\"Name\" value=\"D\" /></Params>";
    for (int i = 0; i < 100; ++i) {
        many += "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"" + std::to_string(40 + i) + "\"><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\c" + std::to_string(i) + ".mp4\" /></PrimarySource></VideoTrack></Clip>";
    }
    many += "</Deck></Composition>";
    rp::Document crowd;
    rp::Report crowdReport;
    const std::vector<std::string> crowdLines = conflictsOf(many, false, crowd, crowdReport);
    CHECK(crowdReport.clipsSkippedPosition == 100);
    CHECK(crowdLines.size() == rp::kMaxConflictCells + 1);
    CHECK(anyLine(crowdLines, "36 more cells are not placed, they are all in the report"));

    std::string tall = "<?xml version='1.0'?><Composition name=\"Tall\" numDecks=\"17\" numLayers=\"1\" numColumns=\"1\">";
    for (int deck = 0; deck < 17; ++deck) {
        tall += "<Deck><Params name=\"Params\"><Param name=\"Name\" value=\"D" + std::to_string(deck) + "\" /></Params>";
        if (deck == 16) {
            tall += "<Clip name=\"Clip\" layerIndex=\"0\" columnIndex=\"0\"><Params name=\"Params\"><Param name=\"Name\" value=\"Last\" /></Params><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\x\\last.mp4\" /></PrimarySource></VideoTrack></Clip>";
        }
        tall += "</Deck>";
    }
    tall += "</Composition>";
    rp::Document tallDoc;
    rp::Report tallReport;
    const std::vector<std::string> tallLines = conflictsOf(tall, false, tallDoc, tallReport);
    CHECK(tallDoc.decks.size() == 17);
    CHECK(anyLine(tallLines, "Deck 17, layer 1, column 1: the clip 'Last' belongs to a deck beyond the 16 decks of NyrexVJ and is not placed"));
}

}

int main() {
    testConflictList();
    testTheCheckCommandOverTheRealFiles();
    testTheCheckWithAndWithoutMedia();
    testTheCheckSaysWhyItFailed();
    return testing::finish();
}
