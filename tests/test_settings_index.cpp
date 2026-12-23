#include "check.hpp"

#include "app/settings_index.hpp"
#include "app/settings_reset.hpp"
#include "core/i18n.hpp"
#include "core/settings.hpp"
#include "core/text_search.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace {

namespace textsearch = nvj::textsearch;

bool found(const std::string& query, int page, const std::string& label, size_t within = 6) {
    const std::vector<nvj::SettingsHit> hits = nvj::searchSettings(query, within);
    return std::any_of(hits.begin(), hits.end(), [&](const nvj::SettingsHit& hit) { return hit.page == page && (hit.label == label || (hit.label.empty() && hit.section == label)); });
}

void testFolding() {
    CHECK(textsearch::fold("ÄÖÜ äöü ß") == "aou aou ss");
    CHECK(textsearch::foldSpelledOut("Lautstärke") == "lautstaerke");
    CHECK(textsearch::fold("Éclairage Ñandú Çok") == "eclairage nandu cok");
    CHECK(textsearch::fold("ЗВУК") == textsearch::fold("звук"));
    CHECK(textsearch::fold("ŁÓDŹ łódź") == "lodz lodz");
    CHECK(textsearch::fold("Şimşek Ğ ı İ") == "simsek g i i");
    CHECK(textsearch::fold("Příliš žluťoučký") == "prilis zlutoucky");
    CHECK(textsearch::fold("NDI 5") == "ndi 5");
}

void testBrokenText() {
    const std::string cut("Gr\xc3", 3);
    const std::string stray("\x80\xff\xfe" "abc");
    const std::string tail("abc\xf0\x9f\x98", 6);
    CHECK(textsearch::fold(cut).rfind("gr", 0) == 0);
    CHECK(textsearch::fold(stray).find("abc") != std::string::npos);
    CHECK(textsearch::fold(tail).rfind("abc", 0) == 0);
    CHECK(textsearch::words(stray).size() <= 2);
    CHECK(nvj::searchSettings(cut, 20).size() <= 20);
}

void testHaystack() {
    const textsearch::Haystack text("Sync to display refresh (VSync)");
    CHECK(text.startsWith("sync"));
    CHECK(text.hasWordStart("display"));
    CHECK(text.hasWordStart("vsync"));
    CHECK(!text.hasWordStart("splay"));
    CHECK(text.contains("splay"));
    CHECK(textsearch::matchesAll(text, {"refresh", "sync"}));
    CHECK(!textsearch::matchesAll(text, {"refresh", "audio"}));
}

void testPages() {
    std::set<int> pages;
    int listed = 0;
    for (int g = 0; g < nvj::settingsGroupCount(); ++g) {
        const nvj::SettingsGroupInfo& group = nvj::settingsGroup(g);
        for (int i = 0; i < group.count; ++i) {
            pages.insert(group.pages[i].page);
            ++listed;
            CHECK(&nvj::settingsPageInfo(group.pages[i].page) == &group.pages[i]);
        }
    }
    CHECK(listed == static_cast<int>(pages.size()));
    CHECK(static_cast<int>(pages.size()) == nvj::SettingsPageCount);
    for (const nvj::SettingsEntry& entry : nvj::settingsIndex()) {
        CHECK(pages.count(entry.page) == 1);
        CHECK(entry.section[0] != '\0' || entry.label != nullptr);
    }
}

void testSearch() {
    nvj::setLanguage(nvj::Language::English);
    CHECK(nvj::searchSettings("", 20).empty());
    CHECK(nvj::searchSettings("   ", 20).empty());
    CHECK(nvj::searchSettings("qqqqzzzz", 20).empty());
    CHECK(found("vsync", nvj::SettingsOutput, "Sync to display refresh (VSync)"));
    CHECK(found("youtube", nvj::SettingsAudio, "Audio source"));
    CHECK(found("obs", nvj::SettingsStream, nvj::tr("Spout (OBS)")));
    CHECK(found("beamer", nvj::SettingsOutput, "Output windows"));
    CHECK(found("chatbox", nvj::SettingsStage, "Show the title in the VRChat chatbox"));
    CHECK(found("vrchat title", nvj::SettingsStage, "Show the title in the VRChat chatbox"));
    CHECK(found("gain", nvj::SettingsAudio, "Gain", 1));
    CHECK(nvj::searchSettings("e", 7).size() == 7);
    const std::vector<nvj::SettingsHit> audio = nvj::searchSettings("audio", 40);
    CHECK(!audio.empty() && audio.front().page == nvj::SettingsAudio);
    CHECK(std::is_sorted(audio.begin(), audio.end(), [](const nvj::SettingsHit& a, const nvj::SettingsHit& b) { return a.score < b.score; }));

    nvj::setLanguage(nvj::Language::German);
    CHECK(found("Verstärkung", nvj::SettingsAudio, nvj::tr("Gain")));
    CHECK(found("verstaerkung", nvj::SettingsAudio, nvj::tr("Gain")));
    CHECK(found("VERSTARKUNG", nvj::SettingsAudio, nvj::tr("Gain")));
    CHECK(found("gain", nvj::SettingsAudio, nvj::tr("Gain")));
    CHECK(found("tonquelle", nvj::SettingsAudio, nvj::tr("Audio source")) || found("audioquelle", nvj::SettingsAudio, nvj::tr("Audio source")));
    nvj::setLanguage(nvj::Language::English);
}

void testReset() {
    nvj::Settings settings;
    const nvj::Settings fresh;
    settings.audioGain = fresh.audioGain + 3.0f;
    settings.audioDevice = "my-device";
    settings.uiScale = 1.7f;
    settings.fpsLimit = 77;
    settings.theme = "other";
    settings.recordProfile = "x";
    settings.recordFolder = "/somewhere";
    settings.apiEnabled = !fresh.apiEnabled;
    settings.dmx.artnetHost = "10.1.2.3";
    settings.dmx.artnetEnabled = !fresh.dmx.artnetEnabled;
    settings.dmx.lanes.resize(2);
    settings.gpuMemoryBudgetMb = 4096;
    settings.gpuMemoryReserveMb = 2048;

    nvj::Settings audio = settings;
    nvj::resetSettingsValues(audio, nvj::SettingsAudio);
    CHECK(audio.audioGain == fresh.audioGain);
    CHECK(audio.audioDevice == "my-device");
    CHECK(audio.uiScale == 1.7f);
    CHECK(audio.fpsLimit == 77);

    nvj::Settings look = settings;
    nvj::resetSettingsValues(look, nvj::SettingsAppearance);
    CHECK(look.uiScale == fresh.uiScale);
    CHECK(look.theme == fresh.theme);
    CHECK(look.audioGain == settings.audioGain);

    nvj::Settings stage = settings;
    nvj::resetSettingsValues(stage, nvj::SettingsStage);
    CHECK(stage.dmx.artnetEnabled == fresh.dmx.artnetEnabled);
    CHECK(stage.dmx.artnetHost == "10.1.2.3");
    CHECK(stage.dmx.lanes.size() == 2);

    nvj::Settings control = settings;
    nvj::resetSettingsValues(control, nvj::SettingsControl);
    CHECK(control.apiEnabled == fresh.apiEnabled);
    CHECK(control.recordProfile == "x");

    nvj::Settings recording = settings;
    nvj::resetSettingsValues(recording, nvj::SettingsRecording);
    CHECK(recording.recordProfile == fresh.recordProfile);
    CHECK(recording.recordFolder == "/somewhere");

    nvj::Settings performance = settings;
    nvj::resetSettingsValues(performance, nvj::SettingsPerformance);
    CHECK(performance.fpsLimit == fresh.fpsLimit);
    CHECK(performance.gpuMemoryBudgetMb == fresh.gpuMemoryBudgetMb && performance.gpuMemoryReserveMb == fresh.gpuMemoryReserveMb);
    CHECK(performance.uiScale == 1.7f);

    nvj::Settings installed;
    nvj::applyNewInstallDefaults(installed);
    nvj::Settings video = settings;
    video.hdrToSdr = !installed.hdrToSdr;
    video.colorLut = "my.cube";
    nvj::resetSettingsValues(video, nvj::SettingsVideo);
    CHECK(video.hdrToSdr == installed.hdrToSdr);
    CHECK(video.colorLut == "my.cube");

    nvj::Settings names = settings;
    names.recordName = "{dj} live";
    names.recordPerDj = true;
    names.oscOutHost = "10.1.2.4";
    names.oscOutPort = 7000;
    names.netSyncHost = "10.1.2.5";
    names.netSyncPort = 7001;
    names.dmx.artnetPort = 7002;
    names.dmx.artnetNet = 3;
    names.dmx.artnetFirstUniverse = 4;
    names.dmx.sacnFirstUniverse = 5;
    names.dmx.input.artnetFirst = 6;
    names.dmx.input.sacnFirst = 7;
    names.dmx.input.followers = "10.1.2.6";
    names.vrchat.port = 7003;
    names.vrchat.chat = true;
    names.vrchat.chatText = "{dj} live";
    names.midiPickup = true;
    names.midiDevice = "my-midi";
    names.keyBindings.resize(1);
    names.oscOutParams.resize(2);
    names.twitchCommands.resize(3);
    names.streamDeck.keys.resize(4);
    names.streamOut.targets.resize(1);
    names.cover.clip = "my logo";
    names.cover.fade = fresh.cover.fade + 1.0f;
    names.cover.byItself = !fresh.cover.byItself;
    names.softShowLoad = !fresh.softShowLoad;
    const size_t targets = names.streamOut.targets.size();
    for (int page = 0; page < nvj::SettingsPageCount; ++page) {
        nvj::resetSettingsValues(names, page);
    }
    CHECK(names.recordName == "{dj} live" && names.recordPerDj == fresh.recordPerDj);
    CHECK(names.oscOutHost == "10.1.2.4" && names.oscOutPort == 7000);
    CHECK(names.netSyncHost == "10.1.2.5" && names.netSyncPort == 7001);
    CHECK(names.dmx.artnetPort == 7002 && names.dmx.artnetNet == 3 && names.dmx.artnetFirstUniverse == 4 && names.dmx.sacnFirstUniverse == 5);
    CHECK(names.dmx.input.artnetFirst == 6 && names.dmx.input.sacnFirst == 7 && names.dmx.input.followers == "10.1.2.6");
    CHECK(names.vrchat.port == 7003);
    CHECK(names.vrchat.chat == fresh.vrchat.chat && names.vrchat.chatText == "{dj} live");
    CHECK(names.midiPickup == fresh.midiPickup && names.midiDevice == "my-midi");
    CHECK(names.keyBindings.size() == 1 && names.oscOutParams.size() == 2 && names.twitchCommands.size() == 3 && names.streamDeck.keys.size() == 4);
    CHECK(names.streamOut.targets.size() == targets);
    CHECK(names.cover.clip == "my logo" && names.cover.fade == fresh.cover.fade && names.cover.byItself == fresh.cover.byItself);
    CHECK(names.softShowLoad == fresh.softShowLoad);
    CHECK(names.audioDevice == "my-device" && names.recordFolder == "/somewhere" && names.dmx.lanes.size() == 2);

    nvj::Settings same = settings;
    nvj::resetSettingsValues(same, nvj::SettingsAbout);
    nvj::resetSettingsValues(same, -1);
    nvj::resetSettingsValues(same, 999);
    CHECK(same.audioGain == settings.audioGain && same.uiScale == settings.uiScale && same.fpsLimit == 77);
}

}

int main() {
    testFolding();
    testBrokenText();
    testHaystack();
    testPages();
    testSearch();
    testReset();
    return testing::finish();
}
