#include "app/app.hpp"
#include "app/stream_question.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/ndi_runtime.hpp"
#include "core/ndi_sender.hpp"
#include "core/stream_output.hpp"
#include "core/stream_retry.hpp"
#include "core/utf.hpp"
#include "media/sdi_probe.hpp"
#include "media/video_recorder.hpp"
#include "platform/platform.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);

struct OutSize {
    int width;
    int height;
    const char* label;
};

constexpr OutSize kOutSizes[] = {
    {640, 360, "640 x 360"},
    {854, 480, "854 x 480"},
    {1280, 720, "1280 x 720"},
    {1920, 1080, "1920 x 1080"},
};

constexpr int kOutRates[] = {24, 25, 30, 50, 60};
constexpr int kSoundRates[] = {128, 160, 192, 256, 320};
constexpr int kKeyframeChoices[] = {0, 500, 1000, 2000, 4000};
constexpr double kQuietAfterSeconds = 3.0;
constexpr double kSteadySeconds = streamout::RetryRules().liveSeconds;
constexpr const char* kStreamTopic = "stream";
constexpr const char* kVrchatProgram = "vrchat.exe";

const char* profileName(int profile) {
    switch (profile) {
    case 0:
        return "Low latency";
    case 2:
        return "Smooth";
    default:
        return "Balanced";
    }
}

std::string bytesText(uint64_t bytes) {
    char text[48];
    const double value = static_cast<double>(bytes);
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.2f GB", value / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        std::snprintf(text, sizeof(text), "%.1f MB", value / (1024.0 * 1024.0));
    } else {
        std::snprintf(text, sizeof(text), "%.0f KB", value / 1024.0);
    }
    return text;
}

std::string retryText(double retryInSeconds) {
    if (retryInSeconds <= 0.05) {
        return tr("Connecting...");
    }
    char text[160];
    std::snprintf(text, sizeof(text), "%s %.0f s", tr("Connection failed, trying again in"), retryInSeconds);
    return text;
}

std::string linkText(LinkState link, double retryInSeconds, bool goesOn) {
    switch (link) {
    case LinkState::Connected:
        return tr("Sending");
    case LinkState::Waiting:
        return tr("Waiting for a receiver to connect...");
    case LinkState::Retrying:
        return retryText(retryInSeconds);
    case LinkState::Connecting:
        return tr("Connecting...");
    case LinkState::Refused:
        return goesOn ? std::string(tr("Refused")) + ". " + retryText(retryInSeconds) : std::string(tr("Refused"));
    default:
        return tr("Stopped");
    }
}

std::string linkText(const RecordStatus& status) {
    const bool goesOn = std::any_of(status.targets.begin(), status.targets.end(), [](const StreamTargetStatus& target) { return !target.ending; });
    return linkText(status.link, status.retryInSeconds, goesOn);
}

std::string rateText(double kilobits) {
    char text[48];
    if (kilobits >= 1000.0) {
        std::snprintf(text, sizeof(text), "%.1f Mbit/s", kilobits / 1000.0);
    } else {
        std::snprintf(text, sizeof(text), "%.0f kbit/s", kilobits);
    }
    return text;
}

size_t sendingTargets(const RecordStatus& status) {
    return static_cast<size_t>(std::count_if(status.targets.begin(), status.targets.end(), [](const StreamTargetStatus& target) { return target.link == LinkState::Connected; }));
}

std::string networkText(const RecordStatus& status) {
    std::string text = std::string(tr("Network")) + ": " + linkText(status);
    if (status.targets.size() > 1) {
        text += " " + std::to_string(sendingTargets(status)) + "/" + std::to_string(status.targets.size());
    }
    return text;
}

struct LinkNews {
    std::string refusal;
    std::string logged;
    bool settled = false;
};

LinkNews readLinks(const std::vector<StreamTargetStatus>& targets, std::array<LinkState, streamout::kMaxTargets>& seen) {
    LinkNews news;
    bool refused = false;
    for (const StreamTargetStatus& target : targets) {
        LinkState& last = seen[static_cast<size_t>(std::clamp(target.slot, 0, streamout::kMaxTargets - 1))];
        const bool steady = target.link == LinkState::Connected && target.connectedSeconds >= kSteadySeconds;
        if (target.link == LinkState::Connected && !steady && last == LinkState::Refused) {
            refused = true;
            continue;
        }
        const bool stopped = target.link == LinkState::Refused && target.ending;
        const LinkState now = stopped ? LinkState::Off : target.link;
        if (target.link == LinkState::Refused && now != last) {
            news.refusal = target.name + ": " + (stopped ? std::string(tr("Stopped")) + ". " : std::string()) + trMessage(target.lastError);
            news.logged = target.display + (stopped ? " stopped: " : " is refused, trying again: ") + target.lastError;
        }
        refused = refused || target.link == LinkState::Refused;
        news.settled = news.settled || steady;
        last = now;
    }
    news.settled = news.settled && !refused;
    return news;
}

std::string keyframeText(int millis) {
    if (millis <= 0) {
        return tr("Automatic");
    }
    char text[24];
    std::snprintf(text, sizeof(text), "%g s", static_cast<double>(millis) / 1000.0);
    return text;
}

const ImVec4& linkColor(LinkState link) {
    return link == LinkState::Connected ? kGood : (link == LinkState::Refused ? kBad : kWarn);
}

template <size_t N>
void fillText(std::array<char, N>& buffer, const std::string& text) {
    std::snprintf(buffer.data(), buffer.size(), "%s", text.c_str());
}

int soundRoute(const std::string& id) {
    const int route = audioRouteFromName(id);
    return id == audioRouteName(route) ? route : -1;
}

bool hearsWholePc(const AudioSystem& input) {
    const std::string& selected = input.selected();
    const ProgramSource program = programSourceFromId(selected);
    if (program.valid()) {
        return program.everythingElse && !sameProgram(program.program, kVrchatProgram);
    }
    const std::vector<AudioDevice>& devices = input.devices();
    return std::any_of(devices.begin(), devices.end(), [&](const AudioDevice& device) { return device.id == selected && device.kind == AudioDeviceKind::System; });
}

void drawPeak(const char* id, float peak) {
    const float width = ui::px(220.0f);
    const float height = std::max(3.0f, ui::px(5.0f));
    const float decibel = peak > 0.00001f ? 20.0f * std::log10(peak) : -100.0f;
    const float share = std::clamp((decibel + 60.0f) / 60.0f, 0.0f, 1.0f);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg));
    draw->AddRectFilled(pos, ImVec2(pos.x + width * share, pos.y + height), ImGui::GetColorU32(decibel > -1.0f ? kBad : (decibel > -9.0f ? kWarn : kGood)));
    ImGui::PushID(id);
    ImGui::Dummy(ImVec2(width, height));
    ImGui::PopID();
}

}

void App::persistStreamOut(bool addresses) {
    settings_.streamOut = streamout::normalize(settings_.streamOut);
    if (!addresses) {
        saveSettings(settings_);
        return;
    }
    std::string problem;
    if (!saveSettings(settings_, &problem) && !problem.empty()) {
        warn(trMessage(problem));
    }
}

std::vector<StreamSoundChoice> App::streamSoundChoices() const {
    std::vector<StreamSoundChoice> choices = {{"", tr("Off"), false}, {"tone", tr("Test tone"), false}};
    bool mixHearsAll = false;
    bool freeShown = false;
    for (int i = 0; i < kAudioInputMax; ++i) {
        const std::string id = audioRouteName(i);
        const AudioSystem& input = audioHub_.input(i);
        const bool hearsAll = hearsWholePc(input);
        mixHearsAll = mixHearsAll || (hearsAll && (i == 0 ? settings_.audioInput1Mix : settings_.audioExtra[static_cast<size_t>(i - 1)].mix));
        const bool hidden = input.selected().empty() && id != settings_.streamOut.sound && std::exchange(freeShown, true);
        if (!hidden) {
            choices.push_back({id, std::string(audioRouteTitle(i)) + ": " + audioInputLabel(i), hearsAll});
        }
    }
    choices.push_back({audioRouteName(kAudioRouteMix), audioRouteTitle(kAudioRouteMix), mixHearsAll});
    choices.push_back({audioRouteName(kAudioRouteClips), audioRouteTitle(kAudioRouteClips), false});
    return choices;
}

StereoSource* App::streamSoundSource(const std::string& id) {
    if (id == "tone") {
        return &streamUi_.tone;
    }
    return soundRoute(id) >= 0 ? &streamUi_.tap : nullptr;
}

void App::routeStreamSound() {
    const int route = soundRoute(settings_.streamOut.sound);
    const bool tapped = route >= 0 && streamOut_.recording();
    if (tapped && !streamUi_.tapped) {
        streamUi_.tap.clear();
    }
    streamUi_.tapped = tapped;
    if (tapped) {
        audioHub_.setFeedRoute(SoundFeed::Stream, route);
    }
    audioHub_.setFeed(SoundFeed::Stream, tapped ? &streamUi_.tap : nullptr);
}

bool App::startStreamOut() {
    if (streamOut_.active()) {
        return false;
    }
    settings_.streamOut = streamout::normalize(settings_.streamOut);
    const streamout::Plan plan = streamout::planTargets(settings_.streamOut);
    if (!plan.ok()) {
        streamUi_.failed = true;
        streamUi_.note = trMessage(plan.error);
        warn(std::string(tr("Network output could not be started")) + ". " + streamUi_.note);
        return false;
    }
    const RecordSettings record = streamout::toRecordSettings(settings_.streamOut);
    int pictureWidth = 0;
    int pictureHeight = 0;
    pictureSizeFrom(settings_.streamOut.from, pictureWidth, pictureHeight);
    std::string error;
    std::string detail;
    if (!streamOut_.startNetwork(record, plan.targets, pictureWidth, pictureHeight, error, detail)) {
        streamUi_.failed = true;
        streamUi_.note = trMessage(error);
        if (!detail.empty()) {
            streamUi_.note += ": " + trMessage(detail);
        }
        warn(std::string(tr("Network output could not be started")) + ". " + streamUi_.note, kStreamTopic);
        logLine("Network output could not be started: " + error + (detail.empty() ? std::string() : " (" + detail + ")"));
        return false;
    }
    streamUi_.failed = false;
    streamUi_.note.clear();
    streamUi_.lastLink.fill(LinkState::Off);
    streamUi_.quietSeconds = 0.0;
    streamUi_.level = StereoPeaks{};
    warningOver(kStreamTopic, tr("Network output started"));
    for (const streamout::Target& target : plan.targets) {
        logLine("Network output started: " + target.display + " (" + streamout::roleName(target.role) + ")");
    }
    return true;
}

void App::stopStreamOut() {
    if (!streamOut_.active()) {
        return;
    }
    if (streamOut_.recording()) {
        streamOut_.stop(steadyNowSeconds());
    } else {
        streamOut_.cancel();
    }
}

void App::toggleStreamTarget(int slot, bool on) {
    if (slot < 0 || slot >= static_cast<int>(settings_.streamOut.targets.size())) {
        return;
    }
    settings_.streamOut.targets[static_cast<size_t>(slot)].on = on;
    persistStreamOut();
    if (!streamOut_.recording()) {
        return;
    }
    streamUi_.lastLink[static_cast<size_t>(slot)] = LinkState::Off;
    if (!on) {
        streamOut_.stopTarget(slot);
        return;
    }
    streamout::Settings single = settings_.streamOut;
    for (size_t i = 0; i < single.targets.size(); ++i) {
        single.targets[i].on = static_cast<int>(i) == slot;
    }
    const streamout::Plan plan = streamout::planTargets(single);
    if (!plan.ok() || !streamOut_.startTarget(plan.targets.front())) {
        warn(plan.error.empty() ? std::string(tr("Network output could not be started")) : trMessage(plan.error));
    }
}

void App::serviceStreamOut() {
    if (streamOut_.recording()) {
        const double dt = static_cast<double>(ImGui::GetIO().DeltaTime);
        const StereoPeaks peaks = streamOut_.takeSoundPeaks();
        const float fall = static_cast<float>(std::pow(0.05, dt));
        streamUi_.level.left = std::max(peaks.left, streamUi_.level.left * fall);
        streamUi_.level.right = std::max(peaks.right, streamUi_.level.right * fall);
        const RecordStatus now = streamOut_.status();
        if (now.connected != coverRun_.wasStreaming) {
            coverRun_.wasStreaming = now.connected;
            coverRun_.signals.push_back({now.connected ? EventKind::StreamStarted : EventKind::StreamFailed, {}});
        }
        streamUi_.quietSeconds = !now.connected || std::max(peaks.left, peaks.right) > 0.001f ? 0.0 : streamUi_.quietSeconds + dt;
        const LinkNews news = readLinks(now.targets, streamUi_.lastLink);
        if (!news.refusal.empty()) {
            warn(news.refusal, kStreamTopic);
            logLine("Network output: " + news.logged);
        } else if (news.settled && warningTopic_ == kStreamTopic && !warningText_.empty()) {
            warningOver(kStreamTopic, networkText(now));
        }
    }
    const RecordEvent event = streamOut_.service();
    if (event == RecordEvent::None) {
        return;
    }
    const RecordStatus status = streamOut_.status();
    if (event != RecordEvent::Failed || std::exchange(coverRun_.wasStreaming, false)) {
        coverRun_.signals.push_back({event == RecordEvent::Failed ? EventKind::StreamFailed : EventKind::StreamStopped, {}});
    }
    coverRun_.wasStreaming = false;
    if (event == RecordEvent::Failed) {
        streamUi_.failed = true;
        streamUi_.note = trMessage(status.error);
        if (!status.detail.empty()) {
            streamUi_.note += ": " + status.detail;
        }
        warn(std::string(tr("Network output failed")) + ". " + streamUi_.note, kStreamTopic);
        logLine("Network output failed: " + status.error + (status.detail.empty() ? std::string() : " (" + status.detail + ")"));
    } else {
        streamUi_.failed = false;
        streamUi_.note.clear();
        if (warningTopic_ == kStreamTopic) {
            warningText_.clear();
        }
        logLine("Network output stopped (" + std::to_string(status.frames) + " pictures, " + std::to_string(status.reconnects) + " reconnects)");
    }
}

void App::drawStreamOutStatusBar() {
    if (!streamOut_.active()) {
        return;
    }
    const RecordStatus status = streamOut_.status();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    double kilobits = 0.0;
    for (const StreamTargetStatus& target : status.targets) {
        kilobits += target.kilobits;
    }
    const size_t sending = sendingTargets(status);
    const std::string text = networkText(status) + (sending > 0 ? ", " + rateText(kilobits) : std::string());
    ImGui::TextColored(sending == status.targets.size() && sending > 0 ? kGood : (status.link == LinkState::Refused ? kBad : kWarn), "%s", text.c_str());
}

void App::drawStreamService(bool running) {
    streamout::Settings& stream = settings_.streamOut;
    const streamout::Service* service = streamout::findService(stream.service);
    ImGui::BeginDisabled(running);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ui::beginCombo(trId("Preset", "streamOutService"), service != nullptr ? service->label : tr("Own settings"))) {
        if (ImGui::Selectable(tr("Own settings"), service == nullptr)) {
            streamout::applyService(stream, std::string());
            persistStreamOut();
        }
        for (const streamout::Service& choice : streamout::services()) {
            if (ImGui::Selectable(choice.label, service == &choice)) {
                streamout::applyService(stream, choice.id);
                if (recordCaps_.available(RecordProfile::H264Hardware)) {
                    stream.codec = streamout::codecId(RecordProfile::H264Hardware);
                }
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    service = streamout::findService(stream.service);
    if (service != nullptr) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr(service->hint));
        ImGui::PopTextWrapPos();
    }
}

void App::drawStreamTargets(const RecordStatus& status) {
    streamout::Settings& stream = settings_.streamOut;
    if (stream.targets.empty()) {
        stream.targets.emplace_back();
    }
    const bool running = streamOut_.active();
    int removed = -1;
    int switched = -1;
    bool switchOn = false;
    bool changed = false;
    for (size_t i = 0; i < stream.targets.size(); ++i) {
        const int slot = static_cast<int>(i);
        streamout::TargetEntry& entry = stream.targets[i];
        StreamTargetEdit& edit = streamUi_.edits[i];
        const StreamTargetStatus* live = nullptr;
        for (const StreamTargetStatus& target : status.targets) {
            live = running && target.slot == slot ? &target : live;
        }
        if (!edit.typing) {
            fillText(edit.name, entry.name);
            fillText(edit.key, entry.key);
            if (edit.problem.empty()) {
                fillText(edit.url, entry.url);
            }
        }
        ImGui::PushID(slot);
        bool on = entry.on;
        ImGui::BeginDisabled(status.state == RecordState::Starting);
        if (ImGui::Checkbox("##on", &on)) {
            switched = slot;
            switchOn = on;
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Sends to this target. You can switch it while the output runs, the other targets go on."));
        const bool refused = live != nullptr && (live->link == LinkState::Refused || streamUi_.lastLink[i] == LinkState::Refused);
        ImGui::BeginDisabled(live != nullptr && !refused);
        bool typing = false;
        bool committed = false;
        const auto field = [&](const char* label, const char* hint, char* buffer, size_t size, ImGuiInputTextFlags flags) {
            const bool entered = ImGui::InputTextWithHint(label, hint, buffer, size, flags | ImGuiInputTextFlags_EnterReturnsTrue);
            const bool done = entered || ImGui::IsItemDeactivatedAfterEdit();
            typing = typing || (ImGui::IsItemActive() && !done);
            committed = committed || done;
        };
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(120.0f));
        field("##name", tr("Name"), edit.name.data(), edit.name.size(), 0);
        ImGui::SameLine();
        const bool removable = stream.targets.size() > 1;
        const float removeWidth = removable ? ImGui::CalcTextSize(tr("Remove")).x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x : 0.0f;
        ImGui::SetNextItemWidth(std::max(ui::px(140.0f), ImGui::GetContentRegionAvail().x - removeWidth));
        field("##url", tr("Address"), edit.url.data(), edit.url.size(), stream::maskUrl(edit.url.data()) != edit.url.data() ? ImGuiInputTextFlags_Password : 0);
        ImGui::SetItemTooltip("%s", tr("Examples: rtmp://server/live with a stream key, srt://receiver:9000 (NyrexVJ connects to the receiver), srt://:9000?mode=listener (a receiver connects to NyrexVJ), rtsp://server:8554/live (NyrexVJ publishes to an RTSP server)"));
        if (removable) {
            ui::sameLineIfRoom(ui::buttonWidth(tr("Remove")));
            ImGui::BeginDisabled(running);
            if (ImGui::Button(tr("Remove"))) {
                removed = slot;
            }
            ImGui::EndDisabled();
        }
        const stream::ParseResult parsed = stream::parseOutputUrl(entry.url);
        const bool rtmp = parsed.ok && stream::isRtmp(parsed.url.scheme);
        const float indent = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
        ImGui::Indent(indent);
        if (rtmp) {
            ImGui::SetNextItemWidth(ui::px(300.0f));
            field("##key", tr("Stream key"), edit.key.data(), edit.key.size(), edit.showKey ? 0 : ImGuiInputTextFlags_Password);
            ImGui::SetItemTooltip("%s", tr("The stream key is saved apart from the settings and never written into logs or reports."));
            ui::sameLineIfRoom(ui::buttonWidth(edit.showKey ? trId("Hide", "showKey") : trId("Show", "showKey")));
            if (ImGui::SmallButton(edit.showKey ? trId("Hide", "showKey") : trId("Show", "showKey"))) {
                edit.showKey = !edit.showKey;
            }
        }
        ImGui::EndDisabled();
        edit.typing = typing && !committed;
        bool corrected = false;
        if (committed) {
            const std::string key = rtmp || !entry.key.empty() ? std::string(edit.key.data()) : std::string();
            streamout::TargetEntry next = entry;
            next.name = edit.name.data();
            streamout::enterAddress(next, edit.url.data(), key);
            const stream::ParseResult check = stream::parseOutputUrl(next.url);
            edit.problem = next.url.empty() || check.ok ? std::string() : check.error;
            if (!edit.problem.empty()) {
                next.url = entry.url;
                next.key = key;
            }
            corrected = refused && (next.url != entry.url || next.key != entry.key);
            entry = next;
            changed = true;
        }
        const streamout::Check check = streamout::checkTarget(entry.url, stream::profileFromInt(stream.profile), entry.key);
        if (corrected && check.ok) {
            switched = slot;
            switchOn = true;
        }
        ImGui::PushTextWrapPos(0.0f);
        if (!edit.problem.empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(edit.problem).c_str());
        } else if (!entry.url.empty() && !check.ok) {
            ImGui::TextColored(kWarn, "%s", trMessage(check.error).c_str());
        } else if (check.ok && live == nullptr) {
            ImGui::TextDisabled("%s", tr(streamout::roleLabel(check.target.role)));
            if (check.target.opensPort && parsed.ok && stream::listenerScope(parsed.url) != stream::ListenScope::Loopback) {
                ImGui::TextColored(kWarn, "%s %d. %s", tr("This opens port"), parsed.url.port, tr("Anyone who can reach this computer on that port can connect and receive the picture. Name the address of one network card, use a passphrase and allow the port in your firewall on purpose."));
            }
        }
        ImGui::PopTextWrapPos();
        if (live != nullptr) {
            ImGui::TextColored(linkColor(live->link), "%s", linkText(live->link, live->retryInSeconds, !live->ending).c_str());
            if (live->link == LinkState::Connected) {
                ImGui::SameLine();
                ImGui::Text("%s", rateText(live->kilobits).c_str());
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s: %llu  %s: %llu", tr("Dropped frames"), static_cast<unsigned long long>(live->framesDropped), tr("Reconnects"), static_cast<unsigned long long>(live->reconnects));
            if (live->link == LinkState::Refused) {
                ui::sameLineIfRoom(ui::buttonWidth(tr("Try again")));
                if (ImGui::SmallButton(tr("Try again"))) {
                    switched = slot;
                    switchOn = true;
                }
            }
            if (!live->lastError.empty() && live->link != LinkState::Connected) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(live->link == LinkState::Refused ? kBad : kWarn, "%s", trMessage(live->lastError).c_str());
                ImGui::PopTextWrapPos();
            }
        }
        ImGui::Unindent(indent);
        ImGui::PopID();
    }
    if (changed) {
        persistStreamOut(true);
    }
    if (switched >= 0) {
        toggleStreamTarget(switched, switchOn);
    }
    if (removed >= 0) {
        stream.targets.erase(stream.targets.begin() + removed);
        for (StreamTargetEdit& edit : streamUi_.edits) {
            edit = StreamTargetEdit{};
        }
        persistStreamOut();
    }
    ImGui::BeginDisabled(running || stream.targets.size() >= static_cast<size_t>(streamout::kMaxTargets));
    if (ImGui::SmallButton(trId("Add a target", "streamOutAdd"))) {
        stream.targets.emplace_back();
        persistStreamOut();
    }
    ImGui::EndDisabled();
}

void App::drawStreamPicture(bool running) {
    streamout::Settings& stream = settings_.streamOut;
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (pictureFromCombo(trId("Picture from", "streamOutFrom"), stream.from, tr("Composition"))) {
        persistStreamOut();
    }
    ImGui::BeginDisabled(running);
    char sizeLabel[40];
    std::snprintf(sizeLabel, sizeof(sizeLabel), "%d x %d", stream.width, stream.height);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ui::beginCombo(trId("Size", "streamOutSize"), sizeLabel)) {
        for (const OutSize& size : kOutSizes) {
            if (ImGui::Selectable(size.label, size.width == stream.width && size.height == stream.height)) {
                stream.width = size.width;
                stream.height = size.height;
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }
    char rateLabel[24];
    std::snprintf(rateLabel, sizeof(rateLabel), "%d", stream.fps);
    ImGui::SetNextItemWidth(ui::px(120.0f));
    if (ui::beginCombo(trId("Frame rate", "streamOutFps"), rateLabel)) {
        for (int rate : kOutRates) {
            std::snprintf(rateLabel, sizeof(rateLabel), "%d", rate);
            if (ImGui::Selectable(rateLabel, rate == stream.fps)) {
                stream.fps = rate;
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }

    RecordProfile current = RecordProfile::H264Software;
    streamout::codecProfile(stream.codec, current);
    const char* ids[streamout::kMaxCodecs] = {"h264", "h264-gpu", "hevc-gpu"};
    if (!recordCaps_.available(current)) {
        for (const char* id : ids) {
            RecordProfile mapped = RecordProfile::H264Software;
            if (streamout::codecProfile(id, mapped) && recordCaps_.available(mapped)) {
                current = mapped;
                break;
            }
        }
        stream.codec = streamout::codecId(current);
    }
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ui::beginCombo(trId("Codec", "streamOutCodec"), tr(streamout::codecLabel(streamout::codecId(current))))) {
        for (const char* id : ids) {
            RecordProfile option = RecordProfile::H264Software;
            if (!streamout::codecProfile(id, option) || !recordCaps_.available(option)) {
                continue;
            }
            if (ImGui::Selectable(tr(streamout::codecLabel(id)), option == current)) {
                stream.codec = id;
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }
    const RecordProbe& probe = recordCaps_.profiles[static_cast<size_t>(current)];
    if (!probe.encoder.empty()) {
        ImGui::SetItemTooltip("%s: %s", tr("Encoder"), probe.encoder.c_str());
    }

    const bool constant = stream.rateMode == static_cast<int>(streamout::RateMode::Constant);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ui::beginCombo(trId("Bit rate", "streamOutRateMode"), constant ? tr("Constant") : tr("By quality"))) {
        if (ImGui::Selectable(tr("Constant"), constant)) {
            stream.rateMode = static_cast<int>(streamout::RateMode::Constant);
            persistStreamOut();
        }
        if (ImGui::Selectable(tr("By quality"), !constant)) {
            stream.rateMode = static_cast<int>(streamout::RateMode::Quality);
            persistStreamOut();
        }
        ImGui::EndCombo();
    }
    if (constant) {
        ImGui::SetNextItemWidth(ui::px(120.0f));
        ui::inputInt("kbit/s##streamOutBitrate", &stream.bitrate, 100, 1000);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            persistStreamOut();
        }
        const streamout::Service* service = streamout::findService(stream.service);
        if (service != nullptr && service->maxBitrate > 0 && stream.bitrate > service->maxBitrate) {
            ImGui::TextColored(kWarn, "%s (%d kbit/s)", tr("This is more than the service takes"), service->maxBitrate);
        }
    } else {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ui::sliderInt(trId("Quality", "streamOutQuality"), &stream.quality, 0, 100, "%d");
        if (ui::editCommitted()) {
            persistStreamOut();
        }
        ImGui::TextDisabled("%s: %s", tr("About"), rateText(static_cast<double>(streamout::estimatedBitrate(stream)) / 1000.0).c_str());
    }

    if (ImGui::TreeNode(trId("Advanced", "streamOutAdvanced"))) {
        const int profile = std::clamp(stream.profile, 0, 2);
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Profile", "streamOutProfile"), tr(profileName(profile)))) {
            for (int i = 0; i < 3; ++i) {
                if (ImGui::Selectable(tr(profileName(i)), i == profile)) {
                    stream.profile = i;
                    persistStreamOut();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Low latency keeps the delay short and may drop pictures on a weak connection. Smooth waits longer and tolerates more loss."));
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Key frame every", "streamOutKeyframe"), keyframeText(stream.keyframeMillis).c_str())) {
            for (int millis : kKeyframeChoices) {
                if (ImGui::Selectable(keyframeText(millis).c_str(), millis == stream.keyframeMillis)) {
                    stream.keyframeMillis = millis;
                    persistStreamOut();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("A viewer can only start at a key frame. VRChat worlds work best with one every second."));
        if (current != RecordProfile::HevcHardware) {
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::beginCombo(trId("H.264 profile", "streamOutH264"), stream.mainProfile ? "Main" : "High")) {
                for (const bool main : {false, true}) {
                    if (ImGui::Selectable(main ? "Main" : "High", main == stream.mainProfile)) {
                        stream.mainProfile = main;
                        persistStreamOut();
                    }
                }
                ImGui::EndCombo();
            }
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Color range", "streamOutRange"), stream.fullRange ? tr("Full range") : tr("Limited range"))) {
            for (const bool full : {false, true}) {
                if (ImGui::Selectable(full ? tr("Full range") : tr("Limited range"), full == stream.fullRange)) {
                    stream.fullRange = full;
                    persistStreamOut();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Limited is the usual choice for video. Try full range when blacks look grey in the world or a DMX strip is read wrong."));
        ImGui::TreePop();
    }
    ImGui::EndDisabled();
}

void App::drawStreamSound(bool running) {
    streamout::Settings& stream = settings_.streamOut;
    const std::vector<StreamSoundChoice> choices = streamSoundChoices();
    const StreamSoundChoice* current = &choices.front();
    for (const StreamSoundChoice& choice : choices) {
        current = choice.id == stream.sound ? &choice : current;
    }
    const bool switchable = !running || !stream.sound.empty();
    ImGui::BeginDisabled(!switchable);
    ImGui::SetNextItemWidth(ui::px(260.0f));
    if (ui::beginCombo(trId("Sound", "streamOutSound"), current->label.c_str())) {
        for (const StreamSoundChoice& choice : choices) {
            if (running && choice.id.empty()) {
                continue;
            }
            if (ImGui::Selectable(choice.label.c_str(), &choice == current)) {
                stream.sound = choice.id;
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    const int route = soundRoute(stream.sound);
    if (route >= 0 && route < kAudioInputMax) {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        if (ui::beginCombo(trId("Source", "streamOutInput"), audioInputLabel(route).c_str(), ImGuiComboFlags_HeightLarge)) {
            drawAudioInputChoices(route);
            ImGui::EndCombo();
        }
        drawAudioInputState(route);
    }
    if (current->systemSound) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("The system sound holds everything this PC plays. When VRChat runs on this PC, the stream sends its own sound back as an echo."));
        ImGui::PopTextWrapPos();
    }
    if (stream.sound.empty()) {
        return;
    }
    ImGui::BeginDisabled(running);
    char label[24];
    std::snprintf(label, sizeof(label), "%d kbit/s", stream.soundBitrate);
    ImGui::SetNextItemWidth(ui::px(120.0f));
    if (ui::beginCombo("AAC##streamOutSoundRate", label)) {
        for (int rate : kSoundRates) {
            std::snprintf(label, sizeof(label), "%d kbit/s", rate);
            if (ImGui::Selectable(label, rate == stream.soundBitrate)) {
                stream.soundBitrate = rate;
                persistStreamOut();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(ui::px(260.0f));
    ui::sliderInt(trId("Sound offset", "streamOutSoundOffset"), &stream.soundOffsetMs, -2000, 2000, "%d ms");
    if (ui::editCommitted()) {
        persistStreamOut();
    }
    ImGui::SetItemTooltip("%s", tr("Plays the sound later (positive) or earlier (negative) than the picture. It can be changed while the output runs."));
    if (running) {
        drawPeak("left", streamUi_.level.left);
        drawPeak("right", streamUi_.level.right);
        if (streamUi_.quietSeconds > kQuietAfterSeconds) {
            ImGui::TextColored(kWarn, "%s", tr("No signal"));
        }
    }
}

void App::drawStreamStatus(const RecordStatus& status) {
    if (streamOut_.active()) {
        ImGui::TextDisabled("%s: %llu | %s: %s | %s: %s", tr("Pictures"), static_cast<unsigned long long>(status.frames), tr("Sent"), bytesText(status.bytes).c_str(), tr("Encoder"), status.encoder.c_str());
        const uint64_t skipped = status.framesStale + status.droppedPool + status.droppedReadback;
        if (skipped > 0) {
            ImGui::TextDisabled("%s: %llu", tr("Pictures not sent"), static_cast<unsigned long long>(skipped));
        }
        if (!status.audioNote.empty()) {
            ImGui::TextColored(kWarn, "%s", trMessage(status.audioNote).c_str());
        }
    }
    if (streamUi_.failed && !streamUi_.note.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kBad);
        ImGui::TextWrapped("%s", streamUi_.note.c_str());
        ImGui::PopStyleColor();
    }
}

void App::drawStreamOutControls() {
    if (!ui::section(tr("Network output (RTMP, SRT, RTSP)"))) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Sends picture and sound to a streaming service, a streaming server or another computer. It stays off until you start it."));
    ImGui::PopTextWrapPos();
    if (!recordCapsKnown_ && !recordProbe_.valid()) {
        startRecordProbe();
    }
    if (!recordCapsKnown_) {
        ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
        return;
    }
    if (!recordCaps_.ffmpegLoaded) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("FFmpeg is needed for network output and was not found."));
        ImGui::PopTextWrapPos();
        return;
    }
    if (!recordCaps_.available(RecordProfile::H264Software) && !recordCaps_.available(RecordProfile::H264Hardware) && !recordCaps_.available(RecordProfile::HevcHardware)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kWarn, "%s", tr("No video encoder works on this computer with this FFmpeg."));
        ImGui::PopTextWrapPos();
        return;
    }
    const bool running = streamOut_.active();
    const RecordStatus status = streamOut_.status();
    drawStreamService(running);
    ImGui::Spacing();
    drawStreamTargets(status);
    ImGui::Spacing();
    drawStreamPicture(running);
    ImGui::Spacing();
    drawStreamSound(running);
    ImGui::Spacing();
    if (running) {
        if (ImGui::Button(trId("Stop network output", "streamOutStop"))) {
            ask(streamEndQuestion(settings_.streamOut, [this]() { stopStreamOut(); }));
        }
    } else {
        const streamout::Plan plan = streamout::planTargets(settings_.streamOut);
        ImGui::BeginDisabled(!plan.ok());
        if (ui::accentButton(trId("Start network output", "streamOutStart"), true)) {
            startStreamOut();
        }
        ImGui::EndDisabled();
        if (!plan.ok()) {
            ImGui::SetItemTooltip("%s", trMessage(plan.error).c_str());
        }
    }
    drawStreamStatus(status);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("NyrexVJ does not run a server. An RTSP or RTMP address publishes to a server that is already running, for example MediaMTX or a streaming service."));
    ImGui::PopTextWrapPos();
}

void App::drawVideoIoStatus() {
    if (ui::section(tr("Video connections"), false)) {
        ImGui::PushTextWrapPos(0.0f);

        ImGui::TextUnformatted(tr("Network"));
        if (!recordCapsKnown_) {
            ImGui::TextDisabled("%s", tr("Checking which formats work on this computer..."));
        } else if (!recordCaps_.ffmpegLoaded) {
            ImGui::TextColored(kWarn, "%s", tr("FFmpeg not found"));
        } else if (streamOut_.active()) {
            ImGui::TextColored(streamOut_.status().link == LinkState::Connected ? kGood : kWarn, "%s", linkText(streamOut_.status()).c_str());
        } else {
            ImGui::TextDisabled("%s", tr("Ready, not started"));
        }

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("NDI"));
        const ndi::RuntimeInfo runtime = ndi::runtimeInfo();
        if (!NdiSender::available()) {
            ImGui::TextColored(kWarn, "%s", tr("NDI runtime not found"));
            ImGui::TextDisabled("%s", trMessage(NdiSender::loadError()).c_str());
        } else {
            const std::string version = runtime.version.empty() ? std::string(tr("version not reported")) : runtime.version;
            ImGui::TextDisabled("%s %s", tr("NDI runtime:"), version.c_str());
        }
        ImGui::TextDisabled("%s", tr("The NDI code was checked against a stand-in library, not against the real NDI runtime and not with a second NDI computer."));

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("SDI (Blackmagic DeckLink)"));
        if (!sdiStatus_.known()) {
            sdiStatus_.refresh(ImGui::GetTime(), 1.0, []() { return describeSdi(probeSdi()); });
        }
        const SdiStatus sdi = sdiStatus_.value();
        ImGui::TextColored(kWarn, "%s", tr(sdi.headline));
        ImGui::TextDisabled("%s", tr(sdi.detail));
        if (sdi.outputAvailable) {
            if (!sdiListed_ || ImGui::SmallButton(tr("Look for SDI devices"))) {
                sdiListed_ = sdiLookup_.refresh(ImGui::GetTime(), 0.0, []() { return listSdiDevices(); }) || sdiListed_;
                sdiLooking_ = true;
            }
            if (sdiLooking_ && !sdiLookup_.busy() && sdiLookup_.known()) {
                sdiLooking_ = false;
                sdiDevices_ = sdiLookup_.value();
                if (sdiDevice_ >= static_cast<int>(sdiDevices_.devices.size())) {
                    sdiDevice_ = -1;
                }
                if (sdiDevice_ < 0 && !sdiDevices_.devices.empty()) {
                    sdiDevice_ = 0;
                }
            }
            if (!sdiDevices_.problem.empty()) {
                ImGui::TextColored(kWarn, "%s", trMessage(sdiDevices_.problem).c_str());
            }
            const bool running = sdi_.active();
            ImGui::BeginDisabled(running);
            const char* deviceLabel = sdiDevice_ >= 0 && sdiDevice_ < static_cast<int>(sdiDevices_.devices.size()) ? sdiDevices_.devices[static_cast<size_t>(sdiDevice_)].description.c_str() : tr("No device");
            ImGui::SetNextItemWidth(260.0f);
            if (ui::beginCombo(tr("SDI device"), deviceLabel)) {
                for (size_t i = 0; i < sdiDevices_.devices.size(); ++i) {
                    if (ImGui::Selectable(sdiDevices_.devices[i].description.c_str(), static_cast<int>(i) == sdiDevice_)) {
                        sdiDevice_ = static_cast<int>(i);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetNextItemWidth(260.0f);
            if (ui::beginCombo(tr("SDI mode"), sdi::modeAt(sdiMode_).label)) {
                for (int i = 0; i < sdi::kModeCount; ++i) {
                    if (ImGui::Selectable(sdi::modeAt(i).label, i == sdiMode_)) {
                        sdiMode_ = i;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("The picture is scaled to the size of the mode when it differs. The card has to offer the mode; if it does not, the output says so and tries again every two seconds."));
            ImGui::EndDisabled();
            ImGui::SetNextItemWidth(260.0f);
            if (pictureFromCombo(trId("Picture from", "sdiFrom"), settings_.sdiFrom, tr("Composition"))) {
                saveSettings(settings_);
            }
            if (!running) {
                ImGui::BeginDisabled(sdiDevice_ < 0);
                if (ImGui::Button(tr("Start SDI output"))) {
                    sdiError_.clear();
                    if (!sdi_.start(sdiDevices_.devices[static_cast<size_t>(sdiDevice_)].name, sdiMode_, sdiError_)) {
                        logLine("SDI output could not start: " + sdiError_);
                    }
                }
                ImGui::EndDisabled();
            } else if (ImGui::Button(tr("Stop SDI output"))) {
                sdi_.stop();
            }
            if (!sdiError_.empty()) {
                ImGui::TextColored(kWarn, "%s", trParts(sdiError_).c_str());
            }
            if (running) {
                const SdiOutputStatus st = sdi_.status();
                ImGui::TextDisabled("%s: %s, %s, %s", tr("SDI"), st.device.c_str(), st.mode.c_str(), tr(sdiStateName(st.state)));
                ImGui::TextDisabled(tr("Pictures sent %llu, repeated %llu, skipped %llu, tries again %llu"), st.framesWritten, st.framesRepeated, st.framesDropped, st.reconnects);
                ImGui::TextDisabled("%s", tr("8 bit 4:2:2, Rec. 709, limited range, SDR. No sound over SDI."));
                if (st.scaled) {
                    ImGui::TextDisabled("%s", tr("The picture is scaled to the size of the mode."));
                }
                if (!st.error.empty()) {
                    ImGui::TextColored(kWarn, "%s", trParts(st.error).c_str());
                }
            }
        }
        drawWebcamOutput();
        ImGui::PopTextWrapPos();
    }
}

void App::drawWebcamOutput() {
    ImGui::Spacing();
    ImGui::TextUnformatted(tr("Virtual webcam"));
#if defined(__linux__)
    ImGui::TextDisabled("%s", tr("The output appears as a webcam in other programs. It needs the v4l2loopback module: sudo modprobe v4l2loopback video_nr=10 exclusive_caps=1"));
    const bool running = webcam_.active();
    ImGui::BeginDisabled(running);
    ImGui::SetNextItemWidth(260.0f);
    ui::inputText(tr("Webcam device"), webcamDevice_, sizeof(webcamDevice_));
    ImGui::SetNextItemWidth(260.0f);
    if (ui::beginCombo(tr("Webcam mode"), sdi::modeAt(webcamMode_).label)) {
        for (int i = 0; i < sdi::kModeCount; ++i) {
            if (sdi::modeAt(i).interlaced) {
                continue;
            }
            if (ImGui::Selectable(sdi::modeAt(i).label, i == webcamMode_)) {
                webcamMode_ = i;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(260.0f);
    if (pictureFromCombo(trId("Picture from", "webcamFrom"), settings_.webcamFrom, tr("Composition"))) {
        saveSettings(settings_);
    }
    if (!running) {
        ImGui::BeginDisabled(webcamDevice_[0] == '\0');
        if (ImGui::Button(tr("Start the virtual webcam"))) {
            webcamError_.clear();
            if (!webcam_.start(webcamDevice_, webcamMode_, webcamError_, "v4l2")) {
                logLine("The virtual webcam could not start: " + webcamError_);
            }
        }
        ImGui::EndDisabled();
    } else if (ImGui::Button(tr("Stop the virtual webcam"))) {
        webcam_.stop();
    }
    if (!webcamError_.empty()) {
        ImGui::TextColored(kWarn, "%s", trParts(webcamError_).c_str());
    }
    if (running) {
        const SdiOutputStatus st = webcam_.status();
        ImGui::TextDisabled("%s: %s, %s, %s", tr("Webcam"), st.device.c_str(), st.mode.c_str(), tr(sdiStateName(st.state)));
        ImGui::TextDisabled(tr("Pictures sent %llu, repeated %llu, skipped %llu, tries again %llu"), st.framesWritten, st.framesRepeated, st.framesDropped, st.reconnects);
        if (!st.error.empty()) {
            ImGui::TextColored(kWarn, "%s", trParts(st.error).c_str());
        }
    }
#else
    ImGui::TextDisabled("%s", tr("On Windows and macOS use the OBS Virtual Camera: send the output with Spout, Syphon or NDI into OBS and start its virtual camera."));
#endif
}

}
