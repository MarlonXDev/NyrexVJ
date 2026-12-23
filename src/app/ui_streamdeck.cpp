#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/i18n.hpp"
#include "core/text_bitmap.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr double kStreamDeckRedrawSeconds = 0.2;

struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

void fill(std::vector<std::uint8_t>& image, int n, int x0, int y0, int x1, int y1, Rgb colour) {
    x0 = std::clamp(x0, 0, n);
    x1 = std::clamp(x1, 0, n);
    y0 = std::clamp(y0, 0, n);
    y1 = std::clamp(y1, 0, n);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            std::uint8_t* p = image.data() + static_cast<size_t>((y * n + x) * 4);
            p[0] = colour.r;
            p[1] = colour.g;
            p[2] = colour.b;
            p[3] = 255;
        }
    }
}

void drawFrame(std::vector<std::uint8_t>& image, int n, int width, Rgb colour) {
    fill(image, n, 0, 0, n, width, colour);
    fill(image, n, 0, n - width, n, n, colour);
    fill(image, n, 0, 0, width, n, colour);
    fill(image, n, n - width, 0, n, n, colour);
}

void coverBottomUp(std::vector<std::uint8_t>& image, int n, const std::vector<std::uint8_t>& source, int width, int height, float dim) {
    if (width <= 0 || height <= 0) {
        return;
    }
    const float side = static_cast<float>(std::min(width, height));
    const float startX = (static_cast<float>(width) - side) * 0.5f;
    const float startY = (static_cast<float>(height) - side) * 0.5f;
    for (int y = 0; y < n; ++y) {
        const int sy = std::clamp(static_cast<int>(startY + (static_cast<float>(y) + 0.5f) * side / static_cast<float>(n)), 0, height - 1);
        const int row = height - 1 - sy;
        for (int x = 0; x < n; ++x) {
            const int sx = std::clamp(static_cast<int>(startX + (static_cast<float>(x) + 0.5f) * side / static_cast<float>(n)), 0, width - 1);
            const std::uint8_t* p = source.data() + static_cast<size_t>((row * width + sx) * 4);
            std::uint8_t* q = image.data() + static_cast<size_t>((y * n + x) * 4);
            q[0] = static_cast<std::uint8_t>(static_cast<float>(p[0]) * dim);
            q[1] = static_cast<std::uint8_t>(static_cast<float>(p[1]) * dim);
            q[2] = static_cast<std::uint8_t>(static_cast<float>(p[2]) * dim);
            q[3] = 255;
        }
    }
}

void stamp(std::vector<std::uint8_t>& image, int n, const text::TextBitmap& bitmap, int top, int bottom, Rgb colour) {
    if (bitmap.empty()) {
        return;
    }
    const int margin = std::max(2, n / 20);
    const int room = std::max(1, n - 2 * margin);
    const int band = std::max(1, bottom - top);
    const float scale = std::min({1.0f, static_cast<float>(room) / static_cast<float>(bitmap.width), static_cast<float>(band) / static_cast<float>(bitmap.height)});
    const int w = std::max(1, static_cast<int>(static_cast<float>(bitmap.width) * scale));
    const int h = std::max(1, static_cast<int>(static_cast<float>(bitmap.height) * scale));
    const int x0 = (n - w) / 2;
    const int y0 = top + (band - h) / 2;
    for (int y = 0; y < h; ++y) {
        const int sy = std::min(bitmap.height - 1, static_cast<int>(static_cast<float>(y) / scale));
        const int ty = y0 + y;
        if (ty < 0 || ty >= n) {
            continue;
        }
        for (int x = 0; x < w; ++x) {
            const int sx = std::min(bitmap.width - 1, static_cast<int>(static_cast<float>(x) / scale));
            const int tx = x0 + x;
            if (tx < 0 || tx >= n) {
                continue;
            }
            const float a = static_cast<float>(bitmap.alpha[static_cast<size_t>(sy * bitmap.width + sx)]) / 255.0f;
            std::uint8_t* q = image.data() + static_cast<size_t>((ty * n + tx) * 4);
            q[0] = static_cast<std::uint8_t>(static_cast<float>(q[0]) * (1.0f - a) + static_cast<float>(colour.r) * a);
            q[1] = static_cast<std::uint8_t>(static_cast<float>(q[1]) * (1.0f - a) + static_cast<float>(colour.g) * a);
            q[2] = static_cast<std::uint8_t>(static_cast<float>(q[2]) * (1.0f - a) + static_cast<float>(colour.b) * a);
        }
    }
}

std::uint64_t mix(std::uint64_t hash, std::uint64_t value) {
    hash ^= value + 0x9E3779B97F4A7C15ull + (hash << 6) + (hash >> 2);
    return hash;
}

std::uint64_t mixText(std::uint64_t hash, const std::string& text) {
    for (unsigned char c : text) {
        hash = mix(hash, c);
    }
    return mix(hash, text.size());
}

std::string shortTarget(const std::string& id) {
    const size_t slash = id.rfind('/');
    if (slash == std::string::npos || slash + 1 >= id.size()) {
        return id;
    }
    const size_t before = id.rfind('/', slash - 1);
    return before == std::string::npos ? id : id.substr(before + 1);
}

}

void App::streamDeckPressTarget(const std::string& id, bool down, float value) {
    const int index = controlTargetIndex(id);
    if (index < 0) {
        return;
    }
    const ControlTarget& target = controlTargets()[static_cast<size_t>(index)];
    switch (target.kind) {
    case ControlKind::Toggle:
        if (controlFollowsKey(target)) {
            control_.setTarget(index, down ? 1.0f : 0.0f);
        } else if (down) {
            control_.router().toggle(index);
        }
        break;
    case ControlKind::Trigger:
        control_.setTarget(index, down ? 1.0f : 0.0f);
        break;
    case ControlKind::Continuous:
        if (down) {
            control_.setTarget(index, value);
        }
        break;
    }
}

void App::streamDeckInput(const streamdeck::InputEvent& event) {
    const StreamDeckSettings& deck = settings_.streamDeck;
    const streamdeck::Model* model = streamDeckModel_;
    if (model == nullptr) {
        return;
    }
    if (event.kind == streamdeck::InputEvent::Kind::Key) {
        if (deck.mode == StreamDeckMode::ClipGrid) {
            const StreamDeckGridKey grid = streamDeckGridKey(*model, event.index, deck.firstLayer, streamDeckPage_);
            if (grid.pageStep != 0) {
                if (event.down) {
                    const int columns = streamDeckGridColumns(*model);
                    const int pages = std::max(1, (std::clamp(engine_.comp.columnCount, 1, kColumnCount) + columns - 1) / columns);
                    streamDeckPage_ = std::clamp(streamDeckPage_ + grid.pageStep, 0, pages - 1);
                    streamDeckDrawAt_ = 0.0;
                }
            } else if (grid.clearLayer >= 0) {
                if (event.down && grid.clearLayer < engine_.comp.layerCount) {
                    engine_.clearLayer(grid.clearLayer);
                }
            } else if (grid.layer >= 0 && grid.layer < engine_.comp.layerCount && grid.column < engine_.comp.columnCount) {
                const Layer& layer = engine_.comp.layers[static_cast<size_t>(grid.layer)];
                if (layer.cells[static_cast<size_t>(grid.column)] >= 0) {
                    if (event.down) {
                        engine_.requestTrigger(grid.layer, grid.column);
                    } else {
                        engine_.requestRelease(grid.layer, grid.column);
                    }
                }
            }
        } else if (event.index >= 0 && event.index < static_cast<int>(deck.keys.size())) {
            const StreamDeckKey& key = deck.keys[static_cast<size_t>(event.index)];
            streamDeckPressTarget(key.target, event.down, key.value);
        }
        streamDeckDrawAt_ = 0.0;
        return;
    }
    if (event.kind == streamdeck::InputEvent::Kind::DialTurn) {
        const bool pageDial = deck.mode == StreamDeckMode::ClipGrid && event.index == 0 && (deck.dials.empty() || deck.dials[0].target.empty());
        if (pageDial) {
            const int columns = streamDeckGridColumns(*model);
            const int pages = std::max(1, (std::clamp(engine_.comp.columnCount, 1, kColumnCount) + columns - 1) / columns);
            streamDeckPage_ = std::clamp(streamDeckPage_ + (event.delta > 0 ? 1 : -1), 0, pages - 1);
            streamDeckDrawAt_ = 0.0;
            return;
        }
        if (event.index < static_cast<int>(deck.dials.size())) {
            const StreamDeckDial& dial = deck.dials[static_cast<size_t>(event.index)];
            const int index = controlTargetIndex(dial.target);
            if (index >= 0 && controlTargets()[static_cast<size_t>(index)].kind == ControlKind::Continuous) {
                const float value = std::clamp(control_.router().value(index) + static_cast<float>(event.delta) * dial.step, 0.0f, 1.0f);
                control_.setTarget(index, value);
            }
        }
        return;
    }
    if (event.index < static_cast<int>(deck.dials.size())) {
        streamDeckPressTarget(deck.dials[static_cast<size_t>(event.index)].press, event.down, 1.0f);
    }
}

std::vector<std::uint8_t> App::streamDeckKeyPicture(const streamdeck::Model& model, int key, std::uint64_t& signature) {
    const StreamDeckSettings& deck = settings_.streamDeck;
    const int n = model.keyPixels;
    std::uint64_t hash = mix(0x51ED27u, static_cast<std::uint64_t>(n));
    hash = mix(hash, static_cast<std::uint64_t>(deck.mode));
    std::string label;
    Rgb background{0, 0, 0};
    Rgb border{0, 0, 0};
    int borderWidth = 0;
    int clip = -1;
    float dim = 1.0f;
    if (deck.mode == StreamDeckMode::ClipGrid) {
        const StreamDeckGridKey grid = streamDeckGridKey(model, key, deck.firstLayer, streamDeckPage_);
        if (grid.pageStep != 0) {
            const int columns = streamDeckGridColumns(model);
            label = grid.pageStep < 0 ? "<" : ">";
            label += " " + std::to_string(streamDeckPage_ * columns + 1) + "-" + std::to_string(streamDeckPage_ * columns + columns);
            background = Rgb{40, 40, 46};
        } else if (grid.clearLayer >= 0) {
            if (grid.clearLayer < engine_.comp.layerCount) {
                label = std::string(tr("Clear")) + " " + std::to_string(grid.clearLayer + 1);
                background = Rgb{55, 28, 28};
            }
        } else if (grid.layer >= 0 && grid.layer < engine_.comp.layerCount && grid.column < engine_.comp.columnCount) {
            const Layer& layer = engine_.comp.layers[static_cast<size_t>(grid.layer)];
            clip = layer.cells[static_cast<size_t>(grid.column)];
            const std::vector<ClipDef>& library = clipLibrary();
            if (clip >= 0 && clip < static_cast<int>(library.size())) {
                const std::string& cellLabel = layer.labelFor(static_cast<size_t>(grid.column), library[static_cast<size_t>(clip)].name);
                label = cellLabel.empty() ? library[static_cast<size_t>(clip)].name : cellLabel;
                const bool playing = layer.activeColumn == grid.column;
                if (playing) {
                    border = Rgb{80, 220, 120};
                    borderWidth = std::max(3, n / 16);
                } else {
                    dim = 0.6f;
                }
                hash = mix(hash, playing ? 1u : 0u);
                hash = mix(hash, clipThumbnailTexture(clip));
            } else {
                clip = -1;
            }
        }
    } else if (key < static_cast<int>(deck.keys.size())) {
        const StreamDeckKey& binding = deck.keys[static_cast<size_t>(key)];
        label = !binding.label.empty() ? binding.label : shortTarget(binding.target);
        const int index = controlTargetIndex(binding.target);
        background = index >= 0 ? Rgb{34, 34, 40} : Rgb{0, 0, 0};
        if (index >= 0 && control_.router().lit(index)) {
            background = Rgb{150, 90, 20};
            hash = mix(hash, 7u);
        }
    }
    hash = mix(hash, static_cast<std::uint64_t>(clip + 1));
    hash = mix(hash, (static_cast<std::uint64_t>(background.r) << 16) | (static_cast<std::uint64_t>(background.g) << 8) | background.b);
    hash = mixText(hash, label);
    signature = hash;
    if (signature == streamDeckKeySig_[static_cast<size_t>(key)]) {
        return {};
    }
    std::vector<std::uint8_t> image(static_cast<size_t>(n * n * 4), 0);
    fill(image, n, 0, 0, n, n, background);
    if (clip >= 0) {
        std::vector<std::uint8_t> thumb;
        int width = 0;
        int height = 0;
        if (clipThumbnailPixels(clip, thumb, width, height)) {
            coverBottomUp(image, n, thumb, width, height, dim);
        }
    }
    if (!label.empty()) {
        if (!streamDeckFontTried_) {
            streamDeckFontTried_ = true;
            text::FontEntry entry;
            auto face = std::make_unique<text::FontFace>();
            std::string error;
            if ((text::resolveFont("Sans Bold", entry) || text::resolveFont(std::string(), entry)) && text::loadFontFile(entry.path, *face, error)) {
                streamDeckFont_ = std::move(face);
            }
        }
        if (streamDeckFont_) {
            text::TextBitmap bitmap;
            std::string error;
            const bool lower = clip >= 0;
            const float pixels = static_cast<float>(n) * (lower ? 0.18f : 0.22f);
            if (text::renderTextBitmap(utf::cut(label, 40), *streamDeckFont_, pixels, bitmap, error)) {
                const int top = lower ? n - static_cast<int>(static_cast<float>(n) * 0.28f) : 0;
                if (lower) {
                    for (int y = top; y < n; ++y) {
                        for (int x = 0; x < n; ++x) {
                            std::uint8_t* q = image.data() + static_cast<size_t>((y * n + x) * 4);
                            q[0] = static_cast<std::uint8_t>(q[0] / 3);
                            q[1] = static_cast<std::uint8_t>(q[1] / 3);
                            q[2] = static_cast<std::uint8_t>(q[2] / 3);
                        }
                    }
                }
                stamp(image, n, bitmap, top, n, Rgb{240, 240, 240});
            }
        }
    }
    if (borderWidth > 0) {
        drawFrame(image, n, borderWidth, border);
    }
    return image;
}

void App::updateStreamDeck(double now) {
    StreamDeckSettings& deck = settings_.streamDeck;
    streamDeck_.update(deck.enabled, deck.serial, deck.brightness, now);
    const streamdeck::Model* model = streamDeck_.model();
    if (model != streamDeckModel_) {
        streamDeckModel_ = model;
        streamDeckKeySig_.fill(0);
        streamDeckDrawAt_ = 0.0;
        if (model != nullptr) {
            streamDeck_.clearKeys();
        }
    }
    if (model == nullptr) {
        return;
    }
    streamDeckEvents_.clear();
    streamDeck_.takeEvents(streamDeckEvents_);
    for (const streamdeck::InputEvent& event : streamDeckEvents_) {
        streamDeckInput(event);
    }
    if (now - streamDeckDrawAt_ < kStreamDeckRedrawSeconds) {
        return;
    }
    streamDeckDrawAt_ = now;
    for (int key = 0; key < model->keys && key < kStreamDeckMaxKeys; ++key) {
        std::uint64_t signature = 0;
        std::vector<std::uint8_t> picture = streamDeckKeyPicture(*model, key, signature);
        if (picture.empty()) {
            continue;
        }
        streamDeckKeySig_[static_cast<size_t>(key)] = signature;
        streamDeck_.setKey(key, streamdeck::nativeKeyImage(*model, picture, model->keyPixels, model->keyPixels));
    }
}

void App::drawStreamDeckSection() {
    StreamDeckSettings& deck = settings_.streamDeck;
    bool changed = false;
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("NyrexVJ talks to the Stream Deck directly, the Elgato software is not needed. Close the Elgato software first, only one program can use the Stream Deck at a time."));
    ImGui::PopTextWrapPos();
    if (ImGui::Checkbox(trId("Use a Stream Deck", "streamDeckOn"), &deck.enabled)) {
        changed = true;
    }
    const std::vector<HidInfo> devices = streamDeck_.devices();
    std::string current = deck.serial.empty() ? std::string(tr("First one found")) : deck.serial;
    for (const HidInfo& info : devices) {
        if (!deck.serial.empty() && info.serial == deck.serial) {
            const streamdeck::Model* m = streamdeck::modelFor(info.product);
            current = std::string(m != nullptr ? m->name : "Stream Deck") + " (" + info.serial + ")";
        }
    }
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (ui::beginCombo(trId("Device", "streamDeckDevice"), current.c_str())) {
        if (ImGui::Selectable(tr("First one found"), deck.serial.empty())) {
            deck.serial.clear();
            changed = true;
        }
        for (const HidInfo& info : devices) {
            const streamdeck::Model* m = streamdeck::modelFor(info.product);
            const std::string name = std::string(m != nullptr ? m->name : "Stream Deck") + " (" + (info.serial.empty() ? info.path : info.serial) + ")";
            if (ImGui::Selectable(name.c_str(), !deck.serial.empty() && info.serial == deck.serial)) {
                deck.serial = info.serial;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Look again")));
    if (ImGui::SmallButton(tr("Look again"))) {
        streamDeck_.rescan(steadyNowSeconds());
    }
    if (!deck.enabled) {
        ImGui::TextDisabled("%s", tr("Off"));
    } else if (streamDeck_.connected()) {
        ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.55f, 1.0f), "%s %s", tr("Connected:"), streamDeck_.deviceName().c_str());
    } else {
        const std::string message = streamDeck_.message();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", message.empty() ? tr("Looking for a Stream Deck") : trMessage(message).c_str());
    }
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::sliderInt(trId("Brightness", "streamDeckBrightness"), &deck.brightness, 0, 100, "%d %%")) {
        changed = true;
    }
    int mode = deck.mode == StreamDeckMode::Buttons ? 1 : 0;
    const char* modes[] = {tr("Clip grid"), tr("Own buttons")};
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::combo(trId("Keys show", "streamDeckMode"), &mode, modes, 2)) {
        deck.mode = mode == 1 ? StreamDeckMode::Buttons : StreamDeckMode::ClipGrid;
        streamDeckKeySig_.fill(0);
        changed = true;
    }
    const streamdeck::Model* model = streamDeck_.model();
    if (deck.mode == StreamDeckMode::ClipGrid) {
        int first = deck.firstLayer + 1;
        ImGui::SetNextItemWidth(ui::px(120.0f));
        if (ui::inputInt(trId("Bottom row is layer", "streamDeckLayer"), &first)) {
            deck.firstLayer = std::clamp(first, 1, kLayerCount) - 1;
            streamDeckKeySig_.fill(0);
            changed = true;
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Each row is a layer, the bottom row the lowest one, and each key a clip with its picture. A green frame shows what plays. On Stream Decks with five or more columns the right column pages: top key back, bottom key forward, the keys between clear their layer. On the Stream Deck + the first dial pages."));
        ImGui::PopTextWrapPos();
        if (model != nullptr) {
            const int columns = streamDeckGridColumns(*model);
            ImGui::TextDisabled("%s %d-%d", tr("Columns shown:"), streamDeckPage_ * columns + 1, streamDeckPage_ * columns + columns);
        }
    } else {
        const int keyCount = model != nullptr ? model->keys : 15;
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Give each key a name and a control address, the same addresses as OSC without the leading slash, for example layer/1/clear or column/2. Switches flip on each press, buttons follow the key."));
        ImGui::PopTextWrapPos();
        if (ImGui::BeginTable("##streamDeckKeys", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn(tr("Key"), ImGuiTableColumnFlags_WidthFixed, ui::px(40.0f));
            ImGui::TableSetupColumn(tr("Name"));
            ImGui::TableSetupColumn(tr("Control"));
            ImGui::TableHeadersRow();
            for (int key = 0; key < keyCount; ++key) {
                if (static_cast<int>(deck.keys.size()) <= key) {
                    deck.keys.resize(static_cast<size_t>(key + 1));
                }
                StreamDeckKey& binding = deck.keys[static_cast<size_t>(key)];
                ImGui::PushID(key);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d", key + 1);
                ImGui::TableNextColumn();
                char label[32] = {};
                utf::copyTo(label, binding.label);
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::InputText("##label", label, sizeof(label))) {
                    binding.label = label;
                    changed = true;
                }
                ImGui::TableNextColumn();
                char target[100] = {};
                utf::copyTo(target, binding.target);
                const bool known = binding.target.empty() || controlTargetIndex(binding.target) >= 0;
                if (!known) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.55f, 0.45f, 1.0f));
                }
                const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
                ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - gap);
                if (ImGui::InputTextWithHint("##target", "layer/1/clear", target, sizeof(target))) {
                    binding.target = target;
                    changed = true;
                }
                if (!known) {
                    ImGui::PopStyleColor();
                    ImGui::SetItemTooltip("%s", tr("NyrexVJ does not know this control address"));
                } else if (!binding.target.empty()) {
                    ImGui::SetItemTooltip("%s", targetLabelById(binding.target).c_str());
                }
                ImGui::SameLine(0.0f, gap);
                changed = targetPickButton("pickTarget", binding.target) || changed;
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    if (model == nullptr || model->dials > 0) {
        if (ImGui::TreeNode(tr("Dials (Stream Deck +)"))) {
            for (int d = 0; d < kStreamDeckMaxDials; ++d) {
                if (static_cast<int>(deck.dials.size()) <= d) {
                    deck.dials.resize(static_cast<size_t>(d + 1));
                }
                StreamDeckDial& dial = deck.dials[static_cast<size_t>(d)];
                ImGui::PushID(100 + d);
                ImGui::Text("%s %d", tr("Dial"), d + 1);
                char target[100] = {};
                utf::copyTo(target, dial.target);
                ImGui::SetNextItemWidth(ui::px(220.0f));
                if (ui::inputTextWithHint(trId("Turn", "turn"), "layer/1/opacity", target, sizeof(target))) {
                    dial.target = target;
                    changed = true;
                }
                ImGui::SameLine();
                changed = targetPickButton("pickTurn", dial.target, true) || changed;
                char press[100] = {};
                utf::copyTo(press, dial.press);
                ImGui::SetNextItemWidth(ui::px(220.0f));
                if (ui::inputTextWithHint(trId("Press", "press"), "layer/1/bypass", press, sizeof(press))) {
                    dial.press = press;
                    changed = true;
                }
                ImGui::SameLine();
                changed = targetPickButton("pickPress", dial.press) || changed;
                float step = dial.step * 100.0f;
                ImGui::SetNextItemWidth(ui::px(160.0f));
                if (ui::sliderFloat(trId("Step", "step"), &step, 0.1f, 25.0f, "%.1f %%")) {
                    dial.step = step / 100.0f;
                    changed = true;
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
    }
    if (changed) {
        streamDeckDrawAt_ = 0.0;
        settings_.streamDeck = sanitisedStreamDeck(deck);
        saveSettings(settings_);
    }
}

}
