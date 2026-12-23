#include "check.hpp"
#include "nyrexvj_build_info.h"

#include "control/midi_map.hpp"
#include "core/composition.hpp"
#include "core/cue_list.hpp"
#include "core/output_map.hpp"
#include "core/preset.hpp"
#include "core/settings.hpp"
#include "core/show_timeline.hpp"
#include "core/venue_setup.hpp"
#include "render/clip_library.hpp"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef NYREXVJ_TEST_DATA
#error NYREXVJ_TEST_DATA is not defined
#endif

namespace fs = std::filesystem;

namespace {

const char* const kNewest = "0.50.0";
const char* const kSettingsNewest = "0.137.0";

fs::path compatDirectory() {
    return fs::path(NYREXVJ_TEST_DATA) / "compat";
}

std::string readText(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

bool writeText(const fs::path& file, const std::string& text) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream << text;
    return static_cast<bool>(stream);
}

std::string frozen(const std::string& kind) {
    return kind + "_v" + (kind == "settings" ? kSettingsNewest : kNewest) + ".json";
}

nlohmann::json parsed(const std::string& text) {
    return nlohmann::json::parse(text, nullptr, false);
}

void useDataDir(const fs::path& path) {
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

nvj::Composition makeComposition() {
    nvj::Composition comp;
    comp.name = "Compat Fixture";
    comp.bpm = 132.0f;
    comp.beatsPerBar = 3;
    comp.layers[0].setCell(0, nvj::clipIndexByName("Plasma"));
    comp.layers[0].setCell(1, nvj::clipIndexByName("Tunnel"));
    comp.layers[0].activeColumn = 0;
    comp.layers[0].opacity = 0.75f;
    comp.layers[1].setCell(0, nvj::clipIndexByName("Kaleido"));
    comp.layers[1].bypass = true;
    comp.activeDeck = 0;
    return comp;
}

nvj::Settings makeSettings() {
    nvj::Settings settings;
    settings.monitors = {3, -1, 7, -1};
    settings.ltcDevice2 = "fixture-ltc-two";
    settings.oscZeroconf = true;
    settings.oscOutClips = true;
    settings.confirmQuit = false;
    settings.defaultTrigger = "piano";
    settings.clipStartDelayMs = 40;
    settings.clipAudioRate = 44100;
    settings.midiMiddleC4 = true;
    settings.cameraPicture[1] = 5;
    settings.snapshotFolder = "fixture-snapshots";
    settings.syncTempoFold = "half";
    settings.midiPickup = true;
    settings.remoteInputs.inputs[0].kind = nvj::RemoteKind::Osc;
    settings.remoteInputs.inputs[0].address = "/fixture/sensor";
    settings.remoteInputs.inputs[0].high = 4.0f;
    settings.dmx.input.kind = nvj::DmxInputKind::Sacn;
    settings.dmx.input.sacnFirst = 5;
    settings.dmx.lightLevel = 0.5f;
    settings.dmx.blackoutLight = false;
    settings.dmx.stripOutput = 2;
    settings.dmx.stripSide = nvj::StripSide::Right;
    settings.dmx.stripSize = nvj::StripSize::Medium;
    settings.dmx.stripOffset = 0.25f;
    settings.dmx.stripRgb = true;
    settings.dmx.input.feeds[1] = nvj::DmxFeed::Input;
    settings.dmx.input.loss = nvj::DmxLoss::Fade;
    settings.audioEventSensitivity = 0.75f;
    settings.audioTempoRange = "fast";
    settings.audioTempoFold = "half";
    settings.audioDelaySeconds = 2.5f;
    settings.audioDelayMusicData = false;
    settings.gpuMemoryReserveMb = 1024;
    settings.sceneEffects = "reduced";
    settings.sceneAntialias = 4;
    settings.browserSingleClick = true;
    settings.streamOut.targets = {{"Fixture world", "rtsp://127.0.0.1:8554/fixture", "", true}, {"Backup", "srt://127.0.0.1:9000", "", false}};
    settings.streamOut.from = "output:1";
    settings.streamOut.rateMode = 1;
    settings.streamOut.bitrate = 4500;
    settings.streamOut.sound = "mix";
    settings.sdiFrom = "output:2";
    settings.webcamFrom = "output:3";
    settings.scheduleMode = "ask";
    settings.lineUpMode = "auto";
    settings.planWarnSeconds = 90;
    settings.planGraceSeconds = 45;
    settings.cover.clip = "Plasma";
    settings.cover.color = {0.25f, 0.5f, 0.75f};
    settings.cover.fade = 1.5f;
    settings.cover.byItself = true;
    settings.cover.afterSeconds = 8.0f;
    settings.cover.stillFade = 2.0f;
    settings.cover.inRecording = false;
    settings.softShowLoad = false;
    settings.recordName = "{date} {dj}";
    settings.recordPerDj = true;
    {
        nvj::KeyBinding key;
        key.key = "J";
        key.shift = true;
        key.target = "layer/2/opacity";
        key.mode = nvj::KeyMode::Hold;
        key.low = 0.25f;
        settings.keyBindings.push_back(key);
    }
    settings.checkUpdates = false;
    settings.vsync = false;
    settings.fpsLimit = 60;
    settings.particleLimit = 4096;
    settings.showStatusBar = false;
    settings.convertMode = "automatic";
    settings.design = 1;
    settings.theme = "studio";
    settings.audioTracking = "improved";
    settings.audioChannel = "left";
    settings.audioLatencyMs = 40.0f;
    settings.audioCrossLow = 180.0f;
    settings.audioCrossHigh = 2500.0f;
    settings.audioAutoGain = false;
    settings.audioMain = "mix";
    settings.audioRecorder = "2";
    settings.audioInput1Mix = false;
    settings.audioReconnect = false;
    settings.audioExtra[0].device = "fixture-device-two";
    settings.audioExtra[0].gain = 2.0f;
    settings.audioExtra[0].mix = true;
    settings.audioExtra[2].device = "fixture-device-four";
    settings.audioExtra[2].gain = 0.5f;
    settings.audioExtra[2].mix = false;
    settings.syncMode = "mixxx";
    settings.linkEnabled = true;
    settings.linkQuantum = 8;
    settings.linkSendTempo = true;
    settings.linkStartStop = true;
    settings.mixxxEnabled = true;
    settings.mixxxDevice = "fixture-mixxx-port";
    settings.mixxxDeck = 3;
    settings.clipAudio = true;
    settings.clipAudioDevice = "fixture-sound-output";
    settings.clipAudioOffsetMs = 35.0f;
    settings.stageLinqEnabled = true;
    settings.videoGpu = "fixture-graphics-card";
    settings.linkBridgeEnabled = true;
    settings.linkBridgeConsent = "GPL-2.0-or-later 1.0.0";
    settings.metronome = true;
    settings.metronomeVolume = 0.25f;
    settings.colorPalette = {"#ff0000", "#00ff88"};
    settings.recordStartAt = 2;
    settings.recordLengthKind = 2;
    settings.recordLength = 16.0f;
    settings.recordIntoCell = true;
    settings.gamepadInput = true;
    settings.autoRestart = true;
    settings.autoRestartDelay = 12;
    settings.presetsNewestFirst = true;
    settings.hoverPreview = false;
    settings.oscOutLive = true;
    settings.deckZoom = 1.5f;
    settings.watchMediaFolders = true;
    settings.twitchCooldown = 7.0f;
    settings.omtEnabled = true;
    settings.omtName = "Fixture OMT";
    settings.clipAudioChannel = 3;
    settings.clipAudioOutputs[1].device = "fixture-sound-two";
    settings.clipAudioOutputs[1].channel = 5;
    settings.clipAudioOutputs[1].levelDb = -6.0f;
    settings.clipAudioOutputs[1].mute = true;
    settings.laser.source = nvj::laser::Source::Shape;
    settings.laser.shape = nvj::laser::Shape::Star;
    settings.laser.pps = 25000;
    settings.laser.size = 0.25f;
    settings.laser.brightness = 0.375f;
    settings.laserDac = "etherdream";
    settings.laserDacId = "fixture-dac";
    settings.streamDeck.enabled = true;
    settings.streamDeck.serial = "FIXTURE1";
    settings.streamDeck.brightness = 40;
    settings.streamDeck.mode = nvj::StreamDeckMode::Buttons;
    settings.streamDeck.firstLayer = 2;
    settings.streamDeck.keys = {{"Clear", "layer/1/clear", 1.0f}};
    settings.streamDeck.dials = {{"layer/1/opacity", 0.0625f, "layer/1/bypass"}};
    return settings;
}

nvj::OutputSet makeVenue() {
    nvj::OutputSet set = nvj::defaultOutputs();
    set[1].enabled = true;
    set[1].fullscreen = true;
    set[1].monitor = 2;
    set[1].name = "Left wall";
    set[1].map.slice = {0.0f, 0.0f, 0.55f, 1.0f};
    set[1].map.blend.right = 0.1f;
    set[1].color.saturation = 0.8f;
    return set;
}

std::vector<nvj::Cue> makeCues() {
    return {{1.5, "master/level", 0.5f}, {10.0, "deck/next", 1.0f}, {20.25, "master/blackout", 0.0f}};
}

nvj::ShowTimeline makeTimeline() {
    nvj::ShowTimeline timeline;
    const int lane = nvj::addLane(timeline, "master/level");
    nvj::insertKey(timeline, static_cast<size_t>(lane), {0.0, 0.0f, nvj::KeyShape::Linear});
    nvj::insertKey(timeline, static_cast<size_t>(lane), {8.0, 1.0f, nvj::KeyShape::Smooth});
    nvj::insertKey(timeline, static_cast<size_t>(lane), {16.0, 0.25f, nvj::KeyShape::Hold});
    nvj::setLoop(timeline, true, 4.0, 12.0);
    return timeline;
}

std::vector<nvj::MidiBinding> makeBindings() {
    std::vector<nvj::MidiBinding> bindings(2);
    bindings[0].kind = nvj::MidiKind::ControlChange;
    bindings[0].channel = 1;
    bindings[0].number = 7;
    bindings[0].target = "master/level";
    bindings[0].low = 0.0f;
    bindings[0].high = 1.0f;
    bindings[1].kind = nvj::MidiKind::Note;
    bindings[1].channel = 2;
    bindings[1].number = 36;
    bindings[1].target = "deck/next";
    return bindings;
}

std::string settingsText(const fs::path& scratch) {
    useDataDir(scratch);
    nvj::saveSettings(makeSettings());
    nlohmann::json doc = parsed(readText(scratch / "settings.json"));
    doc.erase("savedBy");
    return doc.dump(2);
}

int writeFixtures(const fs::path& directory) {
    std::error_code ec;
    fs::create_directories(directory, ec);
    bool ok = true;
    ok = writeText(directory / frozen("composition"), nvj::compositionToJson(makeComposition())) && ok;
    ok = writeText(directory / frozen("settings"), settingsText(fs::temp_directory_path() / "nyrexvj_compat_write")) && ok;
    ok = writeText(directory / frozen("venue"), nvj::venueToJson("Fixture Venue", makeVenue()).dump(2)) && ok;
    ok = writeText(directory / frozen("cues"), nvj::cuesToJson(makeCues())) && ok;
    ok = writeText(directory / frozen("timeline"), nvj::timelineToJson(makeTimeline())) && ok;
    ok = writeText(directory / frozen("midi-profile"), nvj::profileToJson("Fixture Controller", makeBindings())) && ok;
    return ok ? 0 : 1;
}

void testComposition() {
    const std::string text = readText(compatDirectory() / frozen("composition"));
    CHECK(!text.empty());
    nvj::Composition loaded;
    std::string error;
    std::vector<std::string> warnings;
    CHECK(nvj::compositionFromJson(text, loaded, error, &warnings));
    CHECK(warnings.empty());
    CHECK(loaded.name == "Compat Fixture");
    CHECK(loaded.bpm == 132.0f);
    CHECK(loaded.beatsPerBar == 3);
    CHECK(loaded.layers[0].cells[0] == nvj::clipIndexByName("Plasma"));
    CHECK(loaded.layers[0].cells[1] == nvj::clipIndexByName("Tunnel"));
    CHECK(loaded.layers[0].activeColumn == 0);
    CHECK(loaded.layers[0].opacity == 0.75f);
    CHECK(loaded.layers[1].cells[0] == nvj::clipIndexByName("Kaleido"));
    CHECK(loaded.layers[1].bypass);
    CHECK(parsed(nvj::compositionToJson(loaded)) == parsed(text));
    CHECK(parsed(nvj::compositionToJson(makeComposition())) == parsed(text));
}

void testCompositionOlderShapes() {
    nvj::Composition loaded;
    std::string error;
    std::vector<std::string> warnings;
    const std::string minimal = readText(compatDirectory() / "composition_older_minimal.json");
    CHECK(!minimal.empty());
    CHECK(nvj::compositionFromJson(minimal, loaded, error, &warnings));
    CHECK(loaded.layers[0].cells[0] == nvj::clipIndexByName("Plasma"));
    CHECK(loaded.layers[0].cells[1] == nvj::clipIndexByName("Plasma"));
    CHECK(loaded.bpm == 128.0f);
    CHECK(loaded.activeDeck == 0);
    for (const nvj::ClipPlayback& item : loaded.layers[0].playback) {
        CHECK(item.isDefault());
    }
    nvj::Composition withUnknown;
    nlohmann::json doc = parsed(readText(compatDirectory() / frozen("composition")));
    doc["somethingFromTheFuture"] = {{"a", 1}, {"b", {1, 2, 3}}};
    doc["layers"][0]["alsoNew"] = "x";
    CHECK(nvj::compositionFromJson(doc.dump(), withUnknown, error, &warnings));
    CHECK(withUnknown.name == "Compat Fixture");
    CHECK(withUnknown.layers[0].opacity == 0.75f);
    CHECK(!nvj::compositionFromJson("{\"layers\":[", withUnknown, error));
    CHECK(!error.empty());
    CHECK(!nvj::compositionFromJson("[]", withUnknown, error));
    CHECK(!nvj::compositionFromJson("{\"name\":\"no layers\"}", withUnknown, error));
}

void testSettings() {
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_compat_settings";
    useDataDir(scratch);
    const std::string text = readText(compatDirectory() / frozen("settings"));
    CHECK(!text.empty());
    CHECK(writeText(scratch / "settings.json", text));
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(!loaded.checkUpdates);
    CHECK(!loaded.vsync);
    CHECK(loaded.fpsLimit == 60);
    CHECK(loaded.particleLimit == 4096);
    CHECK(!loaded.showStatusBar);
    CHECK(loaded.convertMode == "automatic");
    CHECK(loaded.audioTracking == "improved");
    CHECK(loaded.audioChannel == "left");
    CHECK(loaded.audioLatencyMs == 40.0f);
    CHECK(loaded.audioCrossLow == 180.0f);
    CHECK(loaded.audioCrossHigh == 2500.0f);
    CHECK(!loaded.audioAutoGain && loaded.audioEventSensitivity == 0.75f && loaded.audioTempoRange == "fast" && loaded.audioTempoFold == "half");
    CHECK(loaded.audioDelaySeconds == 2.5f && !loaded.audioDelayMusicData);
    CHECK(loaded.gpuMemoryReserveMb == 1024 && loaded.browserSingleClick);
    CHECK(loaded.sceneEffects == "reduced" && loaded.sceneAntialias == 4);
    CHECK(loaded.scheduleMode == "ask" && loaded.lineUpMode == "auto" && loaded.planWarnSeconds == 90 && loaded.planGraceSeconds == 45);
    CHECK(loaded.cover == makeSettings().cover && !loaded.softShowLoad);
    CHECK(loaded.recordName == "{date} {dj}" && loaded.recordPerDj);
    CHECK(loaded.streamOut == makeSettings().streamOut && loaded.sdiFrom == "output:2" && loaded.webcamFrom == "output:3");
    CHECK(loaded.audioMain == "mix");
    CHECK(loaded.audioRecorder == "2");
    CHECK(!loaded.audioInput1Mix);
    CHECK(!loaded.audioReconnect);
    CHECK(loaded.audioExtra[0].device == "fixture-device-two" && loaded.audioExtra[0].gain == 2.0f && loaded.audioExtra[0].mix);
    CHECK(loaded.audioExtra[1].device.empty() && loaded.audioExtra[1].gain == 1.0f && loaded.audioExtra[1].mix);
    CHECK(loaded.audioExtra[2].device == "fixture-device-four" && loaded.audioExtra[2].gain == 0.5f && !loaded.audioExtra[2].mix);
    CHECK(loaded.syncMode == "mixxx");
    CHECK(loaded.linkEnabled && loaded.linkQuantum == 8 && loaded.linkSendTempo && loaded.linkStartStop);
    CHECK(loaded.mixxxEnabled && loaded.mixxxDevice == "fixture-mixxx-port" && loaded.mixxxDeck == 3);
    CHECK(loaded.clipAudio && loaded.clipAudioDevice == "fixture-sound-output" && loaded.clipAudioOffsetMs == 35.0f);
    CHECK(loaded.stageLinqEnabled);
    CHECK(loaded.videoGpu == "fixture-graphics-card");
    CHECK(loaded.linkBridgeEnabled && loaded.linkBridgeConsent == "GPL-2.0-or-later 1.0.0");
    CHECK(loaded.metronome && loaded.metronomeVolume == 0.25f);
    CHECK(loaded.colorPalette.size() == 2 && loaded.colorPalette[1] == "#00ff88");
    CHECK(loaded.recordStartAt == 2 && loaded.recordLengthKind == 2 && loaded.recordLength == 16.0f && loaded.recordIntoCell);
    CHECK(parsed(settingsText(scratch)) == parsed(text));

    CHECK(!loaded.videoZeroCopy && !loaded.hardwareSwapGroup && !loaded.swapGroupBarrier);
    CHECK(loaded.collabTls && loaded.collabTlsCert.empty() && loaded.collabTlsKey.empty() && !loaded.collabJoinTls);
    CHECK(loaded.oscZeroconf && loaded.oscOutClips && !loaded.oscOutAllChanges && !loaded.confirmQuit);
    CHECK(loaded.defaultTrigger == "piano" && loaded.defaultTarget == "own" && loaded.clipStartDelayMs == 40);
    CHECK(loaded.gamepadInput && loaded.autoRestart && loaded.autoRestartDelay == 12 && loaded.presetsNewestFirst && !loaded.hoverPreview);
    CHECK(loaded.oscOutLive && loaded.deckZoom == 1.5f && loaded.watchMediaFolders && loaded.twitchCooldown == 7.0f);
    CHECK(loaded.omtEnabled && loaded.omtName == "Fixture OMT" && loaded.clipAudioChannel == 3);
    CHECK(loaded.clipAudioOutputs[1].device == "fixture-sound-two" && loaded.clipAudioOutputs[1].channel == 5 && loaded.clipAudioOutputs[1].levelDb == -6.0f && loaded.clipAudioOutputs[1].mute && loaded.clipAudioOutputs[0].isDefault());
    CHECK(loaded.laser.source == nvj::laser::Source::Shape && loaded.laser.shape == nvj::laser::Shape::Star && loaded.laser.pps == 25000 && loaded.laser.size == 0.25f && loaded.laser.brightness == 0.375f);
    CHECK(loaded.laserDac == "etherdream" && loaded.laserDacId == "fixture-dac");
    CHECK(loaded.streamDeck.enabled && loaded.streamDeck.serial == "FIXTURE1" && loaded.streamDeck.brightness == 40 && loaded.streamDeck.mode == nvj::StreamDeckMode::Buttons && loaded.streamDeck.firstLayer == 2);
    CHECK(loaded.streamDeck.keys.size() == 1 && loaded.streamDeck.keys[0].target == "layer/1/clear" && loaded.streamDeck.dials.size() == 1 && loaded.streamDeck.dials[0].step == 0.0625f && loaded.streamDeck.dials[0].press == "layer/1/bypass");

    CHECK(loaded.clipAudioRate == 44100 && loaded.midiMiddleC4 && loaded.cameraPicture[1] == 5 && loaded.cameraPicture[0] == 0);
    CHECK(loaded.snapshotFolder == "fixture-snapshots");
    CHECK(loaded.syncTempoFold == "half");
    CHECK(loaded.midiPickup && loaded.remoteInputs == makeSettings().remoteInputs);
    CHECK(loaded.dmx.input.kind == nvj::DmxInputKind::Sacn && loaded.dmx.input.sacnFirst == 5 && loaded.dmx.lightLevel == 0.5f);
    CHECK(loaded.dmx.stripPadUniverses && !loaded.dmx.blackoutLight && loaded.dmx.input == makeSettings().dmx.input);
    CHECK(nvj::stripShape(loaded.dmx) == nvj::stripShape(makeSettings().dmx) && loaded.dmx.stripOutput == 2);

    useDataDir(scratch);
    const std::string fromHundredThirtyFour = readText(compatDirectory() / "settings_v0.134.0.json");
    CHECK(!fromHundredThirtyFour.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredThirtyFour));
    nvj::Settings hundredThirtyFour;
    CHECK(nvj::loadSettings(hundredThirtyFour));
    CHECK(hundredThirtyFour.syncTempoFold == "half" && !hundredThirtyFour.midiPickup && hundredThirtyFour.remoteInputs == nvj::RemoteInputConfig{});
    CHECK(!hundredThirtyFour.dmx.stripPadUniverses && hundredThirtyFour.dmx.lightLevel == 1.0f && hundredThirtyFour.dmx.input == nvj::DmxInputConfig{});
    CHECK(!hundredThirtyFour.audioAutoGain && hundredThirtyFour.audioDelaySeconds == 0.0f && hundredThirtyFour.audioTempoRange == "auto" && hundredThirtyFour.audioTempoFold == "off");
    CHECK(hundredThirtyFour.sceneEffects == "auto" && hundredThirtyFour.sceneAntialias == -1);
    CHECK(hundredThirtyFour.scheduleMode == "off" && hundredThirtyFour.lineUpMode == "off" && hundredThirtyFour.cover == nvj::CoverSettings{} && hundredThirtyFour.softShowLoad);
    CHECK(hundredThirtyFour.recordName == nvj::kDefaultRecordName && !hundredThirtyFour.recordPerDj);
    CHECK(hundredThirtyFour.gpuMemoryReserveMb == 0 && !hundredThirtyFour.browserSingleClick && hundredThirtyFour.streamOut == nvj::streamout::Settings{});

    useDataDir(scratch);
    const std::string fromHundredThirtyThree = readText(compatDirectory() / "settings_v0.133.0.json");
    CHECK(!fromHundredThirtyThree.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredThirtyThree));
    nvj::Settings hundredThirtyThree;
    CHECK(nvj::loadSettings(hundredThirtyThree));
    CHECK(hundredThirtyThree.syncTempoFold == "auto" && hundredThirtyThree.snapshotFolder == "fixture-snapshots");

    useDataDir(scratch);
    const std::string fromHundredThirtyTwo = readText(compatDirectory() / "settings_v0.132.0.json");
    CHECK(!fromHundredThirtyTwo.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredThirtyTwo));
    nvj::Settings hundredThirtyTwo;
    CHECK(nvj::loadSettings(hundredThirtyTwo));
    CHECK(hundredThirtyTwo.clipAudioRate == 48000 && !hundredThirtyTwo.midiMiddleC4 && hundredThirtyTwo.snapshotFolder.empty());
    CHECK(hundredThirtyTwo.cameraPicture == (std::array<int, nvj::kLiveInputSlots>{}));
    CHECK(hundredThirtyTwo.omtEnabled && hundredThirtyTwo.omtName == "Fixture OMT");

    useDataDir(scratch);
    const std::string fromHundredThirtyOne = readText(compatDirectory() / "settings_v0.131.0.json");
    CHECK(!fromHundredThirtyOne.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredThirtyOne));
    nvj::Settings hundredThirtyOne;
    CHECK(nvj::loadSettings(hundredThirtyOne));
    CHECK(!hundredThirtyOne.omtEnabled && hundredThirtyOne.omtName.empty() && hundredThirtyOne.clipAudioChannel == 1);
    CHECK(hundredThirtyOne.clipAudioOutputs[0].isDefault() && hundredThirtyOne.clipAudioOutputs[3].isDefault());
    CHECK(hundredThirtyOne.laser == nvj::laser::Settings{} && hundredThirtyOne.laserDac.empty() && hundredThirtyOne.laserDacId.empty());
    CHECK(defaultStreamDeck(hundredThirtyOne.streamDeck));
    CHECK(hundredThirtyOne.gamepadInput && hundredThirtyOne.watchMediaFolders);

    useDataDir(scratch);
    const std::string fromHundredTwentySeven = readText(compatDirectory() / "settings_v0.127.0.json");
    CHECK(!fromHundredTwentySeven.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredTwentySeven));
    nvj::Settings hundredTwentySeven;
    CHECK(nvj::loadSettings(hundredTwentySeven));
    CHECK(!hundredTwentySeven.gamepadInput && !hundredTwentySeven.autoRestart && hundredTwentySeven.autoRestartDelay == 5 && !hundredTwentySeven.presetsNewestFirst);
    CHECK(hundredTwentySeven.hoverPreview && !hundredTwentySeven.oscOutLive && hundredTwentySeven.deckZoom == 1.0f && !hundredTwentySeven.watchMediaFolders);
    CHECK(hundredTwentySeven.oscZeroconf && hundredTwentySeven.clipStartDelayMs == 40);

    useDataDir(scratch);
    const std::string fromHundredTwentySix = readText(compatDirectory() / "settings_v0.126.0.json");
    CHECK(!fromHundredTwentySix.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredTwentySix));
    nvj::Settings hundredTwentySix;
    CHECK(nvj::loadSettings(hundredTwentySix));
    CHECK(!hundredTwentySix.oscZeroconf && !hundredTwentySix.oscOutClips && !hundredTwentySix.oscOutAllChanges);
    CHECK(hundredTwentySix.confirmQuit && hundredTwentySix.defaultTrigger == "normal" && hundredTwentySix.defaultTarget == "own" && hundredTwentySix.clipStartDelayMs == 0);
    CHECK(hundredTwentySix.monitors[0] == 3 && hundredTwentySix.ltcDevice2 == "fixture-ltc-two");

    useDataDir(scratch);
    const std::string fromHundredTwenty = readText(compatDirectory() / "settings_v0.120.0.json");
    CHECK(!fromHundredTwenty.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredTwenty));
    nvj::Settings hundredTwenty;
    CHECK(nvj::loadSettings(hundredTwenty));
    CHECK(hundredTwenty.linkBridgeEnabled && hundredTwenty.linkBridgeConsent == "GPL-2.0-or-later 1.0.0");
    CHECK(hundredTwenty.videoGpu == "fixture-graphics-card");
    CHECK(!hundredTwenty.videoZeroCopy && !hundredTwenty.hardwareSwapGroup && !hundredTwenty.swapGroupBarrier);
    CHECK(hundredTwenty.collabTls && !hundredTwenty.collabJoinTls);

    useDataDir(scratch);
    const std::string fromHundredTwo = readText(compatDirectory() / "settings_v0.102.0.json");
    CHECK(!fromHundredTwo.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredTwo));
    nvj::Settings hundredTwo;
    CHECK(nvj::loadSettings(hundredTwo));
    CHECK(hundredTwo.videoGpu == "fixture-graphics-card");
    CHECK(!hundredTwo.linkBridgeEnabled && hundredTwo.linkBridgeConsent.empty());

    useDataDir(scratch);
    const std::string fromHundredOne = readText(compatDirectory() / "settings_v0.101.0.json");
    CHECK(!fromHundredOne.empty());
    CHECK(writeText(scratch / "settings.json", fromHundredOne));
    nvj::Settings hundredOne;
    CHECK(nvj::loadSettings(hundredOne));
    CHECK(hundredOne.stageLinqEnabled);
    CHECK(hundredOne.videoGpu == "auto");

    useDataDir(scratch);
    const std::string fromEightySeven = readText(compatDirectory() / "settings_v0.87.0.json");
    CHECK(!fromEightySeven.empty());
    CHECK(writeText(scratch / "settings.json", fromEightySeven));
    nvj::Settings eightySeven;
    CHECK(nvj::loadSettings(eightySeven));
    CHECK(eightySeven.syncMode == "mixxx");
    CHECK(eightySeven.clipAudio && eightySeven.clipAudioDevice == "fixture-sound-output" && eightySeven.clipAudioOffsetMs == 35.0f);
    CHECK(!eightySeven.stageLinqEnabled);
    CHECK(eightySeven.videoGpu == "auto");

    useDataDir(scratch);
    const std::string fromEightyOne = readText(compatDirectory() / "settings_v0.81.0.json");
    CHECK(!fromEightyOne.empty());
    CHECK(writeText(scratch / "settings.json", fromEightyOne));
    nvj::Settings eightyOne;
    CHECK(nvj::loadSettings(eightyOne));
    CHECK(eightyOne.syncMode == "mixxx");
    CHECK(eightyOne.mixxxEnabled && eightyOne.mixxxDevice == "fixture-mixxx-port" && eightyOne.mixxxDeck == 3);
    CHECK(!eightyOne.clipAudio && eightyOne.clipAudioDevice.empty() && eightyOne.clipAudioOffsetMs == 0.0f);

    useDataDir(scratch);
    nvj::Settings withoutFolders;
    CHECK(writeText(scratch / "settings.json", text));
    CHECK(nvj::loadSettings(withoutFolders));
    CHECK(withoutFolders.mediaFolders.empty());
    const nlohmann::json written = parsed(settingsText(scratch));
    CHECK(written.find("mediaFolders") == written.end());

    useDataDir(scratch);
    nlohmann::json withFolders = parsed(text);
    withFolders["mediaFolders"] = nlohmann::json::array({"/media/one", "/media/one", "", 5, "/media/bad\u0001", "/media/two", "/media/3", "/media/4", "/media/5", "/media/6", "/media/7", "/media/8", "/media/9"});
    CHECK(writeText(scratch / "settings.json", withFolders.dump()));
    nvj::Settings folders;
    CHECK(nvj::loadSettings(folders));
    CHECK(folders.mediaFolders.size() == 8);
    CHECK(folders.mediaFolders[0] == "/media/one" && folders.mediaFolders[1] == "/media/two" && folders.mediaFolders[7] == "/media/8");
    CHECK(nvj::saveSettings(folders));
    nvj::Settings again;
    CHECK(nvj::loadSettings(again));
    CHECK(again.mediaFolders == folders.mediaFolders);

    useDataDir(scratch);
    const std::string fromEighty = readText(compatDirectory() / "settings_v0.80.0.json");
    CHECK(!fromEighty.empty());
    CHECK(writeText(scratch / "settings.json", fromEighty));
    nvj::Settings eighty;
    CHECK(nvj::loadSettings(eighty));
    CHECK(eighty.syncMode == "link");
    CHECK(eighty.linkEnabled && eighty.linkQuantum == 8 && eighty.linkSendTempo && eighty.linkStartStop);
    CHECK(!eighty.mixxxEnabled && eighty.mixxxDevice.empty() && eighty.mixxxDeck == 0);
    CHECK(!eighty.clipAudio && eighty.clipAudioDevice.empty() && eighty.clipAudioOffsetMs == 0.0f);

    useDataDir(scratch);
    const std::string fromSeventyNine = readText(compatDirectory() / "settings_v0.79.0.json");
    CHECK(!fromSeventyNine.empty());
    CHECK(writeText(scratch / "settings.json", fromSeventyNine));
    nvj::Settings seventyNine;
    CHECK(nvj::loadSettings(seventyNine));
    CHECK(seventyNine.audioMain == "mix");
    CHECK(seventyNine.syncMode == "manual");
    CHECK(!seventyNine.linkEnabled && seventyNine.linkQuantum == 4 && !seventyNine.linkSendTempo && !seventyNine.linkStartStop);
    CHECK(!seventyNine.mixxxEnabled && seventyNine.mixxxDevice.empty() && seventyNine.mixxxDeck == 0);
    CHECK(!seventyNine.clipAudio && seventyNine.clipAudioDevice.empty() && seventyNine.clipAudioOffsetMs == 0.0f);

    useDataDir(scratch);
    const std::string fromSixtyFour = readText(compatDirectory() / "settings_v0.64.0.json");
    CHECK(!fromSixtyFour.empty());
    CHECK(writeText(scratch / "settings.json", fromSixtyFour));
    nvj::Settings sixtyFour;
    CHECK(nvj::loadSettings(sixtyFour));
    CHECK(sixtyFour.audioTracking == "improved");
    CHECK(sixtyFour.audioCrossLow == 180.0f);
    CHECK(sixtyFour.audioMain == "1");
    CHECK(sixtyFour.audioRecorder == "1");
    CHECK(sixtyFour.audioInput1Mix);
    CHECK(sixtyFour.audioReconnect);
    CHECK(!sixtyFour.linkEnabled && sixtyFour.linkQuantum == 4 && !sixtyFour.linkSendTempo && !sixtyFour.linkStartStop);
    CHECK(!sixtyFour.mixxxEnabled && sixtyFour.mixxxDevice.empty() && sixtyFour.mixxxDeck == 0);
    CHECK(!sixtyFour.clipAudio && sixtyFour.clipAudioDevice.empty() && sixtyFour.clipAudioOffsetMs == 0.0f);
    for (const nvj::AudioExtraInput& extra : sixtyFour.audioExtra) {
        CHECK(extra.device.empty() && extra.gain == 1.0f && extra.mix);
    }

    useDataDir(scratch);
    const std::string fromFifty = readText(compatDirectory() / "settings_v0.50.0.json");
    CHECK(!fromFifty.empty());
    CHECK(writeText(scratch / "settings.json", fromFifty));
    nvj::Settings fifty;
    CHECK(nvj::loadSettings(fifty));
    CHECK(!fifty.checkUpdates);
    CHECK(fifty.fpsLimit == 60);
    CHECK(fifty.convertMode == "automatic");
    CHECK(fifty.audioTracking == "classic");
    CHECK(fifty.audioChannel == "mix");
    CHECK(fifty.audioLatencyMs == 0.0f);
    CHECK(fifty.audioCrossLow == 150.0f);
    CHECK(fifty.audioCrossHigh == 2000.0f);
    CHECK(!fifty.audioAutoGain && fifty.audioEventSensitivity == 0.5f && fifty.audioTempoRange == "auto" && fifty.audioTempoFold == "off");
    CHECK(fifty.audioDelaySeconds == 0.0f && fifty.audioDelayMusicData);
    CHECK(fifty.audioMain == "1" && fifty.audioRecorder == "1" && fifty.audioReconnect);

    nvj::Settings listening = fifty;
    listening.audioAutoGain = true;
    listening.audioEventSensitivity = 0.75f;
    listening.audioTempoRange = "fast";
    listening.audioTempoFold = "half";
    listening.audioDelaySeconds = 12.5f;
    listening.audioDelayMusicData = false;
    listening.audioMain = "8";
    listening.audioRecorder = "6";
    listening.launchQuantize = "16bars";
    useDataDir(scratch);
    CHECK(nvj::saveSettings(listening));
    nvj::Settings heard;
    CHECK(nvj::loadSettings(heard));
    CHECK(heard.audioAutoGain && heard.audioEventSensitivity == 0.75f && heard.audioTempoRange == "fast" && heard.audioTempoFold == "half");
    CHECK(heard.audioDelaySeconds == 12.5f && !heard.audioDelayMusicData);
    CHECK(heard.audioMain == "8" && heard.audioRecorder == "6" && heard.launchQuantize == "16bars");

    useDataDir(scratch);
    CHECK(writeText(scratch / "settings.json", readText(compatDirectory() / "settings_older.json")));
    nvj::Settings older;
    CHECK(nvj::loadSettings(older));
    CHECK(older.fpsLimit == 90);
    CHECK(older.checkUpdates);
    CHECK(older.vsync);
    CHECK(older.convertMode == "ask");
    CHECK(older.particleLimit == nvj::Settings().particleLimit);
    CHECK(older.showStatusBar);

    useDataDir(scratch);
    CHECK(writeText(scratch / "settings.json", "{ this is not json"));
    nvj::Settings broken;
    CHECK(!nvj::loadSettings(broken));
    CHECK(broken.fpsLimit == nvj::Settings().fpsLimit);
    useDataDir(scratch);
    CHECK(!nvj::loadSettings(broken));
}

void testSettingsSavedBy() {
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_compat_saved_by";
    useDataDir(scratch);
    CHECK(nvj::saveSettings(makeSettings()));
    const nlohmann::json written = parsed(readText(scratch / "settings.json"));
    CHECK(written.is_object());
    CHECK(written.contains("savedBy") && written["savedBy"].is_string());
    CHECK(written["savedBy"].get<std::string>() == std::string(NYREXVJ_VERSION));
    CHECK(!fs::exists(scratch / "settings.json.tmp"));

    useDataDir(scratch);
    nlohmann::json fromNewer = parsed(readText(compatDirectory() / frozen("settings")));
    fromNewer["savedBy"] = "999.1.2";
    fromNewer["aKeyFromTheFuture"] = {{"a", 1}};
    CHECK(writeText(scratch / "settings.json", fromNewer.dump(2)));
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.fpsLimit == 60);
    CHECK(loaded.syncMode == "mixxx");
    CHECK(loaded.videoGpu == "fixture-graphics-card");

    useDataDir(scratch);
    CHECK(writeText(scratch / "settings.json", readText(compatDirectory() / frozen("settings"))));
    CHECK(nvj::loadSettings(loaded));
    CHECK(nvj::saveSettings(loaded));
    const nlohmann::json upgraded = parsed(readText(scratch / "settings.json"));
    CHECK(upgraded.contains("savedBy"));
}

void testSettingsNewerFile() {
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_compat_newer_file";
    const fs::path file = scratch / "settings.json";

    useDataDir(scratch);
    const std::string frozenText = readText(compatDirectory() / frozen("settings"));
    CHECK(writeText(file, frozenText));
    nvj::SettingsFileNote none = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(!none.newer && !none.backedUp && none.savedBy.empty() && none.backup.empty());
    std::size_t files = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator(scratch)) {
        (void)entry;
        ++files;
    }
    CHECK(files == 1);

    const auto withSavedBy = [&frozenText](const nlohmann::json& value) {
        nlohmann::json doc = parsed(frozenText);
        doc["savedBy"] = value;
        return doc.dump(2);
    };

    CHECK(writeText(file, withSavedBy("0.103.0")));
    nvj::SettingsFileNote same = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(!same.newer && same.savedBy == "0.103.0" && !same.backedUp);
    CHECK(writeText(file, withSavedBy("0.103.0-dev")));
    CHECK(!nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(writeText(file, withSavedBy("0.102.9")));
    CHECK(!nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(writeText(file, withSavedBy("0.9.0")));
    CHECK(!nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(writeText(file, withSavedBy("not a version")));
    nvj::SettingsFileNote garbage = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(!garbage.newer && garbage.savedBy == "not a version" && !garbage.backedUp);
    CHECK(writeText(file, withSavedBy(7)));
    CHECK(!nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(writeText(file, withSavedBy("0.104.0")));
    CHECK(!nvj::inspectSettingsFile(file, "not a version").newer);
    CHECK(writeText(file, "{ this is not json"));
    CHECK(!nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(!nvj::inspectSettingsFile(scratch / "missing.json", "0.103.0").newer);
    files = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator(scratch)) {
        (void)entry;
        ++files;
    }
    CHECK(files == 1);

    const std::string newerText = withSavedBy("0.104.0");
    CHECK(writeText(file, newerText));
    nvj::SettingsFileNote first = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(first.newer && first.backedUp && first.savedBy == "0.104.0");
    CHECK(first.backup == "settings.json.from-0.104.0");
    CHECK(readText(scratch / first.backup) == newerText);
    CHECK(readText(file) == newerText);
    CHECK(!fs::exists(scratch / "settings.json.from-0.104.0.tmp"));

    nvj::SettingsFileNote second = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(second.newer && second.backedUp && second.backup == first.backup);
    CHECK(readText(scratch / first.backup) == newerText);

    CHECK(writeText(file, withSavedBy("1.20.3-dev")));
    nvj::SettingsFileNote dev = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(dev.newer && dev.backedUp && dev.backup == "settings.json.from-1.20.3");
    CHECK(readText(scratch / "settings.json.from-0.104.0") == newerText);
    CHECK(readText(scratch / dev.backup) == readText(file));

    CHECK(writeText(file, withSavedBy("0.103.1")));
    CHECK(nvj::inspectSettingsFile(file, "0.103.0").newer);
    CHECK(writeText(file, withSavedBy(std::string(500, '9'))));
    nvj::SettingsFileNote longText = nvj::inspectSettingsFile(file, "0.103.0");
    CHECK(longText.savedBy.size() <= 40);
    CHECK(!longText.newer);

    useDataDir(scratch);
    CHECK(writeText(file, newerText));
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.fpsLimit == 60);
    CHECK(nvj::saveSettings(loaded));
    const nlohmann::json after = parsed(readText(file));
    CHECK(after["savedBy"].get<std::string>() == std::string(NYREXVJ_VERSION));
}

void testNewerFormatsAreRefused() {
    nvj::Composition comp;
    std::string error;
    nlohmann::json preset = parsed(readText(compatDirectory() / frozen("composition")));
    preset["format"] = 3;
    CHECK(!nvj::compositionFromJson(preset.dump(), comp, error));
    CHECK(error == "This preset was made with a newer version of NyrexVJ");
    preset["format"] = 99;
    error.clear();
    CHECK(!nvj::compositionFromJson(preset.dump(), comp, error));
    CHECK(!error.empty());
    for (const nlohmann::json& value : {nlohmann::json(2), nlohmann::json(1), nlohmann::json(0), nlohmann::json("3"), nlohmann::json(3.5), nlohmann::json(nullptr)}) {
        preset["format"] = value;
        error.clear();
        CHECK(nvj::compositionFromJson(preset.dump(), comp, error));
    }
    preset.erase("format");
    CHECK(nvj::compositionFromJson(preset.dump(), comp, error));

    std::vector<nvj::Cue> cues;
    nlohmann::json cueDoc = parsed(readText(compatDirectory() / frozen("cues")));
    cueDoc["version"] = 2;
    CHECK(!nvj::cuesFromJson(cueDoc.dump(), cues));
    CHECK(cues.empty());
    cueDoc["version"] = 1;
    CHECK(nvj::cuesFromJson(cueDoc.dump(), cues));
    CHECK(cues.size() == 3);
    cueDoc.erase("version");
    std::vector<nvj::Cue> unversioned;
    CHECK(nvj::cuesFromJson(cueDoc.dump(), unversioned));
    CHECK(unversioned.size() == 3);
    cueDoc["version"] = "2";
    std::vector<nvj::Cue> textVersion;
    CHECK(nvj::cuesFromJson(cueDoc.dump(), textVersion));

    nvj::ShowTimeline timeline;
    nlohmann::json timelineDoc = parsed(readText(compatDirectory() / frozen("timeline")));
    timelineDoc["version"] = 2;
    CHECK(!nvj::timelineFromJson(timelineDoc.dump(), timeline));
    CHECK(timeline.lanes.empty());
    timelineDoc["version"] = 1;
    CHECK(nvj::timelineFromJson(timelineDoc.dump(), timeline));
    CHECK(timeline.lanes.size() == 1);
    timelineDoc.erase("version");
    nvj::ShowTimeline unversionedTimeline;
    CHECK(nvj::timelineFromJson(timelineDoc.dump(), unversionedTimeline));
    CHECK(unversionedTimeline.lanes.size() == 1);
}

void testVenue() {
    const std::string text = readText(compatDirectory() / frozen("venue"));
    CHECK(!text.empty());
    nvj::OutputSet outputs;
    std::string name;
    std::string error;
    CHECK(nvj::venueFromJson(parsed(text), name, outputs, error));
    CHECK(name == "Fixture Venue");
    CHECK(outputs[0].enabled);
    CHECK(outputs[1].enabled && outputs[1].fullscreen);
    CHECK(outputs[1].monitor == 2);
    CHECK(outputs[1].name == "Left wall");
    CHECK(outputs[1].map.slice[2] == 0.55f);
    CHECK(outputs[1].map.blend.right == 0.1f);
    CHECK(outputs[1].color.saturation == 0.8f);
    CHECK(nvj::venueToJson(name, outputs) == parsed(text));
    CHECK(nvj::venueToJson("Fixture Venue", makeVenue()) == parsed(text));

    nvj::OutputSet noVersion;
    std::string noVersionName;
    const nlohmann::json older = parsed(readText(compatDirectory() / "venue_no_version.json"));
    CHECK(older.is_object() && !older.contains("version"));
    CHECK(nvj::venueFromJson(older, noVersionName, noVersion, error));
    CHECK(noVersionName == "Old Venue");
    CHECK(noVersion[0].enabled);

    nvj::OutputSet refused;
    std::string refusedName;
    CHECK(!nvj::venueFromJson(parsed(readText(compatDirectory() / "venue_newer.json")), refusedName, refused, error));
    CHECK(error == "This venue setup was made with a newer version of NyrexVJ");
    CHECK(!nvj::venueFromJson(parsed("{\"format\":\"something-else\",\"version\":1}"), refusedName, refused, error));
    CHECK(!nvj::venueFromJson(parsed("{\"format\":\"nyrexvj-venue\",\"version\":0,\"outputs\":[{}]}"), refusedName, refused, error));
    CHECK(!nvj::venueFromJson(parsed("{\"format\":\"nyrexvj-venue\",\"version\":1,\"outputs\":[]}"), refusedName, refused, error));
}

void testCues() {
    const std::string text = readText(compatDirectory() / frozen("cues"));
    CHECK(!text.empty());
    std::vector<nvj::Cue> cues;
    CHECK(nvj::cuesFromJson(text, cues));
    CHECK(cues.size() == 3);
    if (cues.size() == 3) {
        CHECK(cues[0].seconds == 1.5 && cues[0].target == "master/level" && cues[0].value == 0.5f);
        CHECK(cues[2].seconds == 20.25 && cues[2].target == "master/blackout" && cues[2].value == 0.0f);
    }
    CHECK(parsed(nvj::cuesToJson(cues)) == parsed(text));
    CHECK(parsed(nvj::cuesToJson(makeCues())) == parsed(text));

    std::vector<nvj::Cue> older;
    CHECK(nvj::cuesFromJson(readText(compatDirectory() / "cues_older.json"), older));
    CHECK(older.size() == 2);
    if (older.size() == 2) {
        CHECK(older[0].value == 1.0f);
        CHECK(older[1].value == 1.0f);
    }
    std::vector<nvj::Cue> none;
    CHECK(!nvj::cuesFromJson("not json", none));
    CHECK(!nvj::cuesFromJson("{\"cues\":5}", none));
}

void testTimeline() {
    const std::string text = readText(compatDirectory() / frozen("timeline"));
    CHECK(!text.empty());
    nvj::ShowTimeline loaded;
    CHECK(nvj::timelineFromJson(text, loaded));
    CHECK(loaded.lanes.size() == 1);
    if (loaded.lanes.size() == 1 && loaded.lanes[0].keys.size() == 3) {
        CHECK(loaded.lanes[0].target == "master/level");
        CHECK(loaded.lanes[0].keys[1].seconds == 8.0 && loaded.lanes[0].keys[1].value == 1.0f);
        CHECK(loaded.lanes[0].keys[1].shape == nvj::KeyShape::Smooth);
        CHECK(loaded.lanes[0].keys[2].shape == nvj::KeyShape::Hold);
    } else {
        CHECK(false);
    }
    CHECK(loaded.loop.enabled && loaded.loop.start == 4.0 && loaded.loop.end == 12.0);
    CHECK(parsed(nvj::timelineToJson(loaded)) == parsed(text));
    CHECK(parsed(nvj::timelineToJson(makeTimeline())) == parsed(text));

    nvj::ShowTimeline older;
    CHECK(nvj::timelineFromJson(readText(compatDirectory() / "timeline_older.json"), older));
    CHECK(older.lanes.size() == 1);
    CHECK(older.lanes.size() == 1 && older.lanes[0].keys.size() == 2);
    if (older.lanes.size() == 1 && older.lanes[0].keys.size() == 2) {
        CHECK(older.lanes[0].keys[0].shape == nvj::KeyShape::Linear);
        CHECK(!older.lanes[0].muted);
    }
    CHECK(!older.loop.enabled);
    nvj::ShowTimeline none;
    CHECK(!nvj::timelineFromJson("", none));
    CHECK(!nvj::timelineFromJson("{\"lanes\":3}", none));
}

void testMidiProfile() {
    const std::string text = readText(compatDirectory() / frozen("midi-profile"));
    CHECK(!text.empty());
    std::vector<nvj::MidiBinding> bindings;
    std::string error;
    CHECK(nvj::profileFromJson(text, bindings, error));
    CHECK(bindings.size() == 2);
    if (bindings.size() == 2) {
        CHECK(bindings[0].kind == nvj::MidiKind::ControlChange && bindings[0].channel == 1 && bindings[0].number == 7);
        CHECK(bindings[0].target == "master/level");
        CHECK(bindings[1].kind == nvj::MidiKind::Note && bindings[1].number == 36);
    }
    CHECK(parsed(nvj::profileToJson("Fixture Controller", bindings)) == parsed(text));
    CHECK(parsed(nvj::profileToJson("Fixture Controller", makeBindings())) == parsed(text));

    std::vector<nvj::MidiBinding> refused;
    CHECK(!nvj::profileFromJson(readText(compatDirectory() / "midi-profile_newer.json"), refused, error));
    CHECK(error == "The profile was written by a newer version of NyrexVJ");
    CHECK(refused.empty());
    CHECK(!nvj::profileFromJson("{\"format\":\"nyrexvj-midi-profile\"}", refused, error));
    CHECK(error == "The profile has no valid version");
    CHECK(!nvj::profileFromJson("garbage", refused, error));
}

void testFrozenFilesAreComplete() {
    const char* kinds[] = {"composition", "settings", "venue", "cues", "timeline", "midi-profile"};
    for (const char* kind : kinds) {
        CHECK(fs::exists(compatDirectory() / frozen(kind)));
    }
    CHECK(fs::exists(compatDirectory() / "README.md"));
}

}

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--write-fixtures") {
        return writeFixtures(argv[2]);
    }
    testFrozenFilesAreComplete();
    testComposition();
    testCompositionOlderShapes();
    testSettings();
    testSettingsSavedBy();
    testSettingsNewerFile();
    testVenue();
    testCues();
    testTimeline();
    testNewerFormatsAreRefused();
    testMidiProfile();
    return testing::finish();
}
