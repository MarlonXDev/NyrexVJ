#include "app/app.hpp"

#include "app/ui_common.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <ctime>
#include <string>
#include <utility>

namespace nvj {

namespace {

constexpr size_t kKeptNotices = 20;
constexpr double kToastSeconds = 4.0;

std::string clockNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[16];
    std::strftime(text, sizeof(text), "%H:%M:%S", &local);
    return text;
}

}

void App::keepNotice(const std::string& message, bool warning) {
    if (message.empty()) {
        return;
    }
    if (!notices_.empty() && notices_.front().text == message && notices_.front().warning == warning) {
        notices_.front().clock = clockNow();
        return;
    }
    notices_.push_front(Notice{clockNow(), message, warning});
    if (notices_.size() > kKeptNotices) {
        notices_.resize(kKeptNotices);
    }
}

void App::toast(const std::string& message) {
    toastText_ = message;
    toastUntil_ = ImGui::GetTime() + kToastSeconds;
    keepNotice(message, false);
}

void App::warn(const std::string& message, const char* topic) {
    if (message.empty()) {
        return;
    }
    warningText_ = message;
    warningTopic_ = topic;
    toastText_.clear();
    keepNotice(message, true);
}

void App::warningOver(const char* topic, const std::string& message) {
    if (!warningText_.empty() && warningTopic_ == topic) {
        warningText_.clear();
    }
    toast(message);
}

void App::drawNoticeInMenuBar() {
    const bool passing = !toastText_.empty() && ImGui::GetTime() < toastUntil_;
    if (!passing && warningText_.empty()) {
        return;
    }
    const bool warning = !passing;
    const std::string& text = passing ? toastText_ : warningText_;
    const float height = ImGui::GetFrameHeight();
    const float closeWidth = warning ? height : 0.0f;
    const float room = ImGui::GetWindowWidth() - ImGui::GetCursorPosX() - closeWidth - ui::px(8.0f);
    if (room < ui::px(40.0f)) {
        return;
    }
    const std::string line = text.substr(0, text.find('\n'));
    const float width = std::min(room, ImGui::CalcTextSize(line.c_str()).x + ui::px(4.0f));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##notice", ImVec2(width, height))) {
        messagesOpen_ = true;
        ImGui::SetWindowFocus("###messagesWindow");
    }
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImGui::SetItemTooltip("%s\n%s", text.c_str(), tr("Click to see the last messages"));
    const ImVec4 color = warning ? ui::kWarn : ImGui::GetStyleColorVec4(hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    const float textTop = origin.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), ImVec2(origin.x, textTop), ImVec2(origin.x + width, textTop + ImGui::GetTextLineHeight()), origin.x + width, line.c_str(), nullptr, nullptr);
    ImGui::PopStyleColor();
    if (warning) {
        if (ImGui::MenuItem("x##closeNotice")) {
            warningText_.clear();
        }
        ImGui::SetItemTooltip("%s", tr("Close"));
    }
}

void App::drawMessagesWindow() {
    if (!messagesOpen_) {
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ui::setNextWindowSize(ImVec2(560.0f, 320.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - ui::px(16.0f), viewport->WorkPos.y + ui::px(16.0f)), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
    if (!ui::beginTool(trId("Messages", "messagesWindow"), &messagesOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::BeginDisabled(notices_.empty());
    if (ImGui::SmallButton(trId("Clear list", "messagesClear"))) {
        notices_.clear();
        warningText_.clear();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", tr("The last 20 messages. Everything older is in the log file."));
    ImGui::Separator();
    ImGui::BeginChild("##messagesList");
    if (notices_.empty()) {
        ImGui::TextDisabled("%s", tr("No messages yet"));
    }
    const float column = ImGui::CalcTextSize("00:00:00").x + ui::px(12.0f);
    for (size_t i = 0; i < notices_.size(); ++i) {
        const Notice& notice = notices_[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::TextDisabled("%s", notice.clock.c_str());
        ImGui::SameLine(column);
        if (notice.warning) {
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kWarn);
        }
        ImGui::TextWrapped("%s", notice.text.c_str());
        if (notice.warning) {
            ImGui::PopStyleColor();
        }
        if (ImGui::IsItemClicked()) {
            ImGui::SetClipboardText(notice.text.c_str());
            toast(tr("Copied"));
            ImGui::PopID();
            break;
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::End();
}

void App::ask(Question question) {
    question_ = std::move(question);
    questionAsked_ = true;
}

void App::drawQuestion() {
    if (questionAsked_) {
        ImGui::OpenPopup("##question");
        questionAsked_ = false;
        questionOpen_ = true;
    }
    if (!questionOpen_) {
        return;
    }
    const float base = ImGui::GetFontSize();
    const float width = std::min(base * 30.0f, ImGui::GetMainViewport()->WorkSize.x * 0.9f);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, FLT_MAX));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(base * 1.2f, base));
    const bool shown = ImGui::BeginPopupModal("##question", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    if (!shown) {
        questionOpen_ = false;
        question_ = Question{};
        return;
    }
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
    ImGui::TextWrapped("%s", question_.title.c_str());
    ImGui::PopFont();
    ImGui::Spacing();
    ImGui::TextWrapped("%s", question_.text.c_str());
    ImGui::Spacing();
    ImGui::Spacing();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const ImVec2 size((ImGui::GetContentRegionAvail().x - gap) * 0.5f, std::ceil(base * 2.0f));
    const bool settled = !ImGui::IsWindowAppearing();
    const bool enter = settled && !ImGui::GetIO().NavVisible && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
    const bool accepted = ui::accentButton((question_.yes + "###questionYes").c_str(), true, size) || enter;
    ImGui::SameLine();
    const bool refused = ImGui::Button(((question_.no.empty() ? std::string(tr("Cancel")) : question_.no) + "###questionNo").c_str(), size) || (settled && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    if (accepted || refused) {
        const std::function<void()> action = accepted ? question_.onYes : std::function<void()>();
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        questionOpen_ = false;
        question_ = Question{};
        if (action) {
            action();
        }
        return;
    }
    ImGui::EndPopup();
}

bool App::liveWorkRunning() const {
    return outputs_.anyOpen() || recorder_.active() || streamOut_.active();
}

std::string App::liveWorkText() const {
    std::string text;
    const auto add = [&text](const char* part) { text += (text.empty() ? "" : ", ") + std::string(part); };
    if (outputs_.anyOpen()) {
        add(tr("Output open"));
    }
    if (streamOut_.active()) {
        add(tr("Stream"));
    }
    if (recorder_.active()) {
        add(tr("Recording"));
    }
    return text;
}

void App::requestCloseOutputs() {
    if (!outputs_.anyOpen()) {
        return;
    }
    ask({tr("Close all output windows?"), tr("The audience no longer sees a picture until you open them again."), tr("Close all"), [this]() {
             outputs_.closeAll();
             toast(tr("All output windows closed"));
         }, std::string()});
}

void App::requestUpdateRestart() {
    if (liveWorkRunning()) {
        installUpdateWhenClosing();
        return;
    }
    std::string text = tr("The show is kept for the next start.");
    if (creatorUnsaved()) {
        text += std::string("\n") + tr("The Clip Creator has a scene that is not saved.");
    }
    if (shaderEditor_.open && shaderEditor_.model.dirty()) {
        text += std::string("\n") + tr("The shader editor has changes that are not saved.");
    }
    ask({tr("Restart NyrexVJ now?"), text, tr("Restart now"), [this]() {
             if (liveWorkRunning()) {
                 installUpdateWhenClosing();
                 return;
             }
             restart_ = true;
             glfwSetWindowShouldClose(window_, GLFW_TRUE);
         }, std::string()});
}

void App::installUpdateWhenClosing() {
    updateCardCollapsed_ = true;
    toast(tr("The new version starts the next time you open NyrexVJ."));
}

void App::requestCancelRecording() {
    ask({tr("Delete this recording?"), tr("Stops the recording and deletes the file."), tr("Delete"), [this]() {
             if (recorder_.active()) {
                 cancelRecording();
             }
         }, tr("Keep recording")});
}

}
