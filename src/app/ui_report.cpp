#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/problem_report.hpp"
#include "core/recovery.hpp"
#include "media/video_decoder.hpp"
#include "platform/platform.hpp"

#include <glad/gl.h>
#include <imgui.h>

#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

const ImVec4 kErrorColor(0.95f, 0.38f, 0.36f, 1.0f);
const ImVec4 kWarningColor(1.00f, 0.76f, 0.32f, 1.0f);

std::string envText(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? std::string(value) : std::string();
}

std::string homeDirectory() {
#ifdef _WIN32
    return envText("USERPROFILE");
#else
    return envText("HOME");
#endif
}

std::string userName() {
#ifdef _WIN32
    return envText("USERNAME");
#else
    std::string name = envText("USER");
    if (name.empty()) {
        name = envText("LOGNAME");
    }
    return name;
#endif
}

std::string glText(GLenum name) {
    const GLubyte* text = glGetString(name);
    return text != nullptr ? std::string(reinterpret_cast<const char*>(text)) : std::string();
}

std::string gigabytes(unsigned long long bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return text;
}

std::string systemName(const platform::SystemInfo& info) {
    std::string name = info.os;
    if (!info.osVersion.empty()) {
        name += " " + info.osVersion;
    }
    if (!info.architecture.empty()) {
        name += " " + info.architecture;
    }
    return name;
}

const char* factLabel(const std::string& name) {
    if (name == "System") {
        return tr("System");
    }
    if (name == "Processor") {
        return tr("Processor");
    }
    if (name == "Memory") {
        return tr("Memory");
    }
    if (name == "Graphics") {
        return tr("Graphics");
    }
    if (name == "Graphics vendor") {
        return tr("Graphics vendor");
    }
    if (name == "Video (FFmpeg)") {
        return tr("Video (FFmpeg)");
    }
    if (name == "Audio source") {
        return tr("Audio source");
    }
    if (name == "Program memory") {
        return tr("Program memory");
    }
    if (name == "Language") {
        return tr("Language");
    }
    if (name == "Data folder") {
        return tr("Data folder");
    }
    return name.c_str();
}

std::string nowText() {
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
#ifdef _WIN32
    localtime_s(&parts, &now);
#else
    localtime_r(&now, &parts);
#endif
    char text[32];
    std::snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d:%02d", parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec);
    return text;
}

}

std::vector<std::pair<std::string, std::string>> App::reportFacts() {
    const platform::SystemInfo info = platform::systemInfo();
    std::vector<std::pair<std::string, std::string>> facts;
    facts.push_back({"System", systemName(info)});
    facts.push_back({"Processor", info.cpuName.empty() ? std::to_string(info.logicalCores) + " cores" : info.cpuName + ", " + std::to_string(info.logicalCores) + " cores"});
    facts.push_back({"Memory", info.memoryBytes > 0 ? gigabytes(info.memoryBytes) : std::string()});
    facts.push_back({"Graphics", glText(GL_RENDERER)});
    facts.push_back({"Graphics vendor", glText(GL_VENDOR)});
    facts.push_back({"OpenGL", glText(GL_VERSION)});
    const VideoSupport video = videoSupport();
    std::string videoText = !video.compiled ? std::string("not in this build") : video.loaded ? "loaded from " + video.loadedFrom : "not loaded";
    if (!video.loaded && !video.problem.empty()) {
        videoText += ": " + video.problem;
    }
    facts.push_back({"Video (FFmpeg)", videoText});
    facts.push_back({"Audio source", audioSourceLabel()});
    facts.push_back({"Program memory", gigabytes(platform::processMemoryBytes())});
    facts.push_back({"Language", settings_.language});
    facts.push_back({"Data folder", userDataDir()});
    return facts;
}

std::string App::reportSystemLine() {
    const platform::SystemInfo info = platform::systemInfo();
    std::string line = systemName(info);
    const std::string renderer = glText(GL_RENDERER);
    if (!renderer.empty()) {
        line += ", " + renderer;
    }
    return report::anonymize(line, homeDirectory(), userName());
}

void App::refreshReportLog(bool force) {
    const double now = ImGui::GetTime();
    if (!force && reportLogReadAt_ >= 0.0 && now - reportLogReadAt_ < 2.0) {
        return;
    }
    reportLogReadAt_ = now;
    std::string text;
    readWholeFile(fs::path(userDataDir()) / "nyrexvj.log", text);
    reportLogText_ = std::move(text);
    const report::LogCounts counts = report::countProblems(reportLogText_);
    reportErrors_ = counts.errors;
    reportWarnings_ = counts.warnings;
    reportProblems_ = report::problemLines(reportLogText_);
    reportFactsCache_ = reportFacts();
}

bool App::createProblemReport() {
    refreshReportLog(true);
    report::Input input;
    input.version = NYREXVJ_VERSION;
    input.build = NYREXVJ_BUILD_NUMBER;
    input.createdAt = nowText();
    input.facts = reportFacts();
    input.currentLog = reportLogText_;
    readWholeFile(previousLogPath(fs::path(userDataDir())), input.previousLog);
    input.previousCrashed = previous_.crashed;
    input.crashReport = previous_.crashReport;
    input.note = reportNote_;
    input.homeDir = homeDirectory();
    input.userName = userName();
    reportText_ = report::build(input);
    const fs::path folder = fs::path(userDataDir()) / "reports";
    std::error_code ec;
    fs::create_directories(folder, ec);
    const fs::path file = folder / report::fileName(std::time(nullptr));
    if (!writeFileAtomic(file, reportText_)) {
        reportError_ = tr("The report file could not be written.");
        reportPath_.clear();
        return false;
    }
    reportError_.clear();
    reportPath_ = file.string();
    logLine("Problem report written to " + reportPath_);
    return true;
}

void App::drawReportPage() {
    refreshReportLog(false);

    if (ui::section(tr("This computer"))) {
        if (ImGui::BeginTable("##reportFacts", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthFixed, ui::px(160.0f));
            ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", tr("Version"));
            ImGui::TableNextColumn();
            if (NYREXVJ_BUILD_NUMBER > 0) {
                ImGui::Text("%s (%s %d)", NYREXVJ_VERSION, tr("build"), NYREXVJ_BUILD_NUMBER);
            } else {
                ImGui::TextUnformatted(NYREXVJ_VERSION);
            }
            for (const auto& [name, value] : reportFactsCache_) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", factLabel(name));
                ImGui::TableNextColumn();
                const std::string shown = report::anonymize(value, homeDirectory(), userName());
                ImGui::TextWrapped("%s", shown.empty() ? "-" : shown.c_str());
            }
            ImGui::EndTable();
        }
    }

    if (ui::section(tr("Problems"))) {
        if (previous_.crashed) {
            ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
            ImGui::TextWrapped("%s", tr("The last session ended with a crash. Its crash report goes into the report."));
            ImGui::PopStyleColor();
        }
        ImGui::Text("%s: %d %s, %d %s", tr("This session"), reportErrors_, tr("errors"), reportWarnings_, tr("warnings"));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Refresh", "reportRefresh"))) {
            refreshReportLog(true);
        }
        ImGui::BeginChild("##reportProblems", ImVec2(0.0f, ui::px(170.0f)), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
        if (reportProblems_.empty()) {
            ImGui::TextDisabled("%s", tr("No errors or warnings in the log so far."));
        }
        for (const std::string& line : reportProblems_) {
            ImGui::PushStyleColor(ImGuiCol_Text, report::isErrorLine(line) ? kErrorColor : kWarningColor);
            ImGui::TextUnformatted(line.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
        if (ImGui::Button(trId("Open log file", "reportOpenLog"))) {
            platform::revealFile((fs::path(userDataDir()) / "nyrexvj.log").string());
        }
    }

    if (ui::section(tr("Report for GitHub"))) {
        ImGui::TextWrapped("%s", tr("Collects the system details, the errors, a crash of the last session and the end of the log into one text file. Your user name and home folder are replaced and keys are hidden. Read the file before you upload it."));
        ImGui::Spacing();
        ImGui::TextUnformatted(tr("What happened (optional)"));
        ImGui::InputTextMultiline("##reportNote", reportNote_, sizeof(reportNote_), ImVec2(-FLT_MIN, ui::px(70.0f)));
        if (ImGui::Button(trId("Create report file", "reportCreate"))) {
            if (createProblemReport()) {
                toast(tr("Report file created"));
            }
        }
        if (!reportError_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
            ImGui::TextWrapped("%s", reportError_.c_str());
            ImGui::PopStyleColor();
        }
        if (!reportPath_.empty()) {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", report::anonymize(reportPath_, homeDirectory(), userName()).c_str());
            if (ImGui::Button(trId("Show file", "reportShow"))) {
                platform::revealFile(reportPath_);
            }
            ImGui::SameLine();
            if (ImGui::Button(trId("Copy text", "reportCopy"))) {
                ImGui::SetClipboardText(reportText_.c_str());
                toast(tr("Report copied"));
            }
            ImGui::SameLine();
            if (ImGui::Button(trId("Report on GitHub", "reportGithub"))) {
                platform::revealFile(reportPath_);
                platform::openUrl(report::issueUrl(ui::kRepoUrl, NYREXVJ_VERSION, reportSystemLine(), ""));
            }
            ImGui::SetItemTooltip("%s", tr("Opens a new bug report on GitHub with the version and system filled in, and shows the report file. Drag the file into the issue."));
        }
    }
}

}
