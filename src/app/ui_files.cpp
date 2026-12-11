#include "app/app.hpp"

#include "platform/platform.hpp"
#include "app/ui_common.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <cstdio>
#include <string>

namespace nvj {

bool App::browseButton(const char* id, char* buffer, size_t size, platform::PickKind kind, const char* filterName, const char* patterns) {
    const std::string key = id;
    auto running = picks_.find(key);
    bool changed = false;
    if (running != picks_.end() && running->second.valid() && running->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const std::string chosen = running->second.get();
        picks_.erase(running);
        running = picks_.end();
        if (!chosen.empty() && chosen.size() < size) {
            std::snprintf(buffer, size, "%s", chosen.c_str());
            changed = true;
        }
    }
    const bool busy = running != picks_.end();
    ImGui::PushID(id);
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(busy ? "...##busy" : "...")) {
        const std::string title = kind == platform::PickKind::Folder ? std::string(tr("Choose a folder")) : (kind == platform::PickKind::SaveFile ? std::string(tr("Save as")) : std::string(tr("Choose a file")));
        const std::string name = filterName != nullptr ? filterName : "";
        const std::string wanted = patterns != nullptr ? patterns : "";
        const std::string start = buffer;
        picks_[key] = std::async(std::launch::async, [kind, title, name, wanted, start]() { return platform::pickPath(kind, title, name, wanted, start); });
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", busy ? tr("The file window is open") : tr("Opens the normal file window of the system. The picture keeps running while it is open."));
    ImGui::PopID();
    return changed;
}

bool App::drawFolderList(const char* id, std::vector<std::string>& folders, char* buffer, size_t size) {
    bool changed = false;
    ImGui::PushID(id);
    int remove = -1;
    for (size_t i = 0; i < folders.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton("x")) {
            remove = static_cast<int>(i);
        }
        ImGui::SetItemTooltip("%s", tr("Remove this folder from the list. The folder itself stays."));
        ImGui::SameLine();
        ImGui::TextUnformatted(folders[i].c_str());
        ImGui::PopID();
    }
    if (remove >= 0) {
        folders.erase(folders.begin() + remove);
        changed = true;
    }
    if (folders.size() < 8) {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputTextWithHint("##folderPath", tr("Path of a folder"), buffer, size);
        ImGui::SameLine();
        browseButton("folderBrowse", buffer, size, platform::PickKind::Folder, nullptr, nullptr);
        ImGui::SameLine();
        std::error_code ec;
        const std::string wanted = buffer;
        const bool valid = !wanted.empty() && std::filesystem::is_directory(pathFromUtf8(wanted), ec) && std::find(folders.begin(), folders.end(), wanted) == folders.end();
        ImGui::BeginDisabled(!valid);
        if (ImGui::SmallButton(tr("Add"))) {
            folders.push_back(wanted);
            buffer[0] = '\0';
            changed = true;
        }
        ImGui::EndDisabled();
    } else {
        ImGui::TextDisabled("%s", tr("Up to 8 folders"));
    }
    ImGui::PopID();
    return changed;
}

}
