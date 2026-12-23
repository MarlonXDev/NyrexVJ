#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/utf.hpp"
#include "core/venue_setup.hpp"
#include "platform/platform.hpp"

#include <stb_image_write.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 230.0f;

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

void rowLabel(const char* label) {
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(ui::px(kLabelColumn));
}

void valueRow(const char* label, const std::string& value, const ImVec4* color = nullptr) {
    rowLabel(label);
    if (color != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, *color);
    }
    ImGui::TextUnformatted(value.c_str());
    if (color != nullptr) {
        ImGui::PopStyleColor();
    }
}

void warnText(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

bool editName(const char* id, std::string& value) {
    char buffer[kStageMaxNameLength + 8] = {};
    utf::copyTo(buffer, value);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText(id, buffer, sizeof(buffer))) {
        value = buffer;
        return true;
    }
    return false;
}

bool slide(const char* label, float& value, float low, float high, const char* format = "%.2f") {
    return ui::sliderFloat(label, &value, low, high, format);
}

const char* pictureLabel(StagePicture picture) {
    switch (picture) {
    case StagePicture::Grid:
        return tr("Grid");
    case StagePicture::Bars:
        return tr("Colour bars");
    case StagePicture::Corners:
        return tr("Corner markers");
    default:
        return tr("Program output");
    }
}

const char* depthLabel(StageDepthMode mode) {
    switch (mode) {
    case StageDepthMode::Improved:
        return tr("Depth buffer, fitted planes");
    case StageDepthMode::Sorted:
        return tr("Sorted drawing, no depth buffer");
    default:
        return tr("Depth buffer");
    }
}

const char* sizeLabel(int size) {
    switch (size) {
    case 0:
        return tr("Small (640 x 360)");
    case 2:
        return tr("Large (1280 x 720)");
    default:
        return tr("Medium (960 x 540)");
    }
}

std::string viewLabel(const StageViewChoice& choice) {
    switch (choice.kind) {
    case StageViewKind::Audience:
        return tr("Audience");
    case StageViewKind::Top:
        return tr("Top view");
    case StageViewKind::Side:
        return tr("Side view");
    case StageViewKind::Projector:
        return std::string(tr("Through projector: ")) + choice.name;
    case StageViewKind::Viewer:
        return std::string(tr("Viewer camera: ")) + choice.name;
    default:
        return choice.name;
    }
}

std::string issueText(const StageIssue& issue) {
    return std::string(tr(issue.text.c_str())) + issue.detail;
}

void fileText(std::string& out, const std::string& path, size_t limit) {
    out.clear();
    std::ifstream file(pathFromUtf8(path), std::ios::binary);
    if (!file) {
        return;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();
    if (out.size() > limit) {
        out.clear();
    }
}

}

bool App::exportStagePlan(const std::string& path) {
    const OutputSet& outputs = stageSource_ == 1 && !stageVenueName_.empty() ? stageVenue_ : outputs_.specs();
    const std::string name = stageSource_ == 1 && !stageVenueName_.empty() ? stageVenueName_ : std::string("Current outputs");
    const nlohmann::json plan = stagePlanToJson(name, outputs, &pixels_.output().config(), stageEdit_, stageScene_, stageCoverageValid_ ? &stageCoverage_ : nullptr);
    const std::string text = plan.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    if (text.size() > kStageMaxPlanBytes) {
        toast(tr("The stage plan is too large to export"));
        return false;
    }
    std::ofstream file(pathFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!file) {
        toast(tr("The stage plan could not be written"));
        return false;
    }
    file << text;
    file.flush();
    if (!file) {
        toast(tr("The stage plan could not be written"));
        return false;
    }
    toast(tr("Stage plan exported"));
    return true;
}

bool App::importStageLayout(const std::string& path) {
    std::string text;
    fileText(text, path, kStageMaxPlanBytes);
    StageSimConfig layout;
    if (text.empty() || !stagePlanLayout(text, layout)) {
        toast(tr("That file is not a stage plan this version can read"));
        return false;
    }
    stageEdit_ = layout;
    stageStore_.setConfig(stageEdit_);
    toast(tr("Stage layout imported"));
    return true;
}

bool App::saveStagePicture(const std::string& path) {
    std::vector<std::uint8_t> rgba;
    if (!stageView_.readPixels(rgba)) {
        toast(tr("The preview is not running"));
        return false;
    }
    OutputPictures::straighten(rgba, stageView_.width(), stageView_.height());
    const int written = stbi_write_png(pathFromUtf8(path).string().c_str(), stageView_.width(), stageView_.height(), 4, rgba.data(), stageView_.width() * 4);
    if (written == 0) {
        toast(tr("The picture could not be written"));
        return false;
    }
    toast(tr("Picture saved"));
    return true;
}

bool App::loadStageVenue(const std::string& name, const std::string& file) {
    OutputSet loaded;
    std::string error;
    std::string venueName = name;
    const bool ok = file.empty() ? loadVenue(venuesDirectory(), name, loaded, error) : loadVenueFile(pathFromUtf8(file), venueName, loaded, error);
    if (!ok) {
        toast(trMessage(error));
        return false;
    }
    stageVenue_ = loaded;
    stageVenueName_ = venueName.empty() ? name : venueName;
    stageSource_ = 1;
    stageSceneValid_ = false;
    return true;
}

void App::rebuildStageScene(const OutputSet& outputs) {
    const PixelMapConfig& pixelConfig = pixels_.output().config();
    stageScene_ = buildStageScene(stageEdit_, outputs, &pixelConfig);
    stageSnapshotOutputs_ = outputs;
    stageSnapshotPixels_ = pixelConfig;
    stageSnapshotConfig_ = stageEdit_;
    stageChoices_ = stageViewChoices(stageEdit_, stageScene_);
    stageChoice_ = std::clamp(stageChoice_, 0, std::max(0, static_cast<int>(stageChoices_.size()) - 1));
    if (stageLocked_ && !stageChoices_.empty()) {
        stageLockedDevice_ = stageChoices_[static_cast<size_t>(stageChoice_)].device;
    }
    stageCoverageValid_ = false;
    stageSceneValid_ = true;
    stageLastRender_ = 0.0;
    if (stageView_.ready()) {
        stageView_.setScene(stageEdit_, stageScene_);
    }
}

void App::renderStageView(double now) {
    stageLastRender_ = now;
    const PixelMode mode = pixelModeFromName(settings_.pixelMapMode);
    const std::vector<std::uint8_t>* led = nullptr;
    if (stageView_.ledPixels() > 0) {
        stageLed_.assign(static_cast<size_t>(stageView_.ledPixels()) * 4u, 0);
        if (mode != PixelMode::Off) {
            const PixelOutput& output = pixels_.output();
            std::vector<std::uint8_t> rgb;
            size_t offset = 0;
            for (const StageWallLayout& wall : stageScene_.walls) {
                const bool filled = stageWallColors(wall, output.plan(), output.dots(), rgb);
                for (size_t i = 0; i < wall.pixels.size() && offset + 4u <= stageLed_.size(); ++i) {
                    stageLed_[offset] = filled ? rgb[i * 3u] : 0;
                    stageLed_[offset + 1u] = filled ? rgb[i * 3u + 1u] : 0;
                    stageLed_[offset + 2u] = filled ? rgb[i * 3u + 2u] : 0;
                    stageLed_[offset + 3u] = 255;
                    offset += 4u;
                }
            }
        }
        led = &stageLed_;
    }
    stageView_.render(stageDevice_, engine_.outputTexture(), led);
}

void App::drawStageLayout(bool& changed) {
    StageSimConfig& config = stageEdit_;
    if (ui::collapsingHeader(tr("Room"))) {
        StageRoom& room = config.room;
        changed |= slide(tr("Left (m)"), room.low.x, -60.0f, 60.0f);
        changed |= slide(tr("Right (m)"), room.high.x, -60.0f, 60.0f);
        changed |= slide(tr("Floor (m)"), room.low.y, -10.0f, 20.0f);
        changed |= slide(tr("Ceiling (m)"), room.high.y, -10.0f, 40.0f);
        changed |= slide(tr("Back (m)"), room.low.z, -60.0f, 60.0f);
        changed |= slide(tr("Front (m)"), room.high.z, -60.0f, 60.0f);
        ImGui::TextDisabled("%s", tr("Right-handed, +X right, +Y up, projectors look along -Z, metres. Stage surfaces and projectors come from the outputs and are not placed here."));
    }
    if (ui::collapsingHeader(tr("Platforms"))) {
        int remove = -1;
        for (size_t i = 0; i < config.platforms.size(); ++i) {
            StagePlatform& platform = config.platforms[i];
            ImGui::PushID(static_cast<int>(i));
            changed |= ImGui::Checkbox("##enabled", &platform.enabled);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= editName("##name", platform.name);
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Remove"))) {
                remove = static_cast<int>(i);
            }
            changed |= slide(tr("Centre X (m)"), platform.center.x, -30.0f, 30.0f);
            changed |= slide(tr("Centre Y (m)"), platform.center.y, -5.0f, 20.0f);
            changed |= slide(tr("Centre Z (m)"), platform.center.z, -30.0f, 30.0f);
            changed |= slide(tr("Width (m)"), platform.size.x, 0.1f, 30.0f);
            changed |= slide(tr("Height (m)"), platform.size.y, 0.05f, 10.0f);
            changed |= slide(tr("Depth (m)"), platform.size.z, 0.1f, 30.0f);
            changed |= slide(tr("Turn (deg)"), platform.yaw, -180.0f, 180.0f, "%.1f");
            ImGui::Separator();
            ImGui::PopID();
        }
        if (remove >= 0) {
            removeStagePlatform(config, remove);
            changed = true;
        }
        ImGui::BeginDisabled(config.platforms.size() >= static_cast<size_t>(kStageMaxPlatforms));
        if (ImGui::Button(tr("Add platform"))) {
            StagePlatform platform;
            platform.name = std::string(tr("Platform")) + " " + std::to_string(config.platforms.size() + 1);
            addStagePlatform(config, platform);
            changed = true;
        }
        ImGui::EndDisabled();
    }
    if (ui::collapsingHeader(tr("LED walls"))) {
        const PixelMapConfig& pixelConfig = pixels_.output().config();
        int remove = -1;
        for (size_t i = 0; i < config.walls.size(); ++i) {
            StageWall& wall = config.walls[i];
            ImGui::PushID(static_cast<int>(i) + 1000);
            changed |= ImGui::Checkbox("##enabled", &wall.enabled);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= editName("##name", wall.name);
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Remove"))) {
                remove = static_cast<int>(i);
            }
            std::string preview = tr("(not linked)");
            if (wall.fixture >= 0) {
                const bool exists = static_cast<size_t>(wall.fixture) < pixelConfig.fixtures.size();
                preview = std::to_string(wall.fixture + 1) + ": " + (exists ? pixelConfig.fixtures[static_cast<size_t>(wall.fixture)].name : std::string(tr("(missing)")));
            }
            ImGui::TextDisabled("%s", tr("Pixel fixture"));
            ImGui::SameLine(ui::px(kLabelColumn));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##fixture", preview.c_str())) {
                if (ImGui::Selectable(tr("(not linked)"), wall.fixture < 0)) {
                    wall.fixture = -1;
                    changed = true;
                }
                for (size_t k = 0; k < pixelConfig.fixtures.size(); ++k) {
                    const std::string entry = std::to_string(k + 1) + ": " + pixelConfig.fixtures[k].name;
                    if (ImGui::Selectable(entry.c_str(), wall.fixture == static_cast<int>(k))) {
                        wall.fixture = static_cast<int>(k);
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            changed |= slide(tr("Centre X (m)"), wall.center.x, -30.0f, 30.0f);
            changed |= slide(tr("Centre Y (m)"), wall.center.y, -5.0f, 20.0f);
            changed |= slide(tr("Centre Z (m)"), wall.center.z, -30.0f, 30.0f);
            changed |= slide(tr("Width (m)"), wall.width, 0.1f, 30.0f);
            changed |= slide(tr("Height (m)"), wall.height, 0.02f, 15.0f);
            changed |= slide(tr("Turn (deg)"), wall.yaw, -180.0f, 180.0f, "%.1f");
            changed |= slide(tr("Tilt (deg)"), wall.pitch, -90.0f, 90.0f, "%.1f");
            ImGui::Separator();
            ImGui::PopID();
        }
        if (remove >= 0) {
            removeStageWall(config, remove);
            changed = true;
        }
        ImGui::BeginDisabled(config.walls.size() >= static_cast<size_t>(kStageMaxWalls));
        if (ImGui::Button(tr("Add LED wall"))) {
            StageWall wall;
            wall.name = std::string(tr("LED wall")) + " " + std::to_string(config.walls.size() + 1);
            for (size_t k = 0; k < pixelConfig.fixtures.size(); ++k) {
                bool used = false;
                for (const StageWall& other : config.walls) {
                    used = used || other.fixture == static_cast<int>(k);
                }
                if (!used) {
                    wall.fixture = static_cast<int>(k);
                    break;
                }
            }
            addStageWall(config, wall);
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("%s", tr("The pixels of the linked fixture sit on the wall the way the fixture is wired. Rotation and flips of the fixture only change which part of the picture it reads."));
    }
    if (ui::collapsingHeader(tr("Saved views"))) {
        int remove = -1;
        int update = -1;
        for (size_t i = 0; i < config.views.size(); ++i) {
            StageView& view = config.views[i];
            ImGui::PushID(static_cast<int>(i) + 2000);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= editName("##name", view.name);
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Use as current camera"))) {
                stageLocked_ = false;
                SpatialDevice device;
                device.pose = view.pose;
                device.lens.fovY = view.fovY;
                stageOrbit_ = stageOrbitFromDevice(device, std::max(3.0f, stageOrbit_.distance));
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Store current camera"))) {
                update = static_cast<int>(i);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Remove"))) {
                remove = static_cast<int>(i);
            }
            ImGui::PopID();
        }
        if (update >= 0) {
            config.views[static_cast<size_t>(update)].pose = stageDevice_.pose;
            config.views[static_cast<size_t>(update)].fovY = stageDevice_.lens.fovY;
            changed = true;
        }
        if (remove >= 0) {
            removeStageView(config, remove);
            changed = true;
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputTextWithHint("##viewName", tr("Name"), stageViewName_, sizeof(stageViewName_));
        ImGui::SameLine();
        ImGui::BeginDisabled(config.views.size() >= static_cast<size_t>(kStageMaxViews));
        if (ImGui::Button(tr("Save current camera"))) {
            StageView view;
            view.name = stageViewName_[0] != '\0' ? std::string(stageViewName_) : std::string(tr("View")) + " " + std::to_string(config.views.size() + 1);
            view.pose = stageDevice_.pose;
            view.fovY = stageDevice_.lens.fovY;
            addStageView(config, view);
            stageViewName_[0] = '\0';
            changed = true;
        }
        ImGui::EndDisabled();
    }
}

void App::drawStageSimWindow() {
    if (!stageOpen_) {
        if (stageView_.ready()) {
            stageView_.release();
        }
        stageSceneValid_ = false;
        stageViewFailed_ = false;
        stageFailedSize_ = -1;
        stageCoverageValid_ = false;
        return;
    }
    ui::setNextWindowSize(ImVec2(920.0f, 840.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Stage simulator")) + "###stageWindow";
    if (!ui::beginTool(title.c_str(), &stageOpen_)) {
        ImGui::End();
        return;
    }
    if (!ImGui::IsAnyItemActive() && !(stageEdit_ == stageStore_.config())) {
        stageEdit_ = stageStore_.config();
    }
    bool changed = false;
    const double now = steadyNowSeconds();

    ImGui::TextWrapped("%s", tr("A 3D room that shows what the outputs, projection surfaces, projectors and LED walls you already set up would cover. It only draws geometry from your real settings. It does not show real brightness, colour or shadows."));

    if (ui::section(tr("Source"))) {
        if (ImGui::RadioButton(tr("Current outputs"), stageSource_ == 0)) {
            stageSource_ = 0;
            stageSceneValid_ = false;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(stageVenueName_.empty());
        if (ImGui::RadioButton(tr("Venue preview"), stageSource_ == 1)) {
            stageSource_ = 1;
            stageSceneValid_ = false;
        }
        ImGui::EndDisabled();
        if (stageSource_ == 1 && !stageVenueName_.empty()) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", stageVenueName_.c_str());
        }
        if (venueListDirty_) {
            venueList_ = listVenues(venuesDirectory());
            venueListDirty_ = false;
        }
        const std::vector<std::string>& venues = venueList_;
        const std::string venuePreview = stageVenuePick_ >= 0 && stageVenuePick_ < static_cast<int>(venues.size()) ? venues[static_cast<size_t>(stageVenuePick_)] : std::string(tr("Preview a saved venue setup"));
        ImGui::SetNextItemWidth(ui::px(280.0f));
        if (ui::beginCombo("##stageVenue", venuePreview.c_str())) {
            for (size_t i = 0; i < venues.size(); ++i) {
                if (ImGui::Selectable(venues[i].c_str(), stageVenuePick_ == static_cast<int>(i))) {
                    stageVenuePick_ = static_cast<int>(i);
                    loadStageVenue(venues[i], std::string());
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Shows a saved venue setup in the room without touching your outputs"));
    }

    const OutputSet& outputs = stageSource_ == 1 && !stageVenueName_.empty() ? stageVenue_ : outputs_.specs();
    const StageViewSettings& settings = stageEdit_.settings;
    const int width = stageSizeWidth(settings.size);
    const int height = stageSizeHeight(settings.size);
    const bool wantsDepth = settings.depthMode != StageDepthMode::Sorted;
    if ((!stageView_.ready() || stageView_.width() != width || stageView_.depthRequested() != wantsDepth) && !(stageViewFailed_ && stageFailedSize_ == settings.size)) {
        if (stageView_.create(width, height, wantsDepth)) {
            stageViewFailed_ = false;
            stageSceneValid_ = false;
            stagePatternApplied_ = StagePicture::Program;
        } else {
            stageViewFailed_ = true;
            stageFailedSize_ = settings.size;
        }
    }
    const PixelMapConfig& pixelConfig = pixels_.output().config();
    if (!stageSceneValid_ || !(outputs == stageSnapshotOutputs_) || !(pixelConfig == stageSnapshotPixels_) || !(stageEdit_ == stageSnapshotConfig_)) {
        rebuildStageScene(outputs);
    }
    if (stageView_.ready() && stagePatternApplied_ != settings.picture) {
        stageView_.setPattern(settings.picture);
        stagePatternApplied_ = settings.picture;
    }

    if (stageLocked_) {
        stageDevice_ = stageLockedDevice_;
    } else {
        stageDevice_ = stageOrbitDevice(stageOrbit_, static_cast<float>(width) / static_cast<float>(height));
    }
    if (stageView_.ready() && (now - stageLastRender_) >= 1.0 / static_cast<double>(std::max(1, settings.rate))) {
        renderStageView(now);
    }

    if (ui::section(tr("View"))) {
        if (stageViewFailed_) {
            ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            ImGui::TextWrapped("%s", tr("The preview could not be created. Try a smaller size."));
            ImGui::PopStyleColor();
        }
        if (stageView_.depthFailed()) {
            warnText(tr("The graphics driver gave the preview no depth buffer, so surfaces are drawn from far to near and can be wrong where they overlap."));
        }
        {
            const std::string current = stageChoices_.empty() ? std::string() : viewLabel(stageChoices_[static_cast<size_t>(std::clamp(stageChoice_, 0, static_cast<int>(stageChoices_.size()) - 1))]);
            ImGui::TextDisabled("%s", tr("Camera"));
            ImGui::SameLine(ui::px(kLabelColumn));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##stageCamera", stageLocked_ || stageChoices_.empty() ? tr("Free camera") : current.c_str())) {
                if (ImGui::Selectable(tr("Free camera"), !stageLocked_)) {
                    stageLocked_ = false;
                }
                for (size_t i = 0; i < stageChoices_.size(); ++i) {
                    const StageViewChoice& choice = stageChoices_[i];
                    const std::string label = viewLabel(choice) + "###cam" + std::to_string(i);
                    if (ImGui::Selectable(label.c_str(), stageLocked_ && stageChoice_ == static_cast<int>(i))) {
                        stageChoice_ = static_cast<int>(i);
                        const bool exact = choice.kind == StageViewKind::Projector || choice.kind == StageViewKind::Viewer;
                        if (exact) {
                            stageLocked_ = true;
                            stageLockedDevice_ = choice.device;
                        } else {
                            stageLocked_ = false;
                            stageOrbit_ = stageOrbitFromDevice(choice.device, std::max(3.0f, stageOrbit_.distance));
                        }
                    }
                }
                ImGui::EndCombo();
            }
        }

        const float avail = std::max(160.0f, ImGui::GetContentRegionAvail().x);
        const float imageWidth = std::min(avail, ui::px(static_cast<float>(width)));
        const ImVec2 imageSize(imageWidth, imageWidth * 9.0f / 16.0f);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        if (stageView_.ready()) {
            ImGui::Image(ui::texId(stageView_.texture()), imageSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            ImGui::SetCursorScreenPos(origin);
            ImGui::InvisibleButton("##stageView", imageSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            const ImGuiIO& io = ImGui::GetIO();
            const bool hovered = ImGui::IsItemHovered();
            const bool active = ImGui::IsItemActive();
            const bool wheel = hovered && io.MouseWheel != 0.0f;
            if ((active && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) || wheel) {
                if (stageLocked_) {
                    stageOrbit_ = stageOrbitFromDevice(stageLockedDevice_, std::max(3.0f, stageOrbit_.distance));
                    stageLocked_ = false;
                }
                if (active && io.MouseDown[0]) {
                    stageOrbitDrag(stageOrbit_, io.MouseDelta.x, io.MouseDelta.y);
                } else if (active && (io.MouseDown[1] || io.MouseDown[2])) {
                    stageOrbitPan(stageOrbit_, io.MouseDelta.x, io.MouseDelta.y);
                }
                if (wheel) {
                    stageOrbitZoom(stageOrbit_, io.MouseWheel);
                }
                stageLastRender_ = 0.0;
            }
            if (settings.showLabels) {
                SpatialDevice labelCamera = stageDevice_;
                labelCamera.lens.aspect = static_cast<float>(width) / static_cast<float>(height);
                ImDrawList* draw = ImGui::GetWindowDrawList();
                draw->PushClipRect(origin, ImVec2(origin.x + imageSize.x, origin.y + imageSize.y), true);
                const auto label = [&](const Vec3f& world, const std::string& text, ImU32 color) {
                    const ProjectedPoint p = projectPoint(labelCamera, world);
                    if (!p.inFront || !p.inside) {
                        return;
                    }
                    draw->AddText(ImVec2(origin.x + p.x * imageSize.x + 4.0f, origin.y + p.y * imageSize.y - 6.0f), color, text.c_str());
                };
                for (const StageProjector& projector : stageScene_.projectors) {
                    label(projector.map.spatial.projector.pose.position, projector.name, IM_COL32(120, 210, 255, 255));
                }
                for (const StageWallLayout& wall : stageScene_.walls) {
                    label({(wall.corners[0].x + wall.corners[2].x) * 0.5f, (wall.corners[0].y + wall.corners[2].y) * 0.5f, (wall.corners[0].z + wall.corners[2].z) * 0.5f}, wall.name, IM_COL32(255, 170, 70, 255));
                }
                if (settings.showPlatforms) {
                    for (const StagePlatform& platform : stageEdit_.platforms) {
                        if (platform.enabled) {
                            label(platform.center, platform.name, IM_COL32(200, 205, 220, 255));
                        }
                    }
                }
                draw->PopClipRect();
            }
            ImGui::TextDisabled("%s", tr("Drag to turn, right drag or middle drag to move, wheel to zoom."));
        } else {
            ImGui::Dummy(imageSize);
        }

        ImGui::BeginDisabled(!stageView_.ready());
        if (ImGui::Button(tr("Reset camera"))) {
            stageLocked_ = false;
            stageOrbit_ = stageDefaultOrbit(stageEdit_);
            stageLastRender_ = 0.0;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(300.0f));
        ImGui::InputTextWithHint("##stagePicture", tr("PNG file path"), stagePicturePath_, sizeof(stagePicturePath_));
        ImGui::SameLine();
        browseButton("stagePictureBrowse", stagePicturePath_, sizeof(stagePicturePath_), platform::PickKind::OpenFile, "PNG", "*.png");
        ImGui::SameLine();
        ImGui::BeginDisabled(stagePicturePath_[0] == '\0');
        if (ImGui::Button(tr("Save picture"))) {
            saveStagePicture(stagePicturePath_);
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
    }

    if (ui::section(tr("Preview"))) {
        StageViewSettings& edit = stageEdit_.settings;
        ImGui::TextDisabled("%s", tr("Picture on the surfaces"));
        ImGui::SameLine(ui::px(kLabelColumn));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##stageSurfacePicture", pictureLabel(edit.picture))) {
            for (int i = 0; i < kStagePictureCount; ++i) {
                const StagePicture choice = static_cast<StagePicture>(i);
                if (ImGui::Selectable(pictureLabel(choice), choice == edit.picture)) {
                    edit.picture = choice;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Program output shows the live picture. The other choices are fixed test pictures for checking where the outputs land."));
        ImGui::TextDisabled("%s", tr("Preview size"));
        ImGui::SameLine(ui::px(kLabelColumn));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##stageSize", sizeLabel(edit.size))) {
            for (int i = 0; i < kStageSizeCount; ++i) {
                if (ImGui::Selectable(sizeLabel(i), i == edit.size)) {
                    edit.size = i;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::TextDisabled("%s", tr("Depth order"));
        ImGui::SameLine(ui::px(kLabelColumn));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##stageDepth", depthLabel(edit.depthMode))) {
            for (int i = 0; i < kStageDepthModeCount; ++i) {
                const StageDepthMode choice = static_cast<StageDepthMode>(i);
                if (ImGui::Selectable(depthLabel(choice), choice == edit.depthMode)) {
                    edit.depthMode = choice;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Depth buffer hides every surface that has another one in front of it. Fitted planes also keep the depth precise from far away and stop platforms from flickering against the floor. Sorted drawing needs no depth buffer and draws from far to near, which can be wrong where surfaces overlap."));
        int rate = edit.rate;
        if (ui::sliderInt(tr("Preview rate (per second)"), &rate, kStageMinRate, kStageMaxRate)) {
            edit.rate = rate;
            changed = true;
        }
        changed |= ImGui::Checkbox(tr("Projection cones"), &edit.showCones);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(tr("Names"), &edit.showLabels);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(tr("Floor grid"), &edit.showFloor);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(trId("Platforms", "stageShowPlatforms"), &edit.showPlatforms);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(trId("LED walls", "stageShowWalls"), &edit.showWalls);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(trId("Outlines", "stageShowOutlines"), &edit.showOutlines);
    }

    if (ui::section(tr("Status"))) {
        const ImVec4* flatColor = stageScene_.outputsFlat > 0 ? &kWarn : nullptr;
        valueRow(tr("Projectors in the room"), std::to_string(stageScene_.projectors.size()));
        valueRow(tr("Projection surfaces"), std::to_string(stageScene_.surfaces));
        valueRow(tr("Outputs without 3D mapping"), std::to_string(stageScene_.outputsFlat), flatColor);
        valueRow(tr("LED wall pixels"), std::to_string(stageView_.ledPixels()));
        if (stageView_.ready()) {
            valueRow(tr("Drawing time (CPU, GPU)"), fixed(stageView_.cpuMillis(), 2) + " ms, " + fixed(stageView_.gpuMillis(), 2) + " ms");
            valueRow(tr("Video memory"), fixed(static_cast<double>(stageView_.bytes()) / (1024.0 * 1024.0), 1) + " MiB");
            valueRow(tr("Depth order"), depthLabel(stageView_.effectiveMode()), stageView_.depthFailed() ? &kWarn : nullptr);
        }
        const PixelMode pixelMode = pixelModeFromName(settings_.pixelMapMode);
        if (stageView_.ledPixels() > 0 && pixelMode == PixelMode::Off) {
            warnText(tr("Pixel mapping is switched off, so the LED walls stay dark."));
            if (ImGui::SmallButton(tr("Switch on Offline test"))) {
                settings_.pixelMapMode = pixelModeName(PixelMode::Offline);
                saveSettings(settings_);
            }
        }
        for (const StageIssue& issue : stageScene_.issues) {
            warnText(issueText(issue));
        }

        drawStageLayout(changed);
    }

    if (ui::section(tr("Coverage"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Samples every projection surface and counts how many projectors reach each spot. A projector only counts if its own surfaces are not in the way."));
        ImGui::PopTextWrapPos();
        if (ImGui::Button(tr("Check coverage"))) {
            stageCoverage_ = computeStageCoverage(stageScene_);
            stageCoverageValid_ = true;
        }
        if (stageCoverageValid_) {
            const StageCoverage& cov = stageCoverage_;
            valueRow(tr("Surface area"), fixed(cov.totalArea, 2) + " m2");
            valueRow(tr("Reached by one projector"), fixed(cov.lit1, 2) + " m2");
            valueRow(tr("Reached by several projectors"), fixed(cov.lit2, 2) + " m2");
            valueRow(tr("Not reached"), fixed(cov.lit0, 2) + " m2", cov.lit0 > cov.totalArea * 0.005f ? &kWarn : &kGood);
            valueRow(tr("Overlap without blending"), fixed(cov.overlapUnblended, 2) + " m2", cov.overlapUnblended > 0.0f ? &kWarn : &kGood);
            for (const StageSurfaceCoverage& surface : cov.perSurface) {
                const float share = surface.area > 0.0f ? surface.lit / surface.area * 100.0f : 0.0f;
                valueRow(surface.name.c_str(), fixed(share, 0) + " % reached, " + fixed(surface.area, 2) + " m2");
            }
            for (const StageIssue& issue : cov.issues) {
                warnText(issueText(issue));
            }
        }
    }

    if (ui::section(tr("Export"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The stage plan is one file with the venue setup, the pixel layout, the room, every projector with its matrices and the surfaces. Importing a plan brings back the room layout only."));
        ImGui::PopTextWrapPos();
        ImGui::SetNextItemWidth(ui::px(-210.0f));
        ImGui::InputTextWithHint("##stagePlan", tr("File path"), stagePlanPath_, sizeof(stagePlanPath_));
        ImGui::SameLine();
        browseButton("stagePlanBrowse", stagePlanPath_, sizeof(stagePlanPath_), platform::PickKind::OpenFile, "Stage plan", "*.*");
        ImGui::SameLine();
        ImGui::BeginDisabled(stagePlanPath_[0] == '\0');
        if (ImGui::Button(tr("Export plan"))) {
            exportStagePlan(stagePlanPath_);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Import layout"))) {
            importStageLayout(stagePlanPath_);
        }
        ImGui::EndDisabled();

    }

    if (changed) {
        stageStore_.setConfig(stageEdit_);
    }
    ImGui::End();
}

}
