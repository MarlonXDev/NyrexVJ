#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/wrapped_checkbox.hpp"
#include "core/person_mask.hpp"
#include "core/person_model.hpp"
#include "media/depth_model.hpp"
#include "platform/platform.hpp"
#include "render/person_session.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

namespace nvj {

namespace {

const ImVec4 kPersonGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kPersonWarn(1.0f, 0.65f, 0.2f, 1.0f);

const char* modeLabel(person::Mode mode) {
    switch (mode) {
    case person::Mode::Difference:
        return tr("Background difference (no model)");
    case person::Mode::Model:
        return tr("AI model (needs a one time download)");
    default:
        return tr("Off");
    }
}

const char* tierLabel(person::Tier tier) {
    switch (tier) {
    case person::Tier::Fast:
        return tr("Fast");
    case person::Tier::Fine:
        return tr("Fine");
    default:
        return tr("Balanced");
    }
}

const char* inputLabel(person::Input input) {
    switch (input) {
    case person::Input::Ndi:
        return tr("NDI");
    case person::Input::Stream:
        return tr("Stream");
    default:
        return tr("Camera");
    }
}

std::string sourceLabel(person::Input input, int slot) {
    return std::string(inputLabel(input)) + " " + std::to_string(slot + 1);
}

const char* stateLabel(person::State state) {
    switch (state) {
    case person::State::Learning:
        return tr("Learning the empty scene");
    case person::State::Running:
        return tr("Watching the scene");
    case person::State::SourceLost:
        return tr("No picture from the source");
    case person::State::Failed:
        return tr("Person detection failed");
    default:
        return tr("Waiting for the first picture");
    }
}

std::string sizeText(unsigned long long bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

std::string megabytesText(unsigned long long bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

bool percentSlider(const char* label, int& value, const char* tooltip) {
    int edit = value;
    ImGui::SetNextItemWidth(ui::px(260.0f));
    const bool changed = ui::sliderInt(label, &edit, 0, 100, "%d %%");
    if (changed) {
        value = std::clamp(edit, 0, 100);
    }
    const bool done = ui::editCommitted();
    ImGui::SetItemTooltip("%s", tooltip);
    return done;
}

}

void App::drawPersonModelBox() {
    const person::ModelInfo& info = person::modelInfo();
    const double now = ImGui::GetTime();
    personModelCheck_.refresh(now, 1.0, []() {
        ModelFileCheck check;
        check.status = static_cast<int>(person::checkModelFile(person::modelFile(), check.problem));
        return check;
    });
    const ModelFileCheck personCheck = personModelCheck_.value();
    const person::ModelStatus personModelStatus = static_cast<person::ModelStatus>(personCheck.status);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::SeparatorText(tr("AI model"));
    ImGui::TextDisabled("%s: %s", tr("Model"), info.title.c_str());
    ImGui::TextDisabled("%s: %s, %s", tr("Licence"), info.licence.c_str(), sizeText(info.sizeBytes).c_str());
    ImGui::TextDisabled("%s: %s", tr("Source"), info.downloadUrl.c_str());
    ImGui::TextDisabled("%s", tr("The model finds the main object in the picture, it was not trained only on people. It runs on the processor of this computer in its own thread and works at 160 pixels width or more, a few times per second. If the file is missing or does not work, the background difference is used instead."));
    const bool ready = personModelStatus == person::ModelStatus::Ready;
    const ModelSetupState setup = personModelSetup_ ? personModelSetup_->state() : ModelSetupState();
    const bool busy = personModelSetup_ && personModelSetup_->running();
    if (ready) {
        ImGui::TextColored(kPersonGood, "%s", tr("The model file is there and has the expected checksum."));
    } else if (personModelStatus == person::ModelStatus::Damaged) {
        ImGui::TextColored(kPersonWarn, "%s: %s", tr("The model file cannot be used"), trMessage(personCheck.problem).c_str());
    } else {
        ImGui::TextColored(kPersonWarn, "%s", tr("The model file is not on this computer yet."));
    }
    if (!ready) {
        ui::wrappedCheckbox(tr("I agree that NyrexVJ connects to github.com once to download this file"), "personModelConsent", &personModelConsent_);
        ImGui::SetItemTooltip("%s", tr("Nothing is downloaded before you agree and press the button. The file is checked against a fixed checksum before it is used. Nothing from this computer is sent."));
        ImGui::BeginDisabled(!personModelConsent_ || busy);
        if (ImGui::Button(trId("Download the model", "personModelDownload"))) {
            if (!personModelSetup_) {
                personModelSetup_ = std::make_unique<PersonModelSetup>();
            }
            personModelSetup_->start();
        }
        ImGui::EndDisabled();
        if (busy) {
            ui::sameLineIfRoom(ui::buttonWidth(trId("Cancel", "personModelCancel")));
            if (ImGui::Button(trId("Cancel", "personModelCancel"))) {
                personModelSetup_->cancel();
            }
        }
    }
    if (busy || setup.stage == ModelSetupStage::Failed || setup.stage == ModelSetupStage::Cancelled || setup.stage == ModelSetupStage::Done) {
        const float fraction = setup.total > 0 ? static_cast<float>(static_cast<double>(setup.received) / static_cast<double>(setup.total)) : 0.0f;
        if (busy) {
            ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(ui::px(260.0f), ui::px(12.0f)), "");
        }
        if (!setup.message.empty()) {
            ImGui::TextDisabled("%s", trMessage(setup.message).c_str());
        }
        if (!setup.detail.empty()) {
            ImGui::TextDisabled("%s", trMessage(setup.detail).c_str());
        }
    }
    if (ImGui::Button(trId("Show the model folder", "personModelFolder"))) {
        std::error_code ec;
        std::filesystem::create_directories(person::modelFolder(), ec);
        platform::openFolder(person::modelFolder().string());
    }
    ImGui::PopTextWrapPos();
}

void App::drawPersonSettings() {
    auto persist = [this]() { saveSettings(settings_); };

    if (ui::switchSection(tr("Person detection"), settings_.personMode != "off")) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Finds people in front of a camera, as a mask and as modulation sources. Background difference needs no model: it learns what the empty scene looks like and reports everything that differs. The AI model finds the main object in the picture. It is experimental and off by default, while it is off nothing extra runs and nothing is created."));
        ImGui::PopTextWrapPos();

        const person::Mode mode = person::modeFromName(settings_.personMode, person::Mode::Off);
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::beginCombo(trId("Person detection (experimental)", "personMode"), modeLabel(mode))) {
            for (int i = 0; i < person::kModeCount; ++i) {
                const person::Mode entry = static_cast<person::Mode>(i);
                if (ImGui::Selectable(modeLabel(entry), entry == mode)) {
                    settings_.personMode = person::modeName(entry);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Background difference compares every picture with a learned picture of the empty scene. It needs a fixed camera and nobody in the picture while it learns. It does not recognise people, it finds everything that differs from the background. No model is used, nothing is downloaded and everything runs on this computer. The AI model needs a file of about 4.4 MB that you download once, it then also works with a moving person against a changing background."));
        if (mode == person::Mode::Off) {
            return;
        }
        if (mode == person::Mode::Model) {
            drawPersonModelBox();
        }

        person::Input input = person::Input::Camera;
        int slot = 0;
        if (!person::parseInput(settings_.personInput, input, slot)) {
            input = person::Input::Camera;
            slot = 0;
        }
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::beginCombo(trId("Picture source", "personSource"), sourceLabel(input, slot).c_str())) {
            for (int kind = 0; kind < person::kInputCount; ++kind) {
                for (int s = 0; s < 4; ++s) {
                    const person::Input entry = static_cast<person::Input>(kind);
                    const bool selected = entry == input && s == slot;
                    if (ImGui::Selectable(sourceLabel(entry, s).c_str(), selected)) {
                        settings_.personInput = person::inputText(entry, s);
                        persist();
                    }
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The live input that is analysed. Choose the camera, NDI source or stream of this input in the Clip panel first. The same picture is still shown by the clips as usual."));

        const person::Tier tier = person::tierFromName(settings_.personQuality, person::Tier::Balanced);
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::beginCombo(trId("Quality", "personQuality"), tierLabel(tier))) {
            for (int i = 0; i < person::kTierCount; ++i) {
                const person::Tier entry = static_cast<person::Tier>(i);
                if (ImGui::Selectable(tierLabel(entry), entry == tier)) {
                    settings_.personQuality = person::tierName(entry);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        if (mode == person::Mode::Model) {
            ImGui::TextDisabled("%s", tr("With the AI model, Fast works like Balanced and the rate is at most 5 per second."));
        }
        ImGui::SetItemTooltip("%s", tr("The analysis works on a small copy of the picture on its own thread. Fast uses about 96 pixels width, Balanced about 160 and Fine about 256. If it cannot keep up it lowers the quality, then the rate, and switches off at the end instead of slowing the show down."));

        int rate = settings_.personRate;
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::sliderInt(trId("Analysis rate (per second)", "personRate"), &rate, person::kMinRate, person::kMaxRate)) {
            settings_.personRate = person::clampRate(rate);
        }
        if (ui::editCommitted()) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("How many pictures per second are analysed at most. Between two analyses the last mask and the last values stay as they are. A low rate saves processor time and makes the movement jumpier."));

        if (percentSlider(trId("Sensitivity", "personSensitivity"), settings_.personSensitivity, tr("Higher values find weaker differences, but also pick up more noise and shadows. Lower values need a clear difference from the background."))) {
            persist();
        }
        if (percentSlider(trId("Softness", "personSoftness"), settings_.personSoftness, tr("How soft the edge of the mask is. Higher values blur the edge, lower values keep it sharp and a little more jittery."))) {
            persist();
        }
        if (percentSlider(trId("Stability", "personStability"), settings_.personStability, tr("How strongly the mask is held between two analyses. Higher values flicker less and follow fast movement a little later."))) {
            persist();
        }

        PersonSession* session = engine_.personSession();
        const bool learnsBackground = mode == person::Mode::Difference || (session != nullptr && session->info().worker.method == "difference-fallback");
        if (learnsBackground) {
            bool robust = settings_.personRobustBackground;
            if (ImGui::Checkbox(trId("Remove ghosts and keep a person who stands still", "personRobust"), &robust)) {
                settings_.personRobustBackground = robust;
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("A shape of the mask that has no visible edge in the picture, for example the place where a person stood while the background was learned, is taken into the background after about a second and a half. A shape with a clear edge, such as a person, is never taken into the background, however long it stands still, and a moved object stays until you press Learn background now."));
        }
        if (learnsBackground && ImGui::Button(trId("Learn background now", "personLearn")) && session != nullptr) {
            session->learn();
        }
        if (learnsBackground) {
            ImGui::SetItemTooltip("%s", tr("Forgets the learned background and starts again. Leave the picture and let nobody stand in it for a few seconds. Do this after the camera, the light or the stage has changed."));
        }

        if (session == nullptr) {
            ImGui::TextDisabled("%s", tr("Waiting for the first picture"));
            return;
        }

        const PersonSessionInfo info = session->info();
        const bool good = info.state == person::State::Running;
        const bool plain = info.state == person::State::Off || info.state == person::State::Learning;
        ImGui::TextColored(good ? kPersonGood : (plain ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled) : kPersonWarn), "%s: %s", tr("State"), stateLabel(info.state));
        if (!info.note.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s: %s", tr("Why"), trMessage(info.note).c_str());
            ImGui::PopTextWrapPos();
        }
        if (!engine_.personNote().empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kPersonWarn, "%s", trMessage(engine_.personNote()).c_str());
            ImGui::PopTextWrapPos();
        }
        if (info.worker.disabled) {
            ImGui::TextColored(kPersonWarn, "%s", tr("Switched off, the analysis was too slow."));
        }
        if (info.state == person::State::Running) {
            ImGui::Text("%s: %d", tr("People found"), info.persons);
        }
        if (info.worker.completed > 0) {
            ImGui::TextDisabled("%s: %.2f ms (%s %.2f ms)", tr("Analysis time"), info.worker.averageMs, tr("budget"), info.worker.budgetMs);
            ImGui::TextDisabled("%s: %d x %d, %s, %d/s", tr("Analysis size"), info.worker.width, info.worker.height, tierLabel(info.tier), info.rate);
        }
        ImGui::TextDisabled("%s: %s", tr("Graphics memory in use for person detection"), megabytesText(info.gpuBytes).c_str());
        ImGui::PushTextWrapPos(0.0f);
        if (info.worker.method == "model") {
            ImGui::TextDisabled("%s", tr("Method: AI model U2-Net-P. It runs on this computer, nothing is sent anywhere while it runs."));
        } else if (info.worker.method == "difference-fallback") {
            ImGui::TextDisabled("%s", tr("Method: background difference, used instead of the AI model. No network, nothing is sent anywhere."));
        } else if (mode == person::Mode::Model) {
            ImGui::TextDisabled("%s", tr("Method: AI model U2-Net-P. It runs on this computer, nothing is sent anywhere while it runs."));
        } else {
            ImGui::TextDisabled("%s", tr("Method: background difference. No model, no download, no network, nothing is sent anywhere."));
        }
        ImGui::PopTextWrapPos();

        if (info.maskWidth > 0 && session->maskReady()) {
            const float width = ui::px(240.0f);
            const float aspect = session->sourceAspect() > 0.1f ? session->sourceAspect() : 1.7778f;
            ImGui::Image(ui::texId(session->texture()), ImVec2(width, width / aspect));
            ImGui::SetItemTooltip("%s", tr("The mask as it is used by the Person Key effect. White is a person, black is the background."));
        }
    }

}

void App::drawDepthSettings() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ui::switchSection(tr("Depth for effects"), settings_.depthMode == "model")) {
        depth::Estimator& estimator = depth::Estimator::instance();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The effects Depth Blur, Depth Fog, Depth Displace, Depth Mask and Depth View need to know how far away each part of the picture is. An AI model works that out from the picture itself, a few times per second, on the processor in its own thread. It is experimental and off by default."));
        ImGui::PopTextWrapPos();
        bool depthOn = settings_.depthMode == "model";
        if (ImGui::Checkbox(trId("Work out depth for the depth effects (experimental)", "depthOn"), &depthOn)) {
            settings_.depthMode = depthOn ? "model" : "off";
            persist();
            estimator.setEnabled(depthOn, settings_.depthRate);
        }
        if (depthOn) {
            ImGui::SetNextItemWidth(ui::px(200.0f));
            if (ui::sliderInt(trId("Depth pictures per second", "depthRate"), &settings_.depthRate, depth::kMinRate, depth::kMaxRate)) {
                estimator.setEnabled(true, settings_.depthRate);
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("How often a new depth picture is worked out. Between two pictures the last one stays, so moving objects lag behind a little. If the processor is too slow, the rate is lower than set."));
        }
        const depth::ModelInfo& info = depth::modelInfo();
        depthModelCheck_.refresh(ImGui::GetTime(), 1.0, []() {
            ModelFileCheck check;
            check.status = static_cast<int>(depth::checkModelFile(depth::modelFile(), check.problem));
            return check;
        });
        const ModelFileCheck depthCheck = depthModelCheck_.value();
        const std::string& problem = depthCheck.problem;
        const depth::FileStatus fileStatus = static_cast<depth::FileStatus>(depthCheck.status);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s: %s", tr("Model"), info.title.c_str());
        ImGui::TextDisabled("%s: %s, %s", tr("Licence"), info.licence.c_str(), sizeText(info.sizeBytes).c_str());
        ImGui::TextDisabled("%s: %s", tr("Source"), info.downloadUrl.c_str());
        const depth::DownloadState download = estimator.downloadState();
        const bool busy = download.stage == depth::DownloadStage::Downloading || download.stage == depth::DownloadStage::Verifying;
        if (fileStatus == depth::FileStatus::Ready) {
            ImGui::TextColored(kPersonGood, "%s", tr("The model file is there and has the expected checksum."));
        } else {
            if (fileStatus == depth::FileStatus::Damaged) {
                ImGui::TextColored(kPersonWarn, "%s: %s", tr("The model file cannot be used"), trMessage(problem).c_str());
            } else {
                ImGui::TextColored(kPersonWarn, "%s", tr("The model file is not on this computer yet."));
            }
            static bool depthConsent = false;
            ui::wrappedCheckbox(tr("I agree that NyrexVJ connects to github.com once to download this file"), "depthModelConsent", &depthConsent);
            ImGui::SetItemTooltip("%s", tr("Nothing is downloaded before you agree and press the button. The file is checked against a fixed checksum before it is used. Nothing from this computer is sent."));
            ImGui::BeginDisabled(!depthConsent || busy);
            if (ImGui::Button(trId("Download the model", "depthModelDownload"))) {
                estimator.startDownload();
            }
            ImGui::EndDisabled();
            if (busy) {
                ui::sameLineIfRoom(ui::buttonWidth(trId("Cancel", "depthModelCancel")));
                if (ImGui::Button(trId("Cancel", "depthModelCancel"))) {
                    estimator.cancelDownload();
                }
                const float fraction = download.total > 0 ? static_cast<float>(static_cast<double>(download.received) / static_cast<double>(download.total)) : 0.0f;
                ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(ui::px(260.0f), ui::px(12.0f)), "");
            }
        }
        if (!download.message.empty() && download.stage != depth::DownloadStage::Idle) {
            ImGui::TextDisabled("%s", trMessage(download.message).c_str());
        }
        if (!download.detail.empty()) {
            ImGui::TextDisabled("%s", trMessage(download.detail).c_str());
        }
        if (depthOn) {
            const depth::Status status = estimator.status();
            if (!status.error.empty()) {
                ImGui::TextColored(kPersonWarn, "%s", trMessage(status.error).c_str());
            } else if (status.runs > 0) {
                ImGui::TextDisabled("%s %.0f ms", tr("Last depth picture took"), status.lastMilliseconds);
            } else {
                ImGui::TextDisabled("%s", tr("No depth picture yet. Put a depth effect on a layer to start."));
            }
        }
        ImGui::PopTextWrapPos();
    }
}

}
