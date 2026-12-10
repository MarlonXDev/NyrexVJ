#pragma once

#include <filesystem>
#include <string>

namespace nvj {

class PluginHost;

namespace pluginpreviews {

unsigned int texture(const std::filesystem::path& png);
std::filesystem::path officialPreview(const std::filesystem::path& pluginDir, const std::string& id);
void forget(const std::filesystem::path& png);
unsigned int frameSlotTexture(const PluginHost& host, int slot, std::string* sourceName);
std::filesystem::path cachedIndexPreview(const std::filesystem::path& cacheDir, const std::string& id, const std::string& version);
void releaseAll();

}

}
