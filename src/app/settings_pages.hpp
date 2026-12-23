#pragma once

namespace nvj {

enum SettingsPage {
    SettingsGeneral = 0,
    SettingsAppearance,
    SettingsAudio,
    SettingsOutput,
    SettingsRecording,
    SettingsControl,
    SettingsStage,
    SettingsSync,
    SettingsUpdates,
    SettingsShortcuts,
    SettingsPerformance,
    SettingsPlugins,
    SettingsAbout,
    SettingsReport,
    SettingsStream,
    SettingsVideo,
    SettingsPageCount
};

struct SettingsPageInfo {
    int page;
    const char* title;
    const char* hint;
    bool resets;
};

struct SettingsGroupInfo {
    const char* title;
    const SettingsPageInfo* pages;
    int count;
};

int settingsGroupCount();
const SettingsGroupInfo& settingsGroup(int index);
const SettingsPageInfo& settingsPageInfo(int page);

}
