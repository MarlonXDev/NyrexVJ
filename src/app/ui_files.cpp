#include "app/app.hpp"

#include "platform/platform.hpp"

#include <chrono>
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

}
