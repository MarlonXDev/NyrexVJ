#include "check.hpp"

#include "control/dmx_map.hpp"
#include "control/event_graph.hpp"
#include "control/link_bridge_setup.hpp"
#include "control/midi_map.hpp"
#include "core/cell_files.hpp"
#include "core/clip_list.hpp"
#include "core/collab_session.hpp"
#include "core/composition.hpp"
#include "core/cover_settings.hpp"
#include "core/cue_list.hpp"
#include "core/dj_show.hpp"
#include "core/effect_chain.hpp"
#include "core/fixture_library.hpp"
#include "core/i18n.hpp"
#include "core/library_meta.hpp"
#include "core/lineup.hpp"
#include "core/lineup_json.hpp"
#include "core/node_graph.hpp"
#include "core/official_plugins.hpp"
#include "core/offline_render.hpp"
#include "core/output_map_json.hpp"
#include "core/pack_workflow.hpp"
#include "core/param_animation.hpp"
#include "core/particles.hpp"
#include "core/pixel_map.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_manifest.hpp"
#include "core/preset.hpp"
#include "core/preset_json.hpp"
#include "core/remote_input.hpp"
#include "core/settings.hpp"
#include "core/shortcuts.hpp"
#include "core/show_package.hpp"
#include "core/show_timeline.hpp"
#include "core/slice_layout.hpp"
#include "core/spatial_map.hpp"
#include "core/stage_sim.hpp"
#include "core/stage_toolkit.hpp"
#include "core/stream_secrets.hpp"
#include "core/text_doc.hpp"
#include "core/venue_setup.hpp"
#include "core/video_transition.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/scene_doc.hpp"
#include "update/update_logic.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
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

struct Reader {
    std::string name;
    std::string text;
    std::function<bool(const std::string&)> read;
};

void addLiveFiles(std::vector<Reader>& list) {
    const nvj::Composition& look = nvj::factoryPresets().front();
    list.push_back({"column", nvj::cellfile::columnToText(look, 0), [](const std::string& text) {
        nvj::Composition comp;
        std::string error;
        return nvj::cellfile::columnFromText(text, comp, 1, error);
    }});
    nvj::cliplist::Doc clips;
    clips.mode = nvj::cliplist::Mode::Stack;
    clips.items = {{"Plasma", 8.0f, 0.5f, nvj::BlendNormal}, {"Tunnel", 4.0f, 1.0f, nvj::BlendNormal}};
    list.push_back({"clip list", nvj::cliplist::toJson(clips), [](const std::string& text) {
        nvj::cliplist::Doc doc;
        std::string error;
        return nvj::cliplist::fromJson(text, doc, error);
    }});
    nvj::videotrans::Doc wipe;
    wipe.clip = "Smoke.mov";
    wipe.softCut = 0.1f;
    list.push_back({"video transition", nvj::videotrans::toJson(wipe), [](const std::string& text) {
        nvj::videotrans::Doc doc;
        std::string error;
        return nvj::videotrans::fromJson(text, doc, error);
    }});
    nvj::ParamAnimation anim;
    anim.source = nvj::AnimBeats;
    anim.useRange = true;
    anim.phaseLock = true;
    anim.fall = 0.5f;
    anim.envelope = {{0.0f, 0.0f, 0}, {0.5f, 1.0f, 1}, {1.0f, 0.0f, 0}};
    list.push_back({"animation", nvj::animationToJson(anim), [](const std::string& text) {
        nvj::ParamAnimation read;
        return nvj::animationFromJson(text, read);
    }});
    list.push_back({"effect chain", nvj::chain::chainToJson(look.layers[0].fx, "Two effects"), [](const std::string& text) {
        nvj::chain::ChainDoc doc;
        std::string error;
        return nvj::chain::chainFromJson(text, doc, error);
    }});
    nvj::ShowTimeline timeline;
    timeline.lanes.push_back({"master.level", false, {{0.0, 0.0f, nvj::KeyShape::Linear}, {4.0, 1.0f, nvj::KeyShape::Linear}}});
    timeline.tracks.push_back({"Clips", nvj::TrackKind::Clip, 1, {0.6f, 0.5f, 0.9f}, false, false, {{1, 0.0, 4.0, "Plasma", "Start", {0.2f, 0.4f, 0.8f}, 0.5, 0.5, 1.0}, {2, 4.0, 8.0, "Tunnel", "", {0.2f, 0.4f, 0.8f}}}});
    timeline.nextBlockId = 3;
    list.push_back({"timeline", nvj::timelineToJson(timeline), [](const std::string& text) {
        nvj::ShowTimeline read;
        return nvj::timelineFromJson(text, read);
    }});
    list.push_back({"cues", nvj::cuesToJson({{1.5, "deck.next", 1.0f}, {12.0, "master.level", 0.5f}}), [](const std::string& text) {
        std::vector<nvj::Cue> cues;
        return nvj::cuesFromJson(text, cues);
    }});
    nvj::LineUp lineup;
    lineup.title = "Friday";
    lineup.entries.push_back({1, "First", "Note", "", "", 22 * 60, 0, 1});
    lineup.entries.push_back({2, "Second", "", "", "", 23 * 60, 1, -1, true});
    list.push_back({"line-up", nvj::lineUpToJson(lineup, {1, 1000}).dump(), [](const std::string& text) {
        nvj::LineUp read;
        nvj::LineUpProgress progress;
        nvj::lineUpFromJson(json::parse(text), read, progress, 4, 8);
        return !read.entries.empty();
    }});
}

void addControlFiles(std::vector<Reader>& list) {
    list.push_back({"DMX input", nvj::dmxBindingsToJson({{0, 1, true, "master.level", 0.0f, 1.0f}, {2, 7, false, "layer1.opacity", 0.2f, 0.8f}}), [](const std::string& text) {
        std::vector<nvj::DmxBinding> bindings;
        int skipped = 0;
        std::string error;
        return nvj::dmxBindingsFromJson(text, bindings, skipped, error);
    }});
    std::vector<nvj::MidiBinding> midi;
    const std::string controller = nvj::builtinControllerProfiles().front();
    CHECK(nvj::builtinControllerProfile(controller, midi));
    midi.resize(std::min<size_t>(midi.size(), 12));
    list.push_back({"MIDI profile", nvj::profileToJson(controller, midi, {"F0 7E F7", "F0 7F F7"}), [](const std::string& text) {
        std::vector<nvj::MidiBinding> bindings;
        std::string error;
        nvj::deviceSetupFromJson(text);
        return nvj::profileFromJson(text, bindings, error);
    }});
    list.push_back({"MIDI assignments", nvj::bindingsToJson(midi, {"F0 7E F7", ""}), [](const std::string& text) {
        std::vector<nvj::MidiBinding> bindings;
        nvj::deviceSetupFromJson(text);
        return nvj::bindingsFromJson(text, bindings);
    }});
    nvj::EventGraph events;
    for (int i = 0; i < 4; ++i) {
        nvj::EventNode node;
        node.id = i + 1;
        node.type = static_cast<nvj::EventNodeType>(i);
        node.in = {i, 0};
        node.target = "master.level";
        events.nodes.push_back(node);
    }
    events.comments.push_back({});
    list.push_back({"events", nvj::eventGraphToJson(events), [](const std::string& text) {
        nvj::EventGraph read;
        return nvj::eventGraphFromJson(text, read);
    }});
    list.push_back({"shortcuts", nvj::shortcuts::Table().toJson(), [](const std::string& text) {
        nvj::shortcuts::Table table;
        table.fromJson(text);
        return true;
    }});
    nvj::DjLibrary dj;
    nvj::DjSet set;
    set.name = "Friday";
    set.songs.push_back({"Song", "Drop", 174.0, {{}}});
    set.cueSets.push_back({"Drop", {{0.0, "deck.next", 1.0f}, {16.0, "master.level", 0.5f}}});
    set.commands.push_back({});
    dj.sets.push_back(set);
    list.push_back({"DJ show", nvj::djLibraryToJson(dj), [](const std::string& text) {
        nvj::DjLibrary read;
        return nvj::djLibraryFromJson(text, read);
    }});
    nvj::RemoteInputConfig remote;
    list.push_back({"remote inputs", nvj::remoteInputsToJson(remote).dump(), [](const std::string& text) {
        nvj::RemoteInputConfig read;
        nvj::remoteInputsFromJson(json::parse(text), read);
        return true;
    }});
    nvj::collab::UserTable users;
    nvj::collab::UserRecord made;
    std::string error;
    CHECK(users.add("Second", nvj::collab::Role::Editor, nvj::collab::systemRandom(), made, error));
    list.push_back({"team", users.toJson(), [](const std::string& text) {
        nvj::collab::UserTable table;
        std::string problem;
        return table.fromJson(text, problem);
    }});
}

void addStageFiles(std::vector<Reader>& list) {
    nvj::OutputSet outputs = nvj::defaultOutputs();
    outputs[0].enabled = true;
    CHECK(nvj::addSlice(outputs[0]));
    list.push_back({"venue", nvj::venueToJson("Club", outputs).dump(), [](const std::string& text) {
        nvj::OutputSet read = nvj::defaultOutputs();
        std::string name;
        std::string error;
        return nvj::venueFromJson(json::parse(text), name, read, error);
    }});
    nvj::SliceLayout layout = nvj::builtinSliceLayouts().front();
    layout.name = "Mine";
    list.push_back({"slice layouts", nvj::sliceLayoutsToJson({layout}), [](const std::string& text) {
        std::vector<nvj::SliceLayout> read;
        int skipped = 0;
        std::string error;
        return nvj::sliceLayoutsFromJson(text, read, skipped, error);
    }});
    nvj::Personality fixture = nvj::builtinPersonalities().front();
    fixture.name = "Mine";
    list.push_back({"fixture library", nvj::libraryToJson({fixture}), [](const std::string& text) {
        std::vector<nvj::Personality> read;
        int skipped = 0;
        std::string error;
        return nvj::libraryFromJson(text, read, skipped, error);
    }});
    nvj::PixelMapConfig pixels;
    pixels.fixtures.push_back({});
    pixels.fixtures.back().name = "Left";
    pixels.fixtures.back().points = {{}, {}};
    pixels.personalities.push_back(fixture);
    list.push_back({"pixel map", nvj::pixelMapToJson(pixels), [](const std::string& text) {
        nvj::PixelMapConfig read;
        return nvj::pixelMapFromJson(text, read);
    }});
    nvj::StageSimConfig stage;
    stage.platforms.push_back({});
    stage.walls.push_back({});
    stage.views.push_back({});
    list.push_back({"stage", nvj::stageToJson(stage), [](const std::string& text) {
        nvj::StageSimConfig read;
        return nvj::stageFromJson(text, read);
    }});
    nvj::StageProfileSet profiles;
    profiles.profiles.push_back({});
    profiles.profiles.back().name = "Club";
    list.push_back({"stage profiles", nvj::stageProfilesToJson(profiles), [](const std::string& text) {
        nvj::StageProfileSet read;
        return nvj::stageProfilesFromJson(text, read);
    }});
    nvj::SpatialMapping spatial;
    spatial.surfaces.push_back({});
    spatial.points.push_back({});
    list.push_back({"spatial mapping", nvj::spatialToJson(spatial).dump(), [](const std::string& text) {
        nvj::SpatialMapping read;
        return nvj::spatialFromJson(json::parse(text), read);
    }});
}

void addCreatorFiles(std::vector<Reader>& list) {
    const std::vector<nvj::ExampleGraph>& examples = nvj::exampleGraphs();
    for (size_t i = 0; i < examples.size(); i += 7) {
        list.push_back({std::string("nodes of ") + examples[i].name, nvj::graphToJson(examples[i].build()), [](const std::string& text) {
            nvj::GraphDocument read;
            std::string error;
            return nvj::graphFromJson(text, read, error);
        }});
    }
    const std::vector<nvj::BuiltinDocInfo>& scenes = nvj::builtinDocs();
    for (size_t i = 0; i < scenes.size(); i += 5) {
        list.push_back({"3D scene " + std::to_string(i), nvj::docToJson(scenes[i].make()), [](const std::string& text) {
            nvj::SceneDoc read;
            std::string error;
            return nvj::docFromJson(text, read, error);
        }});
    }
    list.push_back({"materials", nvj::materialPresetsToJson({{"Steel", {}}, {"Glass", {}}}), [](const std::string& text) {
        std::vector<nvj::DocMaterialPreset> read;
        std::string error;
        return nvj::materialPresetsFromJson(text, read, error);
    }});
    list.push_back({"text", nvj::text::textDocToJson({}), [](const std::string& text) {
        nvj::text::TextDoc read;
        std::string error;
        return nvj::text::textDocFromJson(text, read, error);
    }});
    list.push_back({"particles", nvj::particles::paramsToJson({}), [](const std::string& text) {
        nvj::particles::Params read;
        std::string error;
        return nvj::particles::paramsFromJson(text, read, error);
    }});
    list.push_back({"cover", nvj::coverSettingsToText({}), [](const std::string& text) {
        nvj::coverSettingsFromText(text);
        return true;
    }});
    list.push_back({"offline render", nvj::offline::specToJson({}), [](const std::string& text) {
        nvj::offline::JobSpec read;
        std::string problem;
        return nvj::offline::specFromJson(text, read, problem);
    }});
    nvj::LibraryMeta tags;
    tags.setFavorite("Plasma", true);
    tags.addTag("Tunnel", "blue");
    list.push_back({"library tags", tags.toJson(), [](const std::string& text) {
        nvj::LibraryMeta read;
        std::string error;
        return read.fromJson(text, error);
    }});
}

void addPackageFiles(std::vector<Reader>& list) {
    const std::string hash(64, 'a');
    nvj::show::Manifest manifest;
    manifest.name = "Friday";
    manifest.appVersion = "0.136.0";
    manifest.items.push_back({nvj::show::Kind::Composition, "composition.json", 200, 0, hash, "CC0"});
    manifest.items.push_back({nvj::show::Kind::Media, "clip.mov", 4000, 0, hash, ""});
    manifest.plugins = {"org.example.lights"};
    for (const nvj::show::Format format : {nvj::show::Format::Show, nvj::show::Format::Pack}) {
        manifest.format = format;
        manifest.meta.id = "org.example.pack";
        manifest.meta.version = "1.2.0";
        manifest.meta.dependencies = {{"org.example.other", "1.0.0"}};
        list.push_back({format == nvj::show::Format::Show ? "show package" : "community package", nvj::show::manifestToJson(manifest), [format](const std::string& text) {
            nvj::show::Manifest read;
            std::vector<std::string> warnings;
            std::string error;
            return nvj::show::manifestFromJson(text, {}, read, warnings, error, format);
        }});
    }
    nvj::pack::Record record;
    record.id = "org.example.pack";
    record.version = "1.2.0";
    record.name = "Lights";
    record.dependencies = {{"org.example.other", "1.0.0"}};
    record.files = {{nvj::show::Kind::Preset, "Look.json", hash, 200}};
    record.skipped = {{nvj::show::Kind::Preset, "Other.json", hash, 200}};
    list.push_back({"installed package", nvj::pack::recordToJson(record), [](const std::string& text) {
        nvj::pack::Record read;
        return nvj::pack::recordFromJson(text, read);
    }});
    nvj::PluginConfig plugins;
    plugins.enabled = {"org.example.lights"};
    plugins.isolated = {"org.example.lights"};
    plugins.parameters["org.example.lights/main"] = {};
    plugins.values["org.example.lights/main"]["size"] = {};
    list.push_back({"plugin settings", nvj::pluginConfigToJson(plugins), [](const std::string& text) {
        nvj::pluginConfigFromJson(text);
        return true;
    }});
    list.push_back({"blocked plugins", nvj::pluginSafeListToJson({{"org.example.lights", "crashed", 1000}}), [](const std::string& text) {
        nvj::pluginSafeListFromJson(text);
        return true;
    }});
    list.push_back({"plugin description", R"({"format":"nyrexvj-plugin","version":1,"id":"org.example.lights","name":"Lights","pluginVersion":"1.0.0","api":{"major":1,"minor":0},"requires":["sources"],"category":"source","library":{"linux-x64":"lights.so","windows-x64":"lights.dll"}})", [](const std::string& text) {
        nvj::parseManifest(text, "plugins/lights", 1, 6, "linux-x64");
        return true;
    }});
    std::map<std::string, nvj::streamsecrets::Entry> secrets;
    secrets["output"] = {"rtmp://example.org/live/{1}", {"value"}};
    list.push_back({"stream addresses", nvj::streamsecrets::toText(secrets), [](const std::string& text) {
        std::map<std::string, nvj::streamsecrets::Entry> read;
        return nvj::streamsecrets::fromText(text, read);
    }});
    list.push_back({"language", R"({"code":"xx","name":"Other","translations":{"Open":"Auf","Close":"Zu"}})", [](const std::string& text) {
        std::string code;
        std::string name;
        std::string error;
        return nvj::parseUserLanguage(text, code, name, error);
    }});
    const std::string release = R"json({"tag_name":"v0.137.0","name":"NyrexVJ 0.137.0 (build 300)","body":"- New: a line","html_url":"https://example.org","prerelease":false,"draft":false,"assets":[{"name":"NyrexVJ.exe","browser_download_url":"https://example.org/a"}]})json";
    list.push_back({"release", release, [](const std::string& text) {
        nvj::ReleaseInfo read;
        std::string error;
        return nvj::parseRelease(text, read, error);
    }});
    list.push_back({"list of releases", "[" + release + "," + release + "]", [](const std::string& text) {
        std::vector<nvj::ReleaseInfo> read;
        int entries = 0;
        std::string error;
        return nvj::parseReleaseList(text, read, entries, error);
    }});
    list.push_back({"index of the Link bridge", R"({"format":"nyrexvj-link-bridge-index","formatVersion":1,"version":"1.2.0","protocol":1,"revision":2,"minAdapterRevision":1,"license":"GPL-2.0-or-later","assets":{"linux-x64":{"name":"nyrexvj-link-bridge-1.2.0-linux-x64.zip","sha256":")" + hash + R"(","size":200000}}})", [](const std::string& text) {
        nvj::linkbridge::ReleaseIndex read;
        std::string error;
        return nvj::linkbridge::parseReleaseIndex(text, read, error);
    }});
}

void testReaders() {
    std::vector<Reader> list;
    addLiveFiles(list);
    addControlFiles(list);
    addStageFiles(list);
    addCreatorFiles(list);
    addPackageFiles(list);
    std::mt19937 random(2026);
    int loaded = 0;
    int refused = 0;
    int threw = 0;
    for (const Reader& reader : list) {
        const json whole = json::parse(reader.text, nullptr, false);
        CHECK(!whole.is_discarded());
        const bool readable = !whole.is_discarded() && reader.read(reader.text);
        CHECK(readable);
        if (!readable) {
            std::printf("  %s cannot be read back: %s\n", reader.name.c_str(), reader.text.substr(0, 300).c_str());
            continue;
        }
        int failed = 0;
        std::string example;
        for (int round = 0; round < 400; ++round) {
            json doc = whole;
            damage(doc, random);
            const std::string text = doc.dump();
            try {
                ++(reader.read(text) ? loaded : refused);
            } catch (const std::exception& problem) {
                ++failed;
                example = problem.what();
            }
        }
        CHECK(failed == 0);
        threw += failed;
        if (failed > 0) {
            std::printf("  %s: %d damaged files threw, the last one with %s\n", reader.name.c_str(), failed, example.c_str());
        }
    }
    std::printf("  %d kinds of files: %d loaded, %d refused, %d threw\n", static_cast<int>(list.size()), loaded, refused, threw);
}

}

int main() {
    testShows();
    testSettings();
    testReaders();
    return testing::finish();
}
