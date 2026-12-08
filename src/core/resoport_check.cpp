#include "core/resoport_check.hpp"

#include "core/log.hpp"
#include "core/resoport.hpp"
#include "core/resoport_conflicts.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <exception>
#include <set>

namespace nvj::resoport {

namespace {

constexpr size_t kPlaceholderRoom = 256;

std::string count(int value, const char* what) {
    return std::to_string(value) + " " + what;
}

void summary(const Document& doc, const Report& report, const CheckRequest& request, const std::string& sha, std::vector<std::string>& lines) {
    lines.push_back("File: " + request.file);
    lines.push_back("SHA-256: " + sha);
    lines.push_back("Made with: " + (doc.application.empty() ? std::string("(not named)") : doc.application) + " " + std::to_string(doc.versionMajor) + "." + std::to_string(doc.versionMinor) + "." + std::to_string(doc.versionMicro) +
                    (doc.adapter.verified ? std::string(", a version that was checked against a real file") : std::string(", NOT checked against a real file, read with the layout of the verified versions")));
    lines.push_back("Composition: " + doc.name + ", " + std::to_string(doc.width) + " x " + std::to_string(doc.height) + ", " + std::to_string(doc.decks.size()) + " decks, " + std::to_string(doc.layers.size()) + " layers, " + std::to_string(doc.clips.size()) + " clips");
    lines.push_back("Cells: " + count(report.clipsImported, "would be imported") + ", " + count(report.clipsMissing, "media not found") + ", " + count(report.clipsAmbiguous, "ambiguous") + ", " + count(report.clipsExternal, "outside the allowed folders") + ", " +
                    count(report.clipsUnsupported, "file type not playable") + ", " + count(report.clipsGenerator + report.textClipsHeldBack + report.clipsRouter + report.clipsOther, "not media") + ", " + count(report.clipsText, "text clips") + ", " + count(report.clipsSkippedPosition + report.cellsCollided, "not placed"));
    lines.push_back("Effects in the effect lists: " + count(report.chainCounts.applied, "taken over") + ", " + count(report.chainCounts.pluginMissing, "need a plugin") + ", " + count(report.chainCounts.notApplied + report.chainCounts.noSlot + report.chainCounts.unsupported, "not taken over"));
    lines.push_back("Transform and transport values: " + count(report.fieldCounts.applied, "taken over") + ", " + count(report.fieldCounts.switchedOff + report.fieldCounts.heldBack, "approximate, left out") + ", " +
                    count(report.fieldCounts.unsupportedTransform + report.fieldCounts.unsupportedTransport, "not supported"));
    lines.push_back("Automation: " + count(static_cast<int>(doc.automation.envelopesTotal), "envelopes") + ", " + count(doc.automation.wireGenerators + doc.automation.ffglGenerators + doc.automation.otherGenerators, "generators") + ", " + count(static_cast<int>(doc.inventory.unreadNodes), "elements not read"));
    const std::vector<std::string> conflicts = conflictLines(doc, report);
    lines.push_back("Conflicts: " + std::to_string(conflicts.size()));
    for (const std::string& line : conflicts) {
        lines.push_back("  - " + line);
    }
}

}

CheckResult runCheck(const CheckRequest& request) {
    CheckResult result;
    if (request.file.empty()) {
        result.error = "No file was given";
        return result;
    }
    try {
        Document doc;
        if (!loadDocument(request.file, doc, result.error)) {
            if (result.error.empty()) {
                result.error = "The file cannot be read";
            }
            return result;
        }
        std::string sha;
        sha256FileHex(pathFromUtf8(request.file), sha);
        MediaFinder finder(request.file, request.mediaFolders);
        const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);

        BuildOptions options;
        options.allowExternal = false;
        options.applyApproximate = false;
        std::set<std::string> kept;
        options.placeholderFor = [&kept](const std::string& fileName) {
            if (kept.count(fileName) > 0) {
                return 0;
            }
            if (kept.size() >= kPlaceholderRoom) {
                return -1;
            }
            kept.insert(fileName);
            return 0;
        };
        options.clipNameAt = [](int) { return std::string("x"); };
        Report report;
        buildComposition(doc, resolved, [](const std::string&) { return 0; }, report, options);

        ReportContext context;
        context.sourceFile = request.file;
        context.sourceSha256 = sha;
        context.stamp = stampNow();
        context.linksSkipped = finder.linksSkipped();
        context.indexCapped = finder.indexCapped();
        context.mode = "check only from the command line, nothing imported";

        const std::string folder = request.reportFolder.empty() ? userDataDir() + "/resoport-reports" : request.reportFolder;
        ReportFiles written;
        if (!writeReportFiles(folder, doc.name, context.stamp, reportJson(doc, report, context), reportText(doc, report, context), written, result.error)) {
            if (result.error.empty()) {
                result.error = "The report could not be written";
            }
            return result;
        }
        result.jsonFile = written.json;
        result.textFile = written.text;
        summary(doc, report, request, sha, result.lines);
        if (finder.linksSkipped() > 0) {
            result.lines.push_back(std::to_string(finder.linksSkipped()) + " links to media files were ignored");
        }
        if (finder.indexCapped()) {
            result.lines.push_back("The folder holds very many files, the search stopped early; give a smaller folder if media is missing");
        }
        result.lines.push_back("Report (text): " + written.text);
        result.lines.push_back("Report (JSON): " + written.json);
        result.lines.push_back("Nothing was imported and no file of the library, the presets or the open composition was changed.");
        result.ok = true;
        result.exitCode = 0;
    } catch (const std::exception& error) {
        result.ok = false;
        result.exitCode = 1;
        result.error = error.what();
    } catch (...) {
        result.ok = false;
        result.exitCode = 1;
        result.error = "unknown error";
    }
    return result;
}

}
