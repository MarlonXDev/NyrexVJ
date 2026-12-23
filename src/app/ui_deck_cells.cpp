#include "app/app.hpp"

#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/composition_shape.hpp"
#include "core/guarded.hpp"
#include "core/library_gate.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/shape_targets.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool deckHasClips(const std::array<Layer, kLayerCount>& layers) {
    return std::any_of(layers.begin(), layers.end(), [](const Layer& layer) { return firstFilledColumn(layer) >= 0; });
}

}

bool App::deckFocused() const {
    return deckFocusFrame_ >= ImGui::GetFrameCount() - 1;
}

int App::nextColumnToPlay(int direction) const {
    int current = -1;
    for (const Layer& layer : engine_.comp.layers) {
        current = std::max(current, layer.activeColumn);
    }
    return stepFilledColumn(engine_.comp, current, direction);
}

void App::followShowTargets(const ShapeChange& change) {
    timeline_.followShape(change, sync_);
    EventGraph graph = events_.graph();
    if (renumberEvents(graph, change)) {
        events_.setGraph(graph);
    }
    for (EventGraph* edited : {&eventEdit_, &eventBefore_}) {
        renumberEvents(*edited, change);
    }
    eventHistory_.rewrite([&change](EventGraph& step) { renumberEvents(step, change); });
    DjLibrary library = djShow_.library();
    if (renumberDjLibrary(library, change)) {
        djShow_.setLibrary(library);
    }
    timelineBlocks_.followShape(change);
    looks_.followDecks(change.decks);
    knobs_.follow(engine_.comp.modulators.knobs, change.decks);
    followRun(lineUpRun_, change);
    followRun(scheduleRun_, change);
    std::array<double, kColumnCount> never{};
    never.fill(-1.0);
    scheduleStarted_ = movedItems(scheduleStarted_, change.decks, never);
    for (std::array<double, kColumnCount>& started : scheduleStarted_) {
        started = movedItems(started, change.columns, -1.0);
    }
    scheduleStart_.deck = movedIndex(change.decks, scheduleStart_.deck);
    scheduleStart_.column = movedIndex(change.columns, scheduleStart_.column);
    scheduleLastDeck_ = movedIndex(change.decks, scheduleLastDeck_);
    scheduleLastColumn_ = movedIndex(change.columns, scheduleLastColumn_);
    findInDecksPick_.deck = movedIndex(change.decks, findInDecksPick_.deck);
    findInDecksPick_.layer = movedIndex(change.layers, findInDecksPick_.layer);
    findInDecksPick_.column = movedIndex(change.columns, findInDecksPick_.column);
    renameDeck_ = movedIndex(change.decks, renameDeck_);
}

bool App::refuseHeldCell(const Layer& layer, int column) {
    if (engine_.viewingPreparedDeck() && engine_.layerKeptFromAir(static_cast<int>(&layer - engine_.comp.layers.data()))) {
        toast(tr("This layer plays on air and is not changed here"));
        return true;
    }
    if (!cellHeld(layer, column)) {
        return false;
    }
    toast(cellLocked(layer, column) ? tr("This cell is locked") : tr("This layer is locked"));
    return true;
}

bool App::copyCells(bool announce) {
    const PreparedDeckScope preparedView(engine_);
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    std::vector<std::pair<int, int>> cells;
    if (cellSelection_.size() >= 2) {
        for (const media::Cell& cell : cellSelection_.cells()) {
            cells.emplace_back(cell.layer, cell.column);
        }
    } else {
        cells.emplace_back(selectedLayer_, selectedColumn_);
    }
    const std::string text = editclip::copyCells(engine_.comp.layers, cells);
    if (text.empty()) {
        toast(cells.size() > 1 ? tr("The selected cells are empty") : tr("The selected cell is empty"));
        return false;
    }
    ImGui::SetClipboardText(text.c_str());
    clipboardKindTime_ = -1.0;
    if (announce) {
        toast(cells.size() > 1 ? tr("Cells copied") : tr("Cell copied"));
    }
    return true;
}

void App::copySelection() {
    copyCells(true);
}

void App::cutSelection() {
    if (copyCells(false) && clearSelection()) {
        toast(tr("Cells cut"));
    }
}

bool App::clearSelection() {
    const PreparedDeckScope preparedView(engine_);
    media::CellSelection cells = cellSelection_;
    if (cells.size() < 2) {
        cells.set(selectedLayer_, selectedColumn_);
    }
    const std::vector<media::Cell> picked = cells.cells();
    const bool locked = std::any_of(picked.begin(), picked.end(), [this](const media::Cell& cell) { return cellHeld(engine_.comp.layers[static_cast<size_t>(cell.layer)], cell.column); });
    EditHistory::Transaction batch(history_, engine_.comp);
    std::array<int, kLayerCount> chosen{};
    std::transform(engine_.comp.layers.begin(), engine_.comp.layers.end(), chosen.begin(), [](const Layer& layer) { return layer.activeColumn; });
    const size_t cleared = media::clearCells(engine_.comp.layers, cells);
    for (size_t l = 0; l < chosen.size() && engine_.viewingPreparedDeck(); ++l) {
        engine_.comp.layers[l].activeColumn = chosen[l];
    }
    toast(cleared > 0 ? std::to_string(cleared) + " " + tr("cells cleared") : std::string(locked ? tr("This cell is locked") : tr("The selected cells are empty")));
    return cleared > 0;
}

void App::pasteSelection() {
    const char* text = ImGui::GetClipboardText();
    const editclip::Pasted pasted = editclip::parse(text ? text : "");
    if (!pasted.ok()) {
        toast(trMessage(pasted.error));
        return;
    }
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    const PreparedDeckScope preparedView(engine_);
    Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    switch (pasted.kind) {
    case editclip::Kind::Cell: {
        if (refuseHeldCell(layer, selectedColumn_)) {
            break;
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        editclip::pasteCell(layer, static_cast<size_t>(selectedColumn_), pasted);
        toast(tr("Cell pasted"));
        break;
    }
    case editclip::Kind::Cells: {
        EditHistory::Transaction batch(history_, engine_.comp);
        const editclip::PasteResult result = editclip::pasteCells(engine_.comp, selectedLayer_, selectedColumn_, pasted);
        if (!result.cells.empty()) {
            cellSelection_.clear();
            for (const auto& [row, column] : result.cells) {
                cellSelection_.toggle(row, column);
            }
        }
        std::string message = std::to_string(result.placed) + " " + tr("cells pasted");
        if (result.locked + result.outside > 0) {
            message += ", " + std::to_string(result.locked + result.outside) + " " + tr("left out, locked or outside the grid");
        }
        toast(message);
        break;
    }
    case editclip::Kind::Layer:
        pasteLayerAt(selectedLayer_);
        break;
    case editclip::Kind::Effect: {
        for (EffectSlot& slot : layer.fx) {
            if (slot.effect < 0) {
                pasteEffectInto(slot);
                return;
            }
        }
        toast(tr("All effect slots of this layer are in use"));
        break;
    }
    case editclip::Kind::Chain: {
        EditHistory::Transaction batch(history_, engine_.comp);
        editclip::pasteChain(layer.fx, pasted);
        toast(tr("Effects pasted"));
        break;
    }
    case editclip::Kind::None:
        break;
    }
}

void App::swapDraggedCell(int layer, int column) {
    EditHistory::Transaction batch(history_, engine_.comp);
    if (media::swapCells(engine_.comp.layers, dragCell_.layer, dragCell_.column, layer, column)) {
        cellSelection_.set(layer, column);
        toast(tr("Cells swapped"));
    } else {
        toast(tr("This cell is locked"));
    }
}

void App::replaceClipInCell(int layer, int column, int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount || clip < 0 || clip >= static_cast<int>(library.size())) {
        return;
    }
    const PreparedDeckScope preparedView(engine_);
    Layer& target = engine_.comp.layers[static_cast<size_t>(layer)];
    if (refuseHeldCell(target, column)) {
        return;
    }
    if (target.cells[static_cast<size_t>(column)] < 0) {
        target.setCell(static_cast<size_t>(column), clip);
        return;
    }
    EditHistory::Transaction batch(history_, engine_.comp);
    target.cells[static_cast<size_t>(column)] = clip;
    target.labels.clear(static_cast<size_t>(column));
}

void App::drawCellRename() {
    if (renameCellRequested_) {
        renameCellRequested_ = false;
        ImGui::OpenPopup("##renameCell");
    }
    if (!ImGui::BeginPopup("##renameCell")) {
        return;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    const bool inside = renameCell_.layer >= 0 && renameCell_.layer < kLayerCount && renameCell_.column >= 0 && renameCell_.column < kColumnCount;
    Layer* layer = inside ? &engine_.comp.layers[static_cast<size_t>(renameCell_.layer)] : nullptr;
    const size_t column = static_cast<size_t>(std::max(renameCell_.column, 0));
    const int clip = layer != nullptr ? layer->cells[column] : -1;
    if (clip < 0 || clip >= static_cast<int>(library.size())) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const std::string& clipName = library[static_cast<size_t>(clip)].name;
    ImGui::TextDisabled("%s", clipName.c_str());
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    const bool entered = ImGui::InputTextWithHint("##cellName", tr("Name in this cell"), cellName_, sizeof(cellName_), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    ImGui::SetItemTooltip("%s", tr("Only this cell shows the name. Leave it empty for the name of the clip."));
    ImGui::SameLine();
    if (entered || ImGui::Button(tr("Rename"))) {
        std::string name = cellName_;
        clampCellLabel(name);
        EditHistory::Transaction batch(history_, engine_.comp);
        layer->labels.set(column, name == clipName ? std::string() : name, clipName);
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::drawClipReplace() {
    if (replaceCellRequested_) {
        replaceCellRequested_ = false;
        replaceQuery_[0] = '\0';
        ImGui::OpenPopup("##replaceClip");
    }
    if (!ImGui::BeginPopup("##replaceClip")) {
        return;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::TextDisabled("%s", tr("Effects, trim, position and trigger settings of the cell stay."));
    ImGui::SetNextItemWidth(ui::px(320.0f));
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    const bool entered = ImGui::InputTextWithHint("##replaceQuery", tr("Search a clip"), replaceQuery_, sizeof(replaceQuery_), ImGuiInputTextFlags_EnterReturnsTrue);
    const std::string query = lowered(replaceQuery_);
    int picked = -1;
    int first = -1;
    int shown = 0;
    ImGui::BeginChild("##replaceClipList", ImVec2(ui::px(320.0f), ui::px(240.0f)), ImGuiChildFlags_Borders);
    for (int i = 0; i < static_cast<int>(library.size()) && shown < 200; ++i) {
        const ClipDef& clip = library[static_cast<size_t>(i)];
        if (clip.isFilePlaceholder() || (!query.empty() && lowered(clip.name).find(query) == std::string::npos)) {
            continue;
        }
        first = first < 0 ? i : first;
        ++shown;
        ImGui::PushID(i);
        if (ImGui::Selectable(clip.name.c_str(), i == selectedLibraryClip_)) {
            picked = i;
        }
        ImGui::PopID();
    }
    if (shown == 0) {
        ImGui::TextDisabled("%s", tr("No clip matches"));
    }
    ImGui::EndChild();
    if (entered) {
        picked = first;
    }
    if (picked >= 0) {
        replaceClipInCell(replaceCell_.layer, replaceCell_.column, picked);
    }
    if (picked >= 0 || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::saveCurrentPreset() {
    const std::string name = sanitizePresetName(presetName_);
    if (name.empty()) {
        toast(tr("Please enter a name"));
        return;
    }
    startShowSave(name);
}

void App::saveShow() {
    if (!loadedShow_.empty()) {
        startShowSave(loadedShow_);
        return;
    }
    utf::copyTo(showName_, sanitizePresetName(engine_.comp.name));
    saveShowRequested_ = true;
}

void App::keepOpenShow(const Composition& comp) {
    constexpr size_t kMostShows = 32;
    auto rest = std::make_shared<Composition>(comp);
    rest->decks = HeapArray<DeckData, kDeckCount>{};
    openShows_[comp.order.epoch] = {loadedShow_, std::move(rest)};
    while (openShows_.size() > kMostShows) {
        openShows_.erase(openShows_.begin());
    }
}

void App::startShowSave(const std::string& name) {
    engine_.comp.name = name;
    loadedShow_ = name;
    selectedUserPreset_ = name;
    utf::copyTo(presetName_, name);
    std::erase_if(showSaves_, [&name](const ShowSave& save) { return save.name == name; });
    showSaves_.push_back({name, std::make_shared<const Composition>(engine_.comp)});
    runShowSave();
}

void App::runShowSave() {
    if (showSaveJob_.valid() || showSaves_.empty()) {
        return;
    }
    const ShowSave next = std::move(showSaves_.front());
    showSaves_.pop_front();
    showSaving_ = next.name;
    showSaveJob_ = std::async(std::launch::async, [next]() {
        std::string error = "Could not write the preset file";
        runGuarded("Saving the show", [&]() {
            std::string text;
            {
                const LibraryHold hold(libraryGate());
                text = compositionToJson(*next.show);
            }
            std::string problem;
            if (saveUserPresetText(next.name, text, problem)) {
                error.clear();
            } else if (!problem.empty()) {
                error = problem;
            }
        });
        return error;
    });
}

void App::serviceShowSave() {
    if (!showSaveJob_.valid() || showSaveJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    const std::string error = showSaveJob_.get();
    if (error.empty()) {
        warningOver("show-save", std::string(tr("Show saved: ")) + showSaving_);
    } else {
        warn(trMessage(error), "show-save");
    }
    refreshUserPresets();
    runShowSave();
}

void App::finishShowSave() {
    while (showSaveJob_.valid()) {
        showSaveJob_.wait();
        serviceShowSave();
    }
}

void App::drawSaveShowPopup() {
    if (saveShowRequested_) {
        saveShowRequested_ = false;
        ImGui::OpenPopup("###saveShow");
    }
    const std::string title = std::string(tr("Save the show")) + "###saveShow";
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::SetNextItemWidth(ui::px(320.0f));
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    const bool entered = ImGui::InputTextWithHint("##showName", tr("Name"), showName_, sizeof(showName_), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    const std::string name = sanitizePresetName(showName_);
    const bool exists = std::find(userPresets_.begin(), userPresets_.end(), name) != userPresets_.end();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ui::px(320.0f));
    ImGui::TextDisabled("%s", exists ? tr("A show with this name exists. Saving replaces it.") : tr("The show is saved under My presets. After that the shortcut saves without asking."));
    ImGui::PopTextWrapPos();
    ImGui::BeginDisabled(name.empty());
    if (ImGui::Button(exists ? tr("Overwrite") : tr("Save")) || (entered && !name.empty() && !exists)) {
        startShowSave(name);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::loadPresetByName(const std::string& name) {
    const bool waiting = std::any_of(showSaves_.begin(), showSaves_.end(), [&name](const ShowSave& save) { return save.name == name; });
    if (waiting || (showSaveJob_.valid() && showSaving_ == name)) {
        finishShowSave();
    }
    auto loaded = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    if (!loadUserPreset(name, *loaded, error, &warnings)) {
        warn(trMessage(error));
        return;
    }
    for (size_t i = 0; i < warnings.size() && i < 8; ++i) {
        logLine("Preset " + name + ": " + warnings[i]);
    }
    std::string message = std::string(tr("Loaded ")) + name;
    if (!warnings.empty()) {
        char counted[200];
        std::snprintf(counted, sizeof(counted), tr("%zu things in it could not be loaded, the log says which"), warnings.size());
        message += ": " + std::string(counted);
    }
    loadComposition(*loaded, message);
    selectedUserPreset_ = name;
    loadedShow_ = name;
}

void App::drawPresetPopups() {
    if (!presetToDelete_.empty() && !ImGui::IsPopupOpen("###deletePreset")) {
        ImGui::OpenPopup("###deletePreset");
    }
    if (!presetToOverwrite_.empty() && !ImGui::IsPopupOpen("###overwritePreset")) {
        ImGui::OpenPopup("###overwritePreset");
    }
    const std::string deleteTitle = std::string(tr("Delete")) + "###deletePreset";
    if (ImGui::BeginPopupModal(deleteTitle.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(tr("Delete this preset?"));
        ImGui::TextDisabled("%s", presetToDelete_.c_str());
        ImGui::TextDisabled("%s", tr("It goes to the trash and can be restored from there."));
        const bool confirmed = ImGui::Button(tr("Delete"));
        if (confirmed) {
            if (deleteUserPreset(presetToDelete_)) {
                selectedUserPreset_ = selectedUserPreset_ == presetToDelete_ ? std::string() : selectedUserPreset_;
                loadedShow_ = loadedShow_ == presetToDelete_ ? std::string() : loadedShow_;
                refreshUserPresets();
                toast(std::string(tr("Moved to the trash: ")) + presetToDelete_);
            } else {
                warn(tr("The preset could not be deleted"));
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel")) || confirmed || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            presetToDelete_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    const std::string overwriteTitle = std::string(tr("Overwrite")) + "###overwritePreset";
    if (ImGui::BeginPopupModal(overwriteTitle.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(tr("Overwrite this preset with the current show?"));
        ImGui::TextDisabled("%s", presetToOverwrite_.c_str());
        const bool confirmed = ImGui::Button(tr("Overwrite"));
        if (confirmed) {
            startShowSave(presetToOverwrite_);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel")) || confirmed || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            presetToOverwrite_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void App::nameEmptyDeck(const std::string& path) {
    Composition& comp = engine_.comp;
    std::string& name = comp.deckNames[static_cast<size_t>(std::clamp(comp.activeDeck, 0, kDeckCount - 1))];
    if (!name.empty() || !pendingImports_.empty() || deckHasClips(comp.layers)) {
        return;
    }
    const std::string folder = utf::fromPath(utf::toPath(path).parent_path().filename());
    if (!folder.empty()) {
        name = utf::cut(folder, 40);
    }
}

void App::placeFolderDeck(const FolderImport& folder) {
    std::vector<int> clips;
    for (const std::string& name : folder.clips) {
        const int clip = clipIndexByName(name);
        if (clip >= 0 && std::find(clips.begin(), clips.end(), clip) == clips.end()) {
            clips.push_back(clip);
        }
    }
    if (clips.empty()) {
        toast(std::string(tr("No pictures or videos in this folder: ")) + folder.name);
        return;
    }
    Composition& comp = engine_.comp;
    int deck = deckHasClips(comp.layers) ? -1 : comp.activeDeck;
    for (int d = 0; d < kDeckCount && deck < 0; ++d) {
        deck = !comp.deckUsed[static_cast<size_t>(d)] ? d : -1;
    }
    if (deck < 0) {
        warn(tr("All 16 decks are in use. Remove one and drop the folder again."));
        return;
    }
    EditHistory::Transaction batch(history_, comp);
    const size_t slot = static_cast<size_t>(deck);
    if (deck != comp.activeDeck) {
        comp.decks[slot] = emptyDeck();
        comp.deckUsed[slot] = true;
        comp.deckClosed[slot] = false;
    }
    std::array<Layer, kLayerCount>& layers = deck == comp.activeDeck ? comp.layers : comp.decks[slot].layers;
    const size_t placed = std::min(clips.size(), static_cast<size_t>(kLayerCount * kColumnCount));
    for (size_t i = 0; i < placed; ++i) {
        layers[i / static_cast<size_t>(kColumnCount)].setCell(i % static_cast<size_t>(kColumnCount), clips[i]);
    }
    comp.columnCount = std::max(comp.columnCount, static_cast<int>(std::min(placed, static_cast<size_t>(kColumnCount))));
    comp.layerCount = std::max(comp.layerCount, static_cast<int>((placed - 1) / static_cast<size_t>(kColumnCount)) + 1);
    if (deck != comp.activeDeck) {
        startFirstColumn(layers);
    }
    comp.deckNames[slot] = utf::cut(folder.name, 40);
    std::string message = std::string(tr("New deck: ")) + deckDisplayName(comp, deck) + " (" + std::to_string(placed) + " " + tr("clips") + ")";
    const size_t skipped = folder.failed + folder.clips.size() - std::min(folder.clips.size(), placed);
    if (skipped > 0) {
        message += ", " + std::to_string(skipped) + " " + tr("files skipped");
        warn(message);
        return;
    }
    toast(message);
}

void App::serviceImports() {
    if (std::optional<ImportBatch> batch = importJob_.take()) {
        int added = 0;
        int existing = 0;
        int rejected = 0;
        std::string firstName;
        std::string reason;
        for (const ImportResult& result : batch->files) {
            if (result.kind == ImportKind::Media || result.kind == ImportKind::Model || result.kind == ImportKind::Shader) {
                if (result.added) {
                    ++added;
                    if (firstName.empty()) {
                        firstName = result.name;
                    }
                } else {
                    ++existing;
                }
            } else if (result.kind != ImportKind::Cancelled) {
                ++rejected;
                reason = reason.empty() ? result.reason : reason;
            }
        }
        if (added > 0 || !batch->folders.empty() || !snapshotName_.empty()) {
            rescanLibrary();
            engine_.syncLibrary();
            assetsDirty_ = true;
            convertScanPending_ = true;
            placeSnapshot();
        }
        std::string message;
        if (added == 1) {
            message = std::string(tr("Added: ")) + firstName;
        } else if (added > 1) {
            message = std::to_string(added) + " " + tr("files added");
        } else if (existing > 0) {
            message = tr("Already in the library");
        }
        if (rejected > 0) {
            message += (message.empty() ? "" : "  |  ") + std::to_string(rejected) + " " + tr("files skipped") + (reason.empty() ? std::string() : ": " + trMessage(reason));
        }
        if (batch->cancelled) {
            message += (message.empty() ? "" : "  |  ") + std::string(tr("Cancelled"));
        }
        if (rejected > 0) {
            warn(message);
        } else if (!message.empty()) {
            toast(message);
        }
        for (const FolderImport& folder : batch->folders) {
            if (!batch->cancelled) {
                placeFolderDeck(folder);
            }
        }
    }
    if (!importJob_.running() && !pendingImports_.empty()) {
        std::vector<std::string> paths;
        paths.swap(pendingImports_);
        if (importJob_.start(std::move(paths))) {
            toast(tr("Importing files..."));
        }
    }
}

void App::drawImportProgress() {
    if (!importJob_.running()) {
        return;
    }
    const unsigned long long total = importJob_.totalBytes();
    const double done = total > 0 ? std::clamp(static_cast<double>(importJob_.doneBytes()) / static_cast<double>(total), 0.0, 1.0) : 0.0;
    char text[96];
    constexpr double kMiB = 1024.0 * 1024.0;
    std::snprintf(text, sizeof(text), "%.0f %%  (%.0f / %.0f MiB)", done * 100.0, static_cast<double>(importJob_.doneBytes()) / kMiB, static_cast<double>(total) / kMiB);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("Importing files..."));
    ImGui::SameLine();
    ImGui::ProgressBar(static_cast<float>(done), ImVec2(ui::px(220.0f), 0.0f), text);
    ImGui::SameLine();
    if (ImGui::SmallButton(trId("Cancel", "importCancel"))) {
        importJob_.cancel();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", importJob_.current().c_str());
}

}
