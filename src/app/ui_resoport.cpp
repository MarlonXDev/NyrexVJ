#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/sha256.hpp"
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
    std::snprintf(target, size, "%s", text.c_str());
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

std::string joined(const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) {
        if (!out.empty()) {
            out += ", ";
        }
        out += name;
    }
    return out;
}

std::vector<std::string> folderList(const char* text) {
    std::vector<std::string> out;
    if (text[0] != '\0') {
        out.push_back(text);
    }
    return out;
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

void App::startResoPortCheck() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() || d.importJob.valid()) {
        return;
    }
    d.checked = false;
    d.hasImported = false;
    d.reportMessage.clear();
    d.message.clear();
    if (d.file[0] == '\0') {
        d.message = tr("Enter the path of a Resolume composition (.avc) first");
        d.messageGood = false;
        return;
    }
    const std::string file = d.file;
    const std::vector<std::string> folders = folderList(d.folder);
    d.checkJob = std::async(std::launch::async, [file, folders]() {
        ResoPortCheck result;
        result.file = file;
        result.ok = resoport::loadDocument(file, result.document, result.error);
        if (result.ok) {
            sha256FileHex(pathFromUtf8(file), result.sha256);
            resoport::MediaFinder finder(file, folders);
            result.resolved = resoport::resolveClips(result.document, finder);
            result.linksSkipped = finder.linksSkipped();
        }
        return result;
    });
}

void App::startResoPortImport() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() || d.importJob.valid() || !d.checked || !d.check.ok) {
        return;
    }
    std::set<std::string> files;
    for (const resoport::ResolvedClip& clip : d.check.resolved) {
        if (!clip.file.empty()) {
            files.insert(clip.file);
        }
    }
    d.message.clear();
    d.reportMessage.clear();
    d.hasImported = false;
    const std::shared_ptr<Composition> snapshot = d.backup ? std::make_shared<Composition>(engine_.comp) : nullptr;
    d.importJob = std::async(std::launch::async, [files, snapshot]() {
        ResoPortImport result;
        if (snapshot) {
            const std::string name = resoport::backupPresetName(resoport::stampNow());
            std::string error;
            if (!saveUserPreset(*snapshot, name, error)) {
                result.backupFailed = true;
                return result;
            }
            result.backupName = name;
            for (const std::string& old : resoport::backupsToRemove(listUserPresets(), resoport::kMaxBackups)) {
                deleteUserPreset(old);
            }
        }
        const std::vector<std::string> listed(files.begin(), files.end());
        const resoport::DedupeResult dedupe = resoport::dedupeByContent(listed);
        result.duplicatesMerged = dedupe.merged;
        result.duplicateBytes = dedupe.bytesSaved;
        for (const std::string& file : listed) {
            const auto canonical = dedupe.canonical.find(file);
            if (canonical != dedupe.canonical.end() && canonical->second != file) {
                continue;
            }
            const ImportResult imported = importAsset(file);
            if (imported.kind == ImportKind::Media) {
                result.libraryNames[file] = imported.name;
                if (imported.added) {
                    ++result.copied;
                }
            } else {
                ++result.failed;
            }
        }
        for (const auto& item : dedupe.canonical) {
            if (item.first != item.second) {
                const auto found = result.libraryNames.find(item.second);
                if (found != result.libraryNames.end()) {
                    result.libraryNames[item.first] = found->second;
                }
            }
        }
        return result;
    });
}

void App::startResoPortReport(bool afterImport) {
    ResoPortDialog& d = resoPort_;
    if (d.reportJob.valid() || !d.checked || !d.check.ok) {
        return;
    }
    const resoport::Document document = d.check.document;
    resoport::Report report;
    std::unordered_map<std::string, std::string> library;
    if (afterImport && d.hasImported) {
        library = d.imported.libraryNames;
        report = d.preview;
    } else {
        resoport::buildComposition(document, d.check.resolved, [](const std::string&) { return 0; }, report);
    }
    resoport::ReportContext context;
    context.sourceFile = d.check.file;
    context.sourceSha256 = d.check.sha256;
    context.stamp = resoport::stampNow();
    context.linksSkipped = d.check.linksSkipped;
    if (afterImport && d.hasImported) {
        context.duplicatesMerged = d.imported.duplicatesMerged;
        context.duplicateBytes = d.imported.duplicateBytes;
        context.backupName = d.imported.backupName;
    }
    d.reportMessage.clear();
    d.reportJob = std::async(std::launch::async, [document, report, context, library, afterImport]() mutable {
        ResoPortReportJob result;
        result.afterImport = afterImport;
        context.libraryNames = &library;
        resoport::ReportFiles written;
        const std::string folder = userDataDir() + "/resoport-reports";
        result.ok = resoport::writeReportFiles(folder, document.name, context.stamp, resoport::reportJson(document, report, context), resoport::reportText(document, report, context), written, result.error);
        result.textFile = written.text;
        return result;
    });
}

void App::serviceResoPort() {
    ResoPortDialog& d = resoPort_;
    if (d.checkJob.valid() && d.checkJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        d.check = d.checkJob.get();
        d.checked = d.check.ok;
        if (d.check.ok) {
            resoport::buildComposition(d.check.document, d.check.resolved, [](const std::string&) { return 0; }, d.preview);
            d.message.clear();
        } else {
            d.message = d.check.error == "The file does not exist" ? std::string(tr("The file does not exist")) : std::string(tr("This file cannot be read as a Resolume composition")) + " (" + d.check.error + ")";
            d.messageGood = false;
        }
    }
    if (d.reportJob.valid() && d.reportJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const ResoPortReportJob done = d.reportJob.get();
        d.reportGood = done.ok;
        d.reportMessage = done.ok ? formatted(tr("Report saved: %s"), done.textFile.c_str()) : std::string(tr("The report could not be saved"));
        logLine(done.ok ? "ResoPort report saved: " + done.textFile : "ResoPort report failed: " + done.error);
    }
    if (d.importJob.valid() && d.importJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const ResoPortImport imported = d.importJob.get();
        if (imported.backupFailed) {
            d.message = tr("The backup could not be saved, nothing was changed");
            d.messageGood = false;
            logLine("ResoPort import stopped: the backup of the open composition could not be saved");
            return;
        }
        if (!imported.backupName.empty()) {
            refreshUserPresets();
        }
        rescanLibrary();
        engine_.syncLibrary();
        assetsDirty_ = true;
        convertScanPending_ = true;
        std::unordered_map<std::string, int> indexes;
        for (const auto& item : imported.libraryNames) {
            indexes[item.first] = clipIndexByName(libraryClipName(item.second));
        }
        resoport::Report report;
        const Composition comp = resoport::buildComposition(d.check.document, d.check.resolved, [&indexes](const std::string& file) {
            const auto found = indexes.find(file);
            return found == indexes.end() ? -1 : found->second;
        }, report);
        loadComposition(comp, formatted(tr("Imported Resolume composition: %s"), comp.name.c_str()));
        d.preview = report;
        d.imported = imported;
        d.hasImported = true;
        d.message = formatted(tr("Imported %d clips, %d media files copied into the library"), report.clipsImported, imported.copied);
        if (!imported.backupName.empty()) {
            d.message += "\n" + formatted(tr("Backup saved as preset: %s"), imported.backupName.c_str());
        }
        d.messageGood = true;
        startResoPortReport(true);
        logLine("ResoPort imported '" + comp.name + "': " + std::to_string(report.clipsImported) + " clips, " + std::to_string(report.clipsMissing) + " missing, " + std::to_string(imported.failed) + " copy failures");
    }
}

void App::drawResoPort() {
    serviceResoPort();
    ResoPortDialog& d = resoPort_;
    if (!d.open) {
        return;
    }
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ui::setNextWindowSize(ImVec2(std::min(700.0f, viewport->Size.x - 60.0f), std::min(620.0f, viewport->Size.y - 60.0f)), ImGuiCond_Appearing);
    ui::setNextWindowSizeConstraints(ImVec2(480.0f, 320.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (d.focus) {
        ImGui::SetNextWindowFocus();
        d.focus = false;
    }
    if (!ui::beginTool(trId("Resolume import (ResoPort)", "resoPortWindow"), &d.open, ImGuiWindowFlags_NoDocking)) {
        ImGui::End();
        return;
    }
    const bool busy = d.checkJob.valid() || d.importJob.valid();
    const bool reporting = d.reportJob.valid();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Reads a Resolume composition (.avc) and builds a NyrexVJ composition from it: media clips, layer blend modes, layer opacity and deck names. Effects, generators and other Resolume settings are not imported. You first see what would happen, nothing is changed until you press Import. You can also drop an .avc file onto the window."));
    ImGui::TextDisabled("%s", tr("The report lists every cell, every effect with its values and every element that was not read. It is saved in the data folder."));
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    ImGui::BeginDisabled(busy);
    const char* checkLabel = tr("Check file");
    const float checkWidth = ImGui::CalcTextSize(checkLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(-(checkWidth + ImGui::GetStyle().ItemSpacing.x));
    ImGui::InputTextWithHint("##resoPortFile", tr("Path of the .avc file"), d.file, sizeof(d.file));
    ImGui::SameLine();
    if (ImGui::Button(checkLabel)) {
        startResoPortCheck();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##resoPortFolder", tr("Also look for media in this folder (optional)"), d.folder, sizeof(d.folder));
    ImGui::EndDisabled();

    if (busy) {
        ImGui::TextDisabled("%s", d.importJob.valid() ? tr("Importing media...") : tr("Reading the composition..."));
    }
    if (!d.message.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(d.messageGood ? kGood : kBad, "%s", d.message.c_str());
        ImGui::PopTextWrapPos();
    }

    if (d.checked && d.check.ok) {
        const resoport::Document& doc = d.check.document;
        const resoport::Report& r = d.preview;
        ImGui::Spacing();
        ui::sectionHeader(doc.name.empty() ? tr("Resolume composition") : doc.name.c_str());
        if (!doc.application.empty()) {
            ImGui::TextDisabled("%s", formatted(tr("Made with %s %d.%d"), doc.application.c_str(), doc.versionMajor, doc.versionMinor).c_str());
        }
        ImGui::BeginChild("##resoPortReport", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing() * 2.2f), ImGuiChildFlags_None);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(r.clipsImported > 0 ? kGood : kWarn, "%s", formatted(tr("%d clips will be imported"), r.clipsImported).c_str());
        if (r.clipsMissing > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d media files were not found, those cells stay empty"), r.clipsMissing).c_str());
            ImGui::TextDisabled("%s", joined(r.missing).c_str());
            ImGui::TextDisabled("%s", tr("Put the media next to the .avc file or enter its folder above, then check again."));
        }
        if (r.clipsUnsupported > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips use a file type NyrexVJ cannot play"), r.clipsUnsupported).c_str());
            ImGui::TextDisabled("%s", joined(r.unsupported).c_str());
        }
        if (r.clipsGenerator > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d generator clips are not imported"), r.clipsGenerator).c_str());
        }
        if (r.clipsRouter + r.clipsOther > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips from other sources are not imported"), r.clipsRouter + r.clipsOther).c_str());
        }
        if (r.clipsSkippedPosition > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d clips lie outside the 4 layers and 8 columns"), r.clipsSkippedPosition).c_str());
        }
        if (r.layersSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d layers beyond the fourth are ignored"), r.layersSkipped).c_str());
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
        if (r.effectPasses > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d effects are not imported"), r.effectPasses).c_str());
        }
        for (const std::string& name : r.unknownBlends) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("Blend mode %s is unknown, Normal is used"), name.c_str()).c_str());
        }
        if (doc.width > 0 && doc.height > 0 && !r.resolutionMatched) {
            const Resolution& chosen = kResolutions[static_cast<size_t>(resolutionIndexFor(doc.width, doc.height))];
            ImGui::TextColored(kWarn, "%s", formatted(tr("Resolution %d x %d is not available, %s is used"), doc.width, doc.height, chosen.label).c_str());
        }
        if (r.tempoTaken) {
            ImGui::TextDisabled("%s", formatted(tr("Tempo %.1f BPM is taken over"), doc.bpm).c_str());
        }
        if (d.check.linksSkipped > 0) {
            ImGui::TextColored(kWarn, "%s", formatted(tr("%d links to media files were ignored"), d.check.linksSkipped).c_str());
        }
        if (d.hasImported && d.imported.duplicatesMerged > 0) {
            ImGui::TextDisabled("%s", formatted(tr("%d media files had the same content as another one and were copied once"), d.imported.duplicatesMerged).c_str());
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
                for (const resoport::PathSummary& path : doc.inventory.unread) {
                    ImGui::TextDisabled("%s", (path.path + "  x" + std::to_string(path.count)).c_str());
                }
                ImGui::TreePop();
            }
        }
        if (!d.reportMessage.empty()) {
            ImGui::TextColored(d.reportGood ? kGood : kBad, "%s", d.reportMessage.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Replaces the current composition. The media files are copied into the library."));
        ImGui::PopTextWrapPos();
        ImGui::Checkbox(tr("Keep a backup of the open composition as a preset first"), &d.backup);
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(tr("Import"))) {
            startResoPortImport();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(busy || reporting);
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
