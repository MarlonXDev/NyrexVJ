#include "core/official_plugins.hpp"

#include "core/archive.hpp"
#include "core/plugin_manifest.hpp"
#include "core/sha256.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

#include <nlohmann/json.hpp>

namespace nvj::official {

namespace fs = std::filesystem;

namespace {

bool readString(const nlohmann::json& object, const char* key, size_t maxBytes, bool required, std::string& out) {
    const auto found = object.find(key);
    if (found == object.end()) {
        return !required;
    }
    if (!found->is_string()) {
        return false;
    }
    out = found->get<std::string>();
    return out.size() <= maxBytes && (!required || !out.empty());
}

bool lowerHex(const std::string& text, size_t length) {
    if (text.size() != length) {
        return false;
    }
    return std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool safeDownloadUrl(const std::string& url) {
    const std::string prefix = kDownloadPrefix;
    if (url.size() <= prefix.size() || url.size() > 400 || url.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    const std::string rest = url.substr(prefix.size());
    if (rest.find("..") != std::string::npos || std::count(rest.begin(), rest.end(), '/') != 1) {
        return false;
    }
    return std::all_of(rest.begin(), rest.end(), [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return std::isalnum(u) || c == '-' || c == '_' || c == '.' || c == '/';
    });
}

bool validLanguageKey(const std::string& key) {
    if (key.size() < 2 || key.size() > 6) {
        return false;
    }
    return std::all_of(key.begin(), key.end(), [](char c) { return (c >= 'a' && c <= 'z') || c == '-'; });
}

}

bool validVersion(const std::string& version) {
    if (version.empty() || version.size() > kMaxPluginVersionLength) {
        return false;
    }
    int parts = 0;
    size_t digits = 0;
    for (const char c : version) {
        if (c >= '0' && c <= '9') {
            ++digits;
            if (digits > 6) {
                return false;
            }
        } else if (c == '.') {
            if (digits == 0) {
                return false;
            }
            ++parts;
            digits = 0;
        } else {
            return false;
        }
    }
    return digits > 0 && parts >= 1 && parts <= 3;
}

int compareVersions(const std::string& a, const std::string& b) {
    size_t i = 0;
    size_t j = 0;
    while (i < a.size() || j < b.size()) {
        long long x = 0;
        long long y = 0;
        while (i < a.size() && a[i] != '.') {
            if (a[i] >= '0' && a[i] <= '9' && x < 100000000) {
                x = x * 10 + (a[i] - '0');
            }
            ++i;
        }
        while (j < b.size() && b[j] != '.') {
            if (b[j] >= '0' && b[j] <= '9' && y < 100000000) {
                y = y * 10 + (b[j] - '0');
            }
            ++j;
        }
        if (x != y) {
            return x < y ? -1 : 1;
        }
        if (i < a.size()) {
            ++i;
        }
        if (j < b.size()) {
            ++j;
        }
    }
    return 0;
}

bool parseIndex(const std::string& text, const std::string& platform, Index& out, std::string& error) {
    out = Index();
    error.clear();
    if (text.size() > kMaxIndexBytes) {
        error = "The list of official plugins is too large";
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "The list of official plugins could not be read";
        return false;
    }
    const auto schema = doc.find("schema");
    if (schema == doc.end() || !schema->is_number_integer() || schema->get<long long>() != 1) {
        error = "The list of official plugins has a format this program does not know";
        return false;
    }
    if (!readString(doc, "release", 64, false, out.release)) {
        error = "The list of official plugins could not be read";
        return false;
    }
    const auto plugins = doc.find("plugins");
    if (plugins == doc.end() || !plugins->is_array() || plugins->size() > kMaxEntries) {
        error = "The list of official plugins could not be read";
        return false;
    }
    std::set<std::string> ids;
    for (const nlohmann::json& item : *plugins) {
        if (!item.is_object()) {
            continue;
        }
        Entry entry;
        if (!readString(item, "id", kMaxPluginIdLength, true, entry.id) || !validPluginId(entry.id) || !ids.insert(entry.id).second) {
            continue;
        }
        if (!readString(item, "name", kMaxPluginNameLength, true, entry.name) || !readString(item, "version", kMaxPluginVersionLength, true, entry.version) || !validVersion(entry.version)) {
            continue;
        }
        if (!readString(item, "category", 32, false, entry.category)) {
            continue;
        }
        const auto description = item.find("description");
        if (description != item.end() && description->is_object()) {
            for (auto it = description->begin(); it != description->end(); ++it) {
                if (validLanguageKey(it.key()) && it.value().is_string() && it.value().get<std::string>().size() <= kMaxDescriptionBytes) {
                    entry.description[it.key()] = it.value().get<std::string>();
                }
            }
        }
        const auto downloads = item.find("downloads");
        if (downloads != item.end() && downloads->is_object() && !platform.empty()) {
            const auto mine = downloads->find(platform);
            if (mine != downloads->end() && mine->is_object()) {
                Download download;
                const auto size = mine->find("size");
                if (readString(*mine, "url", 400, true, download.url) && safeDownloadUrl(download.url) && readString(*mine, "sha256", 64, true, download.sha256) && lowerHex(download.sha256, 64) && size != mine->end() && size->is_number_unsigned()) {
                    download.size = size->get<unsigned long long>();
                    if (download.size > 0 && download.size <= kMaxPluginBytes) {
                        entry.download = download;
                        entry.available = true;
                    }
                }
            }
        }
        const auto preview = item.find("preview");
        if (preview != item.end() && preview->is_object()) {
            Download image;
            const auto size = preview->find("size");
            if (readString(*preview, "url", 400, true, image.url) && safeDownloadUrl(image.url) && readString(*preview, "sha256", 64, true, image.sha256) && lowerHex(image.sha256, 64) && size != preview->end() && size->is_number_unsigned()) {
                image.size = size->get<unsigned long long>();
                if (image.size > 0 && image.size <= kMaxPreviewBytes) {
                    entry.preview = image;
                    entry.hasPreview = true;
                }
            }
        }
        out.plugins.push_back(entry);
    }
    return true;
}

std::string localizedDescription(const Entry& entry, const std::string& languageCode) {
    std::string code = languageCode;
    std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    auto found = entry.description.find(code);
    if (found == entry.description.end() && code.size() > 2) {
        found = entry.description.find(code.substr(0, 2));
    }
    if (found == entry.description.end()) {
        found = entry.description.find("en");
    }
    if (found == entry.description.end() && !entry.description.empty()) {
        found = entry.description.begin();
    }
    return found == entry.description.end() ? std::string() : found->second;
}

bool installFromZip(const fs::path& zip, const fs::path& pluginsDir, const Entry& entry, std::string& error) {
    error.clear();
    std::error_code ec;
    if (!entry.available || !validPluginId(entry.id)) {
        error = "This plugin is not offered for this system";
        return false;
    }
    const auto size = fs::file_size(zip, ec);
    if (ec || size != entry.download.size) {
        error = "The downloaded file does not have the expected size";
        return false;
    }
    std::string hex;
    if (!sha256FileHex(zip, hex) || hex != entry.download.sha256) {
        error = "The downloaded file does not have the expected checksum";
        return false;
    }
    const fs::path work = pluginsDir.parent_path() / "cache" / "plugin-install";
    const fs::path staging = work / (entry.id + "-new");
    const fs::path backup = work / (entry.id + "-old");
    fs::remove_all(staging, ec);
    fs::remove_all(backup, ec);
    fs::create_directories(staging, ec);
    if (ec) {
        error = "The plugin could not be unpacked";
        return false;
    }
    archive::Options options;
    options.maxTotalBytes = 256ull * 1024ull * 1024ull;
    options.maxEntryBytes = 128ull * 1024ull * 1024ull;
    options.maxEntries = 256;
    const std::string prefix = entry.id + "/";
    options.map = [&](const std::string& name, bool) -> std::string {
        if (name.size() < prefix.size() || name.compare(0, prefix.size(), prefix) != 0 || !archive::safeRelativePath(name)) {
            return std::string();
        }
        return name;
    };
    const archive::Result unpacked = archive::extractZip(zip, staging, options);
    if (!unpacked.ok) {
        fs::remove_all(staging, ec);
        error = "The plugin could not be unpacked";
        return false;
    }
    const fs::path folder = staging / entry.id;
    std::ifstream file(folder / "plugin.json", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();
    const PluginEntry manifest = parseManifest(text, folder, kPluginApiMajor, kPluginApiMinor, pluginPlatformKey());
    if (!manifest.usable() || manifest.manifest.id != entry.id || manifest.manifest.version != entry.version) {
        fs::remove_all(staging, ec);
        error = "The downloaded plugin does not match the list of official plugins";
        return false;
    }
    {
        fs::remove(folder / "official.json", ec);
        nlohmann::json marker = {{"id", entry.id}, {"version", entry.version}};
        std::ofstream out(folder / "official.json", std::ios::binary | std::ios::trunc);
        out << marker.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) << "\n";
        if (!out) {
            fs::remove_all(staging, ec);
            error = "The plugin could not be unpacked";
            return false;
        }
    }
    fs::path target = pluginsDir / entry.id;
    size_t folders = 0;
    for (const PluginEntry& existing : scanPlugins(pluginsDir)) {
        ++folders;
        if (existing.manifest.id == entry.id) {
            target = existing.directory;
            --folders;
        }
    }
    const bool replacing = fs::exists(target, ec);
    if (!replacing && folders >= kMaxPluginFolders) {
        fs::remove_all(staging, ec);
        error = "There are already 16 plugin folders. Remove one first.";
        return false;
    }
    fs::create_directories(pluginsDir, ec);
    if (replacing) {
        fs::rename(target, backup, ec);
        if (ec) {
            fs::remove_all(staging, ec);
            error = "The old version of the plugin could not be moved away. Close programs that use its folder and try again.";
            return false;
        }
    }
    fs::rename(folder, target, ec);
    if (ec) {
        std::error_code ignored;
        if (replacing) {
            fs::rename(backup, target, ignored);
        }
        fs::remove_all(staging, ignored);
        error = "The plugin could not be put into the plugins folder";
        return false;
    }
    fs::remove_all(staging, ec);
    fs::remove_all(backup, ec);
    return true;
}

bool isOfficialInstall(const fs::path& pluginDir, const std::string& id) {
    std::error_code ec;
    const fs::path path = pluginDir / "official.json";
    const auto size = fs::file_size(path, ec);
    if (ec || size > 4096) {
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    return json.is_object() && json.contains("id") && json["id"].is_string() && json["id"].get<std::string>() == id;
}

fs::path officialPreviewPath(const fs::path& pluginDir, const std::string& id) {
    if (!isOfficialInstall(pluginDir, id)) {
        return {};
    }
    std::error_code ec;
    const fs::path path = pluginDir / "preview.png";
    const auto size = fs::file_size(path, ec);
    if (ec || size == 0 || size > kMaxPreviewBytes) {
        return {};
    }
    return path;
}

}
