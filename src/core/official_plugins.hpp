#pragma once

#include <cstdint>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace nvj::official {

constexpr const char* kIndexUrl = "https://github.com/MarlonXDev/NyrexVJ-Plugins/releases/latest/download/index.json";
constexpr const char* kDownloadPrefix = "https://github.com/MarlonXDev/NyrexVJ-Plugins/releases/download/";
constexpr const char* kRepositoryUrl = "https://github.com/MarlonXDev/NyrexVJ-Plugins";
constexpr unsigned long long kMaxIndexBytes = 512ull * 1024ull;
constexpr unsigned long long kMaxPluginBytes = 64ull * 1024ull * 1024ull;
constexpr size_t kMaxEntries = 64;
constexpr size_t kMaxDescriptionBytes = 2000;

struct Download {
    std::string url;
    unsigned long long size = 0;
    std::string sha256;
};

struct Entry {
    std::string id;
    std::string name;
    std::string version;
    std::string category;
    std::map<std::string, std::string> description;
    Download download;
    bool available = false;
    Download preview;
    bool hasPreview = false;
};

struct Index {
    std::string release;
    std::vector<Entry> plugins;
};

bool parseIndex(const std::string& text, const std::string& platform, Index& out, std::string& error);
int compareVersions(const std::string& a, const std::string& b);
bool validVersion(const std::string& version);
std::string localizedDescription(const Entry& entry, const std::string& languageCode);
bool installFromZip(const std::filesystem::path& zip, const std::filesystem::path& pluginsDir, const Entry& entry, std::string& error);
bool isOfficialInstall(const std::filesystem::path& pluginDir, const std::string& id);
std::filesystem::path officialPreviewPath(const std::filesystem::path& pluginDir, const std::string& id);
constexpr std::uintmax_t kMaxPreviewBytes = 2u * 1024u * 1024u;

}
