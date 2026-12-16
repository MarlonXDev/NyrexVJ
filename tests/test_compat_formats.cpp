#include "check.hpp"

#include "control/midi_map.hpp"
#include "core/archive.hpp"
#include "core/composition.hpp"
#include "core/library_meta.hpp"
#include "core/preset.hpp"
#include "core/sha256.hpp"
#include "core/shortcuts.hpp"
#include "core/show_package.hpp"
#include "core/workspace.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifndef NYREXVJ_TEST_DATA
#error NYREXVJ_TEST_DATA is not defined
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

const char* const kReleaseName = "0.108.0";

fs::path compatDirectory() {
    return fs::path(NYREXVJ_TEST_DATA) / "compat";
}

std::string withoutCarriageReturns(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

std::string readText(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

std::string readFixture(const std::string& name) {
    return readText(compatDirectory() / name);
}

bool writeText(const fs::path& file, const std::string& text) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    return static_cast<bool>(stream);
}

json parsed(const std::string& text) {
    return json::parse(text, nullptr, false);
}

void useDataDir(const fs::path& path) {
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

bool contains(const json& whole, const json& part) {
    if (part.is_object()) {
        if (!whole.is_object()) {
            return false;
        }
        for (auto it = part.begin(); it != part.end(); ++it) {
            const auto found = whole.find(it.key());
            if (found == whole.end() || !contains(*found, it.value())) {
                return false;
            }
        }
        return true;
    }
    if (part.is_array()) {
        if (!whole.is_array() || whole.size() != part.size()) {
            return false;
        }
        for (size_t i = 0; i < part.size(); ++i) {
            if (!contains(whole[i], part[i])) {
                return false;
            }
        }
        return true;
    }
    return whole == part;
}

std::unique_ptr<nvj::Composition> makeFullComposition() {
    auto holder = std::make_unique<nvj::Composition>();
    nvj::Composition& comp = *holder;
    comp.name = "Format Fixture";
    comp.bpm = 126.5f;
    comp.beatsPerBar = 3;
    comp.autopilotSeed = 77u;
    comp.resolution = 2;
    comp.modulators.lfos[0].shape = nvj::LfoSquare;
    comp.modulators.lfos[0].rate = 3;
    comp.modulators.lfos[0].phase = 0.25f;
    comp.modulators.macros[0] = 0.8f;
    comp.master.level = 0.9f;
    comp.master.mix = 0.7f;
    comp.master.grade.hue = 0.1f;
    comp.master.grade.contrast = 1.2f;
    nvj::setEffect(comp.master.fx[0], nvj::effectIndexByName("Invert"));
    comp.layers[0].setCell(0, nvj::clipIndexByName("Plasma"));
    comp.layers[0].setCell(1, nvj::clipIndexByName("Tunnel"));
    comp.layers[0].activeColumn = 1;
    comp.layers[0].opacity = 0.6f;
    comp.layers[0].blend = nvj::BlendAdd;
    comp.layers[0].solo = true;
    comp.layers[0].mix = 0.8f;
    comp.layers[0].group = 1;
    comp.layers[0].speed = 1.5f;
    comp.layers[0].scale = 1.25f;
    comp.layers[0].transform.x = 0.2f;
    comp.layers[0].transform.rotation = 30.0f;
    comp.layers[0].grade.saturation = 1.4f;
    comp.layers[0].mods[0].band = nvj::BandBass;
    comp.layers[0].mods[0].amount = 0.3f;
    comp.layers[0].playback[0].in = 1.5;
    comp.layers[0].playback[0].out = 6.0;
    comp.layers[0].playback[0].speed = 0.5f;
    nvj::setEffect(comp.layers[0].fx[0], nvj::effectIndexByName("Trails"));
    comp.layers[0].fx[0].params = {0.9f, 0.4f, 0.3f, 0.2f};
    comp.layers[0].fx[0].opacity = 0.75f;
    nvj::setEffect(comp.layers[0].fx[2], nvj::effectIndexByName("Time Echo"));
    comp.layers[1].setCell(0, nvj::clipIndexByName("Kaleido"));
    comp.layers[1].bypass = true;
    comp.groups[1].opacity = 0.5f;
    comp.groups[1].blend = nvj::BlendAdd;
    comp.groups[1].bypass = true;
    nvj::setEffect(comp.groups[1].fx[0], nvj::effectIndexByName("Invert"));
    comp.crossfader.position = 0.25f;
    comp.crossfader.neutralBelow = true;
    comp.audioMix.master.gainDb = -3.0f;
    comp.deckUsed[2] = true;
    comp.deckNames[2] = "Second look";
    comp.decks[2].layers[0].setCell(0, nvj::clipIndexByName("Plasma"));
    comp.decks[2].layers[0].opacity = 0.4f;
    comp.decks[2].master.level = 0.5f;
    comp.deckSettings.seconds = 2.5f;
    comp.deckSettings.syncBeats = true;
    comp.deckSettings.beats = 8;
    return holder;
}

nvj::shortcuts::Table makeShortcutTable() {
    nvj::shortcuts::Table table;
    nvj::shortcuts::Binding tap;
    tap.key = "Q";
    tap.ctrl = true;
    table.set(nvj::shortcuts::Action::Tap, tap);
    table.set(nvj::shortcuts::Action::ToggleMultiview, nvj::shortcuts::Binding{});
    nvj::shortcuts::Binding blackout;
    blackout.key = "F9";
    table.set(nvj::shortcuts::Action::Blackout, blackout);
    return table;
}

const char* kLayout =
    "[Window][deck]\n"
    "Pos=0,23\n"
    "Size=1600,466\n"
    "Collapsed=0\n"
    "DockId=0x00000001,0\n"
    "\n"
    "[Window][output]\n"
    "Pos=0,491\n"
    "Size=399,211\n"
    "Collapsed=0\n"
    "DockId=0x00000005,0\n"
    "\n"
    "[Docking][Data]\n"
    "DockSpace   ID=0x7C6B3D9B Window=0xA87D555D Pos=0,23 Size=1600,848 Split=Y\n"
    "  DockNode  ID=0x00000001 Parent=0x7C6B3D9B SizeRef=1600,466 Selected=0x1\n"
    "  DockNode  ID=0x00000002 Parent=0x7C6B3D9B SizeRef=1600,380 Split=X\n";

std::vector<nvj::MidiBinding> makeBindings() {
    std::vector<nvj::MidiBinding> bindings(2);
    bindings[0].kind = nvj::MidiKind::ControlChange;
    bindings[0].channel = 3;
    bindings[0].number = 21;
    bindings[0].target = "layer/1/opacity";
    bindings[0].low = 0.0f;
    bindings[0].high = 1.0f;
    bindings[1].kind = nvj::MidiKind::Note;
    bindings[1].channel = 1;
    bindings[1].number = 60;
    bindings[1].target = "deck/next";
    return bindings;
}

nvj::LibraryMeta makeLibraryMeta() {
    nvj::LibraryMeta meta;
    meta.setFavorite("Plasma", true);
    meta.addTag("Plasma", "warm");
    meta.addTag("Tunnel", "tunnel");
    meta.addTag("Tunnel", "fast");
    return meta;
}

nvj::show::WriteRequest makeShowRequest() {
    nvj::show::WriteRequest request;
    request.name = "Format Fixture Show";
    request.notes = "Written for the compatibility tests";
    request.appVersion = kReleaseName;
    request.created = "2026-12-04T10:00:00Z";
    nvj::show::SourceItem composition;
    composition.kind = nvj::show::Kind::Composition;
    composition.name = "composition.json";
    composition.data = readFixture("composition_v0.50.0.json");
    composition.fromData = true;
    request.items.push_back(composition);
    nvj::show::SourceItem cues;
    cues.kind = nvj::show::Kind::Cues;
    cues.name = "cues.json";
    cues.data = readFixture("cues_v0.50.0.json");
    cues.fromData = true;
    request.items.push_back(cues);
    return request;
}

int writeFixtures(const fs::path& directory) {
    std::error_code ec;
    fs::create_directories(directory, ec);
    bool ok = true;
    ok = writeText(directory / "composition_v0.108.0.json", nvj::compositionToJson(*makeFullComposition())) && ok;
    ok = writeText(directory / "shortcuts_v1.json", makeShortcutTable().toJson()) && ok;
    ok = writeText(directory / "workspace_v1.ini", nvj::workspace::compose(kLayout, 1920, 1080, kReleaseName)) && ok;
    ok = writeText(directory / "controls_v1.json", nvj::bindingsToJson(makeBindings())) && ok;
    ok = writeText(directory / "library_v1.json", makeLibraryMeta().toJson()) && ok;
    const nvj::show::WriteResult shown = nvj::show::writePackage(makeShowRequest(), directory / "show_v1.nyxshow", true);
    ok = shown.ok && ok;
    return ok ? 0 : 1;
}

void testFixturesAreComplete() {
    const char* names[] = {
        "composition_v0.50.0.json", "composition_older_minimal.json", "composition_v0.108.0.json", "settings_v0.50.0.json", "settings_v0.102.0.json", "cues_v0.50.0.json", "timeline_v0.50.0.json", "venue_v0.50.0.json", "midi-profile_v0.50.0.json",
        "shortcuts_v1.json", "shortcuts_older.json", "workspace_v1.ini", "workspace_older.ini", "controls_v1.json", "controls_older.json", "library_v1.json", "show_v1.nyxshow"};
    for (const char* name : names) {
        std::error_code ec;
        CHECK(fs::exists(compatDirectory() / name, ec));
    }
}

void testComposition() {
    const std::string text = readFixture("composition_v0.108.0.json");
    CHECK(!text.empty());
    const auto loadedHolder = std::make_unique<nvj::Composition>();
    nvj::Composition& loaded = *loadedHolder;
    std::string error;
    std::vector<std::string> warnings;
    CHECK(nvj::compositionFromJson(text, loaded, error, &warnings));
    CHECK(warnings.empty());
    CHECK(loaded.name == "Format Fixture" && loaded.bpm == 126.5f && loaded.beatsPerBar == 3 && loaded.autopilotSeed == 77u && loaded.resolution == 2);
    CHECK(loaded.modulators.lfos[0].shape == nvj::LfoSquare && loaded.modulators.lfos[0].rate == 3 && loaded.modulators.macros[0] == 0.8f);
    CHECK(loaded.master.level == 0.9f && loaded.master.mix == 0.7f && loaded.master.fx[0].effect == nvj::effectIndexByName("Invert"));
    CHECK(loaded.layers[0].cells[0] == nvj::clipIndexByName("Plasma") && loaded.layers[0].cells[1] == nvj::clipIndexByName("Tunnel"));
    CHECK(loaded.layers[0].opacity == 0.6f && loaded.layers[0].blend == nvj::BlendAdd && loaded.layers[0].solo && loaded.layers[0].group == 1);
    CHECK(loaded.layers[0].transform.x == 0.2f && loaded.layers[0].transform.rotation == 30.0f);
    CHECK(loaded.layers[0].playback[0].in == 1.5 && loaded.layers[0].playback[0].out == 6.0 && loaded.layers[0].playback[0].speed == 0.5f);
    CHECK(loaded.layers[0].fx[0].effect == nvj::effectIndexByName("Trails") && loaded.layers[0].fx[0].opacity == 0.75f && loaded.layers[0].fx[0].params[0] == 0.9f);
    CHECK(loaded.layers[0].fx[2].effect == nvj::effectIndexByName("Time Echo"));
    CHECK(loaded.layers[1].bypass);
    CHECK(loaded.groups[1].opacity == 0.5f && loaded.groups[1].bypass && loaded.groups[1].blend == nvj::BlendAdd);
    CHECK(loaded.crossfader.position == 0.25f && loaded.crossfader.neutralBelow);
    CHECK(loaded.audioMix.master.gainDb == -3.0f);
    CHECK(loaded.deckUsed[2] && loaded.deckNames[2] == "Second look" && loaded.decks[2].layers[0].opacity == 0.4f && loaded.decks[2].master.level == 0.5f);
    CHECK(loaded.deckSettings.seconds == 2.5f && loaded.deckSettings.syncBeats && loaded.deckSettings.beats == 8);
    CHECK(contains(parsed(nvj::compositionToJson(loaded)), parsed(text)));
    CHECK(contains(parsed(nvj::compositionToJson(*makeFullComposition())), parsed(text)));

    const json doc = parsed(text);
    CHECK(doc["format"] == 2);
    json future = doc;
    future["format"] = 3;
    CHECK(!nvj::compositionFromJson(future.dump(), loaded, error));
    CHECK(error == "This preset was made with a newer version of NyrexVJ");
    json unknown = doc;
    unknown["fromTheFuture"] = {{"a", 1}};
    unknown["layers"][0]["alsoNew"] = true;
    unknown["decks"]["alsoNew"] = "x";
    CHECK(nvj::compositionFromJson(unknown.dump(), loaded, error));
    CHECK(loaded.layers[0].opacity == 0.6f);
}

void testPresetAndSessionFiles() {
    const fs::path data = fs::temp_directory_path() / "nvj-compat-formats-presets";
    useDataDir(data);
    const char* fixtures[] = {"composition_v0.50.0.json", "composition_older_minimal.json", "composition_v0.108.0.json"};
    for (const char* fixture : fixtures) {
        const std::string text = readFixture(fixture);
        CHECK(writeText(fs::path(nvj::presetsDirectory()) / "Fixture.json", text));
        const auto loaded = std::make_unique<nvj::Composition>();
        std::string error;
        CHECK(nvj::loadUserPreset("Fixture", *loaded, error));
        CHECK(loaded->name == "Fixture");
        CHECK(writeText(data / "autosave.json", text));
        const auto restored = std::make_unique<nvj::Composition>();
        CHECK(nvj::loadSession(*restored));
        restored->name = loaded->name;
        CHECK(nvj::compositionToJson(*restored) == nvj::compositionToJson(*loaded));
    }
    json newer = parsed(readFixture("composition_v0.108.0.json"));
    newer["format"] = 3;
    CHECK(writeText(data / "autosave.json", newer.dump()));
    const auto untouched = std::make_unique<nvj::Composition>();
    untouched->name = "Untouched";
    CHECK(!nvj::loadSession(*untouched));
    CHECK(untouched->name == "Untouched");
}

void testShortcuts() {
    const std::string text = readFixture("shortcuts_v1.json");
    CHECK(!text.empty());
    nvj::shortcuts::Table loaded;
    const nvj::shortcuts::LoadResult result = loaded.fromJson(text);
    CHECK(result.state == nvj::shortcuts::LoadState::Loaded && result.notes.empty());
    CHECK(loaded.get(nvj::shortcuts::Action::Tap).key == "Q" && loaded.get(nvj::shortcuts::Action::Tap).ctrl);
    CHECK(loaded.get(nvj::shortcuts::Action::Blackout).key == "F9");
    CHECK(parsed(loaded.toJson()) == parsed(text));
    CHECK(parsed(makeShortcutTable().toJson()) == parsed(text));

    nvj::shortcuts::Table lastRelease;
    const nvj::shortcuts::LoadResult lastResult = lastRelease.fromJson(readFixture("shortcuts_v0.132.0.json"));
    CHECK(lastResult.state == nvj::shortcuts::LoadState::Loaded && lastResult.notes.size() == 1);
    CHECK(!lastResult.notes.empty() && lastResult.notes[0].find("window.multiview") == 0);
    CHECK(lastRelease.get(nvj::shortcuts::Action::ToggleMultiview).empty());
    CHECK(lastRelease.get(nvj::shortcuts::Action::Tap).key == "Q" && lastRelease.get(nvj::shortcuts::Action::Blackout).key == "F9");
    CHECK(lastRelease.get(nvj::shortcuts::Action::CreatorArray) == nvj::shortcuts::Table{}.get(nvj::shortcuts::Action::CreatorArray));
    CHECK(lastRelease.get(nvj::shortcuts::Action::NodeRename) == nvj::shortcuts::Table{}.get(nvj::shortcuts::Action::NodeRename));

    nvj::shortcuts::Table older;
    const nvj::shortcuts::LoadResult olderResult = older.fromJson(readFixture("shortcuts_older.json"));
    CHECK(olderResult.state == nvj::shortcuts::LoadState::Loaded);
    CHECK(older.get(nvj::shortcuts::Action::Tap).key == "Q" && older.get(nvj::shortcuts::Action::Blackout).key == "F9");
    const nvj::shortcuts::Table defaults;
    for (int i = nvj::shortcuts::kGlobalActionCount; i < nvj::shortcuts::kActionCount; ++i) {
        const nvj::shortcuts::Action action = static_cast<nvj::shortcuts::Action>(i);
        if (action == nvj::shortcuts::Action::ToggleMultiview) {
            CHECK(older.get(action).empty());
            continue;
        }
        CHECK(older.get(action) == defaults.get(action));
    }
    CHECK(older.isDefault(nvj::shortcuts::Scope::Timeline) && older.isDefault(nvj::shortcuts::Scope::Node));

    json future = parsed(text);
    future["version"] = 2;
    future["bindings"]["aNewAction"] = "Ctrl+Z";
    nvj::shortcuts::Table kept = makeShortcutTable();
    const nvj::shortcuts::LoadResult newer = kept.fromJson(future.dump());
    CHECK(newer.state == nvj::shortcuts::LoadState::Newer && !newer.error.empty());
    CHECK(kept.get(nvj::shortcuts::Action::Tap).key == "Q");

    json noVersion = parsed(text);
    noVersion.erase("version");
    CHECK(kept.fromJson(noVersion.dump()).state == nvj::shortcuts::LoadState::Damaged);
    CHECK(kept.fromJson("not json").state == nvj::shortcuts::LoadState::Damaged);

    json unknownEntries = parsed(text);
    unknownEntries["bindings"]["tap"] = "Ctrl+NoSuchKey";
    unknownEntries["bindings"]["aNewAction"] = "F1";
    nvj::shortcuts::Table partial;
    const nvj::shortcuts::LoadResult partialResult = partial.fromJson(unknownEntries.dump());
    CHECK(partialResult.state == nvj::shortcuts::LoadState::Loaded && partialResult.notes.size() == 1);
    CHECK(partial.get(nvj::shortcuts::Action::Tap) == defaults.get(nvj::shortcuts::Action::Tap));
}

void testWorkspace() {
    const std::string text = withoutCarriageReturns(readFixture("workspace_v1.ini"));
    CHECK(!text.empty());
    nvj::workspace::Header header;
    const nvj::workspace::Check check = nvj::workspace::inspectFile(text, &header);
    CHECK(check.ok && check.windows == 2);
    CHECK(header.format == 1 && header.width == 1920 && header.height == 1080 && header.app == kReleaseName);
    CHECK(withoutCarriageReturns(nvj::workspace::compose(kLayout, 1920, 1080, kReleaseName)) == text);

    nvj::workspace::Header olderHeader;
    const nvj::workspace::Check older = nvj::workspace::inspectFile(withoutCarriageReturns(readFixture("workspace_older.ini")), &olderHeader);
    CHECK(older.ok && olderHeader.format == 1 && olderHeader.app.empty() && olderHeader.width == 0);

    std::string future = text;
    future.replace(future.find("format=1"), 8, "format=2");
    const nvj::workspace::Check refused = nvj::workspace::inspectFile(future);
    CHECK(!refused.ok && refused.reason == "This workspace was saved by a newer version of NyrexVJ");
    std::string unnumbered = text;
    unnumbered.erase(unnumbered.find("; format=1\n"), 11);
    CHECK(!nvj::workspace::inspectFile(unnumbered).ok);
    CHECK(!nvj::workspace::inspectFile("[Window][deck]\nPos=0,0\n").ok);

    const fs::path data = fs::temp_directory_path() / "nvj-compat-formats-workspace";
    std::error_code ec;
    fs::remove_all(data, ec);
    CHECK(writeText(nvj::workspace::folder(data) / "Fixture.ini", text));
    CHECK(writeText(nvj::workspace::folder(data) / "Newer.ini", future));
    const std::vector<nvj::workspace::Entry> entries = nvj::workspace::list(data);
    CHECK(entries.size() == 2);
    for (const nvj::workspace::Entry& entry : entries) {
        CHECK(entry.valid == (entry.name == "Fixture"));
    }
    std::string layout;
    CHECK(nvj::workspace::load(data, "Fixture", layout).ok);
    CHECK(!nvj::workspace::load(data, "Newer", layout).ok);
    CHECK(readText(nvj::workspace::folder(data) / "Newer.ini") == future);
}

void testControlMapping() {
    const std::string text = readFixture("controls_v1.json");
    CHECK(!text.empty());
    std::vector<nvj::MidiBinding> bindings;
    CHECK(nvj::bindingsFromJson(text, bindings));
    CHECK(bindings.size() == 2);
    if (bindings.size() == 2) {
        CHECK(bindings[0].kind == nvj::MidiKind::ControlChange && bindings[0].channel == 3 && bindings[0].number == 21 && bindings[0].target == "layer/1/opacity");
        CHECK(bindings[1].kind == nvj::MidiKind::Note && bindings[1].number == 60 && bindings[1].target == "deck/next");
    }
    CHECK(parsed(nvj::bindingsToJson(bindings)) == parsed(text));
    CHECK(parsed(nvj::bindingsToJson(makeBindings())) == parsed(text));

    std::vector<nvj::MidiBinding> older;
    CHECK(nvj::bindingsFromJson(readFixture("controls_older.json"), older));
    CHECK(older.size() == 2 && older[0].low == 0.0f && older[0].high == 1.0f);

    json future = parsed(text);
    future["version"] = 2;
    std::vector<nvj::MidiBinding> kept = makeBindings();
    CHECK(!nvj::bindingsFromJson(future.dump(), kept));
    CHECK(kept.size() == 2);
    future["version"] = "2";
    CHECK(nvj::bindingsFromJson(future.dump(), kept));
}

void testLibraryFile() {
    const std::string text = readFixture("library_v1.json");
    CHECK(!text.empty());
    nvj::LibraryMeta meta;
    std::string error;
    CHECK(meta.fromJson(text, error));
    CHECK(meta.favorite("Plasma") && meta.tags("Plasma").size() == 1 && meta.tags("Tunnel").size() == 2);
    CHECK(parsed(meta.toJson()) == parsed(text));
    CHECK(parsed(makeLibraryMeta().toJson()) == parsed(text));

    json future = parsed(text);
    future["version"] = 2;
    nvj::LibraryMeta refused;
    CHECK(!refused.fromJson(future.dump(), error));
    CHECK(error.find("newer version") != std::string::npos);
    CHECK(refused.size() == 0);

    const fs::path data = fs::temp_directory_path() / "nvj-compat-formats-library";
    std::error_code ec;
    fs::remove_all(data, ec);
    CHECK(writeText(data / "library_meta.json", future.dump(2)));
    nvj::LibraryMeta onDisk;
    CHECK(!nvj::loadLibraryMetaFile(onDisk, data / "library_meta.json", error));
    CHECK(!fs::exists(data / "library_meta.json", ec));
    CHECK(readText(data / "library_meta.broken.json") == future.dump(2));
}

std::string rawPackage(const std::string& manifestText, unsigned headerVersion, unsigned footerVersion) {
    const auto put32 = [](std::string& out, unsigned value) {
        for (int i = 0; i < 4; ++i) {
            out.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
        }
    };
    const auto put64 = [](std::string& out, unsigned long long value) {
        for (int i = 0; i < 8; ++i) {
            out.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
        }
    };
    std::string out;
    out.append("NYXSHOW\0", 8);
    put32(out, headerVersion);
    put32(out, 0);
    const unsigned long long manifestOffset = 16;
    out += manifestText;
    put64(out, manifestOffset);
    put32(out, static_cast<unsigned>(manifestText.size()));
    put32(out, nvj::archive::crc32Update(0, reinterpret_cast<const unsigned char*>(manifestText.data()), manifestText.size()));
    put32(out, footerVersion);
    put32(out, 0);
    out.append("NYXSHEND", 8);
    return out;
}

void testShowPackage() {
    const fs::path file = compatDirectory() / "show_v1.nyxshow";
    const nvj::show::Inspection inspection = nvj::show::inspectPackage(file);
    CHECK(inspection.ok);
    CHECK(inspection.manifest.version == 1 && inspection.manifest.appVersion == kReleaseName && inspection.manifest.name == "Format Fixture Show");
    CHECK(inspection.manifest.items.size() == 2);
    const nvj::show::Item* composition = nullptr;
    for (const nvj::show::Item& item : inspection.manifest.items) {
        if (item.kind == nvj::show::Kind::Composition) {
            composition = &item;
        }
    }
    CHECK(composition != nullptr);
    if (composition != nullptr) {
        std::string data;
        std::string error;
        CHECK(nvj::show::readItemData(file, *composition, 8u * 1024u * 1024u, data, error));
        const auto loaded = std::make_unique<nvj::Composition>();
        CHECK(nvj::compositionFromJson(data, *loaded, error));
        CHECK(loaded->name == "Compat Fixture");
        CHECK(withoutCarriageReturns(data) == withoutCarriageReturns(readFixture("composition_v0.50.0.json")));
    }

    json manifest;
    manifest["format"] = "nyrexvj-show";
    manifest["version"] = 2;
    manifest["name"] = "from the future";
    manifest["files"] = json::array();
    const fs::path scratch = fs::temp_directory_path() / "nvj-compat-formats-show";
    std::error_code ec;
    fs::remove_all(scratch, ec);
    CHECK(writeText(scratch / "newer.nyxshow", rawPackage(manifest.dump(), 2, 2)));
    const nvj::show::Inspection newer = nvj::show::inspectPackage(scratch / "newer.nyxshow");
    CHECK(!newer.ok && newer.error == "The package was made by a newer version of NyrexVJ");
    manifest["version"] = 1;
    CHECK(writeText(scratch / "plain.nyxshow", rawPackage(manifest.dump(), 1, 1)));
    CHECK(nvj::show::inspectPackage(scratch / "plain.nyxshow").ok);
    manifest["version"] = 2;
    CHECK(writeText(scratch / "manifest-newer.nyxshow", rawPackage(manifest.dump(), 1, 1)));
    const nvj::show::Inspection onlyManifest = nvj::show::inspectPackage(scratch / "manifest-newer.nyxshow");
    CHECK(!onlyManifest.ok && onlyManifest.error == "The package was made by a newer version of NyrexVJ");
    CHECK(nvj::show::inspectPackage(scratch / "missing.nyxshow").ok == false);
}

}

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--write-fixtures") {
        return writeFixtures(argv[2]);
    }
    testFixturesAreComplete();
    testComposition();
    testPresetAndSessionFiles();
    testShortcuts();
    testWorkspace();
    testControlMapping();
    testLibraryFile();
    testShowPackage();
    return testing::finish();
}
