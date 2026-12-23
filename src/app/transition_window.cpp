#include "app/transition_window.hpp"

#include "app/app.hpp"
#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/generator_files.hpp"
#include "core/log.hpp"
#include "core/text_search.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/transition_library.hpp"
#include "scene3d/image_decode.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

extern const unsigned char nvjTransitionStills[];
extern const unsigned long long nvjTransitionStillsSize;
extern const unsigned char nvjTransitionStillNames[];
extern const unsigned long long nvjTransitionStillNamesSize;

namespace nvj {

namespace {

constexpr int kSheetColumns = 16;
constexpr float kTileWidth = 116.0f;
constexpr float kDetailWidth = 300.0f;
constexpr double kPreviewPause = 0.6;
constexpr double kHoverDelay = 0.25;
constexpr double kSaveDelay = 0.4;
constexpr double kWriteSeconds = 3.0;
constexpr int kClipLookFrames = 60;
constexpr float kFirstLayerSeconds = 1.0f;
constexpr const char* kBuiltinFolder = "builtin/";

std::string builtinKey(int type) {
    return std::string(kTransitionPrefix) + kBuiltinFolder + transitionName(type);
}

bool mediaClip(const ClipDef& def) {
    return (def.kind == ClipKind::VideoFile || def.kind == ClipKind::ImageFile) && !def.missing;
}

void nextInRow(const char* label) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float wanted = style.ItemSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x + style.FramePadding.x * 2.0f;
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    if (ImGui::GetItemRectMax().x + wanted <= right) {
        ImGui::SameLine();
    }
}

std::string inBrackets(const std::string& text) {
    const std::pair<std::string, std::string> brackets[] = {{"(", ")"}, {"\xEF\xBC\x88", "\xEF\xBC\x89"}};
    for (const auto& [left, right] : brackets) {
        const size_t begin = text.find(left);
        const size_t end = begin == std::string::npos ? begin : text.find(right, begin);
        if (end == std::string::npos) {
            continue;
        }
        std::string inner = text.substr(begin + left.size(), end - begin - left.size());
        if (!inner.empty() && inner[0] >= 'a' && inner[0] <= 'z') {
            inner[0] = static_cast<char>(inner[0] - 'a' + 'A');
        }
        return inner;
    }
    return text;
}

std::string bareClipName(const std::string& name) {
    const size_t colon = name.find(": ");
    return colon == std::string::npos ? name : name.substr(colon + 2);
}

std::shared_ptr<const TransitionWindow::Sheet> readSheet() {
    auto sheet = std::make_shared<TransitionWindow::Sheet>();
    SceneImage image;
    std::string error;
    if (!decodeMediaImage(nvjTransitionStills, static_cast<size_t>(nvjTransitionStillsSize), 8192, 256u * 1024u * 1024u, image, error)) {
        logLine("The pictures of the transitions could not be read: " + error);
        return sheet;
    }
    sheet->width = image.width;
    sheet->height = image.height;
    sheet->rgba = std::move(image.rgba);
    std::istringstream names(std::string(reinterpret_cast<const char*>(nvjTransitionStillNames), static_cast<size_t>(nvjTransitionStillNamesSize)));
    std::string line;
    while (std::getline(names, line)) {
        if (!line.empty()) {
            sheet->cells.emplace(line, static_cast<int>(sheet->cells.size()));
        }
    }
    return sheet;
}

}

std::string transitionKey(int type) {
    return isNamedTransition(type) ? namedTransitionName(type) : builtinKey(type);
}

std::string transitionLabel(int type) {
    return isNamedTransition(type) ? transitionTitle(namedTransitionName(type)) : std::string(tr(transitionName(type)));
}

std::string deckTransitionLabel(const DeckSettings& settings) {
    return settings.customTransition.empty() ? transitionLabel(settings.transition) : transitionTitle(settings.customTransition);
}

void chooseClipTransition(ClipTransport& clip, const Layer& layer, int type) {
    clip.transition = type;
    if (clip.transitionSeconds < 0.0f && layer.transitionSeconds <= 0.0f) {
        clip.transitionSeconds = kFirstLayerSeconds;
    }
}

void App::drawDeckTransitionCombo(const char* id) {
    DeckSettings& settings = engine_.comp.deckSettings;
    if (ui::beginCombo(id, deckTransitionLabel(settings).c_str())) {
        drawTransitionChoices(settings.customTransition.empty() ? builtinKey(settings.transition) : settings.customTransition, -1, -1, [&settings](int type) {
            chooseDeckTransition(settings, namedTransitionName(type));
            settings.transition = isNamedTransition(type) ? settings.transition : type;
        });
        ImGui::EndCombo();
    }
}

void App::openTransitionWindow(int layer, int column) {
    transitionWindow_->show(layer, column);
}

void App::scanTransitions() {
    if (transitionNews_.busy()) {
        return;
    }
    if (transitionNews_.known()) {
        const std::shared_ptr<TransitionNews> news = transitionNews_.value();
        if (news != adoptedTransitions_) {
            adoptedTransitions_ = news;
            adoptTransitions(adoptTransitionNews(*news));
        }
    }
    if (transitionScanAt_ >= 0.0) {
        const bool started = transitionNews_.refresh(transitionScanAt_, 0.0, [snapshot = transitionSnapshot()]() { return std::make_shared<TransitionNews>(readTransitionNews(snapshot)); });
        transitionScanAt_ = started ? -1.0 : transitionScanAt_;
    }
}

void App::adoptTransitions(const TransitionScan& scan) {
    if (!scan.changed.empty()) {
        assetsDirty_ = true;
        if (transitionWindow_) {
            transitionWindow_->refresh();
        }
    }
}

void App::useTransition(const std::string& name, int layer, int column) {
    Composition& comp = engine_.comp;
    const int type = transitionWindow_->typeOf(name);
    if (type < 0 || layer >= kLayerCount || column >= kColumnCount) {
        return;
    }
    history_.checkpoint(comp);
    if (layer < 0) {
        chooseDeckTransition(comp.deckSettings, isNamedTransition(type) ? name : std::string());
        if (!isNamedTransition(type)) {
            comp.deckSettings.transition = type;
        }
    } else if (column < 0) {
        Layer& target = comp.layers[static_cast<size_t>(layer)];
        target.transitionType = type;
        target.transitionRandom = false;
        if (target.transitionSeconds <= 0.0f) {
            target.transitionSeconds = kFirstLayerSeconds;
        }
    } else {
        Layer& target = comp.layers[static_cast<size_t>(layer)];
        chooseClipTransition(target.transport[static_cast<size_t>(column)], target, type);
    }
    history_.checkpoint(comp);
}

void App::drawTransitionChoices(const std::string& current, int layer, int column, const std::function<void(int)>& choose) {
    for (int t = 0; t < TransitionTypeCount; ++t) {
        ImGui::PushID(t);
        if (ImGui::Selectable(tr(transitionName(t)), current == builtinKey(t))) {
            choose(t);
        }
        ImGui::PopID();
    }
    bool titled = false;
    for (const TransitionDef& def : transitionLibrary()) {
        const bool own = def.origin != TransitionOrigin::Collection;
        if (def.name != current && (def.gone || (!own && !libraryMeta_.favorite(def.name)))) {
            continue;
        }
        if (!titled) {
            ImGui::SeparatorText(tr("Your transitions"));
            titled = true;
        }
        const std::string label = def.title + (def.usable() ? "" : "  (!)") + "##" + def.name;
        if (ImGui::Selectable(label.c_str(), def.name == current)) {
            choose(namedTransition(def.name));
        }
    }
    ImGui::Separator();
    if (ImGui::Selectable((std::string(tr("Transitions")) + "...").c_str())) {
        openTransitionWindow(layer, column);
    }
}

TransitionWindow::~TransitionWindow() = default;

void TransitionWindow::release() {
    writeVideo();
    files.waitIdle(kWriteSeconds);
    files.stop(kWriteSeconds);
    if (sheetTexture) {
        glDeleteTextures(1, &sheetTexture);
        sheetTexture = 0;
    }
}

int TransitionWindow::typeOf(const std::string& name) const {
    for (int t = 0; t < TransitionTypeCount; ++t) {
        if (name == builtinKey(t)) {
            return t;
        }
    }
    return namedTransition(name);
}

void TransitionWindow::show(int wantedLayer, int wantedColumn) {
    open = true;
    layer = wantedLayer;
    column = wantedColumn;
    const Composition& comp = app.engine_.comp;
    int type = comp.deckSettings.transition;
    std::string name = comp.deckSettings.customTransition;
    if (layer >= 0) {
        const Layer& target = comp.layers[static_cast<size_t>(layer)];
        type = column >= 0 ? target.transport[static_cast<size_t>(column)].transition : target.transitionType;
        name = isNamedTransition(type) ? namedTransitionName(type) : std::string();
    }
    selected = name.empty() ? (type >= 0 ? builtinKey(type) : std::string()) : name;
}

void TransitionWindow::select(const std::string& name) {
    selected = name;
}

void TransitionWindow::refresh() {
    librarySize = 0;
    if (saveWaits) {
        setVideoTransition(saveName, saveDoc);
    }
}

void TransitionWindow::rebuild() {
    const std::vector<TransitionDef>& library = transitionLibrary();
    const std::string spoken = languageCode(currentLanguage());
    if (librarySize == library.size() + 1 && language == spoken) {
        return;
    }
    librarySize = library.size() + 1;
    language = spoken;
    entries.clear();
    for (int t = 0; t < TransitionTypeCount; ++t) {
        Entry entry;
        entry.name = builtinKey(t);
        entry.title = tr(transitionName(t));
        entry.search = entry.title + " " + transitionName(t);
        entry.builtin = t;
        entries.push_back(entry);
    }
    for (size_t i = 0; i < library.size(); ++i) {
        const TransitionDef& def = library[i];
        if (def.gone) {
            continue;
        }
        Entry entry;
        entry.name = def.name;
        entry.title = def.title;
        entry.search = def.title + " " + def.about.credit + " " + def.about.description;
        for (const std::string& tag : def.about.categories) {
            entry.search += " " + tag;
        }
        entry.def = i;
        entry.group = def.origin == TransitionOrigin::Collection ? Filter::Collection : (def.origin == TransitionOrigin::Video ? Filter::Video : Filter::Own);
        entries.push_back(entry);
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        const std::string left = textsearch::fold(a.title);
        const std::string right = textsearch::fold(b.title);
        return left != right ? left < right : a.name < b.name;
    });
    applied.clear();
}

void TransitionWindow::applyFilter() {
    const std::string key = std::string(search) + "\n" + std::to_string(static_cast<int>(filter)) + "\n" + std::to_string(app.libraryMeta_.size()) + "\n" + std::to_string(entries.size());
    if (key == applied) {
        return;
    }
    applied = key;
    shown.clear();
    const std::vector<std::string> words = textsearch::words(search);
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry& entry = entries[i];
        const bool wanted = filter == Filter::All || (filter == Filter::Favorites ? app.libraryMeta_.favorite(entry.name) : entry.group == filter);
        if (wanted && (words.empty() || textsearch::matchesAll(textsearch::Haystack(entry.search), words))) {
            shown.push_back(i);
        }
    }
}

void TransitionWindow::serviceSheet() {
    if (sheet) {
        return;
    }
    if (!sheetLoad.known()) {
        sheetLoad.refresh(steadyNowSeconds(), 5.0, &readSheet);
        return;
    }
    sheet = sheetLoad.value();
    if (!sheet || sheet->width <= 0) {
        return;
    }
    glGenTextures(1, &sheetTexture);
    glBindTexture(GL_TEXTURE_2D, sheetTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sheet->width, sheet->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, sheet->rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

int TransitionWindow::clipOf(const Entry& entry) {
    const std::string& wanted = transitionLibrary()[entry.def].video->clip;
    const std::vector<ClipDef>& library = clipLibrary();
    ClipPlace& place = clipPlaces[wanted];
    const bool known = place.index >= 0 && static_cast<size_t>(place.index) < library.size() && library[static_cast<size_t>(place.index)].name == wanted;
    if (!known && (place.lookedAt < 0 || ImGui::GetFrameCount() - place.lookedAt >= kClipLookFrames)) {
        place.index = clipIndexByName(wanted);
        place.lookedAt = ImGui::GetFrameCount();
    } else if (!known) {
        return -1;
    }
    return place.index;
}

void TransitionWindow::drawPicture(const Entry& entry, const ImVec2& from, const ImVec2& to) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(from, to, ImGui::GetColorU32(ImGuiCol_FrameBg));
    if (sheet && sheetTexture) {
        const auto found = sheet->cells.find(entry.name);
        if (found != sheet->cells.end()) {
            const int rows = (static_cast<int>(sheet->cells.size()) + kSheetColumns - 1) / kSheetColumns;
            const float cellX = 1.0f / static_cast<float>(kSheetColumns);
            const float cellY = 1.0f / static_cast<float>(std::max(rows, 1));
            const ImVec2 corner(static_cast<float>(found->second % kSheetColumns) * cellX, static_cast<float>(found->second / kSheetColumns) * cellY);
            draw->AddImage(ui::texId(sheetTexture), from, to, corner, ImVec2(corner.x + cellX, corner.y + cellY));
            return;
        }
    }
    if (entry.builtin >= 0 || entry.group == Filter::Collection) {
        return;
    }
    const TransitionDef& def = transitionLibrary()[entry.def];
    GLuint texture = 0;
    if (def.video) {
        texture = app.engine_.clipThumbnail(clipOf(entry));
    } else if (def.usable()) {
        app.engine_.requestTransitionStill(def.name);
        texture = app.engine_.transitionStillTexture(def.name);
    }
    if (texture) {
        draw->AddImage(ui::texId(texture), from, to, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
}

bool TransitionWindow::drawTile(const Entry& entry, float width, bool chosen) {
    const float line = ImGui::GetTextLineHeight();
    const float picture = width * 9.0f / 16.0f;
    const ImVec2 size(width, picture + line + ui::px(6.0f));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(entry.name.c_str());
    const bool pressed = ImGui::InvisibleButton("tile", size);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNone);
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        app.useTransition(entry.name, layer, column);
    }
    if (ImGui::IsItemHovered() && ImGui::GetCurrentContext()->HoveredIdTimer > static_cast<float>(kHoverDelay) && previewed != entry.name) {
        previewed = entry.name;
        previewStart = ImGui::GetTime();
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    drawPicture(entry, at, ImVec2(at.x + width, at.y + picture));
    const bool broken = entry.builtin < 0 && !transitionLibrary()[entry.def].usable();
    if (chosen || hovered) {
        draw->AddRect(at, ImVec2(at.x + width, at.y + picture), ImGui::GetColorU32(chosen ? ui::kAccent : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)), 0.0f, 0, ui::px(2.0f));
    }
    if (app.libraryMeta_.favorite(entry.name)) {
        const ImVec2 mark(at.x + width - ui::px(12.0f), at.y + ui::px(4.0f));
        draw->AddRectFilled(mark, ImVec2(mark.x + ui::px(8.0f), mark.y + ui::px(8.0f)), ImGui::GetColorU32(ui::kAccent));
    }
    draw->PushClipRect(ImVec2(at.x, at.y + picture), ImVec2(at.x + width, at.y + size.y), true);
    draw->AddText(ImVec2(at.x + ui::px(2.0f), at.y + picture + ui::px(3.0f)), broken ? IM_COL32(255, 110, 90, 255) : ImGui::GetColorU32(ImGuiCol_Text), entry.title.c_str());
    draw->PopClipRect();
    if (ImGui::BeginPopupContextItem("tileMenu")) {
        const bool favorite = app.libraryMeta_.favorite(entry.name);
        if (ImGui::MenuItem(favorite ? tr("Remove from favorites") : tr("Add to favorites"))) {
            app.libraryMeta_.setFavorite(entry.name, !favorite);
            app.saveLibraryMeta();
            applied.clear();
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return pressed;
}

void TransitionWindow::drawGrid() {
    const float gap = ui::px(8.0f);
    const float available = ImGui::GetContentRegionAvail().x;
    const int columns = std::max(static_cast<int>((available + gap) / (ui::px(kTileWidth) + gap)), 1);
    const float width = (available - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const float height = width * 9.0f / 16.0f + ImGui::GetTextLineHeight() + ui::px(6.0f) + gap;
    if (shown.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
        return;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    bool onTile = false;
    ImGuiListClipper clipper;
    clipper.Begin((static_cast<int>(shown.size()) + columns - 1) / columns, height);
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            for (int c = 0; c < columns; ++c) {
                const size_t place = static_cast<size_t>(row * columns + c);
                if (place >= shown.size()) {
                    break;
                }
                if (c > 0) {
                    ImGui::SameLine();
                }
                const Entry& entry = entries[shown[place]];
                if (drawTile(entry, width, entry.name == selected)) {
                    selected = entry.name;
                    previewed = entry.name;
                    previewStart = ImGui::GetTime();
                }
                onTile = ImGui::IsItemHovered() || onTile;
            }
        }
    }
    ImGui::PopStyleVar();
    if (!onTile && previewed != selected) {
        previewed = selected;
        previewStart = ImGui::GetTime();
    }
}

void TransitionWindow::drawFilters() {
    const char* names[] = {tr("All"), tr("Favorites"), tr("Built-in"), "GL Transitions", tr("Your transitions"), tr("Video")};
    ImGui::SetNextItemWidth(ui::px(180.0f));
    ImGui::InputTextWithHint("##transitionSearch", tr("Search"), search, sizeof(search));
    for (int i = 0; i < static_cast<int>(std::size(names)); ++i) {
        nextInRow(names[i]);
        bool on = static_cast<int>(filter) == i;
        if (ui::toggleButton((std::string(names[i]) + "##filter" + std::to_string(i)).c_str(), on)) {
            filter = static_cast<Filter>(i);
        }
    }
    nextInRow(tr("New video transition..."));
    if (ImGui::SmallButton(tr("New video transition..."))) {
        ImGui::OpenPopup("newVideoTransition");
    }
    drawNewVideo();
    nextInRow(tr("Open folder"));
    if (ImGui::SmallButton(tr("Open folder"))) {
        std::error_code ec;
        std::filesystem::create_directories(pathFromUtf8(transitionDirectory()), ec);
        platform::openFolder(transitionDirectory());
    }
    ImGui::SetItemTooltip("%s", tr("Files in the format of GL Transitions go into this folder. You can also drop them onto the window."));
    if (filter == Filter::Own) {
        nextInRow(tr("Create example transition"));
        if (ImGui::SmallButton(tr("Create example transition"))) {
            const std::string created = createExampleTransition();
            if (created.empty()) {
                app.warn(tr("The example transition could not be created"));
            } else {
                app.adoptTransitions(refreshCustomTransitions());
                app.toast(std::string(tr("Created: ")) + created);
            }
        }
    }
}

void TransitionWindow::drawNewVideo() {
    if (!ImGui::BeginPopup("newVideoTransition")) {
        return;
    }
    ImGui::TextDisabled("%s", tr("Pick a video or picture sequence with transparency, or a grey one."));
    ImGui::SetNextItemWidth(ui::px(320.0f));
    ImGui::InputTextWithHint("##newVideoSearch", tr("Search"), clipSearch, sizeof(clipSearch));
    const std::vector<std::string> words = textsearch::words(clipSearch);
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::BeginChild("newVideoList", ImVec2(ui::px(320.0f), ui::px(220.0f)), ImGuiChildFlags_Borders);
    int listed = 0;
    for (size_t i = 0; i < library.size() && listed < 200; ++i) {
        const ClipDef& def = library[i];
        if (!mediaClip(def) || (!words.empty() && !textsearch::matchesAll(textsearch::Haystack(def.name), words))) {
            continue;
        }
        ++listed;
        if (ImGui::Selectable((def.name + "##newVideo" + std::to_string(i)).c_str())) {
            std::vector<std::string> taken;
            for (const TransitionDef& other : transitionLibrary()) {
                if (other.origin == TransitionOrigin::Video && !other.gone) {
                    taken.push_back(other.title);
                }
            }
            videotrans::Doc doc;
            doc.clip = def.name;
            const std::string stem = gen::uniqueName(gen::cleanName(bareClipName(def.name)), taken);
            if (addVideoTransition(stem, doc)) {
                refresh();
                selected = videoTransitionName(stem);
                previewed = selected;
                previewStart = ImGui::GetTime();
                filter = Filter::Video;
                saveVideo(selected, doc);
            } else {
                app.warn(tr("The list is full"));
            }
            ImGui::CloseCurrentPopup();
        }
    }
    if (listed == 0) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

void TransitionWindow::drawUse(const Entry& entry) {
    const Composition& comp = app.engine_.comp;
    const int type = typeOf(entry.name);
    const auto button = [&](const std::string& label, int toLayer, int toColumn, bool on) {
        if (ui::accentButton((label + "##use" + std::to_string(toLayer) + "_" + std::to_string(toColumn)).c_str(), on, ImVec2(-FLT_MIN, 0.0f))) {
            app.useTransition(entry.name, toLayer, toColumn);
        }
    };
    const std::string& deckName = comp.deckSettings.customTransition;
    button(tr("Use for decks"), -1, -1, deckName.empty() ? comp.deckSettings.transition == type : deckName == entry.name);
    const int row = layer >= 0 ? layer : app.selectedLayer_;
    if (row < 0 || row >= kLayerCount) {
        return;
    }
    const Layer& target = comp.layers[static_cast<size_t>(row)];
    const std::string where = tr("Layer ") + std::to_string(row + 1);
    button(where, row, -1, target.transitionSeconds > 0.0f && !target.transitionRandom && target.transitionType == type);
    const int cell = column >= 0 ? column : app.selectedColumn_;
    if (cell >= 0 && cell < kColumnCount && target.cells[static_cast<size_t>(cell)] >= 0) {
        button(where + " / " + clipLibrary()[static_cast<size_t>(target.cells[static_cast<size_t>(cell)])].name, row, cell, target.transport[static_cast<size_t>(cell)].transition == type);
    }
}

void TransitionWindow::drawAbout(const Entry& entry) {
    if (entry.builtin >= 0) {
        return;
    }
    const TransitionDef& def = transitionLibrary()[entry.def];
    ImGui::PushTextWrapPos(0.0f);
    if (!def.about.credit.empty()) {
        ImGui::TextDisabled("%s: %s", tr("Author"), def.about.credit.c_str());
    }
    if (!def.about.license.empty()) {
        ImGui::TextDisabled("%s: %s%s", tr("Licence"), def.about.license.c_str(), def.origin == TransitionOrigin::Collection ? ", GL Transitions" : "");
    }
    if (!def.about.description.empty()) {
        ImGui::TextUnformatted(def.about.description.c_str());
    }
    const std::string problem = def.error.empty() ? app.engine_.customTransitionError(def.name) : def.error;
    if (!problem.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", tr("This transition cannot run. The built-in transition is used instead."));
        ImGui::TextDisabled("%s", trMessage(problem).c_str());
    }
    ImGui::PopTextWrapPos();
    if (def.origin == TransitionOrigin::Folder && !def.path.empty() && pathFromUtf8(def.path).parent_path() == pathFromUtf8(shaderDirectory()) && ImGui::SmallButton(tr("Edit in shader editor"))) {
        app.openShaderEditor(utf::fromPath(pathFromUtf8(def.path).filename()));
    }
}

void TransitionWindow::drawControls(const Entry& entry) {
    if (entry.builtin >= 0 || transitionLibrary()[entry.def].video || !loadTransitionPlan(entry.def)) {
        return;
    }
    const std::shared_ptr<const ShaderPlan> plan = transitionLibrary()[entry.def].plan;
    if (!plan || plan->params.empty()) {
        return;
    }
    DeckSettings& settings = app.engine_.comp.deckSettings;
    ShaderValues values = transitionValuesOf(settings, entry.name);
    drawShaderControlValues(*plan, values);
    if (!(values == transitionValuesOf(settings, entry.name))) {
        editTransitionValues(settings, entry.name) = values;
    }
    for (const std::string& note : plan->info.notes) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", note.c_str());
        ImGui::PopTextWrapPos();
    }
}

void TransitionWindow::drawDeckControls() {
    const std::string name = app.engine_.comp.deckSettings.customTransition;
    if (!name.empty()) {
        const std::string problem = app.engine_.customTransitionError(name);
        if (!problem.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", tr("This transition cannot run. The built-in transition is used instead."));
            ImGui::TextDisabled("%s", trMessage(problem).c_str());
            ImGui::PopTextWrapPos();
        }
        rebuild();
        const auto found = std::find_if(entries.begin(), entries.end(), [&name](const Entry& entry) { return entry.name == name; });
        if (found != entries.end()) {
            const Entry entry = *found;
            drawControls(entry);
        }
    }
    if (ImGui::SmallButton((std::string(tr("Transitions")) + "...").c_str())) {
        app.openTransitionWindow(-1, -1);
    }
}

void TransitionWindow::saveVideo(const std::string& name, const videotrans::Doc& doc) {
    if (saveName != name) {
        writeVideo();
    }
    setVideoTransition(name, doc);
    saveWaits = true;
    saveAt = ImGui::GetTime() + kSaveDelay;
    saveName = name;
    saveDoc = doc;
}

void TransitionWindow::writeVideo() {
    const int index = saveWaits ? customTransitionIndex(saveName) : -1;
    saveWaits = false;
    if (index < 0) {
        return;
    }
    const std::filesystem::path file = pathFromUtf8(transitionLibrary()[static_cast<size_t>(index)].path);
    files.post([folder = file.parent_path(), stem = utf::fromPath(file.stem()), doc = saveDoc]() {
        std::string error;
        if (!videotrans::saveDoc(folder, stem, doc, error)) {
            logLine("Video transition '" + stem + "': " + error);
        }
    });
}

void TransitionWindow::drawVideo(const Entry& entry) {
    if (entry.builtin >= 0 || !transitionLibrary()[entry.def].video) {
        return;
    }
    videotrans::Doc doc = *transitionLibrary()[entry.def].video;
    ui::fieldLabel(tr("Clip"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##videoClip", doc.clip.c_str())) {
        int listed = 0;
        for (size_t i = 0; i < clipLibrary().size() && listed < 500; ++i) {
            const ClipDef& def = clipLibrary()[i];
            if (mediaClip(def) && ++listed > 0 && ImGui::Selectable((def.name + "##videoClip" + std::to_string(i)).c_str(), def.name == doc.clip)) {
                doc.clip = def.name;
            }
        }
        ImGui::EndCombo();
    }
    int kind = static_cast<int>(doc.kind);
    const char* kinds[] = {tr("Runs over the change (stinger)"), tr("Its brightness reveals the new picture (luma matte)")};
    ui::fieldLabel(tr("Type"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##videoKind", inBrackets(kinds[kind]).c_str())) {
        for (int k = 0; k < 2; ++k) {
            if (ImGui::Selectable(kinds[k], k == kind)) {
                doc.kind = static_cast<videotrans::Kind>(k);
            }
        }
        ImGui::EndCombo();
    }
    if (doc.kind == videotrans::Kind::Stinger) {
        float cut = doc.cut * 100.0f;
        if (ui::sliderFloat(tr("Change at"), &cut, 0.0f, 100.0f, "%.0f %%")) {
            doc.cut = cut / 100.0f;
        }
        float soft = doc.softCut * 100.0f;
        if (ui::sliderFloat(tr("Soft change"), &soft, 0.0f, videotrans::kMaxSoftCut * 100.0f, "%.0f %%")) {
            doc.softCut = soft / 100.0f;
        }
        ImGui::Checkbox(trId("Black is transparent", "wipeBlack"), &doc.blackIsClear);
    } else {
        bool order = doc.reveal == videotrans::Reveal::Brightness;
        if (ImGui::Checkbox(trId("Bright parts first", "wipeOrder"), &order)) {
            doc.reveal = order ? videotrans::Reveal::Brightness : videotrans::Reveal::Picture;
        }
        ImGui::SetItemTooltip("%s", tr("Off: the video itself is the mask, white shows the new picture"));
        if (order) {
            ui::sliderFloat(tr("Soft edge"), &doc.edge, 0.0f, 0.5f, "%.2f");
        }
        ImGui::Checkbox(trId("Invert", "wipeInvert"), &doc.invert);
    }
    ui::fieldLabel(tr("Fit"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##videoFit", tr(fitModeLabel(static_cast<int>(doc.fit))))) {
        for (int f = 0; f < kFitModeCount; ++f) {
            if (ImGui::Selectable(tr(fitModeLabel(f)), static_cast<int>(doc.fit) == f)) {
                doc.fit = static_cast<FitMode>(f);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox(trId("As long as the video", "wipeLength"), &doc.ownLength);
    ImGui::Checkbox(trId("Sound", "wipeSound"), &doc.sound);
    if (doc.sound) {
        ui::sliderFloat("##wipeDb", &doc.soundDb, videotrans::kMinSoundDb, videotrans::kMaxSoundDb, "%.0f dB");
    }
    videotrans::clampDoc(doc);
    if (!(doc == *transitionLibrary()[entry.def].video)) {
        saveVideo(entry.name, doc);
    }
    if (ImGui::SmallButton(tr("Delete"))) {
        app.ask({tr("Delete for good?"), entry.title, tr("Delete"), [this, name = entry.name, file = pathFromUtf8(transitionLibrary()[entry.def].path)]() {
                     files.post([file]() {
                         std::error_code ec;
                         std::filesystem::remove(file, ec);
                     });
                     saveWaits = false;
                     selected.clear();
                     app.adoptTransitions(forgetTransition(name));
                 }, std::string()});
    }
}

void TransitionWindow::drawDetails(const Entry& entry) {
    const float width = ImGui::GetContentRegionAvail().x;
    const Entry* running = &entry;
    if (!previewed.empty() && previewed != entry.name) {
        const auto found = std::find_if(entries.begin(), entries.end(), [this](const Entry& item) { return item.name == previewed; });
        running = found == entries.end() ? &entry : &*found;
    }
    const double own = app.engine_.transitionOwnSeconds(running->name);
    const double length = own > 0.0 ? own : 1.6;
    double elapsed = ImGui::GetTime() - previewStart;
    if (elapsed > length + kPreviewPause) {
        previewStart = ImGui::GetTime();
        elapsed = 0.0;
    }
    const float progress = static_cast<float>(std::clamp(elapsed / length, 0.0, 1.0));
    app.engine_.requestTransitionPreview(running->builtin >= 0 ? std::string() : running->name, std::max(running->builtin, 0), progress, transitionValuesOf(app.engine_.comp.deckSettings, running->name));
    const ImVec2 size(width, width * 9.0f / 16.0f);
    if (app.engine_.transitionPreviewTexture() != 0) {
        ImGui::Image(ui::texId(app.engine_.transitionPreviewTexture()), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    } else {
        ImGui::Dummy(size);
    }
    ImGui::TextUnformatted(running->title.c_str());
    ImGui::PushID(entry.name.c_str());
    drawUse(entry);
    drawAbout(entry);
    drawVideo(entry);
    drawControls(entry);
    ImGui::PopID();
}

void TransitionWindow::draw() {
    if (saveWaits && ImGui::GetTime() >= saveAt && !ImGui::IsAnyItemActive()) {
        writeVideo();
    }
    if (!open) {
        return;
    }
    const PreparedDeckScope preparedView(app.engine_);
    ui::setNextWindowSize(ImVec2(900.0f, 600.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Transitions")) + "###transitionsWindow";
    if (!ui::beginTool(title.c_str(), &open)) {
        ImGui::End();
        return;
    }
    serviceSheet();
    rebuild();
    drawFilters();
    applyFilter();
    const float side = std::min(ui::px(kDetailWidth), ImGui::GetContentRegionAvail().x * 0.45f);
    ImGui::BeginChild("transitionGrid", ImVec2(-side - ImGui::GetStyle().ItemSpacing.x, 0.0f));
    drawGrid();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("transitionDetails", ImVec2(0.0f, 0.0f));
    const auto found = std::find_if(entries.begin(), entries.end(), [this](const Entry& entry) { return entry.name == selected; });
    if (found != entries.end()) {
        const Entry entry = *found;
        drawDetails(entry);
    } else if (!entries.empty()) {
        const Entry entry = entries.front();
        drawDetails(entry);
    }
    ImGui::EndChild();
    ImGui::End();
}

}
