#include "app/settings_index.hpp"

#include "core/i18n.hpp"
#include "core/text_search.hpp"

#include <algorithm>
#include <iterator>

namespace nvj {

namespace {

const SettingsPageInfo kSoundPages[] = {
    {SettingsAudio, "Audio", "Audio source, level and beat detection.", true},
    {SettingsSync, "Sync", "Beat clock, timecode, DJ players and cues.", true},
};

const SettingsPageInfo kPicturePages[] = {
    {SettingsOutput, "Output", "Resolution, output windows, slices and projectors.", true},
    {SettingsStream, "Stream", "Send the picture to OBS, other programs and streaming servers.", false},
    {SettingsRecording, "Recording", "Record the final picture to a video file.", true},
    {SettingsVideo, "Video", "Video playback, FFmpeg, colour and picture analysis.", true},
};

const SettingsPageInfo kLightPages[] = {
    {SettingsStage, "Stage", "DMX for stage lights, the VRSL strip and VRChat.", true},
    {SettingsControl, "Control", "Play NyrexVJ with MIDI, keys, OSC and other devices.", true},
};

const SettingsPageInfo kProgramPages[] = {
    {SettingsGeneral, "General", "Language, start-up behavior and new clips.", true},
    {SettingsAppearance, "Appearance", "Theme color and size of the interface.", true},
    {SettingsShortcuts, "Shortcuts", "Keyboard shortcuts for live use.", true},
};

const SettingsPageInfo kSystemPages[] = {
    {SettingsPerformance, "Performance", "Frame time, budget and memory.", true},
    {SettingsPlugins, "Plugins", "Extra modulation sources and image sources from plugin files.", false},
    {SettingsUpdates, "Updates", "Update channel and automatic updates.", true},
    {SettingsReport, "Problem report", "Log, system details and a report file for GitHub.", false},
    {SettingsAbout, "About", "Version and links.", false},
};

const SettingsGroupInfo kGroups[] = {
    {"Sound and beat", kSoundPages, static_cast<int>(std::size(kSoundPages))},
    {"Picture and output", kPicturePages, static_cast<int>(std::size(kPicturePages))},
    {"Light and control", kLightPages, static_cast<int>(std::size(kLightPages))},
    {"Program", kProgramPages, static_cast<int>(std::size(kProgramPages))},
    {"System", kSystemPages, static_cast<int>(std::size(kSystemPages))},
};

const SettingsEntry kEntries[] = {
    {SettingsAudio, "Audio source", nullptr, "sound input loopback speakers headphones microphone line-in browser youtube program application demo music kopfhörer lautsprecher mikrofon eingang ton klang musik", true},
    {SettingsAudio, "Audio source", "Source", "sound input program device klang eingang programm", true},
    {SettingsAudio, "Audio source", "Level", "meter volume signal pegel aussteuerung", true},
    {SettingsAudio, "Audio source", "Refresh devices", "search again", true},
    {SettingsAudio, "Analysis", "Gain", "volume louder amplify lauter leiser", true},
    {SettingsAudio, "Analysis", "Smoothing", "soft calm", true},
    {SettingsAudio, "Analysis", "Beat sensitivity", "kick threshold takt empfindlichkeit schwelle", true},
    {SettingsAudio, "Analysis", "Spectrum scale", "fft logarithmic linear mel", true},
    {SettingsAudio, "Analysis", "Sync BPM to audio", "tempo beat detection", true},
    {SettingsAudio, "Analysis", "Automatic gain", "normalize loud quiet lauter leiser automatisch", true},
    {SettingsAudio, "Beat tracking", nullptr, "bpm tempo improved classic detection takt tempo erkennung", true},
    {SettingsAudio, "Beat tracking", "Mode", "classic improved method", true},
    {SettingsAudio, "Beat tracking", "Audio latency", "delay offset verzögerung", false},
    {SettingsAudio, "Beat tracking", "Tempo range", "bpm drum and bass hardcore", true},
    {SettingsAudio, "Beat tracking", "Tempo", "bpm half time double time normal", true},
    {SettingsAudio, "Beat tracking", "Delay", "stream later seconds verzögerung", true},
    {SettingsAudio, "Beat tracking", "Delay beat and title from DJ software too", "mixxx link", true},
    {SettingsAudio, "Beat tracking", "Channel", "left right stereo", true},
    {SettingsAudio, "Beat tracking", "Bass and mid split", "frequency crossover", true},
    {SettingsAudio, "Beat tracking", "Mid and high split", "frequency crossover", true},
    {SettingsAudio, "Music events", nullptr, "drop breakdown build-up snare hi-hat", true},
    {SettingsAudio, "Music events", "Sensitivity", "drop snare", true},
    {SettingsAudio, "More inputs and mix", nullptr, "second input audio 2 audio 3 audio 4 mixer", true},
    {SettingsAudio, "More inputs and mix", "Drives the show", "main input", true},
    {SettingsAudio, "More inputs and mix", "Recorder source", "recording sound", true},
    {SettingsAudio, "More inputs and mix", "Connect lost devices again", "reconnect usb", true},

    {SettingsSync, "Beat clock", "Clock source", "tempo bpm master", true},
    {SettingsSync, "Beat clock", "Latency", "delay offset early late", true},
    {SettingsSync, "Beat clock", "Align to the bar start", "downbeat phrase", true},
    {SettingsSync, "Beat clock", "Half and double time", "bpm range fold", true},
    {SettingsSync, "Ableton Link", nullptr, "tempo network", true},
    {SettingsSync, "Mixxx", "Follow Mixxx", "dj software midi", true},
    {SettingsSync, "Mixxx", "MIDI port", "dj software", false},
    {SettingsSync, "Pro DJ Link", "Listen for Pro DJ Link beats", "cdj pioneer alphatheta rekordbox", true},
    {SettingsSync, "Pro DJ Link", "Follow player", "cdj pioneer deck", true},
    {SettingsSync, "StageLinq", "Listen for StageLinq devices", "denon engine", true},
    {SettingsSync, "MIDI clock", nullptr, "tempo mtc", true},
    {SettingsSync, "Timecode", "LTC input", "smpte sound", true},
    {SettingsSync, "Timecode", "LTC input 2", "smpte second", true},
    {SettingsSync, "Plugin sync", nullptr, "provider", true},
    {SettingsSync, "Network sync", "Role", "master follower two computers", true},
    {SettingsSync, "Network sync", "Port", "network", false},
    {SettingsSync, "Cue list", "Run cues", "timecode trigger", true},

    {SettingsOutput, "Picture", "Resolution", "size 1080p 4k 1440p width height composition auflösung grösse bildgrösse", true},
    {SettingsOutput, "Picture", "Sync to display refresh (VSync)", "tearing", true},
    {SettingsOutput, "Picture", "Frame rate limit", "fps cap", true},
    {SettingsOutput, "Output windows", nullptr, "projector beamer screen monitor fullscreen led wall bildschirm monitor vollbild leinwand led-wand", true},
    {SettingsOutput, "Output windows", "Test pattern", "grid projector", true},
    {SettingsOutput, "Output windows", "Freeze", "hold picture", true},
    {SettingsOutput, "Output windows", "Display", "monitor projector screen", true},
    {SettingsOutput, "Output windows", "Delay", "frames latency", true},
    {SettingsOutput, "NDI output", "Send this output as NDI", "network", true},
    {SettingsOutput, "OMT output", "Send this output as OMT", "network open media transport", true},
    {SettingsOutput, "Spout output", nullptr, "obs send", false},
    {SettingsOutput, "Slices of this output", nullptr, "mapping warp mask led wall", false},
    {SettingsOutput, "Picture area", nullptr, "crop mirror flip rotate", false},
    {SettingsOutput, "Corners and warp", nullptr, "keystone bezier mapping ecken verzerren entzerren", false},
    {SettingsOutput, "Edge blending", nullptr, "projector overlap soft edge überblendung kanten", false},
    {SettingsOutput, "Slice layouts", nullptr, "save load mapping", false},
    {SettingsOutput, "3D mapping", nullptr, "projector pose object stage", false},
    {SettingsOutput, "Display of this output", nullptr, "hdr pq hlg gamut 10 bit rec 2020 p3", false},
    {SettingsOutput, "Brightness", nullptr, "dim", false},
    {SettingsOutput, "Colour of this output", nullptr, "gamma contrast", false},
    {SettingsOutput, "Several projectors", "Columns", "grid overlap", true},
    {SettingsOutput, "Several projectors", "Arrange outputs", "grid overlap blending", true},
    {SettingsOutput, "Still picture and emergency picture", "Emergency picture", "panic fallback logo black notfall notbild ersatzbild schwarz", true},
    {SettingsOutput, "Still picture and emergency picture", "Switch it on by itself when a live source on air has no picture", "automatic stream lost signal ausfall", true},
    {SettingsOutput, "Still picture and emergency picture", "Fade after the still picture", "freeze hold standbild einfrieren", true},
    {SettingsOutput, "Still picture and emergency picture", "The recording shows them too", "record aufnahme", true},
    {SettingsOutput, "Still picture and emergency picture", "Load a show with its transition", "open file fade crossfade laden überblendung", true},
    {SettingsOutput, "Venue setups", nullptr, "save load mapping club location", true},
    {SettingsOutput, "Frame lock", "Show the same frame on all outputs", "sync genlock", true},
    {SettingsOutput, "Frame lock", "Join a hardware swap group", "genlock quadro", true},

    {SettingsStream, "Spout (OBS)", "Send to OBS via Spout", "stream twitch vrchat", false},
    {SettingsStream, "Spout (OBS)", nullptr, "stream obs twitch vrchat syphon livestream streamen", true},
    {SettingsStream, "Network output (RTMP, SRT, RTSP)", nullptr, "stream server vrchat vrcdn mediamtx topaz twitch key bitrate codec livestream streamen schlüssel", true},
    {SettingsStream, "NDI", "Send via NDI", "network", true},
    {SettingsStream, "NDI", "NDI name", "sender", true},
    {SettingsStream, "OMT", "Send via OMT", "open media transport network", true},
    {SettingsStream, "OMT", "OMT name", "sender", true},
    {SettingsStream, "Video connections", nullptr, "sdi decklink blackmagic virtual webcam camera", true},

    {SettingsRecording, "Recording", "Start recording", "record video capture aufnahme aufzeichnen mitschneiden", false},
    {SettingsRecording, "Recording", "Picture from", "output bus source", false},
    {SettingsRecording, "Recording", "Start", "beat bar clip", false},
    {SettingsRecording, "Recording", "Length", "seconds beats loop", false},
    {SettingsRecording, "Recording", "Put the recording into an empty cell of the selected layer", "loop clip", false},
    {SettingsRecording, "Format", "Format", "codec h264 hevc hap prores mp4 mov dateiformat", false},
    {SettingsRecording, "Picture", "Size", "resolution width height", false},
    {SettingsRecording, "Picture", "Frame rate", "fps", false},
    {SettingsRecording, "Picture", "Quality", "bitrate", false},
    {SettingsRecording, "Sound", "Record sound", "audio stereo", false},
    {SettingsRecording, "File", "Folder", "path save where ordner speicherort", false},
    {SettingsRecording, "File", "Snapshot folder", "picture png path", false},
    {SettingsRecording, "File", "File name", "pattern date time dj dateiname muster", false},
    {SettingsRecording, "File", "A new file for every DJ", "split line-up next teilen", false},
    {SettingsRecording, "File", "Keep the file readable after a crash", "safe", false},

    {SettingsVideo, "Video playback", "Video decoder", "hardware gpu cpu h264 hevc", true},
    {SettingsVideo, "Video playback", "Graphics card for decoding", "gpu nvidia intel amd", true},
    {SettingsVideo, "Video playback", "Convert video colours on the graphics card", "gpu", true},
    {SettingsVideo, "Video playback", "Prepare the next clip of every layer", "preload stutter", true},
    {SettingsVideo, "Video playback", "Upload HAP videos compressed", "gpu", true},
    {SettingsVideo, "Video playback", "Keep hardware pictures on the graphics card (experimental)", "zero copy", true},
    {SettingsVideo, "Video playback", "Test hardware decoding", "gpu", true},
    {SettingsVideo, "FFmpeg", nullptr, "video codec library download missing videocodec herunterladen", true},
    {SettingsVideo, "Convert DXV videos to HAP", nullptr, "resolume converter cache umwandeln konvertieren", false},
    {SettingsVideo, "Proxy copies", nullptr, "small copies weak laptop", false},
    {SettingsVideo, "Videos", nullptr, "running decoder list", true},
    {SettingsVideo, "Colour", "Colour stage with LUT (experimental)", "cube grading look", true},
    {SettingsVideo, "Colour", "Tone map HDR videos to SDR", "pq hlg nits", true},
    {SettingsVideo, "Colour", "16 bit per channel composition", "banding deep 10 bit", true},
    {SettingsVideo, "Colour", "Linear light composition (experimental)", "gamma blend", true},
    {SettingsVideo, "Optical flow", "Optical flow mode (experimental)", "interpolate slow motion blur", true},
    {SettingsVideo, "Person detection", "Person detection (experimental)", "camera mask ai freistellen hintergrund kamera", true},
    {SettingsVideo, "Depth for effects", "Work out depth for the depth effects (experimental)", "ai model fog blur", true},

    {SettingsStage, "Light", "Light master", "dmx dim licht heller dunkler", true},
    {SettingsStage, "Light", "Blackout also turns the light off", "dmx licht schwarz", true},
    {SettingsStage, "Input from a light program", nullptr, "dmx qlc console magic art-net sacn lichtpult lichtprogramm", true},
    {SettingsStage, "DMX strip in the video (VRSL)", "Draw the strip into the video", "vrchat light grid", true},
    {SettingsStage, "DMX strip in the video (VRSL)", "Draw into", "output composition ausgabe", true},
    {SettingsStage, "DMX strip in the video (VRSL)", "Position", "top bottom left right vertical", true},
    {SettingsStage, "DMX strip in the video (VRSL)", "Size", "1080 720 480", true},
    {SettingsStage, "DMX strip in the video (VRSL)", "Nine universes in red, green and blue", "rgb extended universe", true},
    {SettingsStage, "Art-Net output", "Send Art-Net", "dmx light hnode qlc console licht lampen scheinwerfer", true},
    {SettingsStage, "Art-Net output", "Address", "ip host network", true},
    {SettingsStage, "Art-Net output", "First universe", "dmx", true},
    {SettingsStage, "Art-Net output", "Network card", "ip interface", true},
    {SettingsStage, "Art-Net output", "Packets per second", "rate", true},
    {SettingsStage, "Channels", nullptr, "dmx fixture lanes add channel licht lampen kanäle", true},
    {SettingsStage, "Test patterns", nullptr, "dmx chase ramp full", true},
    {SettingsStage, "VRChat avatar parameters", "Send to VRChat", "osc avatar", true},
    {SettingsStage, "VRChat avatar parameters", "Show the title in the VRChat chatbox", "osc chat text song track dj line-up titel lied", true},
    {SettingsStage, "sACN output (E1.31)", "Send sACN", "dmx light console", true},
    {SettingsStage, "sACN output (E1.31)", "Multicast", "network", true},

    {SettingsControl, "MIDI", "Device", "controller pad knob launchpad apc gerät regler", true},
    {SettingsControl, "MIDI", "Note names", "middle c c3 c4", true},
    {SettingsControl, "MIDI", "Send feedback to the controller", "led lights motor fader", true},
    {SettingsControl, "MIDI", "Feedback device", "led output port", true},
    {SettingsControl, "Mappings", "Add mapping", "midi learn assign knob belegung zuweisen anlernen", true},
    {SettingsControl, "Controller profiles", nullptr, "midi apc launchpad akai novation", true},
    {SettingsControl, "Keys on controls", "Add a key", "keyboard assign mouse taste tastatur belegen", true},
    {SettingsControl, "Stream Deck", "Use a Stream Deck", "elgato", true},
    {SettingsControl, "Stream Deck", "Brightness", "elgato", true},
    {SettingsControl, "Stream Deck", "Keys show", "elgato grid buttons", true},
    {SettingsControl, "Gamepad", "Use gamepads and joysticks", "xbox controller", true},
    {SettingsControl, "OSC", "Receive OSC messages", "touchosc port", true},
    {SettingsControl, "OSC", "Accept messages from other computers", "network remote", true},
    {SettingsControl, "OSC", "OSCQuery: show all controls to other apps", "touchosc chataigne", true},
    {SettingsControl, "OSC and body motion as sources", nullptr, "tracker avatar modulation slimevr vmc body körper bewegung", true},
    {SettingsControl, "OSC and body motion as sources", "Receive body motion (VMC, for example from SlimeVR)", "tracker full body vr", true},
    {SettingsControl, "OSC output", "Send OSC data", "unreal touchdesigner tempo", true},
    {SettingsControl, "OSC output", "Updates per second", "rate", true},
    {SettingsControl, "OSC output", "Send every change of a control", "motor fader", true},
    {SettingsControl, "Web interface", "Turn on the web interface", "browser phone tablet remote api token handy tablet fernsteuerung", true},
    {SettingsControl, "Web interface", "Allow other devices on the network", "phone tablet remote", true},
    {SettingsControl, "Web interface", "Turn on the WebSocket stream", "api", true},
    {SettingsControl, "Twitch chat", "Let the chat trigger actions", "viewers commands", true},
    {SettingsControl, "DMX input", "Receive DMX over Art-Net", "console desk light", true},
    {SettingsControl, "Network access", nullptr, "security open ports firewall", true},

    {SettingsGeneral, "Language", "Language", "german english translation sprache deutsch englisch", true},
    {SettingsGeneral, "Startup", "Restore last session on start", "autosave open last show letzte sitzung automatisch", true},
    {SettingsGeneral, "Startup", "Open the output window on start", "projector automatic", true},
    {SettingsGeneral, "Startup", "Start again by itself after a crash", "restart automatic absturz neustart", true},
    {SettingsGeneral, "Startup", "Ask before quitting", "close confirm beenden schliessen nachfragen", true},
    {SettingsGeneral, "Defaults", "Loop mode for new clips", "ping-pong once", true},
    {SettingsGeneral, "Defaults", "Start mode for new clips", "restart continue pick up", true},
    {SettingsGeneral, "Defaults", "Trigger style for new clips", "toggle piano", true},
    {SettingsGeneral, "Defaults", "New clips play on", "layer target", true},
    {SettingsGeneral, "Defaults", "Clip start delay", "latency offset", true},
    {SettingsGeneral, "Defaults", "Blend mode for new layers", "mix add", true},
    {SettingsGeneral, "Defaults", "Tempo nudge", "pitch bend bpm", true},

    {SettingsAppearance, "Interface", "Theme", "accent colour design dark farbe design dunkel", true},
    {SettingsAppearance, "Interface", "Interface size", "scale zoom bigger smaller font text grösse schrift skalierung grösser kleiner", true},
    {SettingsAppearance, "Interface", "Match the display scale", "dpi zoom", true},
    {SettingsAppearance, "Interface", "High contrast", "accessibility readable", true},
    {SettingsAppearance, "Interface", "Keyboard navigation", "accessibility tab arrow", true},
    {SettingsAppearance, "Interface", "Remember the window position", "monitor screen", true},
    {SettingsAppearance, "Interface", "Show status bar", "bottom line", true},
    {SettingsAppearance, "Layout", "Reset window layout", "panels default fenster anordnung zurücksetzen", true},
    {SettingsAppearance, "Workspaces", nullptr, "layout save load arrangement", true},

    {SettingsShortcuts, "Keyboard", nullptr, "keys layout qwertz tastenkürzel tastatur", true},
    {SettingsShortcuts, "Presets", nullptr, "keys left hand", true},

    {SettingsPerformance, "Frame rate", "Frame rate limit", "fps cap vrchat bildrate begrenzen", true},
    {SettingsPerformance, "Frame rate", "Sync to display refresh (VSync)", "tearing", true},
    {SettingsPerformance, "Frame rate", "Use the strong graphics card on laptops", "gpu nvidia", false},
    {SettingsPerformance, "Render quality", "Layer resolution", "faster lag slow half ruckeln langsam schneller", true},
    {SettingsPerformance, "Frame budget", "Target frame rate", "fps", true},
    {SettingsPerformance, "Frame budget", "Show timings in the status bar", "cpu gpu ms", true},
    {SettingsPerformance, "Frame budget", "Show CPU and memory in the status bar", "ram", true},
    {SettingsPerformance, "Measured", nullptr, "frame time graph lag stutter slow ruckeln langsam", true},
    {SettingsPerformance, "Render load", nullptr, "layers effects count", true},
    {SettingsPerformance, "Where the GPU time goes", "Measure every render pass", "profiler slow effect", true},
    {SettingsPerformance, "Memory", nullptr, "ram gpu vram speicher arbeitsspeicher", true},
    {SettingsPerformance, "Graphics memory and traffic", "Memory budget (0 = off)", "vram limit vrchat", true},
    {SettingsPerformance, "Graphics memory and traffic", "Keep free for other programs (0 = off)", "vram reserve vrchat", true},
    {SettingsPerformance, "Graphics memory and traffic", "Release clips that are not in use when over the budget", "vram unload", true},
    {SettingsPerformance, "Warnings", "Show warnings in the status bar", "alert", true},
    {SettingsPerformance, "Output and memory watch", "Watch the output picture", "black frozen alarm", true},
    {SettingsPerformance, "Output and memory watch", "Warn when memory runs low", "ram alarm", true},
    {SettingsPerformance, "Graphics driver", "Detect graphics driver resets", "crash tdr timeout", true},
    {SettingsPerformance, "Text and particles", "Particle limit per layer", "fast", true},
    {SettingsPerformance, "Text and particles", "Experimental GPU particles", "million", true},
    {SettingsPerformance, "Text and particles", "Show text and particle clips in the library", "generators", true},
    {SettingsPerformance, "3D scenes", "3D effects", "shadow glow beam quality", true},
    {SettingsPerformance, "3D scenes", "Smooth 3D edges", "antialiasing msaa jagged", true},
    {SettingsPerformance, "3D scenes", "Music moves 3D materials", "audio", true},
    {SettingsPerformance, "3D scenes", "Camera moves in 3D scenes", "zoom", true},
    {SettingsPerformance, "3D scenes", "Shared 3D worlds", "depth", true},
    {SettingsPerformance, "3D scenes", "Geometry graphs", "nodes", true},
    {SettingsPerformance, "Feedback", "Feedback budget (0 = off)", "trails vram", true},
    {SettingsPerformance, "Feedback", "Trails and Hue Feedback fade by time", "frame rate independent", true},
    {SettingsPerformance, "Render graph", "Skip passes that only copy", "optimizer faster", true},

    {SettingsPlugins, "FFGL plugins (experimental)", "Load FFGL plugins", "resolume effect", true},
    {SettingsPlugins, "Audio plugins, CLAP and VST3 (experimental)", "Load audio plugins (CLAP and VST3)", "sound effect", true},
    {SettingsPlugins, "Official plugins", nullptr, "download install", true},
    {SettingsPlugins, "Installed plugins", nullptr, "enable folder", true},
    {SettingsPlugins, "Extra plugin folders", nullptr, "path", true},
    {SettingsPlugins, "Modulation sources", nullptr, "plugin value lfo", true},
    {SettingsPlugins, "Image sources", nullptr, "plugin picture clip", true},

    {SettingsUpdates, "Status", "Check now", "new version update aktualisierung neue version", true},
    {SettingsUpdates, "Channel", nullptr, "nightly stable release", true},
    {SettingsUpdates, "Automatic updates", "Check for updates on start", "internet", true},
    {SettingsUpdates, "Automatic updates", "Download updates automatically", "install", true},
    {SettingsUpdates, "Versions", "Load version list", "older go back downgrade rollback", true},

    {SettingsReport, "Problems", nullptr, "log error crash", true},
    {SettingsReport, "Report for GitHub", "Create report file", "bug support fehler melden absturz bericht", true},
    {SettingsAbout, "", "Data folder", "files settings path autosave", true},
    {SettingsAbout, "", "What's new", "changelog version", true},
};

}

int settingsGroupCount() {
    return static_cast<int>(std::size(kGroups));
}

const SettingsGroupInfo& settingsGroup(int index) {
    return kGroups[std::clamp(index, 0, settingsGroupCount() - 1)];
}

const SettingsPageInfo& settingsPageInfo(int page) {
    for (const SettingsGroupInfo& group : kGroups) {
        for (int i = 0; i < group.count; ++i) {
            if (group.pages[i].page == page) {
                return group.pages[i];
            }
        }
    }
    return kSoundPages[0];
}

const std::vector<SettingsEntry>& settingsIndex() {
    static const std::vector<SettingsEntry> entries(std::begin(kEntries), std::end(kEntries));
    return entries;
}

std::vector<SettingsHit> searchSettings(const std::string& query, size_t limit) {
    std::vector<SettingsHit> hits;
    const std::vector<std::string> words = textsearch::words(query);
    if (words.empty()) {
        return hits;
    }
    std::string whole = words.front();
    for (size_t i = 1; i < words.size(); ++i) {
        whole += " " + words[i];
    }
    const auto add = [&](int page, const char* section, const char* label, const std::string& extra) {
        const std::string sectionText = section[0] != '\0' ? tr(section) : "";
        const std::string labelText = label != nullptr ? tr(label) : "";
        const std::string shown = !labelText.empty() ? labelText : (!sectionText.empty() ? sectionText : std::string(tr(settingsPageInfo(page).title)));
        const textsearch::Haystack name(shown);
        SettingsHit hit;
        hit.page = page;
        hit.section = sectionText;
        hit.label = labelText;
        if (name.startsWith(whole)) {
            hit.score = 0;
        } else if (name.hasWordStart(whole)) {
            hit.score = 1;
        } else if (textsearch::matchesAll(name, words)) {
            hit.score = 2;
        } else {
            const std::string all = shown + " " + sectionText + " " + tr(settingsPageInfo(page).title) + " " + extra;
            if (!textsearch::matchesAll(textsearch::Haystack(all), words)) {
                return;
            }
            hit.score = 3;
        }
        hits.push_back(std::move(hit));
    };
    for (const SettingsGroupInfo& group : kGroups) {
        for (int i = 0; i < group.count; ++i) {
            add(group.pages[i].page, "", nullptr, group.pages[i].title);
        }
    }
    for (const SettingsEntry& entry : kEntries) {
        add(entry.page, entry.section, entry.label, std::string(entry.section) + " " + (entry.label != nullptr ? entry.label : "") + " " + entry.words);
    }
    std::stable_sort(hits.begin(), hits.end(), [](const SettingsHit& a, const SettingsHit& b) { return a.score < b.score; });
    if (hits.size() > limit) {
        hits.resize(limit);
    }
    return hits;
}

}
