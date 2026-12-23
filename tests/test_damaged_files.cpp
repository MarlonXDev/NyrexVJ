#include "check.hpp"

#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/preset_json.hpp"
#include "core/settings.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

using json = nlohmann::json;

const fs::path kCompat = fs::path(NYREXVJ_TEST_DATA) / "compat";

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void collect(json& node, std::vector<json*>& out) {
    out.push_back(&node);
    if (node.is_structured()) {
        for (json& child : node) {
            collect(child, out);
        }
    }
}

json strangeValue(std::mt19937& random) {
    switch (random() % 18u) {
    case 0: return 0;
    case 1: return -1;
    case 2: return 1.0e30;
    case 3: return -1.0e30;
    case 4: return 1.0e308;
    case 5: return -1.0e308;
    case 6: return std::numeric_limits<std::int64_t>::max();
    case 7: return std::numeric_limits<std::int64_t>::min();
    case 8: return std::numeric_limits<std::uint64_t>::max();
    case 9: return std::numeric_limits<int>::max();
    case 10: return std::numeric_limits<int>::min();
    case 11: return 65536;
    case 12: return 1.0e-300;
    case 13: return nullptr;
    case 14: return std::string("text");
    case 15: return json::array();
    case 16: return json::object();
    default: return true;
    }
}

void damage(json& doc, std::mt19937& random) {
    const int changes = 1 + static_cast<int>(random() % 6u);
    for (int i = 0; i < changes; ++i) {
        std::vector<json*> nodes;
        collect(doc, nodes);
        json& node = *nodes[1 + random() % (nodes.size() - 1)];
        const unsigned kind = random() % 10u;
        if (kind == 0 && node.is_array() && !node.empty()) {
            node.erase(node.begin() + static_cast<std::ptrdiff_t>(random() % node.size()));
        } else if (kind == 1 && node.is_array() && !node.empty()) {
            const json copy = node.front();
            for (int n = 0; n < 40; ++n) {
                node.push_back(copy);
            }
        } else if (kind == 2 && node.is_object() && !node.empty()) {
            node.erase(node.begin());
        } else if (node.is_primitive() || kind > 7) {
            node = strangeValue(random);
        } else {
            --i;
            if (random() % 50u == 0) {
                ++i;
            }
        }
    }
}

bool allFinite(const json& node) {
    if (node.is_number_float()) {
        return std::isfinite(node.get<double>());
    }
    if (node.is_structured()) {
        for (const json& child : node) {
            if (!allFinite(child)) {
                return false;
            }
        }
    }
    return true;
}

void testShows() {
    std::vector<json> shows;
    for (const fs::directory_entry& entry : fs::directory_iterator(kCompat)) {
        if (entry.path().filename().string().rfind("composition_", 0) == 0) {
            shows.push_back(json::parse(readText(entry.path())));
        }
    }
    const std::vector<nvj::Composition>& looks = nvj::factoryPresets();
    for (size_t i = 0; i < looks.size(); i += 5) {
        shows.push_back(nvj::compositionToJsonValue(looks[i]));
    }
    CHECK(shows.size() > 4);
    std::mt19937 random(20261223);
    int loaded = 0;
    int refused = 0;
    int threw = 0;
    int notFinite = 0;
    int outOfRange = 0;
    int notAgain = 0;
    std::string example;
    for (int round = 0; round < 1500; ++round) {
        json doc = shows[random() % shows.size()];
        damage(doc, random);
        nvj::Composition comp;
        std::string error;
        try {
            if (!nvj::compositionFromJson(doc.dump(), comp, error)) {
                ++refused;
                continue;
            }
            ++loaded;
            const bool inRange = comp.activeDeck >= 0 && comp.activeDeck < nvj::kDeckCount && comp.layerCount >= 1 && comp.layerCount <= nvj::kLayerCount && std::isfinite(comp.bpm) && comp.bpm > 0.0;
            outOfRange += inRange ? 0 : 1;
            const json again = nvj::compositionToJsonValue(comp);
            if (!allFinite(again)) {
                ++notFinite;
                for (const auto& [key, value] : again.items()) {
                    if (!allFinite(value) && example.find(key) == std::string::npos) {
                        example += key + " ";
                    }
                }
            }
            nvj::Composition second;
            notAgain += nvj::compositionFromJson(again.dump(), second, error) ? 0 : 1;
        } catch (const std::exception& problem) {
            ++threw;
            example = problem.what();
        }
    }
    CHECK(loaded > 200);
    CHECK(threw == 0);
    CHECK(notFinite == 0);
    CHECK(outOfRange == 0);
    CHECK(notAgain == 0);
    std::printf("  shows: %d loaded, %d refused, %d threw, %d not finite, %d out of range, %d not loadable again %s\n", loaded, refused, threw, notFinite, outOfRange, notAgain, example.c_str());
}

void testSettings() {
    const fs::path folder = fs::temp_directory_path() / "nyrexvj_damaged_files_test";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", folder.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", folder.string().c_str(), 1);
#endif
    std::vector<json> files;
    nvj::Settings plain;
    CHECK(nvj::saveSettings(plain));
    files.push_back(json::parse(readText(folder / "settings.json")));
    for (const fs::directory_entry& entry : fs::directory_iterator(kCompat)) {
        if (entry.path().filename().string().rfind("settings_v", 0) == 0) {
            files.push_back(json::parse(readText(entry.path())));
        }
    }
    CHECK(files.size() > 3);
    std::mt19937 random(7);
    int loaded = 0;
    int threw = 0;
    int notFinite = 0;
    std::string example;
    for (int round = 0; round < 800; ++round) {
        json doc = files[random() % files.size()];
        damage(doc, random);
        std::ofstream(folder / "settings.json", std::ios::binary | std::ios::trunc) << doc.dump();
        nvj::Settings settings;
        try {
            loaded += nvj::loadSettings(settings) ? 1 : 0;
            CHECK(nvj::saveSettings(settings));
            const json again = json::parse(readText(folder / "settings.json"));
            if (!allFinite(again) || again.dump().find("null") != std::string::npos) {
                ++notFinite;
                for (const auto& [key, value] : again.items()) {
                    if (value.dump().find("null") != std::string::npos && example.find(key) == std::string::npos) {
                        example += key + " ";
                    }
                }
            }
        } catch (const std::exception& problem) {
            ++threw;
            example = problem.what();
        }
    }
    CHECK(loaded > 100);
    CHECK(threw == 0);
    CHECK(notFinite == 0);
    std::printf("  settings: %d loaded, %d threw, %d not finite %s\n", loaded, threw, notFinite, example.c_str());
    fs::remove_all(folder, ec);
}

}

int main() {
    testShows();
    testSettings();
    return testing::finish();
}
