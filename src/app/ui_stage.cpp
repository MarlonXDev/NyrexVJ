#include "app/app.hpp"
#include "control/udp_socket.hpp"

#include "app/ui_common.hpp"
#include "core/modulation.hpp"
#include "core/stage.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

void warnText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

bool sourceCombo(const char* id, int& source) {
    bool changed = false;
    ImGui::SetNextItemWidth(ui::px(110.0f));
    if (ui::beginCombo(id, source == 0 ? tr("Fixed") : tr(audioBandName(source)))) {
        if (ImGui::Selectable(tr("Fixed"), source == 0)) {
            source = 0;
            changed = true;
        }
        for (int i = 1; i < stageSourceCount(); ++i) {
            if (!remoteBandVisible(i, source)) {
                continue;
            }
            if (i == BandLfo1 || i == BandMacro1 || i == BandBeat || i == BandPlugin1 || i == BandPersonPresent || i == BandMixxxCrossfader || i == BandGroupSound1 || i == BandBodyTopX || i == BandCrossfader || i == BandRemote1 || i == BandSnare || isAudioInputBandStart(i)) {
                ImGui::Separator();
            }
            if (ImGui::Selectable(tr(audioBandName(i)), source == i)) {
                source = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool bindingEditor(SourceBinding& binding) {
    bool changed = false;
    changed |= sourceCombo("##source", binding.source);
    ui::sameLineIfRoom(ui::px(binding.source == 0 ? 150.0f : 70.0f));
    if (binding.source == 0) {
        ImGui::SetNextItemWidth(ui::px(150.0f));
        changed |= ui::sliderFloat("##fixed", &binding.fixed, 0.0f, 1.0f, "%.2f");
    } else {
        ImGui::SetNextItemWidth(ui::px(70.0f));
        changed |= ImGui::DragFloat("##low", &binding.low, 0.005f, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Value when the source is at 0"));
        ui::sameLineIfRoom(ui::px(70.0f));
        ImGui::SetNextItemWidth(ui::px(70.0f));
        changed |= ImGui::DragFloat("##high", &binding.high, 0.005f, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Value when the source is at 1"));
        ui::sameLineIfRoom(ui::checkboxWidth(tr("Invert")));
        changed |= ImGui::Checkbox(tr("Invert"), &binding.invert);
    }
    return changed;
}

bool textField(const char* id, std::string& value, size_t limit, float width) {
    char buffer[80] = {};
    utf::copyTo(buffer, value);
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputText(id, buffer, std::min(sizeof(buffer), limit + 1))) {
        value = buffer;
        return true;
    }
    return false;
}

}

void App::drawStagePage() {
    auto persist = [this]() { stageDirty_ = true; };
    DmxConfig& dmx = settings_.dmx;
    VrchatConfig& vrchat = settings_.vrchat;

    if (ui::section(tr("Light"))) {
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::sliderFloat(trId("Light master", "stageLightMaster"), &dmx.lightLevel, 0.0f, 1.0f, "%.2f")) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Dims the DMX light. The picture stays as it is."));
        ui::fieldLabel("");
        ui::toggleButton(trId("Light blackout", "stageLightBlackout"), lightBlackout_);
        if (ImGui::Checkbox(trId("Blackout also turns the light off", "stageBlackoutLight"), &dmx.blackoutLight)) {
            persist();
        }
    }

    if (ui::section(tr("Input from a light program"))) {
        drawStageInputSection();
    }

    if (ui::section(tr("DMX strip in the video (VRSL)"))) {
        drawStripSection();
    }

    if (ui::switchSection(tr("Art-Net output"), dmx.artnetEnabled)) {
        ui::helpText(tr("Sends the channels below as Art-Net DMX, for example to HNode, QLC+ or a lighting console."));
        if (ImGui::Checkbox(trId("Send Art-Net", "dmxArtnet"), &dmx.artnetEnabled)) {
            persist();
        }
        ImGui::BeginDisabled(!dmx.artnetEnabled);
        ui::fieldLabel(tr("Address"));
        if (textField("##artnetHost", dmx.artnetHost, 64, ui::rowFieldWidth())) {
            persist();
        }
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::inputInt(trId("Port", "dmxPort"), &dmx.artnetPort, 0, 0)) {
            persist();
        }
        ImGui::SetNextItemWidth(ui::px(180.0f));
        if (ui::beginCombo(trId("Network card", "dmxBind"), dmx.artnetBind.empty() ? tr("Automatic") : dmx.artnetBind.c_str())) {
            if (ImGui::IsWindowAppearing()) {
                networkCards_ = UdpSocket::localIpv4Addresses();
            }
            if (ImGui::Selectable(tr("Automatic"), dmx.artnetBind.empty())) {
                dmx.artnetBind.clear();
                persist();
            }
            for (const std::string& card : networkCards_) {
                if (ImGui::Selectable(card.c_str(), dmx.artnetBind == card)) {
                    dmx.artnetBind = card;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The network card the Art-Net packets leave from. Automatic lets the system choose."));
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::inputInt(trId("Net", "dmxNet"), &dmx.artnetNet, 0, 0)) {
            persist();
        }
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::inputInt(trId("First universe", "dmxFirst"), &dmx.artnetFirstUniverse, 0, 0)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Universe 1 of this program is sent as this Art-Net universe, the next ones follow."));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        if (ui::sliderInt(trId("Packets per second", "dmxRate"), &dmx.artnetRate, 1, 44)) {
            persist();
        }
        if (ImGui::Checkbox(trId("Send ArtSync after each frame", "dmxArtSync"), &dmx.artSync)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Receivers that understand ArtSync wait for it and then show all universes at the same moment."));
        ImGui::EndDisabled();
        if (!dmx.artnetEnabled) {
            ImGui::TextDisabled("%s", tr("Art-Net is off"));
        } else if (stage_.quiet()) {
            ImGui::TextDisabled("%s", tr("Standby (follower)"));
        } else if (stage_.artnetSending()) {
            ImGui::TextColored(kGood, "%s%s:%d", tr("Sending to "), dmx.artnetHost.c_str(), dmx.artnetPort);
            ImGui::SameLine();
            ImGui::TextDisabled("(%llu %s)", stage_.artnetPackets(), tr("packets"));
        } else if (!stage_.artnetError().empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(stage_.artnetError()).c_str());
        }
        if (dmx.artnetEnabled && dmx.artnetHost != "127.0.0.1" && dmx.artnetHost != "localhost") {
            warnText(tr("Data is sent to another address. Only use addresses in a network you trust."));
        }
    }

    if (ui::switchSection(tr("sACN output (E1.31)"), dmx.sacnEnabled)) {
        ui::helpText(tr("Sends the same channels as sACN, which many lighting consoles, nodes and LED controllers use instead of Art-Net. It uses the packet rate set above."));
        if (ImGui::Checkbox(trId("Send sACN", "dmxSacn"), &dmx.sacnEnabled)) {
            persist();
        }
        ImGui::BeginDisabled(!dmx.sacnEnabled);
        if (ImGui::Checkbox(trId("Multicast", "dmxSacnMulticast"), &dmx.sacnMulticast)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Multicast sends each universe to its own group address (239.255.x.y). Turn it off to send everything to one address."));
        ImGui::BeginDisabled(dmx.sacnMulticast);
        ui::fieldLabel(tr("Address"));
        if (textField("##sacnHost", dmx.sacnHost, 64, ui::rowFieldWidth())) {
            persist();
        }
        ImGui::EndDisabled();
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::inputInt(trId("First universe", "dmxSacnFirst"), &dmx.sacnFirstUniverse, 0, 0)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Universe 1 of this program is sent as this sACN universe, the next ones follow."));
        ImGui::SetNextItemWidth(ui::px(180.0f));
        if (ui::beginCombo(trId("Network card", "dmxSacnBind"), dmx.sacnBind.empty() ? tr("Automatic") : dmx.sacnBind.c_str())) {
            if (ImGui::IsWindowAppearing()) {
                networkCards_ = UdpSocket::localIpv4Addresses();
            }
            if (ImGui::Selectable(tr("Automatic"), dmx.sacnBind.empty())) {
                dmx.sacnBind.clear();
                persist();
            }
            for (const std::string& card : networkCards_) {
                if (ImGui::Selectable(card.c_str(), dmx.sacnBind == card)) {
                    dmx.sacnBind = card;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The network card the sACN packets leave from, also for multicast. It can be another card than the one for Art-Net, for two separate networks."));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        if (ui::sliderInt(trId("Priority", "dmxSacnPriority"), &dmx.sacnPriority, 0, 200)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("When two sources send the same universe, the receiver takes the one with the higher priority. 100 is normal."));
        ImGui::EndDisabled();
        if (!dmx.sacnEnabled) {
            ImGui::TextDisabled("%s", tr("sACN is off"));
        } else if (stage_.quiet()) {
            ImGui::TextDisabled("%s", tr("Standby (follower)"));
        } else if (stage_.sacnSending()) {
            ImGui::TextColored(kGood, "%s%s", tr("Sending to "), dmx.sacnMulticast ? sacnMulticastHost(sacnUniverse(dmx, 0)).c_str() : dmx.sacnHost.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("(%llu %s)", stage_.sacnPackets(), tr("packets"));
        } else if (!stage_.sacnError().empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(stage_.sacnError()).c_str());
        }
    }

    if (ui::section(tr("Test patterns"))) {
        const StageTest current = stage_.test();
        const struct {
            StageTest test;
            const char* label;
        } tests[] = {{StageTest::Off, "Off"}, {StageTest::Full, "All 255"}, {StageTest::Ramp, "Ramp"}, {StageTest::Chase, "Chase"}};
        for (size_t i = 0; i < 4; ++i) {
            if (i > 0) {
                ui::sameLineIfRoom(ui::buttonWidth(tr(tests[i].label)));
            }
            const bool active = current == tests[i].test;
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
            }
            if (ImGui::Button(tr(tests[i].label))) {
                stage_.setTest(tests[i].test);
            }
            if (active) {
                ImGui::PopStyleColor();
            }
        }
        ImGui::SetItemTooltip("%s", tr("Overrides the channels with a test signal on Art-Net and the strip until you pick Off."));
        if (current != StageTest::Off) {
            warnText(tr("A test pattern is running. The channels below are ignored."));
        }
    }

    if (ui::section(tr("Channels"))) {
        ui::helpText(tr("Each row drives one DMX channel from a fixed value or a modulation source such as an audio band, an LFO, a macro or the beat."));
        int removeLane = -1;
        if (ImGui::BeginChild("dmxLanes", ImVec2(0.0f, std::min(260.0f, 36.0f + 30.0f * static_cast<float>(dmx.lanes.size()))), ImGuiChildFlags_Borders)) {
            for (size_t i = 0; i < dmx.lanes.size(); ++i) {
                DmxLane& lane = dmx.lanes[i];
                ImGui::PushID(static_cast<int>(i));
                bool changed = false;
                changed |= textField("##name", lane.name, 48, 110.0f);
                ImGui::SetItemTooltip("%s", tr("Name"));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(48.0f));
                changed |= ImGui::DragInt("##universe", &lane.universe, 0.1f, 1, kDmxUniverses, "U%d");
                ImGui::SetItemTooltip("%s", tr("Universe"));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(58.0f));
                changed |= ImGui::DragInt("##channel", &lane.channel, 0.3f, 1, kDmxChannels, "%d");
                ImGui::SetItemTooltip("%s", tr("Channel"));
                ImGui::SameLine();
                changed |= ImGui::Checkbox("16##fine", &lane.fine);
                ImGui::SetItemTooltip("%s", tr("16 bit: uses this channel and the next one"));
                ImGui::SameLine();
                changed |= ImGui::Checkbox("M##light", &lane.followsLight);
                ImGui::SetItemTooltip("%s", tr("Follows the light master. Turn it off for channels that move a light or choose a color wheel."));
                ui::sameLineIfRoom(ui::px(110.0f));
                changed |= bindingEditor(lane.binding);
                ImGui::SameLine();
                const StripShape shape = stripShape(dmx);
                const std::string place = stripPlace(shape, lane.universe, lane.channel);
                const bool lost = dmx.stripEnabled && shape.pad && !place.empty() && vrslUnreadable(lane.universe, lane.channel, shape.rgb);
                ImGui::TextColored(lost ? kWarn : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", place.empty() ? "-" : place.c_str());
                ImGui::SetItemTooltip("%s", lost ? tr("VRSL cannot read this channel") : tr("Block in the strip (column / row)"));
                ui::sameLineIfRoom(ui::buttonWidth("X"));
                if (ImGui::SmallButton("X")) {
                    removeLane = static_cast<int>(i);
                }
                ImGui::SetItemTooltip("%s", tr("Remove"));
                if (changed) {
                    persist();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if (removeLane >= 0) {
            dmx.lanes.erase(dmx.lanes.begin() + removeLane);
            persist();
        }
        if (ImGui::Button(trId("Add channel", "dmxAdd")) && dmx.lanes.size() < kMaxDmxLanes) {
            DmxLane lane;
            if (!dmx.lanes.empty()) {
                lane.universe = dmx.lanes.back().universe;
                lane.channel = std::min(dmx.lanes.back().channel + (dmx.lanes.back().fine ? 2 : 1), kDmxChannels);
            }
            lane.name = std::string(tr("Channel")) + " " + std::to_string(dmx.lanes.size() + 1);
            dmx.lanes.push_back(lane);
            persist();
        }
        ui::sameLineIfRoom(ui::buttonWidth(trId("Remove all", "dmxClear")));
        if (ImGui::Button(trId("Remove all", "dmxClear")) && !dmx.lanes.empty()) {
            ask({tr("Remove all"), std::string(tr("Channels")) + ": " + std::to_string(dmx.lanes.size()), tr("Remove all"), [this]() {
                     settings_.dmx.lanes.clear();
                     stageDirty_ = true;
                 }, std::string()});
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%zu / %zu", dmx.lanes.size(), kMaxDmxLanes);
    }

    if (ui::switchSection(tr("VRChat avatar parameters"), vrchat.enabled || vrchat.chat)) {
        ImGui::TextWrapped("%s", tr("Sends values to VRChat over OSC as /avatar/parameters/<name>, so an avatar can follow the music or the beat. VRChat must have OSC enabled."));
        if (ImGui::Checkbox(trId("Send to VRChat", "vrcSend"), &vrchat.enabled)) {
            persist();
        }
        if (ImGui::Checkbox(trId("Show the title in the VRChat chatbox", "vrcChat"), &vrchat.chat)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The text stands above your head for everybody who sees your chatbox. It goes to the address below, and VRChat must have OSC enabled."));
        if (vrchat.chat) {
            ui::fieldLabel(tr("Text"));
            char chatText[kMaxVrchatChat + 1] = {};
            utf::copyTo(chatText, vrchat.chatText);
            static std::string typedChat;
            if (ImGui::InputTextMultiline("##vrcChatText", chatText, sizeof(chatText), ImVec2(ui::rowFieldWidth(), ImGui::GetTextLineHeight() * 3.5f))) {
                typedChat = chatText;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                vrchat.chatText = typedChat;
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Words in braces are filled in, the same ones as in text clips: {title}, {dj}, {next}, {time} and more. When all of them are empty, nothing is shown. VRChat shows at most 144 letters and 9 lines."));
            const std::string& shown = stage_.chatShown();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            ImGui::TextWrapped("%s", stage_.quiet() ? tr("Standby (follower)") : (shown.empty() ? tr("Nothing to show yet.") : shown.c_str()));
            ImGui::PopStyleColor();
        }
        const bool sends = vrchat.enabled || vrchat.chat;
        ImGui::BeginDisabled(!sends);
        ui::fieldLabel(tr("Address"));
        if (textField("##vrcHost", vrchat.host, 64, ui::rowFieldWidth())) {
            persist();
        }
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::inputInt(trId("Port", "vrcPort"), &vrchat.port, 0, 0)) {
            persist();
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!vrchat.enabled);
        ImGui::SetNextItemWidth(ui::px(160.0f));
        if (ui::sliderInt(trId("Updates per second", "vrcRate"), &vrchat.rate, 1, 60)) {
            persist();
        }
        ImGui::EndDisabled();
        if (!sends) {
            ImGui::TextDisabled("%s", tr("VRChat output is off"));
        } else if (stage_.vrchatSending()) {
            ImGui::TextColored(kGood, "%s%s:%d", tr("Sending to "), vrchat.host.c_str(), vrchat.port);
            ImGui::SameLine();
            ImGui::TextDisabled("(%llu %s)", stage_.vrchatPackets(), tr("packets"));
        } else if (!stage_.vrchatError().empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(stage_.vrchatError()).c_str());
        }
        if (sends && vrchat.host != "127.0.0.1" && vrchat.host != "localhost") {
            warnText(tr("Data is sent to another address. Only use addresses in a network you trust."));
        }

        int removeParam = -1;
        if (ImGui::BeginChild("vrcParams", ImVec2(0.0f, std::min(220.0f, 36.0f + 30.0f * static_cast<float>(vrchat.params.size()))), ImGuiChildFlags_Borders)) {
            for (size_t i = 0; i < vrchat.params.size(); ++i) {
                VrchatParam& param = vrchat.params[i];
                ImGui::PushID(static_cast<int>(i));
                bool changed = false;
                changed |= textField("##pname", param.name, 64, 150.0f);
                ImGui::SetItemTooltip("%s", tr("Parameter name in the avatar"));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(70.0f));
                const char* typeNames[] = {"Float", "Bool", "Int"};
                int type = static_cast<int>(param.type);
                if (ImGui::Combo("##ptype", &type, typeNames, 3)) {
                    param.type = static_cast<VrchatType>(type);
                    changed = true;
                }
                ui::sameLineIfRoom(ui::px(110.0f));
                changed |= bindingEditor(param.binding);
                ui::sameLineIfRoom(ui::buttonWidth("X"));
                if (ImGui::SmallButton("X")) {
                    removeParam = static_cast<int>(i);
                }
                ImGui::SetItemTooltip("%s", tr("Remove"));
                if (!validVrchatName(param.name)) {
                    ImGui::SameLine();
                    ImGui::TextColored(kBad, "%s", tr("Invalid name"));
                }
                if (changed) {
                    persist();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if (removeParam >= 0) {
            vrchat.params.erase(vrchat.params.begin() + removeParam);
            persist();
        }
        if (ImGui::Button(trId("Add parameter", "vrcAdd")) && vrchat.params.size() < kMaxVrchatParams) {
            VrchatParam param;
            param.name = "Nyrex" + std::to_string(vrchat.params.size() + 1);
            param.binding.source = 4;
            vrchat.params.push_back(param);
            persist();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%zu / %zu", vrchat.params.size(), kMaxVrchatParams);

    }

    if (stageDirty_ && !ImGui::IsAnyItemActive()) {
        stageDirty_ = false;
        saveSettings(settings_);
    }
}

}
