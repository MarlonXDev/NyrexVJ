#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/routing.hpp"

#include <imgui.h>

#include <algorithm>
#include <string>

namespace nvj {

namespace {

enum MonitorSource {
    MonitorComposition = 0,
    MonitorSelectedClip,
    MonitorSideA,
    MonitorSideB,
    MonitorMix,
    MonitorLayerFirst,
    MonitorGroupFirst = MonitorLayerFirst + kLayerCount,
    MonitorOutputFirst = MonitorGroupFirst + kGroupCount,
    MonitorSourceCount = MonitorOutputFirst + kMaxOutputs
};

std::string monitorSourceLabel(int source) {
    if (source >= MonitorLayerFirst && source < MonitorGroupFirst) {
        return tr("Layer ") + std::to_string(source - MonitorLayerFirst + 1);
    }
    if (source >= MonitorOutputFirst && source < MonitorSourceCount) {
        return std::string(tr("Output")) + " " + std::to_string(source - MonitorOutputFirst + 1) + " " + tr("with mapping");
    }
    if (source >= MonitorGroupFirst && source < MonitorOutputFirst) {
        return std::string(tr("Group")) + " " + std::to_string(source - MonitorGroupFirst + 1);
    }
    switch (source) {
    case MonitorComposition:
        return tr("Composition");
    case MonitorSelectedClip:
        return tr("Selected clip");
    case MonitorSideA:
        return tr("Crossfader side A");
    case MonitorSideB:
        return tr("Crossfader side B");
    case MonitorMix:
        return tr("Crossfader mix");
    default:
        break;
    }
    return tr("Composition");
}

}

bool App::monitorsWantGroups() const {
    for (int source : settings_.monitors) {
        if (source >= MonitorGroupFirst && source < MonitorOutputFirst) {
            return true;
        }
    }
    return false;
}

int App::monitorSourceOfOutput(int index) {
    return static_cast<int>(MonitorOutputFirst) + index;
}

bool App::monitorsWantOutput(int index) const {
    return std::find(settings_.monitors.begin(), settings_.monitors.end(), monitorSourceOfOutput(index)) != settings_.monitors.end();
}

bool App::monitorsWantMix() const {
    for (int source : settings_.monitors) {
        if (source == MonitorSideA || source == MonitorSideB || source == MonitorMix) {
            return true;
        }
    }
    return false;
}

void App::drawMonitorMenu() {
    if (!ImGui::BeginMenu(trId("Monitors", "menuMonitors"))) {
        return;
    }
    for (size_t m = 0; m < settings_.monitors.size(); ++m) {
        int& source = settings_.monitors[m];
        bool open = source >= 0;
        const std::string label = std::string(tr("Monitor")) + " " + std::to_string(m + 1);
        if (ImGui::MenuItem(label.c_str(), nullptr, &open)) {
            source = open ? MonitorComposition : -1;
            saveSettings(settings_);
        }
    }
    ImGui::EndMenu();
}

void App::drawMonitors() {
    engine_.setRoutePreviewsWanted(routingOpen_ || monitorsWantGroups());
    if (monitorsWantMix()) {
        engine_.setMixPreviewsWanted(true);
    }
    for (size_t m = 0; m < settings_.monitors.size(); ++m) {
        int& source = settings_.monitors[m];
        if (source < 0) {
            continue;
        }
        source = std::clamp(source, 0, static_cast<int>(MonitorSourceCount) - 1);
        bool open = true;
        const std::string title = std::string(tr("Monitor")) + " " + std::to_string(m + 1) + "###monitor" + std::to_string(m);
        ImGui::SetNextWindowSize(ImVec2(ui::px(360.0f), ui::px(240.0f)), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin(title.c_str(), &open)) {
            ImGui::End();
            if (!open) {
                source = -1;
                saveSettings(settings_);
            }
            continue;
        }
        ImGui::SetNextItemWidth(ui::px(180.0f));
        if (ui::beginCombo("##monitorSource", monitorSourceLabel(source).c_str())) {
            for (int s = 0; s < MonitorSourceCount; ++s) {
                if (ImGui::Selectable(monitorSourceLabel(s).c_str(), s == source)) {
                    source = s;
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        GLuint texture = 0;
        int pictureWidth = engine_.width();
        int pictureHeight = engine_.height();
        std::string note;
        if (source == MonitorComposition) {
            texture = engine_.outputTexture();
        } else if (source == MonitorSelectedClip) {
            const int layer = std::clamp(selectedLayer_, 0, kLayerCount - 1);
            const int column = std::clamp(selectedColumn_, 0, kColumnCount - 1);
            const Layer& l = engine_.comp.layers[static_cast<size_t>(layer)];
            if (l.activeColumn == column && engine_.layerLive(layer)) {
                texture = engine_.layerPreview(layer);
            } else if (l.cells[static_cast<size_t>(column)] >= 0) {
                engine_.requestPreview(layer, column);
                texture = engine_.previewTexture();
            }
        } else if (source == MonitorSideA || source == MonitorSideB || source == MonitorMix) {
            texture = engine_.mixPreviewTexture(source - MonitorSideA);
            if (!engine_.mixActive()) {
                note = tr("No layer is on side A or B of the crossfader.");
            }
        } else if (source >= MonitorLayerFirst && source < MonitorGroupFirst) {
            const int layer = source - MonitorLayerFirst;
            texture = engine_.layerLive(layer) ? engine_.layerPreview(layer) : 0;
            if (!texture) {
                note = tr("Nothing plays on this layer.");
            }
        } else if (source >= MonitorOutputFirst) {
            const PictureFrom picture = pictureFrom(std::string(kOutputSliceSourcePrefix) + std::to_string(source - MonitorOutputFirst + 1));
            if (picture.missing) {
                note = tr("This output is closed.");
            } else {
                texture = picture.texture;
                pictureWidth = picture.width;
                pictureHeight = picture.height;
            }
        } else {
            const int group = source - MonitorGroupFirst;
            texture = engine_.routeSlot(routing::slotOf(routing::Source{routing::SourceKind::LayerGroup, group, false})).preview;
            if (!texture) {
                note = tr("Nothing plays in this group.");
            }
        }
        ImVec2 avail = ImGui::GetContentRegionAvail();
        if (texture && avail.x > 8.0f && avail.y > 8.0f) {
            const float aspect = static_cast<float>(std::max(1, pictureWidth)) / static_cast<float>(std::max(1, pictureHeight));
            ImVec2 size = avail;
            if (size.x / size.y > aspect) {
                size.x = size.y * aspect;
            } else {
                size.y = size.x / aspect;
            }
            const ImVec2 cursor = ImGui::GetCursorPos();
            ImGui::SetCursorPos(ImVec2(cursor.x + (avail.x - size.x) * 0.5f, cursor.y + (avail.y - size.y) * 0.5f));
            ImGui::Image(ui::texId(texture), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        } else if (!note.empty()) {
            ImGui::TextDisabled("%s", note.c_str());
        }
        ImGui::End();
        if (!open) {
            source = -1;
            saveSettings(settings_);
        }
    }
}

}
