#include "check.hpp"
#include "core/archive.hpp"
#include "core/official_plugins.hpp"
#include "core/plugin_manifest.hpp"
#include "core/sha256.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace nvj;

namespace {

void put16(std::string& out, uint32_t value) {
    out.push_back(static_cast<char>(value & 0xff));
    out.push_back(static_cast<char>((value >> 8) & 0xff));
}

void put32(std::string& out, uint32_t value) {
    put16(out, value & 0xffff);
    put16(out, value >> 16);
}

std::string storedZip(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string out;
    std::string central;
    for (const auto& [name, data] : files) {
        const uint32_t crc = archive::crc32Update(0, reinterpret_cast<const unsigned char*>(data.data()), data.size());
        const uint32_t offset = static_cast<uint32_t>(out.size());
        put32(out, 0x04034b50u);
        put16(out, 20);
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        put32(out, crc);
        put32(out, static_cast<uint32_t>(data.size()));
        put32(out, static_cast<uint32_t>(data.size()));
        put16(out, static_cast<uint32_t>(name.size()));
        put16(out, 0);
        out += name;
        out += data;
        put32(central, 0x02014b50u);
        put16(central, 20);
        put16(central, 20);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, crc);
        put32(central, static_cast<uint32_t>(data.size()));
        put32(central, static_cast<uint32_t>(data.size()));
        put16(central, static_cast<uint32_t>(name.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central += name;
    }
    const uint32_t start = static_cast<uint32_t>(out.size());
    out += central;
    put32(out, 0x06054b50u);
    put16(out, 0);
    put16(out, 0);
    put16(out, static_cast<uint32_t>(files.size()));
    put16(out, static_cast<uint32_t>(files.size()));
    put32(out, static_cast<uint32_t>(central.size()));
    put32(out, start);
    put16(out, 0);
    return out;
}

std::string manifest(const std::string& id, const std::string& version) {
    return "{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"" + id + "\",\"name\":\"Test\",\"pluginVersion\":\"" + version + "\",\"api\":{\"major\":1,\"minor\":2},\"library\":{\"linux-x64\":\"lib.so\",\"windows-x64\":\"lib.dll\"}}";
}

std::string indexFor(const std::string& url, unsigned long long size, const std::string& sha) {
    return "{\"schema\":1,\"release\":\"plugins-7\",\"plugins\":[{\"id\":\"nyrexvj-test\",\"name\":\"Test\",\"version\":\"1.2.0\",\"category\":\"control.input\",\"description\":{\"en\":\"English text\",\"de\":\"Deutscher Text\"},\"downloads\":{\"" + std::string(pluginPlatformKey()) + "\":{\"url\":\"" + url + "\",\"size\":" + std::to_string(size) + ",\"sha256\":\"" + sha + "\"}}}]}";
}

std::string readAll(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

}

int main() {
    CHECK(official::validVersion("1.0.0"));
    CHECK(official::validVersion("2.10"));
    CHECK(!official::validVersion("1"));
    CHECK(!official::validVersion("1..2"));
    CHECK(!official::validVersion("1.0.0-beta"));
    CHECK(!official::validVersion(""));
    CHECK(official::compareVersions("1.0.0", "1.0.1") < 0);
    CHECK(official::compareVersions("1.10.0", "1.9.9") > 0);
    CHECK(official::compareVersions("2.0", "2.0.0") == 0);
    CHECK(official::compareVersions("1.2.0", "1.2.0") == 0);

    const std::string url = std::string(official::kDownloadPrefix) + "plugins-7/nyrexvj-test-1.2.0.zip";
    const std::string sha(64, 'a');
    official::Index index;
    std::string error;
    CHECK(official::parseIndex(indexFor(url, 1000, sha), pluginPlatformKey(), index, error));
    CHECK(index.release == "plugins-7");
    CHECK(index.plugins.size() == 1 && index.plugins[0].available && index.plugins[0].download.size == 1000);
    CHECK(official::localizedDescription(index.plugins[0], "de") == "Deutscher Text");
    CHECK(official::localizedDescription(index.plugins[0], "fr") == "English text");
    CHECK(official::localizedDescription(index.plugins[0], "zh-tw") == "English text");

    CHECK(official::parseIndex(indexFor(url, 1000, sha), "other-platform", index, error));
    CHECK(index.plugins.size() == 1 && !index.plugins[0].available);
    CHECK(official::parseIndex(indexFor("https://example.com/evil.zip", 1000, sha), pluginPlatformKey(), index, error));
    CHECK(!index.plugins[0].available);
    CHECK(official::parseIndex(indexFor(std::string(official::kDownloadPrefix) + "../x/evil.zip", 1000, sha), pluginPlatformKey(), index, error));
    CHECK(!index.plugins[0].available);
    CHECK(official::parseIndex(indexFor(url, 1000, std::string(64, 'G')), pluginPlatformKey(), index, error));
    CHECK(!index.plugins[0].available);
    CHECK(official::parseIndex(indexFor(url, official::kMaxPluginBytes + 1, sha), pluginPlatformKey(), index, error));
    CHECK(!index.plugins[0].available);
    CHECK(!official::parseIndex("{\"schema\":2,\"plugins\":[]}", pluginPlatformKey(), index, error) && !error.empty());
    CHECK(!official::parseIndex("not json", pluginPlatformKey(), index, error));
    {
        const std::string previewUrl = std::string(official::kDownloadPrefix) + "plugins-9/good-1.0-preview.png";
        const std::string withPreview = "{\"schema\":1,\"plugins\":[{\"id\":\"good\",\"name\":\"x\",\"version\":\"1.0\",\"preview\":{\"url\":\"" + previewUrl + "\",\"size\":500,\"sha256\":\"" + sha + "\"}}]}";
        CHECK(official::parseIndex(withPreview, pluginPlatformKey(), index, error));
        CHECK(index.plugins.size() == 1 && index.plugins[0].hasPreview && index.plugins[0].preview.size == 500 && index.plugins[0].preview.url == previewUrl);
        const std::string evilPreview = "{\"schema\":1,\"plugins\":[{\"id\":\"good\",\"name\":\"x\",\"version\":\"1.0\",\"preview\":{\"url\":\"https://example.com/a.png\",\"size\":500,\"sha256\":\"" + sha + "\"}}]}";
        CHECK(official::parseIndex(evilPreview, pluginPlatformKey(), index, error));
        CHECK(index.plugins.size() == 1 && !index.plugins[0].hasPreview);
        const std::string hugePreview = "{\"schema\":1,\"plugins\":[{\"id\":\"good\",\"name\":\"x\",\"version\":\"1.0\",\"preview\":{\"url\":\"" + previewUrl + "\",\"size\":99999999,\"sha256\":\"" + sha + "\"}}]}";
        CHECK(official::parseIndex(hugePreview, pluginPlatformKey(), index, error));
        CHECK(index.plugins.size() == 1 && !index.plugins[0].hasPreview);
    }
    CHECK(official::parseIndex("{\"schema\":1,\"plugins\":[{\"id\":\"Bad Id\",\"name\":\"x\",\"version\":\"1.0\"},{\"id\":\"good\",\"name\":\"x\",\"version\":\"1.0\"},{\"id\":\"good\",\"name\":\"y\",\"version\":\"1.0\"}]}", pluginPlatformKey(), index, error));
    CHECK(index.plugins.size() == 1 && index.plugins[0].id == "good");

    const fs::path root = fs::temp_directory_path() / "nvj_official_plugins_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path plugins = root / "plugins";
    fs::create_directories(plugins);
    const std::string library = std::string(pluginPlatformKey()) == "windows-x64" ? "lib.dll" : "lib.so";
    const std::string zipData = storedZip({{"nyrexvj-test/plugin.json", manifest("nyrexvj-test", "1.2.0")}, {"nyrexvj-test/" + library, "binary"}, {"other/evil.txt", "x"}});
    const fs::path zip = root / "download.zip";
    {
        std::ofstream file(zip, std::ios::binary);
        file << zipData;
    }
    official::Entry entry;
    entry.id = "nyrexvj-test";
    entry.version = "1.2.0";
    entry.available = true;
    entry.download.size = zipData.size();
    entry.download.sha256 = sha256Hex(zipData);

    official::Entry wrongSum = entry;
    wrongSum.download.sha256 = std::string(64, '0');
    CHECK(!official::installFromZip(zip, plugins, wrongSum, error) && error.find("checksum") != std::string::npos);
    official::Entry wrongSize = entry;
    wrongSize.download.size += 1;
    CHECK(!official::installFromZip(zip, plugins, wrongSize, error) && error.find("size") != std::string::npos);
    official::Entry wrongVersion = entry;
    wrongVersion.version = "1.3.0";
    CHECK(!official::installFromZip(zip, plugins, wrongVersion, error));
    CHECK(!fs::exists(plugins / "nyrexvj-test"));

    CHECK(official::installFromZip(zip, plugins, entry, error));
    CHECK(error.empty());
    CHECK(fs::exists(plugins / "nyrexvj-test" / "plugin.json"));
    CHECK(fs::exists(plugins / "nyrexvj-test" / library));
    CHECK(!fs::exists(plugins / "other"));
    CHECK(!fs::exists(root / "cache" / "plugin-install" / "nyrexvj-test-new"));
    CHECK(official::isOfficialInstall(plugins / "nyrexvj-test", "nyrexvj-test"));
    CHECK(!official::isOfficialInstall(plugins / "nyrexvj-test", "other-id"));
    CHECK(official::officialPreviewPath(plugins / "nyrexvj-test", "nyrexvj-test").empty());
    {
        std::ofstream file(plugins / "nyrexvj-test" / "preview.png", std::ios::binary);
        file << "png";
    }
    CHECK(official::officialPreviewPath(plugins / "nyrexvj-test", "nyrexvj-test") == plugins / "nyrexvj-test" / "preview.png");
    fs::create_directories(plugins / "selfmade");
    {
        std::ofstream file(plugins / "selfmade" / "preview.png", std::ios::binary);
        file << "png";
    }
    CHECK(official::officialPreviewPath(plugins / "selfmade", "selfmade").empty());
    fs::remove_all(plugins / "selfmade", ec);

    fs::create_directories(plugins / "renamed");
    fs::rename(plugins / "nyrexvj-test", plugins / "renamed" / "x", ec);
    fs::remove_all(plugins / "renamed", ec);
    fs::create_directories(plugins / "my-copy");
    {
        std::ofstream file(plugins / "my-copy" / "plugin.json", std::ios::binary);
        file << manifest("nyrexvj-test", "1.0.0");
    }
    {
        std::ofstream file(plugins / "my-copy" / library, std::ios::binary);
        file << "old";
    }
    CHECK(official::installFromZip(zip, plugins, entry, error));
    CHECK(readAll(plugins / "my-copy" / "plugin.json").find("1.2.0") != std::string::npos);
    CHECK(readAll(plugins / "my-copy" / library) == "binary");
    CHECK(!fs::exists(plugins / "nyrexvj-test"));

    fs::remove_all(root, ec);
    return testing::finish();
}
