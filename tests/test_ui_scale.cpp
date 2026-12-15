#include "check.hpp"

#include "core/library_kind.hpp"
#include "core/settings.hpp"
#include "core/ui_scale.hpp"
#include "core/window_geometry.hpp"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

using nvj::windowgeo::Margins;
using nvj::windowgeo::Rect;
using nvj::windowgeo::State;
using nvj::windowgeo::Tracker;

void testLibraryKind() {
    int kind = -5;
    CHECK(nvj::kLibraryKindCount == 13);
    CHECK(nvj::kLibraryKindRouting == 11);
    CHECK(nvj::kLibraryKindRecent == nvj::kLibraryKindCount - 1);
    CHECK(nvj::parseLibraryKind("12", kind) && kind == nvj::kLibraryKindRecent);
    CHECK(nvj::parseLibraryKind("0", kind) && kind == 0);
    CHECK(nvj::parseLibraryKind("10", kind) && kind == nvj::kLibraryKindFavorites);
    CHECK(nvj::parseLibraryKind("11", kind) && kind == nvj::kLibraryKindRouting);
    kind = 7;
    CHECK(!nvj::parseLibraryKind("13", kind) && kind == 7);
    CHECK(!nvj::parseLibraryKind("-1", kind));
    CHECK(!nvj::parseLibraryKind("", kind));
    CHECK(!nvj::parseLibraryKind("abc", kind));
    CHECK(!nvj::parseLibraryKind("11x", kind));
    CHECK(!nvj::parseLibraryKind(" 3", kind));
    CHECK(!nvj::parseLibraryKind("3 ", kind));
    CHECK(!nvj::parseLibraryKind("99999999999999999999", kind));
    CHECK(!nvj::parseLibraryKind("1.5", kind));
    CHECK(kind == 7);
    for (int i = 0; i < nvj::kLibraryKindCount; ++i) {
        CHECK(nvj::validLibraryKind(i));
    }
    CHECK(!nvj::validLibraryKind(-1));
    CHECK(!nvj::validLibraryKind(nvj::kLibraryKindCount));
}

void testScaleLimit() {
    using nvj::uiscale::apply;
    nvj::uiscale::Applied a = apply(1.0f, 1.0f);
    CHECK(a.user == 1.0f && a.display == 1.0f && a.total == 1.0f && !a.limited);
    a = apply(2.0f, 2.0f);
    CHECK(a.total == 4.0f && !a.limited);
    a = apply(2.5f, 2.0f);
    CHECK(a.limited && a.user == 2.0f && a.total == 4.0f);
    a = apply(2.5f, 4.0f);
    CHECK(a.limited && a.user == 1.0f && a.total == 4.0f);
    a = apply(0.7f, 4.0f);
    CHECK(!a.limited && a.user == 0.7f && a.total > 2.79f && a.total < 2.81f);
    a = apply(1.0f, 9.0f);
    CHECK(a.display == 4.0f && a.total == 4.0f);
    a = apply(1.0f, 0.1f);
    CHECK(a.display == 0.75f && a.total == 0.75f);
    a = apply(99.0f, 1.0f);
    CHECK(a.user == 2.5f && !a.limited);
    a = apply(-3.0f, 1.0f);
    CHECK(a.user == 0.7f);
    for (float user = 0.7f; user <= 2.5f; user += 0.1f) {
        for (float display = 0.75f; display <= 4.0f; display += 0.25f) {
            const nvj::uiscale::Applied each = apply(user, display);
            CHECK(each.total <= nvj::uiscale::kLargestTotal + 0.0001f);
            CHECK(each.user >= nvj::uiscale::kSmallestUser - 0.0001f);
        }
    }
}

void testRecommendedScale() {
    using nvj::uiscale::recommended;
    CHECK(recommended(720.0f, 1.0f) == 1.0f);
    CHECK(recommended(768.0f, 1.0f) == 1.0f);
    CHECK(recommended(900.0f, 1.0f) == 1.0f);
    CHECK(recommended(1080.0f, 1.0f) == 1.0f);
    CHECK(recommended(1200.0f, 1.0f) == 1.1f);
    CHECK(recommended(1440.0f, 1.0f) == 1.35f);
    CHECK(recommended(2160.0f, 1.0f) == 2.0f);
    CHECK(recommended(4320.0f, 1.0f) == 2.0f);
    CHECK(recommended(2160.0f, 2.0f) == 1.0f);
    CHECK(recommended(2160.0f, 1.5f) == 1.35f);
    CHECK(recommended(1080.0f, 1.25f) == 1.0f);
    CHECK(recommended(0.0f, 1.0f) == 1.0f);
    CHECK(recommended(-5.0f, 1.0f) == 1.0f);
    CHECK(recommended(std::numeric_limits<float>::quiet_NaN(), 1.0f) == 1.0f);
    CHECK(recommended(1080.0f, 0.0f) == 1.0f);
    CHECK(recommended(1080.0f, std::numeric_limits<float>::quiet_NaN()) == 1.0f);
    CHECK(recommended(1620.0f, 1.0f) == 1.5f);
    for (float height = 480.0f; height <= 4320.0f; height += 60.0f) {
        for (float display = 0.75f; display <= 4.0f; display += 0.25f) {
            const float value = recommended(height, display);
            CHECK(value >= 1.0f && value <= nvj::uiscale::kLargestRecommended);
            CHECK(nvj::uiscale::apply(value, display).total <= nvj::uiscale::kLargestTotal + 0.0001f);
            CHECK(value >= nvj::uiscale::kSmallestUser && value <= nvj::uiscale::kLargestUser);
        }
    }
}

void testScaledDefaultSize() {
    State state;
    State scaled = nvj::windowgeo::scaleDefaultSize(state, 1.0f);
    CHECK(scaled.width == 1600 && scaled.height == 900);
    scaled = nvj::windowgeo::scaleDefaultSize(state, 2.0f);
    CHECK(scaled.width == 3200 && scaled.height == 1800);
    scaled = nvj::windowgeo::scaleDefaultSize(state, 1.25f);
    CHECK(scaled.width == 2000 && scaled.height == 1125);
    scaled = nvj::windowgeo::scaleDefaultSize(state, 0.5f);
    CHECK(scaled.width == 1600 && scaled.height == 900);
    scaled = nvj::windowgeo::scaleDefaultSize(state, 9.0f);
    CHECK(scaled.width == 4800 && scaled.height == 2700);
    State remembered;
    remembered.width = 1234;
    remembered.height = 777;
    scaled = nvj::windowgeo::scaleDefaultSize(remembered, 2.0f);
    CHECK(scaled.width == 1234 && scaled.height == 777);
    const std::vector<Rect> uhd = {{0, 0, 3840, 2080}};
    CHECK(nvj::windowgeo::fit(nvj::windowgeo::scaleDefaultSize(state, 2.0f), uhd).width == 3200);
    const std::vector<Rect> fullHd = {{0, 0, 1920, 1040}};
    CHECK(nvj::windowgeo::fit(nvj::windowgeo::scaleDefaultSize(state, 2.0f), fullHd).width == 1904);
}

void testFit() {
    const std::vector<Rect> one = {{0, 0, 1920, 1040}};
    State state;
    State fitted = nvj::windowgeo::fit(state, one);
    CHECK(fitted.width == 1600 && fitted.height == 900 && !fitted.hasPosition && !fitted.maximized);

    const std::vector<Rect> laptop = {{0, 0, 1366, 728}};
    fitted = nvj::windowgeo::fit(state, laptop);
    CHECK(fitted.width == 1366 - 16 && fitted.height == 728 - 48);

    const std::vector<Rect> small = {{0, 0, 1280, 720}};
    fitted = nvj::windowgeo::fit(state, small);
    CHECK(fitted.width == 1264 && fitted.height == 672);

    State big;
    big.width = 9000;
    big.height = 7000;
    fitted = nvj::windowgeo::fit(big, one);
    CHECK(fitted.width == 1904 && fitted.height == 992);

    State tiny;
    tiny.width = 10;
    tiny.height = 10;
    fitted = nvj::windowgeo::fit(tiny, one);
    CHECK(fitted.width == nvj::windowgeo::kSmallestWidth && fitted.height == nvj::windowgeo::kSmallestHeight);

    State placed;
    placed.width = 1200;
    placed.height = 700;
    placed.hasPosition = true;
    placed.x = 100;
    placed.y = 120;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(fitted.hasPosition && fitted.x == 100 && fitted.y == 120 && fitted.width == 1200 && fitted.height == 700);

    placed.x = 1800;
    placed.y = 900;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(fitted.hasPosition && fitted.x + fitted.width <= 1920 - 8 && fitted.y + fitted.height <= 1040 - 8 && fitted.x >= 8 && fitted.y >= 40);

    placed.x = -500;
    placed.y = -300;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(fitted.hasPosition && fitted.x == 8 && fitted.y == 40);

    placed.x = 5000;
    placed.y = 100;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(!fitted.hasPosition);

    placed.x = 29999;
    placed.y = 29999;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(!fitted.hasPosition);

    placed.x = 123456;
    placed.y = 100;
    fitted = nvj::windowgeo::fit(placed, one);
    CHECK(!fitted.hasPosition);

    const std::vector<Rect> two = {{0, 0, 1920, 1040}, {1920, -200, 2560, 1400}};
    placed.width = 1500;
    placed.height = 800;
    placed.x = 2200;
    placed.y = 100;
    fitted = nvj::windowgeo::fit(placed, two);
    CHECK(fitted.hasPosition && fitted.x == 2200 && fitted.y == 100);

    placed.x = 1700;
    placed.y = 100;
    fitted = nvj::windowgeo::fit(placed, two);
    CHECK(fitted.hasPosition && fitted.x >= 1920 + 8 - 1 && fitted.x + fitted.width <= 1920 + 2560 - 8);

    const std::vector<Rect> onlyFirst = {{0, 0, 1920, 1040}};
    placed.x = 2200;
    placed.y = 100;
    fitted = nvj::windowgeo::fit(placed, onlyFirst);
    CHECK(!fitted.hasPosition);

    const std::vector<Rect> none;
    fitted = nvj::windowgeo::fit(state, none);
    CHECK(fitted.width == 1600 && fitted.height == 900);
    fitted = nvj::windowgeo::fit(tiny, none);
    CHECK(fitted.width == nvj::windowgeo::kSmallestWidth && fitted.height == nvj::windowgeo::kSmallestHeight);

    const std::vector<Rect> degenerate = {{0, 0, 200, 100}};
    fitted = nvj::windowgeo::fit(state, degenerate);
    CHECK(fitted.width >= 320 && fitted.height >= 240);

    State maximized;
    maximized.maximized = true;
    fitted = nvj::windowgeo::fit(maximized, one);
    CHECK(fitted.maximized && fitted.width == 1600);

    const std::vector<Rect> ultrawide = {{0, 0, 3440, 1400}};
    State wide;
    wide.width = 3400;
    wide.height = 1300;
    fitted = nvj::windowgeo::fit(wide, ultrawide);
    CHECK(fitted.width == 3400 && fitted.height == 1300);

    CHECK(nvj::windowgeo::isDefault(State()));
    CHECK(!nvj::windowgeo::isDefault(placed));
    State sized;
    sized.width = 1280;
    CHECK(!nvj::windowgeo::isDefault(sized));
}

void testTracker() {
    State initial;
    Tracker tracker(initial);
    State out = tracker.result();
    CHECK(out.width == 1600 && out.height == 900 && !out.hasPosition && !out.maximized);

    Tracker moved(initial);
    moved.onSize(1280, 720, 1.0);
    moved.onPosition(50, 60, 1.0);
    out = moved.result();
    CHECK(out.width == 1280 && out.height == 720 && out.hasPosition && out.x == 50 && out.y == 60 && !out.maximized);

    Tracker race(initial);
    race.onSize(1280, 720, 1.0);
    race.tick(2.0);
    race.onSize(1920, 1040, 5.0);
    race.onPosition(0, 0, 5.0);
    race.onMaximize(true);
    race.tick(9.0);
    out = race.result();
    CHECK(out.maximized && out.width == 1280 && out.height == 720);

    Tracker restore(initial);
    restore.onMaximize(true);
    restore.onSize(1920, 1040, 1.0);
    restore.onMaximize(false);
    restore.onSize(1400, 800, 2.0);
    restore.onPosition(30, 40, 2.0);
    out = restore.result();
    CHECK(!out.maximized && out.width == 1400 && out.height == 800 && out.x == 30 && out.y == 40);

    Tracker minimised(initial);
    minimised.onSize(1200, 700, 1.0);
    minimised.tick(2.0);
    minimised.onIconify(true);
    minimised.onSize(0, 0, 3.0);
    minimised.onPosition(-32000, -32000, 3.0);
    out = minimised.result();
    CHECK(out.width == 1200 && out.height == 700 && !out.hasPosition);

    Tracker startedMaximized(State{1500, 850, true, 20, 30, true});
    startedMaximized.onSize(1920, 1040, 1.0);
    out = startedMaximized.result();
    CHECK(out.maximized && out.width == 1500 && out.height == 850 && out.x == 20);

    Tracker drag(initial);
    for (int i = 0; i < 100; ++i) {
        drag.onSize(1000 + i, 600 + i, 1.0 + i * 0.01);
        drag.tick(1.0 + i * 0.01);
    }
    out = drag.result();
    CHECK(out.width == 1099 && out.height == 699);

    Tracker silly(initial);
    silly.onSize(-5, 20000, 1.0);
    silly.onSize(100, 100, 1.0);
    out = silly.result();
    CHECK(out.width == 1600 && out.height == 900);
}

std::string readAll(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void writeAll(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

void testSettingsKeys() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "nvj-ui-scale-tests";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", folder.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", folder.string().c_str(), 1);
#endif
    const fs::path file = folder / "settings.json";

    nvj::Settings settings;
    CHECK(nvj::saveSettings(settings));
    nlohmann::json doc = nlohmann::json::parse(readAll(file));
    CHECK(!doc.contains("windowWidth") && !doc.contains("windowHeight") && !doc.contains("windowX") && !doc.contains("windowY") && !doc.contains("windowMaximized") && !doc.contains("uiRememberWindowPosition"));

    settings.windowWidth = 1280;
    settings.windowHeight = 720;
    settings.windowPlaced = true;
    settings.windowX = 40;
    settings.windowY = 50;
    settings.windowMaximized = true;
    CHECK(nvj::saveSettings(settings));
    doc = nlohmann::json::parse(readAll(file));
    CHECK(doc["windowWidth"] == 1280 && doc["windowHeight"] == 720 && doc["windowMaximized"] == true);
    CHECK(!doc.contains("windowX") && !doc.contains("windowY"));

    settings.uiRememberWindowPosition = true;
    CHECK(nvj::saveSettings(settings));
    doc = nlohmann::json::parse(readAll(file));
    CHECK(doc["windowX"] == 40 && doc["windowY"] == 50 && doc["uiRememberWindowPosition"] == true);

    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.windowWidth == 1280 && loaded.windowHeight == 720 && loaded.windowMaximized && loaded.windowPlaced && loaded.windowX == 40 && loaded.windowY == 50 && loaded.uiRememberWindowPosition);

    settings.windowWidth = 1600;
    settings.windowHeight = 900;
    settings.windowMaximized = false;
    settings.windowPlaced = false;
    settings.uiRememberWindowPosition = false;
    CHECK(nvj::saveSettings(settings));
    doc = nlohmann::json::parse(readAll(file));
    CHECK(!doc.contains("windowWidth") && !doc.contains("windowX") && !doc.contains("windowMaximized") && !doc.contains("uiRememberWindowPosition"));

    writeAll(file, R"({"windowWidth": 20, "windowHeight": 20, "windowX": 999999, "windowY": 5, "windowMaximized": "yes"})");
    nvj::Settings broken;
    CHECK(nvj::loadSettings(broken));
    CHECK(broken.windowWidth == 1600 && broken.windowHeight == 900 && !broken.windowPlaced && !broken.windowMaximized);

    writeAll(file, R"({"windowWidth": "wide", "windowHeight": 700.5, "windowX": 1.5, "windowY": "a"})");
    nvj::Settings wrongTypes;
    CHECK(nvj::loadSettings(wrongTypes));
    CHECK(wrongTypes.windowWidth == 1600 && wrongTypes.windowHeight == 900 && !wrongTypes.windowPlaced);

    writeAll(file, R"({"windowWidth": 1300})");
    nvj::Settings onlyWidth;
    CHECK(nvj::loadSettings(onlyWidth));
    CHECK(onlyWidth.windowWidth == 1600 && onlyWidth.windowHeight == 900);

    writeAll(file, R"({"uiScale": 1.0})");
    nvj::Settings old;
    CHECK(nvj::loadSettings(old));
    CHECK(old.windowWidth == 1600 && old.windowHeight == 900 && !old.windowPlaced && !old.windowMaximized && !old.uiRememberWindowPosition);

    fs::remove_all(folder, ec);
}

}

int main() {
    testLibraryKind();
    testScaleLimit();
    testRecommendedScale();
    testScaledDefaultSize();
    testFit();
    testTracker();
    testSettingsKeys();
    return testing::finish();
}
