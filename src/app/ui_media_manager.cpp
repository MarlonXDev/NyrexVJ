#include "app/app.hpp"
#include "core/cell_files.hpp"
#include "platform/platform.hpp"

#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/launch_quantizer.hpp"
#include "core/library_gate.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kMediaWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kMediaBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kMediaGood(0.45f, 0.85f, 0.5f, 1.0f);

std::string sizeText(unsigned long long bytes) {
    char text[48];
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.2f GiB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.1f MiB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        std::snprintf(text, sizeof(text), "%.1f KiB", static_cast<double>(bytes) / 1024.0);
    }
    return text;
}

std::string cleanedPath(const char* raw) {
    std::string text = raw;
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n')) {
        text.pop_back();
    }
    size_t start = 0;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) {
        ++start;
    }
    text = text.substr(start);
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
        text = text.substr(1, text.size() - 2);
    }
    return text;
}

const char* kindName(media::Kind kind) {
    switch (kind) {
    case media::Kind::Video:
        return tr("Video");
    case media::Kind::Audio:
        return tr("Audio");
    default:
        return tr("Image");
    }
}

const char* stateName(media::CollectState state) {
    switch (state) {
    case media::CollectState::Copy:
        return tr("Will be copied");
    case media::CollectState::AlreadyThere:
        return tr("Already there");
    case media::CollectState::Missing:
        return tr("File missing");
    default:
        return tr("Blocked");
    }
}

std::string placeText(const media::Place& place) {
    return std::string(tr("Deck")) + " " + std::to_string(place.deck + 1) + ", " + tr("layer") + " " + std::to_string(place.layer + 1) + ", " + tr("column") + " " + std::to_string(place.column + 1);
}

}

void App::mediaLibraryChanged() {
    rescanLibrary();
    engine_.syncLibrary();
    assetsDirty_ = true;
    convertScanPending_ = true;
}

void App::startMediaCheck() {
    std::vector<MediaFileRef> refs = mediaFileRefs();
    if (!refs.empty()) {
        mediaManager_.startPresence(std::move(refs));
    }
}

void App::serviceMediaManager(double dt) {
    MediaManagerUi& ui = mediaUi_;
    if (!ui.externalsStarted) {
        ui.externalsStarted = true;
        if (!settings_.mediaFolders.empty()) {
            mediaManager_.startExternals(settings_.mediaFolders);
        }
    }
    bool changed = false;
    {
        const std::unique_lock<std::recursive_mutex> library(libraryGate(), std::try_to_lock);
        if (auto presence = library.owns_lock() ? mediaManager_.takePresence() : std::nullopt) {
            const MediaPresenceResult result = applyMediaPresence(*presence);
            changed = result.changed > 0;
            ui.presenceEvery = result.waiting ? 2.0 : 10.0;
        }
    }
    if (auto externals = mediaManager_.takeExternals()) {
        setExternalMediaFiles(externals->files);
        changed = true;
        ui.folderMessage = std::to_string(externals->files.size()) + " " + tr("media files found in the extra folders");
        if (externals->truncated) {
            ui.folderMessage += ". " + std::string(tr("Only part of them is listed, the limit was reached"));
        }
        if (!externals->errors.empty()) {
            ui.folderMessage += ". " + externals->errors.front();
        }
        if (externals->cancelled) {
            ui.folderMessage += ". " + std::string(tr("Cancelled"));
        }
    }
    if (auto relink = mediaManager_.takeRelink()) {
        changed = true;
        ui.message = std::to_string(relink->relinked + relink->alreadyThere) + " " + tr("clips linked again");
        if (relink->failed > 0) {
            ui.message += ", " + std::to_string(relink->failed) + " " + tr("failed");
            if (!relink->errors.empty()) {
                ui.message += ": " + relink->errors.front();
            }
        }
        if (relink->cancelled) {
            ui.message += ". " + std::string(tr("Cancelled"));
        }
        ui.scan.reset();
        ui.picked.clear();
        ui.selected = -1;
    }
    if (auto scan = mediaManager_.takeScan()) {
        ui.picked.assign(scan->candidates.size(), 1);
        ui.message.clear();
        if (!scan->scan.error.empty()) {
            ui.message = trMessage(scan->scan.error);
        } else if (scan->scan.cancelled) {
            ui.message = tr("Cancelled");
        }
        ui.scan = std::move(scan);
    }
    if (auto duplicates = mediaManager_.takeDuplicates()) {
        ui.keep.assign(duplicates->groups.size(), 0);
        ui.message = duplicates->cancelled ? std::string(tr("Cancelled")) : std::string();
        ui.duplicates = std::move(duplicates);
    }
    if (auto plan = mediaManager_.takeCollectPlan()) {
        ui.collected.reset();
        ui.message = plan->cancelled ? std::string(tr("Cancelled")) : std::string();
        ui.plan = std::move(plan);
    }
    if (auto result = mediaManager_.takeCollect()) {
        ui.message.clear();
        ui.collected = std::move(result);
        ui.plan.reset();
    }
    if (changed) {
        mediaLibraryChanged();
    }
    ui.presenceTimer += dt;
    if (ui.presenceTimer >= ui.presenceEvery && mediaManager_.idle()) {
        ui.presenceTimer = 0.0;
        startMediaCheck();
    }
}

void App::drawMediaBusy() {
    if (!mediaManager_.busy()) {
        return;
    }
    const double progress = mediaManager_.progress();
    ImGui::ProgressBar(progress < 0.0 ? -1.0f : static_cast<float>(progress), ImVec2(ui::px(260.0f), ui::px(14.0f)), "");
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Cancel"))) {
        mediaManager_.cancel();
    }
    const std::string detail = mediaManager_.detail();
    if (!detail.empty()) {
        ImGui::TextDisabled("%s", detail.c_str());
    }
}

void App::drawMediaMissing() {
    MediaManagerUi& ui = mediaUi_;
    const std::vector<ClipDef>& library = clipLibrary();
    const std::vector<media::MissingItem> missing = media::missingItems(engine_.comp, library);
    size_t used = 0;
    for (const media::MissingItem& item : missing) {
        used += item.references > 0 ? 1 : 0;
    }
    if (missing.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kMediaGood);
        ImGui::TextWrapped("%s", tr("All media files of the clips are there."));
        ImGui::PopStyleColor();
    } else {
        ImGui::PushStyleColor(ImGuiCol_Text, kMediaWarn);
        ImGui::TextWrapped("%zu %s, %zu %s", missing.size(), tr("clips have no file"), used, tr("of them are used in the project"));
        ImGui::PopStyleColor();
    }
    ImGui::BeginDisabled(!mediaManager_.idle());
    if (ImGui::SmallButton(tr("Check now"))) {
        startMediaCheck();
        ui.presenceTimer = 0.0;
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Looks again whether the files are there. This also happens every few seconds."));
    if (missing.empty()) {
        return;
    }

    if (ImGui::BeginTable("##missing", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(180.0f)))) {
        ImGui::TableSetupColumn(tr("Clip"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Type"), ImGuiTableColumnFlags_WidthFixed, ui::px(60.0f));
        ImGui::TableSetupColumn(tr("Used"), ImGuiTableColumnFlags_WidthFixed, ui::px(50.0f));
        ImGui::TableSetupColumn(tr("Where"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (const media::MissingItem& item : missing) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::PushID(item.clip);
            if (ImGui::Selectable(item.name.c_str(), ui.selected == item.clip, ImGuiSelectableFlags_SpanAllColumns)) {
                ui.selected = item.clip;
            }
            if (!item.path.empty()) {
                ImGui::SetItemTooltip("%s", item.path.c_str());
            }
            ImGui::PopID();
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(kindName(item.kind));
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%zu", item.references);
            ImGui::TableSetColumnIndex(3);
            if (!item.places.empty()) {
                const std::string where = placeText(item.places.front()) + (item.references > 1 ? " ..." : "");
                ImGui::TextDisabled("%s", where.c_str());
            }
        }
        ImGui::EndTable();
    }

    const media::MissingItem* chosen = nullptr;
    for (const media::MissingItem& item : missing) {
        if (item.clip == ui.selected) {
            chosen = &item;
        }
    }
    ImGui::SeparatorText(tr("Link one clip to a file"));
    ImGui::TextWrapped("%s", tr("Pick a clip above and type or paste the path of the file. The file is copied into the media folder under the name the clip expects. The original stays where it is."));
    ImGui::SetNextItemWidth(-ui::px(120.0f));
    ImGui::InputTextWithHint("##relinkFile", tr("Path of the file"), ui.relinkFile, sizeof(ui.relinkFile));
    ImGui::SameLine();
    browseButton("relinkFileBrowse", ui.relinkFile, sizeof(ui.relinkFile), platform::PickKind::OpenFile, "Media", "*.*");
    ImGui::SameLine();
    ImGui::BeginDisabled(chosen == nullptr || ui.relinkFile[0] == '\0' || !mediaManager_.idle());
    if (ImGui::Button(tr("Link"))) {
        mediaManager_.startRelink({{chosen->name, cleanedPath(ui.relinkFile)}}, mediaDirectory());
        ui.message.clear();
    }
    ImGui::EndDisabled();

    ImGui::SeparatorText(tr("Search a folder"));
    ImGui::TextWrapped("%s", tr("Looks in the folder and its subfolders for files with the same names as the missing clips. Nothing is changed until you press the link button."));
    ImGui::SetNextItemWidth(-ui::px(120.0f));
    ImGui::InputTextWithHint("##searchFolder", tr("Path of the folder"), ui.searchFolder, sizeof(ui.searchFolder));
    ImGui::SameLine();
    browseButton("searchFolderBrowse", ui.searchFolder, sizeof(ui.searchFolder), platform::PickKind::Folder, nullptr, nullptr);
    ImGui::SameLine();
    ImGui::BeginDisabled(ui.searchFolder[0] == '\0' || !mediaManager_.idle());
    if (ImGui::Button(tr("Search"))) {
        mediaManager_.startFolderScan(missing, cleanedPath(ui.searchFolder));
        ui.scan.reset();
        ui.message.clear();
    }
    ImGui::EndDisabled();

    if (ui.scan) {
        const MediaScanResult& scan = *ui.scan;
        ImGui::TextDisabled("%zu %s, %zu %s", scan.scan.files.size(), tr("media files looked at"), scan.candidates.size(), tr("matches"));
        if (scan.scan.truncated) {
            ImGui::PushStyleColor(ImGuiCol_Text, kMediaWarn);
            ImGui::TextWrapped("%s", tr("The folder is large. Only the first part was searched."));
            ImGui::PopStyleColor();
        }
        size_t chosenCount = 0;
        if (ImGui::BeginTable("##candidates", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(150.0f)))) {
            ImGui::TableSetupColumn("##pick", ImGuiTableColumnFlags_WidthFixed, ui::px(26.0f));
            ImGui::TableSetupColumn(tr("Clip"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("Found file"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();
            for (size_t i = 0; i < scan.candidates.size() && i < ui.picked.size(); ++i) {
                const media::Candidate& candidate = scan.candidates[i];
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::PushID(static_cast<int>(i));
                bool picked = ui.picked[i] != 0;
                if (ImGui::Checkbox("##candidatePick", &picked)) {
                    ui.picked[i] = picked ? 1 : 0;
                }
                ImGui::PopID();
                chosenCount += ui.picked[i] != 0 ? 1 : 0;
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(candidate.clipName.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(candidate.path.c_str());
                if (candidate.alternatives > 0) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("(+%zu)", candidate.alternatives);
                    ImGui::SetItemTooltip("%s", tr("More files have this name. The one closest to the top of the folder is used."));
                }
            }
            ImGui::EndTable();
        }
        ImGui::BeginDisabled(chosenCount == 0 || !mediaManager_.idle());
        const std::string label = std::string(tr("Link selected")) + " (" + std::to_string(chosenCount) + ")";
        if (ImGui::Button(label.c_str())) {
            std::vector<std::pair<std::string, std::string>> pairs;
            for (size_t i = 0; i < scan.candidates.size() && i < ui.picked.size(); ++i) {
                if (ui.picked[i] != 0) {
                    pairs.emplace_back(scan.candidates[i].clipName, scan.candidates[i].path);
                }
            }
            mediaManager_.startRelink(std::move(pairs), mediaDirectory());
        }
        ImGui::EndDisabled();
    }
}

void App::drawMediaDuplicates() {
    MediaManagerUi& ui = mediaUi_;
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::TextWrapped("%s", tr("Finds clips whose files have exactly the same content, even under different names. Files are compared by size first and then by a SHA-256 hash. A merge only changes which clip the cells use. No file is deleted or moved."));
    ImGui::BeginDisabled(!mediaManager_.idle());
    if (ImGui::Button(tr("Find duplicates"))) {
        std::vector<media::HashInput> inputs;
        for (size_t i = 0; i < library.size() && inputs.size() < media::kMaxHashFiles; ++i) {
            const ClipDef& clip = library[i];
            if (isFileClipName(clip.name) && !clip.missing && !clip.path.empty()) {
                inputs.push_back({i, clip.name, clip.path});
            }
        }
        mediaManager_.startDuplicates(std::move(inputs));
        ui.duplicates.reset();
        ui.message.clear();
    }
    ImGui::EndDisabled();
    if (!ui.duplicates) {
        return;
    }
    media::DuplicateScan& scan = *ui.duplicates;
    ImGui::TextDisabled("%zu %s, %zu %s", scan.files, tr("files compared"), scan.hashed, tr("of them read completely"));
    if (scan.truncated) {
        ImGui::PushStyleColor(ImGuiCol_Text, kMediaWarn);
        ImGui::TextWrapped("%s", tr("There are more files than the limit. Only the first part was compared."));
        ImGui::PopStyleColor();
    }
    if (scan.unreadable > 0) {
        ImGui::TextDisabled("%zu %s", scan.unreadable, tr("files could not be read"));
    }
    if (scan.groups.empty() && !scan.cancelled) {
        ImGui::PushStyleColor(ImGuiCol_Text, kMediaGood);
        ImGui::TextUnformatted(tr("No duplicates found."));
        ImGui::PopStyleColor();
        return;
    }
    const std::vector<media::Usage> usage = media::usageByClip(engine_.comp, library.size());
    for (size_t g = 0; g < scan.groups.size(); ++g) {
        media::DuplicateGroup& group = scan.groups[g];
        if (ui.keep.size() <= g) {
            ui.keep.resize(g + 1, 0);
        }
        ImGui::PushID(static_cast<int>(g));
        const std::string header = std::to_string(group.members.size()) + " " + tr("files with the same content") + ", " + sizeText(group.bytes) + "###dup" + std::to_string(g);
        if (ui::collapsingHeader(header.c_str(), g == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            int& keep = ui.keep[g];
            keep = std::clamp(keep, 0, static_cast<int>(group.members.size()) - 1);
            for (size_t m = 0; m < group.members.size(); ++m) {
                const media::DuplicateMember& member = group.members[m];
                const size_t uses = member.index < usage.size() ? usage[member.index].count : 0;
                ImGui::RadioButton(("##keep" + std::to_string(m)).c_str(), &keep, static_cast<int>(m));
                ImGui::SameLine();
                ImGui::Text("%s  (%s %zu)", member.name.c_str(), tr("used"), uses);
                ImGui::SetItemTooltip("%s", member.path.c_str());
            }
            ImGui::BeginDisabled(!mediaManager_.idle());
            const std::string keptName = group.members[static_cast<size_t>(keep)].name;
            const std::string label = std::string(tr("Use the marked clip everywhere")) + "##merge";
            if (ImGui::Button(label.c_str())) {
                const int target = static_cast<int>(group.members[static_cast<size_t>(keep)].index);
                int changed = 0;
                EditHistory::Transaction batch(history_, engine_.comp);
                for (size_t m = 0; m < group.members.size(); ++m) {
                    if (static_cast<int>(m) != keep) {
                        changed += replaceClipEverywhere(engine_.comp, static_cast<int>(group.members[m].index), target, true);
                    }
                }
                ui.message = std::to_string(changed) + " " + tr("cells now use") + " " + keptName + ". " + tr("The files were not touched.");
                toast(ui.message);
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", tr("Every cell that uses one of the other clips of this group switches to the marked clip. Undo works as usual. The files stay on the disk."));
        }
        ImGui::PopID();
    }
}

void App::drawMediaCollect() {
    MediaManagerUi& ui = mediaUi_;
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::TextWrapped("%s", tr("Copies the image, video and audio files that the project uses into one folder, for example to take them to another computer. Models, scene packs and shaders are not included. Existing files are never overwritten and the originals stay where they are."));
    ImGui::SetNextItemWidth(-ui::px(120.0f));
    ImGui::InputTextWithHint("##collectFolder", tr("Folder to copy into"), ui.collectFolder, sizeof(ui.collectFolder));
    ImGui::SameLine();
    ImGui::BeginDisabled(ui.collectFolder[0] == '\0' || !mediaManager_.idle());
    if (ImGui::Button(tr("Check"))) {
        const std::vector<media::Usage> usage = media::usageByClip(engine_.comp, library.size());
        std::vector<media::CollectInput> inputs;
        for (size_t i = 0; i < library.size(); ++i) {
            if (isFileClipName(library[i].name) && usage[i].count > 0) {
                inputs.push_back({i, library[i].name, library[i].missing ? std::string() : library[i].path, usage[i].count});
            }
        }
        mediaManager_.startCollectPlan(std::move(inputs), cleanedPath(ui.collectFolder));
        ui.plan.reset();
        ui.collected.reset();
        ui.message.clear();
    }
    ImGui::EndDisabled();
    if (ui.plan) {
        const media::CollectPlan& plan = *ui.plan;
        ImGui::Text("%zu %s, %zu %s, %zu %s, %zu %s", plan.count(media::CollectState::Copy), tr("to copy"), plan.count(media::CollectState::AlreadyThere), tr("already there"), plan.count(media::CollectState::Missing), tr("missing"), plan.count(media::CollectState::Blocked), tr("blocked"));
        ImGui::TextDisabled("%s: %s, %s: %s", tr("Size to copy"), sizeText(plan.copyBytes).c_str(), tr("Free space"), sizeText(plan.freeBytes).c_str());
        if (!plan.enoughSpace) {
            ImGui::PushStyleColor(ImGuiCol_Text, kMediaBad);
            ImGui::TextWrapped("%s", tr("There is not enough free space in that folder."));
            ImGui::PopStyleColor();
        }
        if (ImGui::BeginTable("##collectItems", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(170.0f)))) {
            ImGui::TableSetupColumn(tr("Clip"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("Size"), ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
            ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();
            for (const media::CollectItem& item : plan.items) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(item.name.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeText(item.bytes).c_str());
                ImGui::TableSetColumnIndex(2);
                const bool bad = item.state == media::CollectState::Missing || item.state == media::CollectState::Blocked;
                if (bad) {
                    ImGui::PushStyleColor(ImGuiCol_Text, kMediaWarn);
                }
                ImGui::TextUnformatted(stateName(item.state));
                if (bad) {
                    ImGui::PopStyleColor();
                }
                if (!item.detail.empty()) {
                    ImGui::SetItemTooltip("%s", tr(item.detail.c_str()));
                }
            }
            ImGui::EndTable();
        }
        ImGui::BeginDisabled(plan.count(media::CollectState::Copy) == 0 || !plan.enoughSpace || !mediaManager_.idle());
        const std::string label = std::string(tr("Copy files")) + " (" + std::to_string(plan.count(media::CollectState::Copy)) + ")";
        if (ImGui::Button(label.c_str())) {
            mediaManager_.startCollect(plan);
        }
        ImGui::EndDisabled();
    }
    if (ui.collected) {
        const media::CollectResult& result = *ui.collected;
        ImGui::PushStyleColor(ImGuiCol_Text, result.failed > 0 || result.cancelled ? kMediaWarn : kMediaGood);
        ImGui::TextWrapped("%zu %s, %s, %zu %s", result.copied, tr("files copied"), sizeText(result.bytes).c_str(), result.failed, tr("failed"));
        ImGui::PopStyleColor();
        if (result.cancelled) {
            ImGui::TextUnformatted(tr("Cancelled. Files that were already copied stay in the folder."));
        }
        for (const std::string& error : result.errors) {
            ImGui::BulletText("%s", trMessage(error).c_str());
        }
    }
}

void App::drawMediaFolders() {
    MediaManagerUi& ui = mediaUi_;
    ImGui::TextWrapped("%s", tr("Extra media folders are searched for images, videos and audio files in addition to the media folder, for example on another drive. The files stay where they are and are only read. Clips found there work like all others."));
    for (size_t i = 0; i < settings_.mediaFolders.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        ImGui::TextUnformatted(settings_.mediaFolders[i].c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Remove"))) {
            settings_.mediaFolders.erase(settings_.mediaFolders.begin() + static_cast<std::ptrdiff_t>(i));
            saveSettings(settings_);
            mediaManager_.startExternals(settings_.mediaFolders);
            ImGui::PopID();
            break;
        }
        ImGui::PopID();
    }
    if (settings_.mediaFolders.empty()) {
        ImGui::TextDisabled("%s", tr("No extra folders."));
    }
    ImGui::SetNextItemWidth(-ui::px(120.0f));
    ImGui::InputTextWithHint("##externalFolder", tr("Path of the folder"), ui.externalFolder, sizeof(ui.externalFolder));
    ImGui::SameLine();
    browseButton("externalFolderBrowse", ui.externalFolder, sizeof(ui.externalFolder), platform::PickKind::Folder, nullptr, nullptr);
    ImGui::SameLine();
    const std::string path = cleanedPath(ui.externalFolder);
    const bool exists = !path.empty() && PathFacts::instance().look(media::pathFromText(path)).folder;
    const bool known = std::find(settings_.mediaFolders.begin(), settings_.mediaFolders.end(), path) != settings_.mediaFolders.end();
    ImGui::BeginDisabled(!exists || known || settings_.mediaFolders.size() >= media::kMaxFolders || !mediaManager_.idle());
    if (ImGui::Button(tr("Add folder"))) {
        settings_.mediaFolders.push_back(path);
        ui.externalFolder[0] = '\0';
        saveSettings(settings_);
        mediaManager_.startExternals(settings_.mediaFolders);
    }
    ImGui::EndDisabled();
    if (ui.externalFolder[0] != '\0' && !exists) {
        ImGui::TextDisabled("%s", tr("This folder does not exist."));
    }
    if (settings_.mediaFolders.size() >= media::kMaxFolders) {
        ImGui::TextDisabled("%s", tr("That is the highest number of extra folders."));
    }
    ImGui::BeginDisabled(settings_.mediaFolders.empty() || !mediaManager_.idle());
    if (ImGui::Button(tr("Search the folders again"))) {
        mediaManager_.startExternals(settings_.mediaFolders);
    }
    ImGui::EndDisabled();
    if (!ui.folderMessage.empty()) {
        ImGui::TextDisabled("%s", ui.folderMessage.c_str());
    }
    ImGui::TextDisabled("%s: %zu", tr("Files in the extra folders"), externalMediaFiles().size());
}

void App::drawMediaManagerWindow() {
    if (!mediaManagerOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(760.0f, 700.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Media manager")) + "###mediaManagerWindow";
    if (!ui::beginTool(title.c_str(), &mediaManagerOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped("%s", tr("Finds missing and duplicate media, gathers the media of the project and adds extra media folders. Nothing is ever deleted or moved."));
    drawMediaBusy();
    if (!mediaUi_.message.empty()) {
        ImGui::TextWrapped("%s", mediaUi_.message.c_str());
    }
    if (ImGui::BeginTabBar("##mediaTabs")) {
        const auto flagsFor = [this](int index) { return mediaUi_.requestTab && mediaUi_.tab == index ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None; };
        if (ImGui::BeginTabItem(tr("Missing"), nullptr, flagsFor(0))) {
            drawMediaMissing();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Duplicates"), nullptr, flagsFor(1))) {
            drawMediaDuplicates();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Collect"), nullptr, flagsFor(2))) {
            drawMediaCollect();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Folders"), nullptr, flagsFor(3))) {
            drawMediaFolders();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    mediaUi_.requestTab = false;
    ImGui::End();
}

namespace {

const char* quantizeLabel(int grid) {
    switch (grid) {
    case static_cast<int>(QuantizeGrid::Off):
        return tr("Off");
    case static_cast<int>(QuantizeGrid::Beat):
        return tr("Beat");
    case static_cast<int>(QuantizeGrid::Bar):
        return tr("Bar");
    case static_cast<int>(QuantizeGrid::TwoBars):
        return tr("2 bars");
    case static_cast<int>(QuantizeGrid::FourBars):
        return tr("4 bars");
    case static_cast<int>(QuantizeGrid::EightBars):
        return tr("8 bars");
    case static_cast<int>(QuantizeGrid::SixteenBars):
        return tr("16 bars");
    case static_cast<int>(QuantizeGrid::ThirtyTwoBars):
        return tr("32 bars");
    default:
        break;
    }
    return tr("Deck setting");
}

void changeBox(const char* id, bool& value, bool mixed) {
    ImGui::PushID(id);
    ImGui::Checkbox("##change", &value);
    ImGui::SetItemTooltip("%s", tr("Tick to change this setting for all selected clips."));
    ImGui::SameLine();
    ImGui::PopID();
    ImGui::BeginDisabled(!value);
    if (mixed && !value) {
        ImGui::TextDisabled("%s", tr("Different values"));
        ImGui::SameLine();
    }
}

}

void App::drawCellBatchBar() {
    const size_t count = cellSelection_.size();
    if (count < 2) {
        if (!cellBatch_.message.empty()) {
            ImGui::TextDisabled("%s", cellBatch_.message.c_str());
        }
        return;
    }
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%zu %s", count, tr("cells selected"));
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("Copy", "cellsCopy"))) {
        copySelection();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("Cut", "cellsCut"))) {
        cutSelection();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("Paste", "cellsPaste"))) {
        pasteSelection();
    }
    ImGui::SetItemTooltip("%s", tr("Pastes at the selected cell. It also works in another deck."));
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("Clear", "cellsClear"))) {
        clearSelection();
    }
    ImGui::SetItemTooltip("%s", tr("Clear the selected cells"));
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Move or copy..."))) {
        const std::vector<media::Cell> cells = cellSelection_.cells();
        cellBatch_.layer = cells.front().layer;
        cellBatch_.column = cells.front().column;
        for (const media::Cell& cell : cells) {
            cellBatch_.layer = std::min(cellBatch_.layer, cell.layer);
            cellBatch_.column = std::min(cellBatch_.column, cell.column);
        }
        ImGui::OpenPopup("##cellMove");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Shared settings..."))) {
        cellBatch_.patch = media::CellPatch{};
        const media::SharedSettings shared = media::sharedSettings(engine_.comp.layers, cellSelection_);
        cellBatch_.patch.loop = shared.loop;
        cellBatch_.patch.speed = shared.speed;
        cellBatch_.patch.syncBeats = shared.syncBeats;
        cellBatch_.patch.trigger = shared.trigger;
        cellBatch_.patch.start = shared.start;
        cellBatch_.patch.quantize = shared.quantize;
        cellBatch_.patch.ignoreColumn = shared.ignoreColumn;
        ImGui::OpenPopup("##cellShared");
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(110.0f));
    if (ui::beginCombo("##batchFit", tr("Fit..."))) {
        for (int f = 0; f < kFitModeCount; ++f) {
            if (ImGui::Selectable(tr(fitModeLabel(f)))) {
                EditHistory::Transaction batch(history_, engine_.comp);
                for (const media::Cell& cell : cellSelection_.cells()) {
                    Layer& target = engine_.comp.layers[static_cast<size_t>(cell.layer)];
                    if (target.cells[static_cast<size_t>(cell.column)] >= 0) {
                        target.clipTransform[static_cast<size_t>(cell.column)].fit = static_cast<FitMode>(f);
                    }
                }
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Sets how the picture of every selected clip fills the layer"));
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Clear selection"))) {
        cellSelection_.set(selectedLayer_, selectedColumn_);
    }
    if (!cellBatch_.message.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", cellBatch_.message.c_str());
    }

    if (ImGui::BeginPopup("##cellMove")) {
        ImGui::TextUnformatted(tr("Move or copy the selected cells"));
        ImGui::TextDisabled("%s", tr("Clip, loop, speed, transport and position of each cell go with it."));
        int layer = cellBatch_.layer + 1;
        int column = cellBatch_.column + 1;
        ImGui::SetNextItemWidth(ui::px(140.0f));
        if (ImGui::SliderInt(tr("Top left cell: layer"), &layer, 1, kLayerCount)) {
            cellBatch_.layer = layer - 1;
        }
        ImGui::SetNextItemWidth(ui::px(140.0f));
        if (ImGui::SliderInt(tr("Top left cell: column"), &column, 1, kColumnCount)) {
            cellBatch_.column = column - 1;
        }
        int mode = cellBatch_.duplicate ? 1 : 0;
        ImGui::RadioButton(tr("Move cells"), &mode, 0);
        ImGui::SameLine();
        ImGui::RadioButton(tr("Copy"), &mode, 1);
        cellBatch_.duplicate = mode == 1;
        const media::MovePlan plan = media::planCellMove(engine_.comp.layers, cellSelection_, cellBatch_.layer, cellBatch_.column, cellBatch_.duplicate);
        if (plan.ok) {
            ImGui::Text("%zu %s", plan.filled, tr("clips are placed"));
            if (plan.overwrites > 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, kMediaWarn);
                ImGui::Text("%zu %s", plan.overwrites, tr("clips in the target cells are replaced"));
                ImGui::PopStyleColor();
            }
            if (plan.stopsPlaying > 0) {
                ImGui::TextDisabled("%s", tr("The playing clip stops."));
            }
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, kMediaBad);
            ImGui::TextUnformatted(trMessage(plan.error).c_str());
            ImGui::PopStyleColor();
        }
        ImGui::BeginDisabled(!plan.ok);
        if (ImGui::Button(tr("Apply"))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            media::CellSelection placed;
            const size_t done = media::applyCellMove(engine_.comp.layers, cellSelection_, cellBatch_.layer, cellBatch_.column, cellBatch_.duplicate, &placed);
            if (done > 0) {
                cellSelection_ = placed;
                selectedLayer_ = cellBatch_.layer;
                selectedColumn_ = cellBatch_.column;
                cellBatch_.message = std::to_string(done) + " " + (cellBatch_.duplicate ? tr("clips copied") : tr("clips moved")) + ". " + tr("Undo brings them back.");
                toast(cellBatch_.message);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopup("##cellShared")) {
        const media::SharedSettings shared = media::sharedSettings(engine_.comp.layers, cellSelection_);
        media::CellPatch& patch = cellBatch_.patch;
        ImGui::Text("%s (%zu)", tr("Settings for all selected clips"), shared.cells);
        ImGui::TextDisabled("%s", tr("Only the ticked settings are changed. Empty cells are skipped."));
        ImGui::Separator();
        const char* loops[] = {tr("Loop"), tr("Ping-pong"), tr("Once, hold last frame"), tr("Once, then disappear"), tr("Random jumps")};
        static_assert(std::size(loops) == kLoopModeCount);
        changeBox("loop", patch.setLoop, shared.loopMixed);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        int loop = static_cast<int>(patch.loop);
        if (ImGui::Combo(tr("Loop mode"), &loop, loops, kLoopModeCount)) {
            patch.loop = static_cast<LoopMode>(std::clamp(loop, 0, kLoopModeCount - 1));
        }
        ImGui::EndDisabled();
        changeBox("speed", patch.setSpeed, shared.speedMixed);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ui::speedSlider(tr("Clip speed"), &patch.speed, kMinPlaySpeed, kMaxPlaySpeed);
        ImGui::EndDisabled();
        changeBox("beats", patch.setSync, shared.syncMixed);
        const int beatIndex = syncBeatsIndex(patch.syncBeats);
        char beatText[24];
        std::snprintf(beatText, sizeof(beatText), "%g", syncBeatsChoice(beatIndex));
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(tr("Clip length in beats"), beatIndex == 0 ? tr("Off") : beatText)) {
            for (int i = 0; i < kSyncBeatChoices; ++i) {
                char text[24];
                std::snprintf(text, sizeof(text), "%g", syncBeatsChoice(i));
                if (ImGui::Selectable(i == 0 ? tr("Off") : text, i == beatIndex)) {
                    patch.syncBeats = syncBeatsChoice(i);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        const char* modes[] = {tr("Normal"), tr("Toggle"), tr("Piano")};
        static_assert(std::size(modes) == kTriggerModeCount);
        changeBox("trigger", patch.setTrigger, shared.triggerMixed);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(tr("Trigger mode"), modes[static_cast<int>(patch.trigger)])) {
            for (int m = 0; m < kTriggerModeCount; ++m) {
                if (ImGui::Selectable(modes[m], static_cast<int>(patch.trigger) == m)) {
                    patch.trigger = static_cast<TriggerMode>(m);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        const char* starts[] = {tr("Restart"), tr("Continue"), tr("Pick up"), tr("Relative pick up")};
        static_assert(std::size(starts) == kStartModeCount);
        changeBox("start", patch.setStart, shared.startMixed);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(tr("Start mode"), starts[static_cast<int>(patch.start)])) {
            for (int m = 0; m < kStartModeCount; ++m) {
                if (ImGui::Selectable(starts[m], static_cast<int>(patch.start) == m)) {
                    patch.start = static_cast<StartMode>(m);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        changeBox("quantize", patch.setQuantize, shared.quantizeMixed);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(tr("Quantize"), quantizeLabel(patch.quantize))) {
            for (int g = kTransportGridInherit; g < kQuantizeGridCount; ++g) {
                if (ImGui::Selectable(quantizeLabel(g), patch.quantize == g)) {
                    patch.quantize = g;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        changeBox("ignore", patch.setIgnoreColumn, shared.ignoreMixed);
        ImGui::Checkbox(tr("Ignore column trigger"), &patch.ignoreColumn);
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::BeginDisabled(patch.empty());
        if (ImGui::Button(tr("Apply"))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            const size_t changed = media::applyPatch(engine_.comp.layers, cellSelection_, patch);
            cellBatch_.message = std::to_string(changed) + " " + tr("clips changed") + ". " + tr("Undo brings them back.");
            toast(cellBatch_.message);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void App::drawLibraryBatchBar() {
    const std::vector<ClipDef>& library = clipLibrary();
    for (auto it = librarySelection_.begin(); it != librarySelection_.end();) {
        it = (*it < 0 || static_cast<size_t>(*it) >= library.size()) ? librarySelection_.erase(it) : std::next(it);
    }
    if (librarySelection_.size() < 2) {
        return;
    }
    const PreparedDeckScope preparedView(engine_);
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%zu %s", librarySelection_.size(), tr("clips selected"));
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Mark as favorite"))) {
        for (const int index : librarySelection_) {
            libraryMeta_.setFavorite(library[static_cast<size_t>(index)].name, true);
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Remove favorite"))) {
        for (const int index : librarySelection_) {
            libraryMeta_.setFavorite(library[static_cast<size_t>(index)].name, false);
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Put in a row"))) {
        const int layerIndex = std::clamp(selectedLayer_, 0, kLayerCount - 1);
        Layer& layer = engine_.comp.layers[static_cast<size_t>(layerIndex)];
        EditHistory::Transaction batch(history_, engine_.comp);
        std::vector<int> ordered(librarySelection_.begin(), librarySelection_.end());
        std::sort(ordered.begin(), ordered.end());
        int column = std::clamp(selectedColumn_, 0, kColumnCount - 1);
        size_t placed = 0;
        for (const int index : ordered) {
            while (column < kColumnCount && (layer.cells[static_cast<size_t>(column)] >= 0 || cellLocked(layer, column))) {
                ++column;
            }
            if (column >= kColumnCount) {
                break;
            }
            layer.setCell(static_cast<size_t>(column), index);
            ++placed;
            ++column;
        }
        toast(std::to_string(placed) + " " + tr("clips placed in empty cells of the selected layer"));
    }
    ImGui::SetItemTooltip("%s", tr("Puts the selected clips into the empty cells of the selected layer, starting at the selected cell"));
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("As a slideshow"))) {
        const int layerIndex = std::clamp(selectedLayer_, 0, kLayerCount - 1);
        Layer& layer = engine_.comp.layers[static_cast<size_t>(layerIndex)];
        EditHistory::Transaction batch(history_, engine_.comp);
        std::vector<int> ordered(librarySelection_.begin(), librarySelection_.end());
        std::sort(ordered.begin(), ordered.end());
        const cellfile::SlideshowResult made = cellfile::placeSlideshow(layer, ordered, std::clamp(selectedColumn_, 0, kColumnCount - 1), slideshowBeats_, slideshowFade_);
        if (made.placed > 0) {
            engine_.comp.columnCount = std::max(engine_.comp.columnCount, made.last + 1);
        }
        toast(std::to_string(made.placed) + " " + tr("pictures placed as a slideshow"));
    }
    ImGui::SetItemTooltip("%s", tr("Puts the selected pictures into the selected layer like Put in a row. Every cell goes on to the next after the set number of beats, the last one back to the first, and the layer fades between them. Start the first cell to begin."));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(70.0f));
    ImGui::InputInt(tr("beats"), &slideshowBeats_, 0, 0);
    slideshowBeats_ = std::clamp(slideshowBeats_, 1, kMaxFollowAmount);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(70.0f));
    ImGui::DragFloat(tr("s fade"), &slideshowFade_, 0.05f, 0.0f, 10.0f, "%.1f");
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Clear selection"))) {
        librarySelection_.clear();
        return;
    }
    ImGui::SetNextItemWidth(ui::px(140.0f));
    ImGui::InputTextWithHint("##clipListName", tr("Name of the list"), clipListName_, sizeof(clipListName_));
    ImGui::SameLine();
    ImGui::BeginDisabled(clipListName_[0] == '\0');
    for (const cliplist::Mode mode : {cliplist::Mode::Sequence, cliplist::Mode::Stack}) {
        if (mode == cliplist::Mode::Stack) {
            ImGui::SameLine();
        }
        if (ImGui::SmallButton(mode == cliplist::Mode::Sequence ? tr("As one clip that plays them in turn") : tr("As one clip with all of them on top of each other"))) {
            std::vector<int> ordered(librarySelection_.begin(), librarySelection_.end());
            std::sort(ordered.begin(), ordered.end());
            makeClipList(mode, clipListName_, ordered);
        }
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Saves the selected clips as one clip in the library and puts it into the selected cell. Edit it later with a right click on the clip."));
    ImGui::SetNextItemWidth(ui::px(140.0f));
    ImGui::InputTextWithHint("##libraryBatchTag", tr("Tag"), libraryBatchTag_, sizeof(libraryBatchTag_));
    ImGui::SameLine();
    ImGui::BeginDisabled(normalizeTag(libraryBatchTag_).empty());
    if (ImGui::SmallButton(tr("Add tag to all"))) {
        size_t added = 0;
        for (const int index : librarySelection_) {
            added += libraryMeta_.addTag(library[static_cast<size_t>(index)].name, libraryBatchTag_) ? 1 : 0;
        }
        toast(std::to_string(added) + " " + tr("clips tagged"));
        libraryBatchTag_[0] = '\0';
    }
    ImGui::EndDisabled();
}

}

namespace nvj {

void App::makeClipList(cliplist::Mode mode, const std::string& name, const std::vector<int>& clips) {
    const std::vector<ClipDef>& library = clipLibrary();
    cliplist::Doc doc;
    doc.mode = mode;
    for (const int index : clips) {
        if (index < 0 || index >= static_cast<int>(library.size()) || static_cast<int>(doc.items.size()) >= cliplist::kMaxItems) {
            continue;
        }
        const ClipDef& def = library[static_cast<size_t>(index)];
        if (def.kind == ClipKind::Sequence || def.kind == ClipKind::Stack || def.kind == ClipKind::AudioFile) {
            continue;
        }
        cliplist::Item item;
        item.clip = def.name;
        item.beats = def.kind == ClipKind::VideoFile ? 0.0f : 16.0f;
        item.blend = doc.items.empty() || mode == cliplist::Mode::Sequence ? BlendNormal : BlendAdd;
        doc.items.push_back(item);
    }
    std::string error;
    if (!cliplist::save(name, doc, error)) {
        warn(trMessage(error));
        return;
    }
    rescanLibrary();
    engine_.syncLibrary();
    assetsDirty_ = true;
    const int made = clipIndexByName(cliplist::clipName(mode, name));
    if (made < 0) {
        toast(tr("The list was saved, but the clip is not in the library yet"));
        return;
    }
    const int layerIndex = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    const int column = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    const PreparedDeckScope preparedView(engine_);
    Layer& layer = engine_.comp.layers[static_cast<size_t>(layerIndex)];
    if (!cellLocked(layer, column)) {
        EditHistory::Transaction batch(history_, engine_.comp);
        layer.setCell(static_cast<size_t>(column), made);
        engine_.comp.columnCount = std::max(engine_.comp.columnCount, column + 1);
        engine_.comp.layerCount = std::max(engine_.comp.layerCount, layerIndex + 1);
    }
    toast(std::string(tr("Saved as a clip: ")) + cliplist::clipName(mode, name));
    clipListName_[0] = '\0';
}

void App::openClipListEditor(const ClipDef& def) {
    clipListEdit_ = cliplist::Doc{};
    clipListEditName_ = utf::fromPath(std::filesystem::path(pathFromUtf8(def.path)).stem());
    std::string error;
    if (!cliplist::load(clipListEditName_, clipListEdit_, error)) {
        warn(trMessage(error));
        return;
    }
    clipListEditOpen_ = true;
}

void App::drawClipListEditor() {
    if (!clipListEditOpen_) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(ui::px(520.0f), ui::px(380.0f)), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(trId("Clip list", "clipListEditor"), &clipListEditOpen_)) {
        ImGui::End();
        return;
    }
    cliplist::Doc& doc = clipListEdit_;
    const bool stack = doc.mode == cliplist::Mode::Stack;
    ImGui::TextUnformatted(cliplist::clipName(doc.mode, clipListEditName_).c_str());
    ImGui::TextDisabled("%s", stack ? tr("The clips are drawn on top of each other from the first to the last.") : tr("The clips play one after another. 0 beats plays a video once through."));
    int moveUp = -1;
    int removeAt = -1;
    for (int i = 0; i < static_cast<int>(doc.items.size()); ++i) {
        cliplist::Item& item = doc.items[static_cast<size_t>(i)];
        ImGui::PushID(i);
        const bool known = clipIndexByName(item.clip) >= 0;
        if (known) {
            ImGui::TextUnformatted(item.clip.c_str());
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.4f, 1.0f), "%s (%s)", item.clip.c_str(), tr("missing"));
        }
        if (stack) {
            ImGui::SetNextItemWidth(ui::px(120.0f));
            ImGui::SliderFloat(trId("Opacity", "itemOpacity"), &item.opacity, 0.0f, 1.0f, "%.2f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(120.0f));
            if (ui::beginCombo("##itemBlend", tr(blendName(item.blend)))) {
                for (int b = 0; b < BlendModeCount; ++b) {
                    if (ImGui::Selectable(tr(blendName(b)), item.blend == b)) {
                        item.blend = b;
                    }
                }
                ImGui::EndCombo();
            }
        } else {
            ImGui::SetNextItemWidth(ui::px(120.0f));
            ImGui::DragFloat(trId("Beats", "itemBeats"), &item.beats, 0.25f, 0.0f, cliplist::kMaxItemBeats, "%.2f");
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::SmallButton(tr("Up"))) {
            moveUp = i;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("Remove"))) {
            removeAt = i;
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (moveUp > 0) {
        std::swap(doc.items[static_cast<size_t>(moveUp)], doc.items[static_cast<size_t>(moveUp - 1)]);
    }
    if (removeAt >= 0) {
        doc.items.erase(doc.items.begin() + removeAt);
    }
    ImGui::BeginDisabled(librarySelection_.empty() || static_cast<int>(doc.items.size()) >= cliplist::kMaxItems);
    if (ImGui::Button(tr("Add the selected library clips"))) {
        for (const int index : librarySelection_) {
            if (index < 0 || index >= static_cast<int>(clipLibrary().size()) || static_cast<int>(doc.items.size()) >= cliplist::kMaxItems) {
                continue;
            }
            const ClipDef& picked = clipLibrary()[static_cast<size_t>(index)];
            if (picked.kind == ClipKind::Sequence || picked.kind == ClipKind::Stack || picked.kind == ClipKind::AudioFile) {
                continue;
            }
            cliplist::Item item;
            item.clip = picked.name;
            item.beats = picked.kind == ClipKind::VideoFile ? 0.0f : 16.0f;
            doc.items.push_back(item);
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(doc.items.empty());
    if (ImGui::Button(tr("Save"))) {
        std::string error;
        if (cliplist::save(clipListEditName_, doc, error)) {
            rescanLibrary();
            engine_.syncLibrary();
            assetsDirty_ = true;
            toast(tr("The clip list was saved."));
        } else {
            warn(trMessage(error));
        }
    }
    ImGui::EndDisabled();
    ImGui::End();
}

}
