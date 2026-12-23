#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "control/udp_socket.hpp"
#include "core/dmx_input.hpp"
#include "core/stage.hpp"
#include "core/timecode.hpp"
#include "core/vrchat_chat.hpp"
#include "render/generators.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <ctime>
#include <string>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

void warnText(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

const char* feedName(DmxFeed feed) {
    switch (feed) {
    case DmxFeed::Input:
        return tr("Input");
    case DmxFeed::Merge:
        return tr("Highest value");
    case DmxFeed::Own:
        break;
    }
    return tr("Own channels");
}

const char* feedStateName(DmxFeedState state) {
    switch (state) {
    case DmxFeedState::Live:
        return tr("Live");
    case DmxFeedState::Holding:
        return tr("Lost, holds the last values");
    case DmxFeedState::Fading:
    case DmxFeedState::Dark:
        return tr("Lost, fades out");
    case DmxFeedState::Waiting:
        return tr("Waiting");
    case DmxFeedState::Off:
        break;
    }
    return tr("Off");
}

const ImVec4& feedStateColor(DmxFeedState state) {
    if (state == DmxFeedState::Live) {
        return kGood;
    }
    return state == DmxFeedState::Off || state == DmxFeedState::Waiting ? ImGui::GetStyle().Colors[ImGuiCol_TextDisabled] : kWarn;
}

void channelGraph(const std::array<std::uint8_t, kDmxChannels>& data, float width, float height) {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), IM_COL32(18, 18, 18, 255));
    const int columns = std::clamp(static_cast<int>(width / 2.0f), 1, kDmxChannels);
    const ImU32 color = ImGui::GetColorU32(ui::kAccent);
    for (int column = 0; column < columns; ++column) {
        const int from = column * kDmxChannels / columns;
        const int to = std::max(from + 1, (column + 1) * kDmxChannels / columns);
        const int peak = *std::max_element(data.begin() + from, data.begin() + to);
        if (peak == 0) {
            continue;
        }
        const float x = origin.x + width * static_cast<float>(column) / static_cast<float>(columns);
        const float top = origin.y + height * (1.0f - static_cast<float>(peak) / 255.0f);
        draw->AddRectFilled(ImVec2(x, top), ImVec2(x + std::max(1.0f, width / static_cast<float>(columns) - 0.5f), origin.y + height), color);
    }
    if (ImGui::IsItemHovered()) {
        const int channel = std::clamp(static_cast<int>((ImGui::GetMousePos().x - origin.x) / width * static_cast<float>(kDmxChannels)), 0, kDmxChannels - 1);
        ImGui::SetTooltip("%s %d: %d", tr("Channel"), channel + 1, static_cast<int>(data[static_cast<size_t>(channel)]));
    }
}

bool universeInUse(const DmxConfig& dmx, const StageOutput& stage, int universe) {
    if (stage.input().present(universe - 1)) {
        return true;
    }
    return std::any_of(dmx.lanes.begin(), dmx.lanes.end(), [universe](const DmxLane& lane) { return lane.universe == universe; });
}

}

void App::updateStage(double dt) {
    StageLight light;
    light.pictureDark = engine_.blackout;
    light.lightDark = lightBlackout_;
    light.now = control_.clock();
    light.input = &control_.dmxReceiver().table();
    stage_.setLight(light);
    stage_.setQuiet(failover_.holding());
    stage_.configure(settings_.dmx, settings_.vrchat);
    if (stage_.wantsChat()) {
        GeneratorFrame words;
        words.clock = engine_.time();
        words.beat = engine_.beat();
        words.bpm = engine_.comp.bpm;
        words.beatsPerBar = engine_.comp.beatsPerBar;
        words.title = djShow_.lastTitle();
        words.lineup = &engine_.lineUpShown().tokens;
        if (sync_.timecodeActive()) {
            words.timecodeSeconds = sync_.timecodeSeconds();
            words.timecodeFps = exactFps(sync_.timecode().rate);
        }
        stage_.setChat(chatboxText(settings_.vrchat.chatText, liveTextValues(words), static_cast<long long>(std::time(nullptr))));
    }
    stage_.update(dt, [this](int id) { return engine_.sourceValue(id); });
    if (stageTool_.active) {
        stageTool_.probe.update(dt);
        stageTool_.profiles.update(dt);
    }
    const StripShape shape = stripShape(settings_.dmx);
    engine_.setDmxStrip(settings_.dmx.stripEnabled, shape, stage_.strip());
    engine_.setDmxStripOnPicture(settings_.dmx.stripOutput == 0);
    for (int output = 0; output < kMaxOutputs; ++output) {
        outputs_.setStrip(output, settings_.dmx.stripEnabled && settings_.dmx.stripOutput == output + 1 ? &engine_.dmxStrip() : nullptr, shape);
    }
}

void App::drawLightMaster() {
    const DmxConfig& dmx = settings_.dmx;
    if (!dmx.artnetEnabled && !dmx.sacnEnabled && !dmx.stripEnabled) {
        return;
    }
    ui::sliderFloat(trId("Light master", "lightMaster"), &settings_.dmx.lightLevel, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("Dims the DMX light. The picture stays as it is."));
    ui::toggleButton(trId("Light blackout", "lightBlackout"), lightBlackout_);
}

void App::drawStripSection() {
    auto persist = [this]() { stageDirty_ = true; };
    DmxConfig& dmx = settings_.dmx;
    ImGui::TextWrapped("%s", tr("Draws the channels as a row of grey blocks into the output video. Spout, NDI and the output windows all carry it, so VRSL in VRChat can read it from the stream."));
    if (ImGui::Checkbox(trId("Draw the strip into the video", "dmxStrip"), &dmx.stripEnabled)) {
        persist();
    }
    if (!dmx.stripPadUniverses && !dmx.stripRgb) {
        warnText(tr("The strip uses the old channel layout. VRSL and HNode read 40 columns per universe."));
        if (ImGui::Button(trId("Use 40 columns per universe", "dmxStripFix"))) {
            dmx.stripPadUniverses = true;
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Universe 1 stays where it is. Universe 2 and 3 move to the place where VRSL looks for them."));
    }
    ImGui::BeginDisabled(!dmx.stripEnabled);
    const auto stripPlace = [this](int output) { return output == 0 ? std::string(tr("Composition")) : pictureFromLabel(std::string(kOutputSliceSourcePrefix) + std::to_string(output), ""); };
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::beginCombo(trId("Draw into", "dmxStripOutput"), stripPlace(dmx.stripOutput).c_str())) {
        for (int output = 0; output <= kMaxOutputs; ++output) {
            if (ImGui::Selectable(stripPlace(output).c_str(), output == dmx.stripOutput)) {
                dmx.stripOutput = output;
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("On an output the strip is drawn last, on top of slices, warp and color correction, so its values stay exact. The other outputs do not show it."));
    if (dmx.stripEnabled && dmx.stripOutput > 0 && !outputs_.isOpen(dmx.stripOutput - 1)) {
        warnText(tr("This output is closed."));
    }
    const char* places[] = {tr("Top edge"), tr("Bottom edge"), tr("Left edge"), tr("Right edge")};
    int place = dmx.stripSide == StripSide::Left ? 2 : (dmx.stripSide == StripSide::Right ? 3 : (dmx.stripAtTop ? 0 : 1));
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::combo(trId("Position", "dmxStripPos"), &place, places, 4)) {
        dmx.stripSide = place == 2 ? StripSide::Left : (place == 3 ? StripSide::Right : StripSide::None);
        dmx.stripAtTop = place < 2 ? place == 0 : dmx.stripAtTop;
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("VRSL looks for a horizontal strip at the bottom edge and for a vertical one at the right edge unless the world was set up differently."));
    const bool vertical = dmx.stripSide != StripSide::None;
    const char* sizes[] = {vertical ? "208 x 1080" : "1920 x 208", vertical ? "139 x 720" : "1280 x 139", vertical ? "92 x 480" : "852 x 92"};
    int size = static_cast<int>(dmx.stripSize);
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::combo(trId("Size", "dmxStripSize"), &size, sizes, 3)) {
        dmx.stripSize = static_cast<StripSize>(std::clamp(size, 0, 2));
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("The size in a 1920 x 1080 picture. Choose the same size as the VRSL camera of the world."));
    if (dmx.stripSize != StripSize::Full) {
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::sliderFloat(trId("Shift along the edge", "dmxStripOffset"), &dmx.stripOffset, 0.0f, 1.0f, "%.2f")) {
            persist();
        }
    }
    if (ImGui::Checkbox(trId("Nine universes in red, green and blue", "dmxStripRgb"), &dmx.stripRgb)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Universes 1 to 3 are red, 4 to 6 green and 7 to 9 blue. The world must have the extended universe mode of VRSL switched on."));
    ImGui::EndDisabled();

    const StripShape shape = stripShape(dmx);
    int pictureWidth = engine_.width();
    int pictureHeight = engine_.height();
    if (dmx.stripOutput > 0) {
        outputs_.pictureSize(dmx.stripOutput - 1, pictureWidth, pictureHeight);
    }
    const StripArea area = stripArea(shape, pictureWidth, pictureHeight);
    ImGui::TextDisabled("%s %.0f x %.0f px, %s %.1f px", tr("Strip size:"), static_cast<double>(area.width), static_cast<double>(area.height), tr("Block"), static_cast<double>(area.block));
    if (dmx.stripEnabled && area.block < 7.0f) {
        warnText(tr("The blocks are smaller than 7 pixels. Video compression can change their values."));
    }
    if (vertical) {
        ImGui::TextWrapped("%s", tr("The vertical strip has room for universe 1 and for channels 1 to 351 of universe 2."));
    }
    if (dmx.stripEnabled) {
        for (int universe = 1; universe <= kDmxUniverses; ++universe) {
            if (!universeInUse(dmx, stage_, universe)) {
                continue;
            }
            int color = 0;
            if (stripCell(shape, universe, 1, color) < 0) {
                char text[160];
                std::snprintf(text, sizeof(text), tr("Universe %d has no place in this strip."), universe);
                warnText(text);
            } else if (const int first = vrslFirstUnreadable(universe, shape.rgb); first > 0 && shape.pad && !vertical) {
                char text[160];
                std::snprintf(text, sizeof(text), tr("VRSL cannot read channels %d to 512 of universe %d."), first, universe);
                warnText(text);
            }
        }
    }
    if (ImGui::Button(tr("Open the VRChat stage toolkit"))) {
        stageToolOpen_ = true;
    }
    ImGui::SetItemTooltip("%s", tr("Diagnostics, a picture of the strip, more test patterns, connection tests and profiles"));
}

void App::drawStageInputSection() {
    auto persist = [this]() { stageDirty_ = true; };
    DmxInputConfig& input = settings_.dmx.input;
    const DmxReceiver& receiver = control_.dmxReceiver();
    ImGui::TextWrapped("%s", tr("Takes the DMX of a light program, for example Nyrex Magic DMX or QLC+, and puts it into the strip. No other program is needed in between."));
    const char* kinds[] = {tr("Off"), "Art-Net", "sACN (E1.31)"};
    int kind = static_cast<int>(input.kind);
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::combo(trId("Input", "stageInputKind"), &kind, kinds, 3)) {
        input.kind = static_cast<DmxInputKind>(std::clamp(kind, 0, 2));
        persist();
    }
    if (input.kind == DmxInputKind::Off) {
        return;
    }
    const bool sacn = input.kind == DmxInputKind::Sacn;
    if (sacn) {
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::beginCombo(trId("Network card", "stageInputBind"), input.sacnBind.empty() ? tr("Automatic") : input.sacnBind.c_str())) {
            if (ImGui::IsWindowAppearing()) {
                networkCards_ = UdpSocket::localIpv4Addresses();
            }
            if (ImGui::Selectable(tr("Automatic"), input.sacnBind.empty())) {
                input.sacnBind.clear();
                persist();
            }
            for (const std::string& card : networkCards_) {
                if (ImGui::Selectable(card.c_str(), input.sacnBind == card)) {
                    input.sacnBind = card;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
    } else {
        ImGui::SetNextItemWidth(ui::px(120.0f));
        int port = settings_.dmxInPort;
        ui::inputInt(trId("Port", "stageInputPort"), &port, 0, 0);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            settings_.dmxInPort = std::clamp(port, 1, 65535);
            persist();
        }
        if (ImGui::Checkbox(trId("Accept packets from other computers", "stageInputRemote"), &settings_.dmxInAllowRemote)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Also needed when the light program on this computer sends to a broadcast address."));
    }
    int first = sacn ? input.sacnFirst : input.artnetFirst;
    ImGui::SetNextItemWidth(ui::px(120.0f));
    ui::inputInt(trId("First universe", "stageInputFirst"), &first, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        (sacn ? input.sacnFirst : input.artnetFirst) = std::clamp(first, sacn ? 1 : 0, sacn ? 63999 : 32767);
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("This incoming universe becomes universe 1 of the strip, the next ones follow."));

    const bool open = sacn ? receiver.sacnOpen() : receiver.artnetOpen();
    const std::string error = sacn ? receiver.sacnError() : control_.dmxError();
    if (open) {
        ImGui::TextColored(kGood, "%s%d", tr("Listening on port "), sacn ? kSacnPort : receiver.artnetPort());
        ImGui::SameLine();
        ImGui::TextDisabled("(%llu %s)", sacn ? receiver.sacnPackets() : receiver.artPackets(), tr("packets"));
    }
    if (!error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, open ? kWarn : kBad);
        ImGui::TextWrapped("%s", trMessage(error).c_str());
        ImGui::PopStyleColor();
    }

    if (ImGui::BeginTable("##stageFeeds", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(tr("Universe"), ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
        ImGui::TableSetupColumn(tr("Use"), ImGuiTableColumnFlags_WidthFixed, ui::px(150.0f));
        ImGui::TableSetupColumn(tr("Input"), ImGuiTableColumnFlags_WidthFixed, ui::px(70.0f));
        ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn(tr("Channels"), ImGuiTableColumnFlags_WidthStretch, 1.2f);
        ImGui::TableHeadersRow();
        const int shown = settings_.dmx.stripRgb || input.toOutputs ? kDmxUniverses : 3;
        for (int u = 0; u < shown; ++u) {
            DmxFeed& feed = input.feeds[static_cast<size_t>(u)];
            const int universe = DmxInputMixer::inputUniverse(input, u);
            const DmxLiveUniverse* live = receiver.table().find(input.kind, universe);
            ImGui::PushID(u);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%d", u + 1);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##feed", feedName(feed))) {
                for (const DmxFeed choice : {DmxFeed::Own, DmxFeed::Input, DmxFeed::Merge}) {
                    if (ImGui::Selectable(feedName(choice), feed == choice)) {
                        feed = choice;
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::TableNextColumn();
            ImGui::Text("%d", universe);
            ImGui::TableNextColumn();
            const DmxFeedState state = stage_.input().state(u);
            ImGui::TextColored(feedStateColor(state), "%s", feedStateName(state));
            if (live != nullptr && state == DmxFeedState::Live) {
                std::string names;
                for (const DmxLiveSource& source : live->sources) {
                    names += (names.empty() ? "" : ", ") + source.name;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s, %.0f/s", names.c_str(), static_cast<double>(live->rate));
            }
            ImGui::TableNextColumn();
            channelGraph(stage_.universes()[static_cast<size_t>(u)], std::max(ImGui::GetContentRegionAvail().x, ui::px(60.0f)), ImGui::GetFrameHeight());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    std::string others;
    for (const DmxLiveUniverse& live : receiver.table().universes()) {
        const int offset = live.universe - DmxInputMixer::inputUniverse(input, 0);
        if (live.kind == input.kind && (offset < 0 || offset >= kDmxUniverses)) {
            others += (others.empty() ? "" : ", ") + std::to_string(live.universe);
        }
    }
    if (!others.empty()) {
        ImGui::TextDisabled("%s %s", tr("Other universes that arrive:"), others.c_str());
    }

    const char* losses[] = {tr("Hold the last values"), tr("Fade out")};
    int loss = static_cast<int>(input.loss);
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::combo(trId("When the input stops", "stageInputLoss"), &loss, losses, 2)) {
        input.loss = loss == 1 ? DmxLoss::Fade : DmxLoss::Hold;
        persist();
    }
    if (input.loss == DmxLoss::Fade) {
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::sliderFloat(trId("After", "stageInputAfter"), &input.lossSeconds, 0.5f, 60.0f, "%.1f s")) {
            persist();
        }
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::sliderFloat(trId("Fade time", "stageInputFade"), &input.fadeSeconds, 0.0f, 30.0f, "%.1f s")) {
            persist();
        }
    }
    if (ImGui::Checkbox(trId("Also send the input to the Art-Net and sACN outputs", "stageInputForward"), &input.toOutputs)) {
        persist();
    }
    char followers[kMaxFollowerText + 1] = {};
    std::snprintf(followers, sizeof(followers), "%s", input.followers.c_str());
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::inputTextWithHint(trId("Channels of the light master", "stageInputFollowers"), tr("All channels"), followers, sizeof(followers))) {
        input.followers = followers;
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Light master, light blackout and fade out only change these channels of the input, so moving heads keep their position. Examples: 1-24, 30 or 6/13 for channel 6 of every fixture with 13 channels."));
    DmxChannelSet parsed;
    if (!parseChannelSet(input.followers, parsed)) {
        ImGui::TextColored(kBad, "%s", tr("This list is not understood. All channels are used."));
    }
}

}
