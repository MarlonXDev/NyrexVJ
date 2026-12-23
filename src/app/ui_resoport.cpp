#include "app/app.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/resoport_apply.hpp"
#include "core/resoport_conflicts.hpp"
#include "core/sha256.hpp"
#include "core/generator_files.hpp"
#include "core/text_doc.hpp"
#include "media/media_image.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);

void copyText(char* target, size_t size, const std::string& text) {
    utf::copyTo(target, size, text);
}

std::string formatted(const char* format, ...) {
    char buffer[640];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    return buffer;
}

std::string libraryClipName(const std::string& libraryFile) {
    const std::string stem = pathToUtf8(pathFromUtf8(libraryFile).stem());
    return isVideoFileName(libraryFile) ? videoClipName(stem) : imageClipName(stem);
}

int placeholderClip(const std::string& fileName) {
    const std::string name = libraryClipName(fileName);
    const int existing = clipIndexByName(name);
    if (existing >= 0) {
        return clipLibrary()[static_cast<size_t>(existing)].missing ? existing : -1;
    }
    return clipIndexOrMissing(name);
}

std::string libraryNameAt(int index) {
    const std::vector<ClipDef>& library = clipLibrary();
    return index >= 0 && index < static_cast<int>(library.size()) ? library[static_cast<size_t>(index)].name : std::string();
}

std::vector<std::string> folderList(const char* text) {
    std::vector<std::string> out;
    if (text[0] != '\0') {
        out.push_back(text);
    }
    return out;
}

const char* modeName(int mode) {
    switch (static_cast<ResoPortMode>(mode)) {
    case ResoPortMode::Merge:
        return "merge";
    case ResoPortMode::NewPreset:
        return "new preset";
    case ResoPortMode::Replace:
        break;
    }
    return "replace";
}

template <typename LineAt>
void drawLines(const char* id, size_t count, LineAt lineAt) {
    ImGui::PushID(id);
    ImGui::BeginChild("##lines", ImVec2(0.0f, std::min(240.0f, ImGui::GetTextLineHeightWithSpacing() * static_cast<float>(count) + 24.0f)), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(count));
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            ImGui::TextDisabled("%s", lineAt(static_cast<size_t>(i)).c_str());
        }
    }
    ImGui::EndChild();
    ImGui::PopID();
}

void drawNames(const char* id, const std::vector<std::string>& names) {
    if (names.empty()) {
        return;
    }
    std::string line;
    const size_t shown = std::min(names.size(), resoport::kMaxListed);
    for (size_t i = 0; i < shown; ++i) {
        line += (i == 0 ? "" : ", ") + names[i];
    }
    ImGui::TextDisabled("%s", line.c_str());
    if (names.size() > shown) {
        ImGui::PushID(id);
        if (ImGui::TreeNode(formatted(tr("Show all %d"), static_cast<int>(names.size())).c_str())) {
            ImGui::BeginChild("##names", ImVec2(0.0f, std::min(180.0f, ImGui::GetTextLineHeightWithSpacing() * static_cast<float>(names.size()) + 8.0f)), ImGuiChildFlags_Borders);
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(names.size()));
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    ImGui::TextDisabled("%s", names[static_cast<size_t>(i)].c_str());
                }
            }
            ImGui::EndChild();
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

std::string stageText(const resoport::Progress& progress) {
    switch (static_cast<resoport::Stage>(progress.stage.load())) {
    case resoport::Stage::Reading:
        return tr("Reading the composition...");
    case resoport::Stage::Searching:
        return tr("Searching for the media files...");
    case resoport::Stage::Space:
        return tr("Checking the free space...");
    case resoport::Stage::Copying: {
        const std::string current = progress.current();
        return current.empty() ? std::string(tr("Importing media...")) : formatted(tr("Copying %s"), current.c_str());
    }
    case resoport::Stage::Backup:
        return tr("Saving the backup...");
    case resoport::Stage::RollingBack:
        return tr("Undoing the copies...");
    case resoport::Stage::Idle:
    case resoport::Stage::Done:
        break;
    }
    return tr("Importing media...");
}

const char* signatureText(resoport_pack::Signature signature) {
    return signature == resoport_pack::Signature::Unknown ? tr("not recognised") : resoport_pack::signatureKey(signature);
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < text.size()) {
        const size_t stop = text.find('\n', start);
        lines.push_back(text.substr(start, stop == std::string::npos ? std::string::npos : stop - start));
        if (stop == std::string::npos) {
            break;
        }
        start = stop + 1;
    }
    return lines;
}

void startFileListing(ResoPortDialog& d) {
    const std::string file = d.check.file;
    const std::shared_ptr<resoport::Progress> progress = d.progress;
    progress->reset();
    progress->stage.store(static_cast<int>(resoport::Stage::Reading));
    d.listLines.clear();
    d.listText.clear();
    const std::filesystem::path staging = pathFromUtf8(userDataDir()) / "resoport-staging";
    d.listJob = std::async(std::launch::async, [file, staging, progress]() {
        resoport_pack::cleanupStaging(staging, std::chrono::hours(1));
        resoport_pack::Options options;
        options.cancel = &progress->cancel;
        return resoport_pack::investigate(pathFromUtf8(file), staging, options);
    });
}

void drawFormatNotice(ResoPortDialog& d, bool busy) {
    if (!d.noticeShown) {
        return;
    }
    const resoport_pack::FileExam& exam = d.notice;
    ImGui::Spacing();
    if (ui::section(tr("This file cannot be imported"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", formatted(tr("File: %s"), exam.fileName.c_str()).c_str());
        ImGui::TextDisabled("%s", formatted(tr("Container, from the first bytes only: %s"), signatureText(exam.signature)).c_str());
        if (exam.notice == resoport_pack::NoticeKind::UnverifiedName) {
            ImGui::TextUnformatted(tr(".pack and .avc2 files are not supported. Their format is not documented and has never been checked against a real file, so NyrexVJ does not guess what is inside."));
        } else {
            ImGui::TextUnformatted(tr("Only archives named .zip, .tar, .tar.xz or .txz whose content fits the name are imported. This file is not one of them, so NyrexVJ does not unpack it."));
        }
        ImGui::TextUnformatted(tr("To use the content now, open the composition in Resolume and save it as an .avc file, or unpack the archive with another program or into a zip, and import that. Nothing was imported or changed."));
        if (exam.notice == resoport_pack::NoticeKind::UnverifiedName) {
            ImGui::TextDisabled("%s", tr("To ask for support of this file type, list the contents and send the list to the maintainers. It holds names and sizes only, no media. Read it before you send it."));
        }
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(tr("List the contents (nothing is imported)"))) {
            startFileListing(d);
        }
        d.listButton[0] = ImGui::GetItemRectMin().x;
        d.listButton[1] = ImGui::GetItemRectMin().y;
        d.listButton[2] = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
        d.listButton[3] = ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y;
        ImGui::EndDisabled();
        if (!d.listLines.empty()) {
            ImGui::SameLine();
            if (ImGui::Button(tr("Copy the list"))) {
                ImGui::SetClipboardText(d.listText.c_str());
            }
            drawLines("resoPortFileList", d.listLines.size(), [&d](size_t index) { return d.listLines[index]; });
        }
    }
}
}

void App::openResoPort(const std::string& path) {
    ResoPortDialog& d = resoPort_;
    d.open = true;
    d.focus = true;
    if (!path.empty()) {
        copyText(d.file, sizeof(d.file), path);
        startResoPortCheck();
    }
}

void App::cancelResoPort() {
    resoPort_.progress->cancel.store(true);
}

void App::restoreResoPort() {
    ResoPortDialog& d = resoPort_;
    if (!d.restorePoint || d.importJob.valid()) {
        return;
    }
    const std::shared_ptr<Composition> restore = d.restorePoint;
    const EditHistory::Project before = EditHistory::projectOf(engine_.comp);
    history_.checkpoint(engine_.comp);
    loadComposition(*restore, tr("The composition from before the import was restored. Undo brings the import back."));
    history_.checkpointProject(engine_.comp, before);
    const std::vector<std::string> shortfalls = resoport::applyShortfalls(*restore, engine_.comp);
    for (const std::string& line : shortfalls) {
        logLine("ResoPort restore: " + line);
    }
    d.restorePoint.reset();
    d.hasImported = false;
    d.message = tr("The composition from before the import was restored. Undo brings the import back.");
    if (!shortfalls.empty()) {
        d.message += "\n" + shortfalls.front();
    }
    d.messageGood = shortfalls.empty();
    d.outcome = shortfalls.empty() ? "restored" : "restored with problems";
}

std::vector<bool> App::resoPortSelection(int& noRoom) const {
    const ResoPortDialog& d = resoPort_;
    noRoom = 0;
    const resoport::Document& doc = d.check.document;
    const int declared = std::min(std::max(static_cast<int>(doc.decks.size()), doc.declaredDecks), kDeckCount);
    std::vector<bool> selection(static_cast<size_t>(kDeckCount), false);
    int freeSlots = kDeckCount;
    const bool merging = d.mode == static_cast<int>(ResoPortMode::Merge);
    if (merging) {
        freeSlots = 0;
        for (int i = 0; i < kDeckCount; ++i) {
            if (!engine_.comp.deckUsed[static_cast<size_t>(i)]) {
                ++freeSlots;
            }
        }
    }
    int placed = 0;
    for (int i = 0; i < declared; ++i) {
        if (!d.deckChosen[static_cast<size_t>(i)]) {
            continue;
        }
        if (merging && placed >= freeSlots) {
            ++noRoom;
            continue;
        }
        selection[static_cast<size_t>(i)] = true;
        ++placed;
    }
    return selection;
}

void App::rebuildResoPortPreview() {
    ResoPortDialog& d = resoPort_;
    d.previewDirty = false;
    if (!d.checked || !d.check.ok) {
        return;
    }
    resoport::BuildOptions options;
    options.deckSelected = resoPortSelection(d.decksNoRoom);
    options.allowExternal = d.allowExternal;
    options.applyApproximate = d.approximate;
    d.placeholderRoom = std::max(0, static_cast<int>(kMaxMissingClips) - static_cast<int>(missingClipCount()));
    std::set<std::string> kept;
    const int room = d.placeholderRoom;
    options.placeholderFor = [&kept, room](const std::string& fileName) {
        const std::string name = libraryClipName(fileName);
        if (kept.count(name) > 0) {
            return 0;
        }
        if (static_cast<int>(kept.size()) >= room) {
            return -1;
        }
        kept.insert(name);
        return 0;
    };
    options.clipNameAt = [](int) { return std::string("x"); };
    resoport::buildComposition(d.check.document, d.check.resolved, [](const std::string&) { return 0; }, d.preview, options);
    d.preview.merged = d.mode == static_cast<int>(ResoPortMode::Merge);
    d.automationLines = resoport::automationLines(d.check.document, d.preview);
    d.conflictLines = resoport::conflictLines(d.check.document, d.preview);
}

void App::startResoPortCheck() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() || d.importJob.valid() || d.listJob.valid()) {
        return;
    }
    d.noticeShown = false;
    d.listLines.clear();
    d.listText.clear();
    d.checked = false;
    d.hasImported = false;
    d.restorePoint.reset();
    d.reportMessage.clear();
    d.message.clear();
    d.failures.clear();
    d.outcome.clear();
    if (d.file[0] == '\0') {
        d.message = tr("Enter the path of a Resolume composition (.avc) first");
        d.messageGood = false;
        return;
    }
    const std::string file = d.file;
    const std::string folderText = d.folder;
    const std::vector<std::string> folders = folderList(d.folder);
    const std::shared_ptr<resoport::Progress> progress = d.progress;
    progress->reset();
    progress->stage.store(static_cast<int>(resoport::Stage::Reading));
    d.checkJob = std::async(std::launch::async, [file, folderText, folders, progress]() {
        ResoPortCheck result;
        result.file = file;
        result.folder = folderText;
        try {
            std::string documentFile = file;
            std::vector<std::string> searchFolders = folders;
            const resoport_pack::FileExam exam = resoport_pack::examineFile(pathFromUtf8(file));
            if (resoport_pack::importableArchive(exam, resoport_pack::detectContainer(pathFromUtf8(file)))) {
                const std::filesystem::path staging = pathFromUtf8(userDataDir()) / "resoport-import-staging";
                resoport_pack::cleanupStaging(staging, std::chrono::hours(1));
                resoport_pack::Options options;
                options.cancel = &progress->cancel;
                resoport_pack::ArchiveImport unpacked = resoport_pack::unpackForImport(pathFromUtf8(file), staging, options);
                if (!unpacked.unpacked.ok) {
                    result.cancelled = unpacked.unpacked.cancelled;
                    result.archiveError = unpacked.unpacked.message.empty() ? resoport_pack::describe(unpacked.unpacked.error) : unpacked.unpacked.message;
                    result.error = "The archive was not unpacked";
                    progress->stage.store(static_cast<int>(resoport::Stage::Done));
                    return result;
                }
                result.archiveStaging = unpacked.unpacked.staging;
                result.archiveComposition = unpacked.compositionName;
                documentFile = pathToUtf8(unpacked.composition);
                searchFolders.insert(searchFolders.begin(), pathToUtf8(unpacked.unpacked.root()));
            } else if (exam.readable && exam.notice != resoport_pack::NoticeKind::None) {
                result.exam = exam;
                result.refusedFormat = true;
                result.error = "Not a composition file";
                progress->stage.store(static_cast<int>(resoport::Stage::Done));
                return result;
            }
            result.ok = resoport::loadDocument(documentFile, result.document, result.error);
            if (result.ok && progress->cancel.load()) {
                result.ok = false;
                result.cancelled = true;
            }
            if (result.ok) {
                sha256FileHex(pathFromUtf8(file), result.sha256);
                progress->stage.store(static_cast<int>(resoport::Stage::Searching));
                resoport::MediaFinder finder(documentFile, searchFolders);
                finder.setCancel(&progress->cancel);
                result.resolved = resoport::resolveClips(result.document, finder);
                result.linksSkipped = finder.linksSkipped();
                result.indexCapped = finder.indexCapped();
                if (finder.cancelled()) {
                    result.ok = false;
                    result.cancelled = true;
                }
            }
            if (result.ok) {
                std::set<std::string> seen;
                for (size_t i = 0; i < result.document.clips.size(); ++i) {
                    const resoport::ClipInfo& clip = result.document.clips[i];
                    if (clip.deck >= 0 && clip.deck < kDeckCount && clip.source == resoport::SourceKind::Media) {
                        ++result.deckClips[static_cast<size_t>(clip.deck)];
                    }
                    if (i < result.resolved.size() && result.resolved[i].ambiguous && seen.insert(clip.path).second) {
                        ResoPortAmbiguity entry;
                        entry.recordedPath = clip.path;
                        entry.shownName = resoport::parseRecordedPath(clip.path).name;
                        entry.candidates = result.resolved[i].candidates;
                        result.ambiguities.push_back(std::move(entry));
                    }
                }
                result.externalFolders = resoport::externalFolders(result.document, result.resolved);
            }
        } catch (const std::exception& error) {
            result.ok = false;
            result.error = error.what();
        } catch (...) {
            result.ok = false;
            result.error = "unknown error";
        }
        progress->stage.store(static_cast<int>(resoport::Stage::Done));
        return result;
    });
}

void App::startResoPortImport() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() || d.importJob.valid() || !d.checked || !d.check.ok) {
        return;
    }
    if (std::strcmp(d.file, d.checkedFile.c_str()) != 0 || std::strcmp(d.folder, d.checkedFolder.c_str()) != 0) {
        d.message = tr("The path or the folder was changed. Check the file again first.");
        d.messageGood = false;
        return;
    }
    if (d.previewDirty) {
        rebuildResoPortPreview();
    }
    const ResoPortMode mode = static_cast<ResoPortMode>(d.mode);
    if (d.preview.decksImported == 0) {
        d.message = d.decksNoRoom > 0 ? std::string(tr("The open composition has no free deck for the chosen decks")) : std::string(tr("No deck is chosen"));
        d.messageGood = false;
        return;
    }
    if (mode == ResoPortMode::NewPreset && sanitizePresetName(d.presetName).empty()) {
        d.message = tr("Enter a name for the new preset first");
        d.messageGood = false;
        return;
    }
    d.message.clear();
    d.reportMessage.clear();
    d.failures.clear();
    d.outcome.clear();
    d.hasImported = false;
    d.restorePoint.reset();
    resoport::StageRequest request;
    request.files = d.preview.neededFiles;
    if (d.backup && mode != ResoPortMode::NewPreset) {
        request.backupOf = std::make_shared<Composition>(engine_.comp);
    }
    const std::shared_ptr<resoport::Progress> progress = d.progress;
    progress->reset();
    progress->stage.store(static_cast<int>(resoport::Stage::Space));
    d.importJob = std::async(std::launch::async, [request, progress]() {
        ResoPortImport result;
        result.staged = resoport::stageMedia(request, *progress);
        return result;
    });
}

void App::startResoPortReport(bool afterImport) {
    ResoPortDialog& d = resoPort_;
    if (d.reportJob.valid() || !d.checked || !d.check.ok) {
        return;
    }
    if (d.previewDirty) {
        rebuildResoPortPreview();
    }
    const resoport::Document document = d.check.document;
    const resoport::Report report = d.preview;
    std::unordered_map<std::string, std::string> library;
    resoport::ReportContext context;
    context.sourceFile = d.check.archiveComposition.empty() ? d.check.file : d.check.file + " (" + d.check.archiveComposition + ")";
    context.sourceSha256 = d.check.sha256;
    context.stamp = resoport::stampNow();
    context.linksSkipped = d.check.linksSkipped;
    context.indexCapped = d.check.indexCapped;
    context.mode = afterImport && d.hasImported ? d.appliedMode : std::string(modeName(d.mode)) + " (preview, nothing imported)";
    context.outcome = d.outcome;
    for (const resoport::Failure& failure : d.failures) {
        context.failures.push_back(std::string(resoport::failureKindName(failure.kind)) + ": " + failure.subject + (failure.reason.empty() ? std::string() : " (" + failure.reason + ")"));
    }
    if (afterImport && d.hasImported) {
        library = d.imported.staged.libraryNames;
        context.duplicatesMerged = d.imported.staged.duplicatesMerged;
        context.duplicateBytes = d.imported.staged.duplicateBytes;
        context.backupName = d.imported.staged.backupName;
    }
    d.reportMessage.clear();
    d.reportJob = std::async(std::launch::async, [document, report, context, library, afterImport]() mutable {
        ResoPortReportJob result;
        result.afterImport = afterImport;
        try {
            context.libraryNames = &library;
            resoport::ReportFiles written;
            const std::string folder = userDataDir() + "/resoport-reports";
            result.ok = resoport::writeReportFiles(folder, document.name, context.stamp, resoport::reportJson(document, report, context), resoport::reportText(document, report, context), written, result.error);
            result.textFile = written.text;
        } catch (const std::exception& error) {
            result.ok = false;
            result.error = error.what();
        } catch (...) {
            result.ok = false;
            result.error = "unknown error";
        }
        return result;
    });
}

void App::serviceResoPort() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() && d.checkJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            d.check = d.checkJob.get();
        } catch (const std::exception& error) {
            d.check = ResoPortCheck{};
            d.check.error = error.what();
        } catch (...) {
            d.check = ResoPortCheck{};
            d.check.error = "unknown error";
        }
        d.checked = d.check.ok;
        if (d.check.ok) {
            d.checkedFile = d.check.file;
            d.checkedFolder = d.check.folder;
            d.deckChosen.fill(true);
            d.allowExternal = false;
            d.decksNoRoom = 0;
            if (d.presetName[0] == '\0') {
                copyText(d.presetName, sizeof(d.presetName), sanitizePresetName(d.check.document.name.empty() ? std::string("Resolume import") : d.check.document.name));
            }
            rebuildResoPortPreview();
            d.message.clear();
        } else if (d.check.refusedFormat) {
            d.notice = d.check.exam;
            d.noticeShown = true;
            d.message.clear();
            logLine(std::string("ResoPort refused a file that is not a composition: container ") + resoport_pack::signatureKey(d.notice.signature) + ", " + (d.notice.notice == resoport_pack::NoticeKind::UnverifiedName ? "name .pack or .avc2" : "archive"));
        } else if (d.check.cancelled) {
            d.message = tr("Cancelled. Nothing was changed.");
            d.messageGood = false;
        } else if (!d.check.archiveError.empty()) {
            d.message = std::string(tr("The archive cannot be imported, nothing was changed.")) + "\n" + trMessage(d.check.archiveError);
            d.messageGood = false;
            logLine("ResoPort did not import an archive: " + d.check.archiveError);
        } else {
            d.message = d.check.error == "The file does not exist" ? std::string(tr("The file does not exist")) : std::string(tr("This file cannot be read as a Resolume composition")) + " (" + d.check.error + ")";
            d.messageGood = false;
            logLine("ResoPort check failed: " + d.check.error);
        }
    }
    if (d.listJob.valid() && d.listJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        resoport_pack::Investigation listed;
        try {
            listed = d.listJob.get();
        } catch (const std::exception& error) {
            listed.error = resoport_pack::ErrorKind::Internal;
            listed.message = error.what();
        } catch (...) {
            listed.error = resoport_pack::ErrorKind::Internal;
            listed.message = "unknown error";
        }
        d.listText = resoport_pack::formatInvestigation(listed);
        d.listLines = splitLines(d.listText);
        logLine(std::string("ResoPort listed the contents of a file: container ") + resoport_pack::signatureKey(listed.exam.signature) + ", " + std::to_string(listed.entryCount) + " entries, " + (listed.ok ? "listed" : listed.cancelled ? "cancelled" : "not listed"));
    }
    if (d.reportJob.valid() && d.reportJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        ResoPortReportJob done;
        try {
            done = d.reportJob.get();
        } catch (const std::exception& error) {
            done.error = error.what();
        } catch (...) {
            done.error = "unknown error";
        }
        d.reportGood = done.ok;
        d.reportMessage = done.ok ? formatted(tr("Report saved: %s"), done.textFile.c_str()) : std::string(tr("The report could not be saved"));
        logLine(done.ok ? "ResoPort report saved: " + done.textFile : "ResoPort report failed: " + done.error);
    }
    if (!d.importJob.valid() || d.importJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    ResoPortImport imported;
    try {
        imported = d.importJob.get();
    } catch (const std::exception& error) {
        imported.staged.failures.push_back({resoport::FailureKind::Internal, std::string(), error.what()});
    } catch (...) {
        imported.staged.failures.push_back({resoport::FailureKind::Internal, std::string(), "unknown error"});
    }
    resoport::StageResult& staged = imported.staged;
    d.failures = staged.failures;
    d.imported = imported;
    d.hasImported = false;
    const ResoPortMode mode = static_cast<ResoPortMode>(d.mode);
    if (!staged.ok) {
        std::string reason;
        for (const resoport::Failure& failure : staged.failures) {
            if (failure.kind != resoport::FailureKind::Cancelled) {
                reason = resoport::summarizeFailures(staged.failures, 3);
                break;
            }
        }
        if (staged.cancelled) {
            d.message = tr("Cancelled. Nothing was changed.");
        } else {
            d.message = std::string(tr("The import failed, nothing was changed.")) + (reason.empty() ? std::string() : "\n" + reason);
        }
        if (staged.rolledBack > 0) {
            d.message += "\n" + formatted(tr("%d copied files were removed again"), staged.rolledBack);
        }
        if (staged.rollbackFailed > 0) {
            d.message += "\n" + formatted(tr("%d copied files could not be removed, see the log"), staged.rollbackFailed);
        }
        d.messageGood = false;
        d.outcome = staged.cancelled ? "cancelled, nothing was changed" : "failed, nothing was changed";
        logLine("ResoPort import stopped: " + d.outcome + (reason.empty() ? std::string() : " - " + reason));
        return;
    }
    if (!staged.backupName.empty()) {
        refreshUserPresets();
    }
    int noRoomText = 0;
    const std::vector<bool> textDecks = resoPortSelection(noRoomText);
    std::map<std::string, std::string> textStems;
    if (d.approximate) {
        std::vector<std::string> takenStems = text::listTextDocs();
        for (const resoport::ClipInfo& clip : d.check.document.clips) {
            if (clip.source != resoport::SourceKind::Generator || !resoport::isTextGenerator(clip.generatorType) || !clip.textFound || clip.text.empty()) {
                continue;
            }
            if (clip.deck < 0 || static_cast<size_t>(clip.deck) >= textDecks.size() || !textDecks[static_cast<size_t>(clip.deck)]) {
                continue;
            }
            if (clip.layer < 0 || clip.layer >= kLayerCount || clip.column < 0 || clip.column >= kColumnCount) {
                continue;
            }
            const std::string stem = gen::uniqueName("Resolume " + (clip.name.empty() ? std::string("Text") : clip.name), takenStems);
            text::TextDoc doc;
            doc.text = clip.text;
            std::string error;
            if (text::saveTextDoc(stem, doc, error)) {
                takenStems.push_back(stem);
                textStems[clip.id] = stem;
                staged.created.push_back(pathToUtf8(text::textDocPath(stem)));
            } else {
                d.failures.push_back({resoport::FailureKind::Copy, clip.name, error});
            }
        }
    }
    rescanLibrary();
    engine_.syncLibrary();
    assetsDirty_ = true;
    convertScanPending_ = true;
    std::unordered_map<std::string, int> indexes;
    std::set<std::string> unmapped;
    for (const auto& item : staged.libraryNames) {
        const int index = clipIndexByName(libraryClipName(item.second));
        if (index >= 0) {
            indexes[item.first] = index;
        } else if (unmapped.insert(item.second).second) {
            d.failures.push_back({resoport::FailureKind::Mapping, item.second, "copied, but no clip of this name was found in the library"});
        }
    }
    resoport::BuildOptions options;
    int noRoom = 0;
    options.deckSelected = resoPortSelection(noRoom);
    options.allowExternal = d.allowExternal;
    options.applyApproximate = d.approximate;
    options.placeholderFor = placeholderClip;
    options.clipNameAt = libraryNameAt;
    options.textClipFor = [this, &textStems](const resoport::ClipInfo& clip) {
        const auto found = textStems.find(clip.id);
        return found == textStems.end() ? -1 : clipIndexByName(textClipName(found->second));
    };
    resoport::Report report;
    const std::shared_ptr<Composition> comp = std::make_shared<Composition>(resoport::buildComposition(d.check.document, d.check.resolved, [&indexes](const std::string& file) {
        const auto found = indexes.find(file);
        return found == indexes.end() ? -1 : found->second;
    }, report, options));
    report.merged = mode == ResoPortMode::Merge;
    d.appliedMode = modeName(d.mode);
    d.preview = report;
    d.automationLines = resoport::automationLines(d.check.document, d.preview);
    d.conflictLines = resoport::conflictLines(d.check.document, d.preview);
    bool applied = true;
    if (mode == ResoPortMode::Replace) {
        d.restorePoint = std::make_shared<Composition>(engine_.comp);
        const EditHistory::Project before = EditHistory::projectOf(engine_.comp);
        history_.checkpoint(engine_.comp);
        loadComposition(*comp, formatted(tr("Imported Resolume composition: %s"), comp->name.c_str()));
        history_.checkpointProject(engine_.comp, before);
        for (const std::string& line : resoport::applyShortfalls(*comp, engine_.comp)) {
            d.failures.push_back({resoport::FailureKind::Load, std::string(), line});
        }
    } else if (mode == ResoPortMode::Merge) {
        d.restorePoint = std::make_shared<Composition>(engine_.comp);
        history_.checkpoint(engine_.comp);
        const resoport::MergeResult merged = resoport::mergeDecks(engine_.comp, *comp, resoport::usedDecks(*comp));
        history_.checkpoint(engine_.comp);
        if (merged.decksNoRoom > 0) {
            d.failures.push_back({resoport::FailureKind::Load, std::string(), std::to_string(merged.decksNoRoom) + " decks found no free slot"});
        }
        toast(formatted(tr("Added %d decks from the Resolume composition"), merged.decksPlaced));
    } else {
        std::string error;
        const std::string name = sanitizePresetName(d.presetName);
        if (saveUserPreset(*comp, name, error)) {
            refreshUserPresets();
            toast(std::string(tr("Saved preset: ")) + name);
        } else {
            applied = false;
            d.failures.push_back({resoport::FailureKind::Load, name, error});
            int failed = 0;
            const int removed = resoport::rollbackCreated(staged.created, failed);
            rescanLibrary();
            engine_.syncLibrary();
            d.message = std::string(tr("The preset could not be saved, nothing was changed.")) + "\n" + trMessage(error);
            if (removed > 0) {
                d.message += "\n" + formatted(tr("%d copied files were removed again"), removed);
            }
            d.messageGood = false;
            d.outcome = "failed, the preset could not be saved; copied files were removed";
        }
    }
    if (!applied) {
        logLine("ResoPort import failed: " + d.outcome);
        return;
    }
    d.hasImported = true;
    int placed = report.clipsImported;
    d.message = formatted(tr("Imported %d clips, %d media files copied into the library"), placed, staged.copied);
    if (!staged.backupName.empty()) {
        d.message += "\n" + formatted(tr("Backup saved as preset: %s"), staged.backupName.c_str());
    }
    if (report.placeholders > 0) {
        d.message += "\n" + formatted(tr("%d cells hold a missing clip, link the files again in the media manager"), report.placeholders);
    }
    if (!d.failures.empty()) {
        d.message += "\n" + std::string(tr("Problems:")) + "\n" + resoport::summarizeFailures(d.failures, 4);
    }
    d.messageGood = d.failures.empty();
    d.outcome = d.failures.empty() ? "imported" : "imported with problems";
    startResoPortReport(true);
    logLine("ResoPort imported '" + comp->name + "' (" + d.appliedMode + "): " + std::to_string(report.clipsImported) + " clips, " + std::to_string(report.clipsMissing + report.clipsAmbiguous + report.clipsExternal) + " not linked, " + std::to_string(d.failures.size()) + " problems");
}

void App::drawResoPort() {
    serviceResoPort();
    ResoPortDialog& d = resoPort_;
    if (!d.open) {
        return;
    }
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ui::setNextWindowSize(ImVec2(std::min(740.0f, viewport->Size.x - 60.0f), std::min(700.0f, viewport->Size.y - 60.0f)), ImGuiCond_Appearing);
    ui::setNextWindowSizeConstraints(ImVec2(480.0f, 360.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (d.focus) {
        ImGui::SetNextWindowFocus();
        d.focus = false;
    }
    if (!ui::beginTool(trId("Resolume import (ResoPort)", "resoPortWindow"), &d.open, ImGuiWindowFlags_NoDocking)) {
        ImGui::End();
        return;
    }
    const bool checking = d.checkJob.valid();
    const bool importing = d.importJob.valid();
    const bool listing = d.listJob.valid();
    const bool busy = checking || importing || listing;
    const bool reporting = d.reportJob.valid();
    const bool stale = d.checked && (std::strcmp(d.file, d.checkedFile.c_str()) != 0 || std::strcmp(d.folder, d.checkedFolder.c_str()) != 0);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Reads a Resolume composition (.avc) and builds a NyrexVJ composition from it: media clips, clip names, layer blend modes, layer opacity and deck names. Effects, generators and other Resolume settings are not imported. You first see what would happen, nothing is changed until you press Import. You can also drop an .avc file onto the window."));
    ImGui::TextDisabled("%s", tr("The report lists every cell, every effect with its values and every element that was not read. It is saved in the data folder."));
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    ImGui::BeginDisabled(busy);
    const char* checkLabel = tr("Check file");
    const float checkWidth = ImGui::CalcTextSize(checkLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(-(checkWidth + ImGui::GetStyle().ItemSpacing.x));
    ImGui::InputTextWithHint("##resoPortFile", tr("Path of the .avc file"), d.file, sizeof(d.file));
    ImGui::SameLine();
    browseButton("resoPortFileBrowse", d.file, sizeof(d.file), platform::PickKind::OpenFile, "Resolume composition", "*.avc");
    ImGui::SameLine();
    if (ImGui::Button(checkLabel)) {
        startResoPortCheck();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##resoPortFolder", tr("Also look for media in this folder (optional)"), d.folder, sizeof(d.folder));
    ImGui::EndDisabled();

    if (busy) {
        const resoport::Progress& progress = *d.progress;
        ImGui::TextDisabled("%s", listing ? tr("Listing the contents of the file...") : stageText(progress).c_str());
        if (importing && progress.stage.load() == static_cast<int>(resoport::Stage::Copying) && progress.bytesTotal.load() > 0) {
            const float fraction = static_cast<float>(static_cast<double>(progress.bytesDone.load()) / static_cast<double>(progress.bytesTotal.load()));
            const std::string text = formatted(tr("%d of %d files"), progress.filesDone.load(), progress.filesTotal.load());
            ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(-FLT_MIN, 0.0f), text.c_str());
        }
        const bool cancelling = progress.cancel.load();
        ImGui::BeginDisabled(cancelling);
        if (ImGui::Button(tr("Cancel"))) {
            cancelResoPort();
        }
        ImGui::EndDisabled();
        if (cancelling) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("Cancelling..."));
        }
    }
    if (!d.message.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(d.messageGood ? kGood : kBad, "%s", d.message.c_str());
        ImGui::PopTextWrapPos();
    }
    drawFormatNotice(d, busy);
    if (d.restorePoint && d.hasImported && !busy) {
        if (ImGui::Button(tr("Restore the composition from before the import"))) {
            restoreResoPort();
        }
    }
    if (stale) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("The path or the folder was changed. Check the file again first."));
        ImGui::PopTextWrapPos();
    }

    if (d.checked && d.check.ok) {
        const resoport::Document& doc = d.check.document;
        if (d.previewDirty) {
            rebuildResoPortPreview();
        }
        const resoport::Report& r = d.preview;
        ImGui::Spacing();
        ui::sectionHeader(doc.name.empty() ? tr("Resolume composition") : doc.name.c_str());
        if (!doc.application.empty()) {
            ImGui::TextDisabled("%s", formatted(tr("Made with %s %d.%d"), doc.application.c_str(), doc.versionMajor, doc.versionMinor).c_str());
        }
        ImGui::BeginChild("##resoPortReport", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing() * 8.0f), ImGuiChildFlags_None);
        ImGui::PushTextWrapPos(0.0f);
        if (!doc.adapter.verified) {
            ImGui::TextColored(kWarn, "%s", tr("This file version was not checked against a real file. It is read with the layout of the verified versions."));
        }
        const int declared = std::min(std::max(static_cast<int>(doc.decks.size()), doc.declaredDecks), kDeckCount);
        if (declared > 0 && ImGui::TreeNodeEx(tr("Decks to import"), ImGuiTreeNodeFlags_DefaultOpen)) {
            for (int i = 0; i < declared; ++i) {
                const std::string name = i < static_cast<int>(doc.decks.size()) && !doc.decks[static_cast<size_t>(i)].name.empty() ? doc.decks[static_cast<size_t>(i)].name : std::string(tr("Deck")) + " " + std::to_string(i + 1);
                const std::string label = formatted(tr("%d  %s  (%d clips)"), i + 1, name.c_str(), d.check.deckClips[static_cast<size_t>(i)]) + "##deck" + std::to_string(i);
                ImGui::BeginDisabled(busy);
                if (ImGui::Checkbox(label.c_str(), &d.deckChosen[static_cast<size_t>(i)])) {
                    d.previewDirty = true;
                }
                ImGui::EndDisabled();
            }
            if (d.decksNoRoom > 0) {
                ImGui::TextColored(kWarn, "%s", formatted(tr("%d chosen decks do not fit, the open composition has no free deck for them"), d.decksNoRoom).c_str());
            }
            ImGui::TreePop();
        }
        if (!d.check.ambiguities.empty()) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d media files exist more than once under this name. Choose the right one, otherwise the cell keeps a missing clip."), static_cast<int>(d.check.ambiguities.size())).c_str());
            for (size_t i = 0; i < d.check.ambiguities.size(); ++i) {
                ResoPortAmbiguity& entry = d.check.ambiguities[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::SetNextItemWidth(-FLT_MIN);
                const std::string current = entry.picked >= 0 ? entry.candidates[static_cast<size_t>(entry.picked)].relative : std::string(tr("Not chosen"));
                if (ImGui::BeginCombo(entry.shownName.c_str(), current.c_str())) {
                    for (size_t c = 0; c < entry.candidates.size(); ++c) {
                        const std::string line = entry.candidates[c].relative + "  (" + std::to_string(entry.candidates[c].size / 1024) + " KiB)";
                        if (ImGui::Selectable(line.c_str(), static_cast<int>(c) == entry.picked)) {
                            entry.picked = static_cast<int>(c);
                            resoport::chooseCandidate(d.check.resolved, d.check.document, entry.recordedPath, entry.candidates[c].file);
                            d.previewDirty = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::PopID();
            }
        }
        if (!d.check.externalFolders.empty()) {
            ImGui::BeginDisabled(busy);
            if (ImGui::Checkbox(formatted(tr("Also copy media from outside the composition folder (%d folders)"), static_cast<int>(d.check.externalFolders.size())).c_str(), &d.allowExternal)) {
                d.previewDirty = true;
            }
            ImGui::EndDisabled();
            drawNames("externalFolders", d.check.externalFolders);
        }
        if (!d.conflictLines.empty()) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d conflicts between the file and NyrexVJ, nothing is approximated without being listed"), static_cast<int>(d.conflictLines.size())).c_str());
            if (ImGui::TreeNodeEx(tr("Conflicts, cells that are not placed and values taken over by name only"), ImGuiTreeNodeFlags_DefaultOpen)) {
                drawLines("conflicts", d.conflictLines.size(), [&d](size_t at) { return d.conflictLines[at]; });
                ImGui::TreePop();
            }
        }
        ImGui::TextColored(r.clipsImported > 0 ? kGood : kWarn, "%s", formatted(tr("%d clips will be imported"), r.clipsImported).c_str());
        if (r.labelsKept > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d clip names are shown on the cells"), r.labelsKept).c_str());
        }
        if (r.decksEmpty > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d decks without media are kept with their name"), r.decksEmpty).c_str());
        }
        if (r.clipsMissing > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d media files were not found, those cells keep a missing clip"), r.clipsMissing).c_str());
            drawNames("missing", r.missing);
            ImGui::TextDisabled("%s", tr("Put the media next to the .avc file or enter its folder above, then check again. Missing clips can also be linked later in the media manager."));
        }
        if (r.clipsAmbiguous > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips point to a file name that exists more than once, none is chosen"), r.clipsAmbiguous).c_str());
            drawNames("ambiguous", r.ambiguous);
        }
        if (r.clipsExternal > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips point to files outside the allowed folders, they are not copied"), r.clipsExternal).c_str());
            drawNames("external", r.external);
        }
        if (r.placeholders > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d cells will keep a missing clip with the recorded file name"), r.placeholders).c_str());
        }
        if (r.placeholdersLost > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d missing clips cannot be kept, the cells stay empty"), r.placeholdersLost).c_str());
        }
        if (r.clipsUnsupported > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips use a file type NyrexVJ cannot play"), r.clipsUnsupported).c_str());
            drawNames("unsupported", r.unsupported);
        }
        if (r.clipsGenerator > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d generator clips are not imported"), r.clipsGenerator).c_str());
        }
        if (r.clipsText > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d text generators become text clips with their text only, size, colour and position are not taken over"), r.clipsText).c_str());
        }
        if (r.textClipsHeldBack > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d text generators are not taken over because approximate values are off"), r.textClipsHeldBack).c_str());
        }
        if (r.clipsRouter + r.clipsOther > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips from other sources are not imported"), r.clipsRouter + r.clipsOther).c_str());
        }
        if (r.clipsSkippedPosition > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips lie outside the 16 layers and 32 columns"), r.clipsSkippedPosition).c_str());
        }
        if (r.cellsCollided > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips share a cell with an earlier clip and are not placed"), r.cellsCollided).c_str());
        }
        if (r.clipsDeselected > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d clips belong to decks that are not chosen"), r.clipsDeselected).c_str());
        }
        if (r.layersSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d layers beyond the fourth are ignored"), r.layersSkipped).c_str());
        }
        if (r.columnsSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d columns beyond the eighth are ignored"), r.columnsSkipped).c_str());
        }
        if (r.groupsTaken > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d layer groups are taken over"), r.groupsTaken).c_str());
        }
        if (r.groupsSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d layer groups are ignored, NyrexVJ has 2"), r.groupsSkipped).c_str());
        }
        if (r.decksSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d decks beyond the sixteenth are ignored"), r.decksSkipped).c_str());
        }
        const resoport::ChainCounts& chain = r.chainCounts;
        if (r.effectPasses - chain.applied > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d effects are not imported"), r.effectPasses - chain.applied).c_str());
        }
        if (chain.applied > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d effects were taken over into effect slots"), chain.applied).c_str());
        }
        if (chain.pluginMissing > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d effects need an FFGL plugin that NyrexVJ does not have, they are named in the report"), chain.pluginMissing).c_str());
        }
        if (chain.notApplied + chain.noSlot > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d effects could not be taken over, the reasons are in the report"), chain.notApplied + chain.noSlot).c_str());
        }
        if (!doc.chain.empty() && ImGui::TreeNode(tr("Effects in the effect lists of the file"))) {
            drawLines("effects", doc.chain.size(), [&doc, &r](size_t at) {
                return resoport::chainEffectLine(doc.chain[at], at < r.chainResults.size() ? &r.chainResults[at] : nullptr);
            });
            ImGui::TreePop();
        }
        const resoport::AutomationInventory& automation = doc.automation;
        if (automation.envelopesTotal > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d parameter envelopes are not imported, their points are in the report"), static_cast<int>(std::min<size_t>(automation.envelopesTotal, 2000000000u))).c_str());
        }
        if (automation.wireGenerators > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d Wire generators were not converted: the file holds their parameters but no patch"), automation.wireGenerators).c_str());
        }
        if (automation.ffglGenerators > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d FFGL generators need a plugin that NyrexVJ does not have"), automation.ffglGenerators).c_str());
        }
        if (resoport::settingsFound(doc) > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d settings of the composition were read and are not taken over, see the report"), resoport::settingsFound(doc)).c_str());
        }
        if (resoport::areasFound(doc) > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d kinds of elements from outputs, slices, mapping, masks, warping, dashboard, MIDI, OSC, DMX or a show timeline were found and are not converted, see the report"), resoport::areasFound(doc)).c_str());
        }
        if (resoport::areasNotFound(doc) > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d of the 10 areas looked for (outputs, slices, mapping, masks, warping, dashboard, MIDI, OSC, DMX, show timeline) are not in the file"), resoport::areasNotFound(doc)).c_str());
        }
        if (!d.automationLines.empty() && ImGui::TreeNode(tr("Automation, generators and settings in the file"))) {
            drawLines("automation", d.automationLines.size(), [&d](size_t at) { return d.automationLines[at]; });
            ImGui::TreePop();
        }
        const resoport::FieldCounts& fields = r.fieldCounts;
        if (fields.applied > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d position and scale values were taken over as approximations"), fields.applied).c_str());
        }
        if (fields.switchedOff > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d position and scale values are not taken over because approximate values are off"), fields.switchedOff).c_str());
        }
        if (fields.heldBack > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d position and scale values are held back because Position Y, rotation or an anchor of the same transform is set"), fields.heldBack).c_str());
        }
        if (fields.unsupportedTransform > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d transform values (Position Y, rotation, anchor) are not supported, their values are in the report"), fields.unsupportedTransform).c_str());
        }
        if (fields.passesInserted > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d transforms inserted into the effect list are not imported"), fields.passesInserted).c_str());
        }
        if (fields.unsupportedTransport > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clip transport values are not supported, their values are in the report"), fields.unsupportedTransport).c_str());
        }
        if (fields.discarded > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d transform and transport values belong to cells or layers that are not imported"), fields.discarded).c_str());
        }
        if (r.fieldsTotal > 0 && ImGui::TreeNode(tr("Transform and transport values in the file"))) {
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(r.fields.size()));
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    ImGui::TextDisabled("%s", resoport::fieldLine(r.fields[static_cast<size_t>(i)]).c_str());
                }
            }
            ImGui::TreePop();
        }
        if (fields.switchedOff + fields.heldBack + fields.applied > 0 || r.clipsText + r.textClipsHeldBack > 0) {
            ImGui::BeginDisabled(busy);
            if (ImGui::Checkbox(tr("Also take over values that are only approximate (position, scale, text clips)"), &d.approximate)) {
                d.previewDirty = true;
            }
            ImGui::EndDisabled();
            ImGui::TextDisabled("%s", tr("Off by default. Only Position X and Scale are taken over, and only where Position Y, rotation and anchors of the same transform are not set. Text generators become text clips with their text only. What these values are measured against in Resolume is not verified, so the picture may not match."));
        }
        for (const std::string& name : r.unknownBlends) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("Blend mode %s is unknown, Normal is used"), name.c_str()).c_str());
        }
        if (d.mode != static_cast<int>(ResoPortMode::Merge)) {
            if (doc.width > 0 && doc.height > 0 && !r.resolutionMatched) {
                const Resolution& chosen = kResolutions[static_cast<size_t>(resolutionIndexFor(doc.width, doc.height))];
                ImGui::TextColored(kWarn, "%s", formatted(tr("Resolution %d x %d is not available, %s is used"), doc.width, doc.height, chosen.label).c_str());
            }
            if (r.tempoTaken) {
                ImGui::TextDisabled("%s", formatted(tr("Tempo %.1f BPM is taken over"), doc.bpm).c_str());
            }
        } else {
            ImGui::TextDisabled("%s", tr("Merging keeps the tempo and the picture size of the open composition."));
        }
        if (!d.check.archiveComposition.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", formatted(tr("From the archive: %s. It was unpacked into a temporary folder; the media that are imported are copied into the library, and the folder is removed when you check another file or close NyrexVJ."), d.check.archiveComposition.c_str()).c_str());
            ImGui::PopTextWrapPos();
        }
        if (d.check.linksSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d links to media files were ignored"), d.check.linksSkipped).c_str());
        }
        if (d.check.indexCapped) {
            ImGui::TextColored(kWarn, "%s", tr("The folder holds very many files, the search stopped early. Enter a smaller folder if media is missing."));
        }
        if (d.hasImported && d.imported.staged.duplicatesMerged > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d media files had the same content as another one and were copied once"), d.imported.staged.duplicatesMerged).c_str());
        }
        if (doc.inventory.unreadNodes > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d elements of the file are not read, see the report"), static_cast<int>(std::min<size_t>(doc.inventory.unreadNodes, 2000000000u))).c_str());
            if (ImGui::TreeNode(tr("Everything in the file that is not imported"))) {
                for (const resoport::EffectEntry& effect : doc.inventory.effects) {
                    std::string line = (effect.layer >= 0 ? "L" + std::to_string(effect.layer + 1) : std::string("-")) + (effect.column >= 0 ? " C" + std::to_string(effect.column + 1) : std::string()) + "  " + effect.name + " (" + effect.type + ")";
                    for (const auto& parameter : effect.parameters) {
                        line += "  " + parameter.first + "=" + parameter.second;
                    }
                    ImGui::TextDisabled("%s", line.c_str());
                }
                if (doc.inventory.pathsCapped) {
                    ImGui::TextColored(kWarn, "%s", tr("The file has more kinds of elements than can be listed, the rest is summed up as other paths"));
                }
                drawLines("unread", doc.inventory.unread.size(), [&doc](size_t at) {
                    const resoport::PathSummary& path = doc.inventory.unread[at];
                    return path.path + "  x" + std::to_string(path.count);
                });
                ImGui::TreePop();
            }
        }
        if (!d.reportMessage.empty()) {
            ImGui::TextColored(d.reportGood ? kGood : kBad, "%s", d.reportMessage.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::EndChild();

        ImGui::BeginDisabled(busy);
        const int previousMode = d.mode;
        ImGui::RadioButton(tr("Replace the open composition"), &d.mode, static_cast<int>(ResoPortMode::Replace));
        ImGui::RadioButton(tr("Add the decks to the open composition"), &d.mode, static_cast<int>(ResoPortMode::Merge));
        ImGui::RadioButton(tr("Save as a new preset, keep the open composition"), &d.mode, static_cast<int>(ResoPortMode::NewPreset));
        if (previousMode != d.mode) {
            d.previewDirty = true;
        }
        if (d.mode == static_cast<int>(ResoPortMode::NewPreset)) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##resoPortPreset", tr("Name of the new preset"), d.presetName, sizeof(d.presetName));
        } else {
            ImGui::Checkbox(tr("Save a backup of the open composition as a preset"), &d.backup);
        }
        ImGui::EndDisabled();
        if (d.mode == static_cast<int>(ResoPortMode::Replace) && !d.hasImported) {
            int decksInUse = 0;
            for (const bool used : engine_.comp.deckUsed) {
                decksInUse += used ? 1 : 0;
            }
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", formatted(tr("The open composition \"%s\" with %d decks in use is replaced. Undo and the restore point bring it back."), engine_.comp.name.c_str(), decksInUse).c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The media files are copied into the library. If something fails or you cancel, the files copied so far are removed again and nothing is changed."));
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(busy || stale);
        if (ImGui::Button(tr("Import"))) {
            startResoPortImport();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(busy || reporting || stale);
        if (ImGui::Button(tr("Save report"))) {
            startResoPortReport(d.hasImported);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Close"))) {
            d.open = false;
        }
    }
    ImGui::End();
}

}
