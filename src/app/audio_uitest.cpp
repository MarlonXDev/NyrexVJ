#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "audio/live_sound.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"

#include <imgui_internal.h>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

AudioDevice listed(const std::string& id, const std::string& name, AudioDeviceKind kind, bool playing) {
    AudioDevice device;
    device.id = id;
    device.name = name;
    device.kind = kind;
    device.loopback = kind != AudioDeviceKind::Input;
    device.program = programSourceFromId(id).program;
    device.playing = playing;
    return device;
}

std::vector<AudioDevice> sampleDevices() {
    return {
        listed("app:vrchat.exe", "VRChat", AudioDeviceKind::Program, false),
        listed("app:chrome.exe", "Google Chrome", AudioDeviceKind::Program, true),
        listed("app:discord.exe", "Discord", AudioDeviceKind::Program, false),
        listed("out:headphones", "Headphones (Realtek Audio)", AudioDeviceKind::System, false),
        listed("in:line", "Line (DJ Mixer)", AudioDeviceKind::Input, false),
    };
}

void openSourceList() {
    ImGuiWindow* const audio = ImGui::FindWindowByName("###audio");
    if (audio == nullptr) {
        return;
    }
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* const before = std::exchange(g.CurrentWindow, audio);
    ImGui::OpenPopupEx(ImHashStr("##ComboPopup", 0, ImHashStr("##audiosource", 0, ImHashStr("audioMainSource", 0, audio->ID))));
    g.CurrentWindow = before;
}

void closeLists() {
    if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
        ImGui::ClosePopupToLevel(0, true);
    }
}

const ImGuiWindow* openList() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    return g.OpenPopupStack.Size > 0 ? g.OpenPopupStack.back().Window : nullptr;
}

}

void App::addAudioUiSteps(const std::function<void(const std::string&)>& shot) {
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [this](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) {
        ShaderEditorUiTest::Step step;
        step.act = std::move(act);
        step.frames = frames;
        step.until = std::move(until);
        step.check = std::move(check);
        interfaceTest_.steps.push_back(std::move(step));
    };
    const auto showDevices = [this]() {
        audioListAt_ = ImGui::GetTime() + 3600.0;
        for (int i = 0; i < kAudioInputMax; ++i) {
            audioHub_.input(i).setDevices(sampleDevices());
        }
        return false;
    };
    const auto picture = [&add, shot, showDevices](const std::string& name) { add([shot, name]() { shot(name); }, 1, showDevices); };
    const auto kept = std::make_shared<Settings>();

    add([this, kept]() {
        *kept = settings_;
        focusTab_ = 2;
        settings_.audioAutoGain = true;
        chooseAudioInput(0, AudioSystem::demoId());
    }, 60, nullptr, [this, record]() {
        const ImGuiWindow* audio = ImGui::FindWindowByName("###audio");
        record("audio: the Audio window is open with the demo signal", audio != nullptr && audio->Active && engine_.audio().active, audioInputLabel(0));
        record("audio: the demo signal moves the bars and the automatic gain", engine_.audio().level > 0.05f && audioHub_.mainAutoGain() > 0.0f, std::to_string(engine_.audio().level));
    });
    picture("audio-window");
    add([this]() { focusTab_ = -1; }, 4);
    const auto listIsLong = []() {
        const ImGuiWindow* list = openList();
        return list != nullptr && list->Active && list->ContentSize.y > ImGui::GetFrameHeight() * 9.0f;
    };
    add([]() { openSourceList(); }, 40, [showDevices, listIsLong]() { return showDevices() || listIsLong(); }, [record, listIsLong]() {
        const ImGuiWindow* list = openList();
        record("audio: the source list opens with programs, system sound and inputs", listIsLong(), list != nullptr ? std::to_string(list->ContentSize.y) : "closed");
    });
    picture("audio-source-list");
    add([this]() {
        closeLists();
        chooseAudioInput(0, programSourceId("Chrome.exe", false));
    }, 30, showDevices, [this, record]() {
        record("audio: a chosen program is kept with its name and shown by its description", audio_.selected() == "app:chrome.exe" && settings_.audioDevice == "app:chrome.exe" && audioInputLabel(0) == std::string(tr("Program: ")) + "Google Chrome", audioInputLabel(0));
        record("audio: opening a program never leaves the picture without an answer", audio_.opening() || audio_.waiting() || audio_.lost() || audio_.deviceActive(), audio_.error());
    });
    picture("audio-one-program");
    add([this]() { chooseAudioInput(0, programSourceId("VRChat.exe", true)); }, 30, showDevices, [this, record]() {
        record("audio: everything except a program has its own label", audioInputLabel(0) == std::string(tr("Everything except: ")) + "VRChat", audioInputLabel(0));
    });
    picture("audio-everything-except");
    add([this]() {
        settings_.streamInputEnabled = true;
        settings_.streamInputs[0] = "udp://@127.0.0.1:5999";
        chooseAudioInput(0, liveSoundId(0));
    }, 300, [this, showDevices]() { return showDevices() || (audio_.waiting() && engine_.liveInfo(LiveKind::Stream, 0).active); }, [this, record]() {
        record("audio: the sound of a stream input is kept with its name", audio_.selected() == "live:1" && settings_.audioDevice == "live:1" && audioInputLabel(0) == std::string(tr("Live source")) + ": Stream Input 1", audioInputLabel(0));
        record("audio: a stream connects for its sound without a layer that shows it", audio_.waiting() && !audio_.lost() && engine_.liveInfo(LiveKind::Stream, 0).active, liveStateName(engine_.liveInfo(LiveKind::Stream, 0).status.state));
    });
    picture("audio-live-source");
    add([]() { openSourceList(); }, 40, [showDevices, listIsLong]() { return showDevices() || listIsLong(); });
    picture("audio-source-list-live");
    add([]() { closeLists(); }, 4);
    add([this]() {
        chooseAudioInput(0, AudioSystem::demoId());
        if (ImGuiWindow* audio = ImGui::FindWindowByName("###audio")) {
            ImGui::SetScrollY(audio, 330.0f);
        }
    }, 40);
    picture("audio-window-tracking");
    add([]() {
        if (ImGuiWindow* audio = ImGui::FindWindowByName("###audio")) {
            ImGui::SetScrollY(audio, 760.0f);
        }
    }, 10);
    picture("audio-window-events");
    add([this]() { openSettings(SettingsAudio); }, 30, showDevices, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("audio: the settings page draws the same controls", window != nullptr && window->Active, window != nullptr ? "open" : "missing");
    });
    picture("audio-settings-page");
    add([this]() {
        settingsOpen_ = false;
        clipAudioOpen_ = true;
        clipAudioDevicesAt_ = -100.0;
        settings_.clipAudio = true;
        settings_.clipAudioDevice = "an-output-that-is-not-there";
    }, 400, [this]() { return !clipAudioDevices_.empty() && !clipAudio_.message().empty(); }, [this, record]() {
        record("audio: the outputs for the clip sound are listed in the background", !clipAudioDevices_.empty() && clipAudioDevices_.back().id == ClipAudioSystem::simulatedId(), std::to_string(clipAudioDevices_.size()));
        record("audio: a missing sound output says why while the picture keeps running", !clipAudio_.running() && !clipAudio_.message().empty(), clipAudio_.message());
    });
    picture("audio-clip-sound");
    add([this]() { settings_.clipAudioDevice = ClipAudioSystem::simulatedId(); }, 200, [this]() { return clipAudio_.running(); }, [this, record]() {
        record("audio: another sound output starts at once", clipAudio_.running() && clipAudio_.outputOpen() && clipAudio_.message().empty(), clipAudio_.driver().outputDescription());
    });
    add([this, kept]() {
        settingsOpen_ = false;
        clipAudioOpen_ = false;
        settings_ = *kept;
        audio_.choose("");
        audioListAt_ = 0.0;
        audioHub_.requestDevices();
        focusTab_ = -1;
        saveSettings(settings_);
    }, 20);
}

}
