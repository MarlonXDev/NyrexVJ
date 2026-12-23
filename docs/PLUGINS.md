# Plugins

A plugin is a shared library (`.dll` on Windows, `.so` on Linux) that adds sources to NyrexVJ:

- **Modulation sources** give one number from 0 to 1 about 60 times a second. They appear as `Plugin 1` to `Plugin 8` in every list of sources (modulations, effect reactions) once you have put a plugin source into the slot.
- **Image sources** give a picture of 1280 x 720 pixels about 30 times a second. They appear as the clips `Plugin Source 1` to `Plugin Source 4` in the clip browser and behave like a camera or an NDI input.
- **Sync sources** (API 1.2) give the tempo, the beat position and the play state of another program or device about 100 times a second, and can take a tempo or a play and pause back. They can be the source of the beat clock, see [Sync sources](#sync-sources-api-12).
- **Video effects** (API 1.3) take the picture of an effect slot, change it on the processor and give it back. They appear in the effect list as `plugin:<plugin id>/<source id>` and work like any other effect (opacity, blend mode, bypass, automation), see [Video effects](#video-effects-api-13). The result arrives one to three frames late. Since API 1.4 a video effect can also describe shader passes that the program draws on the graphics card without delay, see [Graphics card passes](#graphics-card-passes-api-14).

The interface is a C header, [`plugins/include/nyrexvj_plugin.h`](../plugins/include/nyrexvj_plugin.h), version 1.4 (every 1.x version is stable, see below). Working plugins are in [`plugins/example`](../plugins/example), for sync [`plugins/example-sync`](../plugins/example-sync), for a video effect [`plugins/example-effect`](../plugins/example-effect) and for a video effect with graphics card passes [`plugins/example-gpu-effect`](../plugins/example-gpu-effect). The reasoning is in [ADR 0018](adr/0018-plugin-system.md), the questions of stability, limits and isolation are in [ADR 0026](adr/0026-plugin-system-2.md), the 1.2 extension is in [ADR 0097](adr/0097-plugin-api-1-2-sync-providers-and-typed-parameters.md), the 1.3 video effect is in [ADR 0105](adr/0105-plugin-api-1-3-video-effects.md), the 1.4 graphics card passes are in [ADR 0156](adr/0156-plugin-api-1-4-graphics-card-passes-described-by-the-plugin-and-drawn-by-the-program.md).

## Trust

**A plugin is native code. It runs with the same rights as NyrexVJ and there is no sandbox.** A plugin can read your files, open the network and do everything a program can do. The rules below protect the show against mistakes, not against a plugin that wants to do harm. Enable only plugins from a source you trust, and read the source if you can.

Because of this, plugins are **off by default**. NyrexVJ lists what it finds, but runs no plugin code until you switch the plugin on in Settings, Plugins. `--no-plugins` starts the program with plugins off for the whole session.

## Install and use

1. Open Settings, Plugins, and press **Open plugins folder** (it is the folder `plugins` in the data folder).
2. Put the plugin folder into it. Each plugin has its own folder with a `plugin.json` and the library file: `plugins/<folder>/plugin.json`.
3. Press **Rescan**. The plugin is listed with its state. Tick **Enable**.
4. In the section *Modulation sources*, pick a plugin source for `Plugin 1` to `Plugin 8`. Then choose that `Plugin N` as the source of a modulation or an effect reaction, like any audio band.
5. In the section *Image sources*, pick a plugin source for a slot. The clip `Plugin Source N` then shows its picture. It is an ordinary live clip: put it on a layer, add effects, use it in a preset.
6. A plugin that was written before API 1.2 has up to four parameters per source. They are sliders from 0 to 1. A plugin for 1.2 can describe up to 16 typed parameters per source (a slider, a whole number, a switch, a list or a short text, see [Typed parameters](#typed-parameters-api-12)); Settings, Plugins draws the right control for each one. All values are saved in `plugins/config.json`.
7. A *sync source* is chosen in Settings, Sync, **Plugin sync** (see [Sync sources](#sync-sources-api-12)).

A plugin can also come in a community package (`.nyxpack`, [PACKAGES.md](PACKAGES.md)). The installer asks for your consent, copies the folder into `plugins/` and leaves the plugin off. Switching it on stays a step you take here in step 3.

A plugin source only runs while something uses it. A modulation source that nobody has read for 3 seconds is stopped and starts again at the next read. An image source runs while its clip is on a layer.

Plugin bands are not available in the stage (3D scene) source list, which is a fixed list.

### Official plugins

The NyrexVJ project publishes its own plugins in the repository [NyrexVJ-Plugins](https://github.com/MarlonXDev/NyrexVJ-Plugins): Beat Patterns (modulation), Countdown (image source) and VHS (video effect), for Windows and Linux. Settings, Plugins, **Official plugins** installs them (since 0.125.0, `src/core/official_plugins.cpp`):

- Nothing is fetched until **Show the official plugins** is pressed. Then NyrexVJ reads `index.json` from the latest release of that repository (at most 512 KiB). Each entry names the plugin, its version, its category, a short description in English and German, and per platform a download with size and SHA-256.
- Only download addresses below `https://github.com/MarlonXDev/NyrexVJ-Plugins/releases/download/` are accepted, with no `..` and one file name. A file can be at most 64 MiB.
- **Install** downloads into `cache/plugin-install` of the data folder, checks size and SHA-256, unpacks only the files inside the folder named after the plugin id and reads its `plugin.json`, which must have the same id and version as the list. It is then moved into `plugins/<id>`, or into the folder that already holds a plugin with that id; the old folder is kept until the new one is in place and put back if that fails. At most 16 plugin folders are allowed.
- A new plugin starts switched off, like any plugin. **Update to** appears when the list has a newer version, and only while the plugin is switched off.
- The plugins of that repository may be used with NyrexVJ for free; changing them or passing them on needs the written permission of MarlonXDev (see its licence file).

## States

| State | Meaning |
| --- | --- |
| Not enabled | Found, not switched on. No code of the plugin has been run. |
| Loading | The library is being opened. This happens on a separate thread. |
| Loaded | The library is open and its sources can be used. |
| Failed | The plugin broke a rule. It stays off until NyrexVJ is restarted. The reason is shown. |
| Not compatible | The manifest or the API version does not fit. No code of the plugin has been run. |
| Safe mode | The plugin was running when NyrexVJ crashed (see below). Press **Enable again** after you have dealt with the cause. |

## The manifest

`plugin.json` is read and checked before any code of the plugin runs. It is plain JSON of at most 16 KiB.

```json
{
  "format": "nyrexvj-plugin",
  "version": 1,
  "id": "nyrexvj-example",
  "name": "Example Plugin",
  "pluginVersion": "1.0.0",
  "api": { "major": 1, "minor": 1 },
  "requires": ["source.modulation", "host.audio"],
  "library": {
    "linux-x64": "nyrexvj_example.so",
    "windows-x64": "nyrexvj_example.dll"
  }
}
```

| Field | Rule |
| --- | --- |
| `format`, `version` | `"nyrexvj-plugin"` and `1`. Another format name or a newer version is refused. |
| `id` | 1 to 32 characters of `a-z`, `0-9`, and `-`, `_`, `.` (not as the first character). Must be unique. It is the name under which settings are stored. |
| `name` | Shown to the user, 1 to 40 printable characters. |
| `pluginVersion` | Free text, at most 24 characters. |
| `api` | The lowest API version the plugin needs. The **major** number must be the same as the one of NyrexVJ. The **minor** number must be the same or lower. A plugin for a newer minor version is refused, because it may need functions that this program does not have. The library reports the same numbers in its table, and a difference between the two is an error. |
| `category` | Optional, only with API 1.2 or higher. What the plugin is for: `sync.provider`, `source.video`, `control.input` and, with API 1.3, `effect.video` run in this version. `effect.video` is refused in a manifest that says API 1.2 or lower. A plugin with a video effect source must write `"category": "effect.video"`. The names `source.audio`, `control.output`, `effect.audio` and `service.background` are reserved: a manifest that uses one is listed as *Not compatible* with the reason that this NyrexVJ cannot run that category yet, and no code of the plugin is run. A plugin without a category gets one from its sources (see [Categories](#categories-api-12)). |
| `requires` | Optional. Up to 16 names of capabilities (see below) that the plugin cannot work without, each 1 to 48 characters of `a-z`, `0-9` and `-`, `_`, `.`. A name that this NyrexVJ does not know makes the plugin *Not compatible* and no code of the plugin is run. Only NyrexVJ 0.33.0 and later read this field, an older program ignores it, so a plugin that needs a 1.1 function also writes `"minor": 1`. |
| `library` | The file for each system, `linux-x64`, `windows-x64`, and since 0.134.0 `macos-arm64` and `macos-x64`. When a plugin has no macOS entry, macOS uses the `linux-x64` entry as before 0.134.0. A file name in the plugin folder: no path, extension `.so` or `.dll`. The file must exist. |

At most 16 plugin folders are read. A folder with a damaged manifest is listed with the reason and nothing else happens.

## Writing a plugin

A plugin exports one function, `nyrexvj_plugin_entry`. NyrexVJ calls it once after loading, and the plugin fills in a `NvjPlugin` table.

```c
#include "nyrexvj_plugin.h"

NYREXVJ_PLUGIN_EXPORT int32_t nyrexvj_plugin_entry(const NvjHost* host, NvjPlugin* plugin);
```

Every struct begins with a `size` field. The side that fills a struct writes its size; the side that reads it checks with `NYREXVJ_HAS_FIELD` before reading a field. This is how fields can be added in a later minor version without breaking an old plugin.

**The entry function** gets a table in which `size` is the number of bytes the program offers. A plugin that needs the whole 1.x table checks `plugin->size >= sizeof(NvjPlugin)` first and returns `NVJ_FAILED` if it does not hold; a plugin built for a larger table than the program offers must not write the fields that do not fit (`NYREXVJ_HAS_FIELD(plugin, NvjPlugin, field)`). The plugin then writes its own `size`, sets `api_major` and `api_minor` to the lowest version it needs (the `NYREXVJ_PLUGIN_API_*` values when it uses everything), an `id` that is the same as in `plugin.json`, a `name`, a `version`, the number of sources (at most 8), and the functions below. It returns `NVJ_OK`. Any other result, a source count above 8, an id that differs from the manifest, a `size` larger than the offered table, a write behind the table or a missing function marks the plugin as Failed.

**`get_source(index, out)`** describes source `index`: an `id` (unique inside the plugin), a `name`, a `kind` (`NVJ_SOURCE_MODULATION`, `NVJ_SOURCE_FRAME`, since 1.2 `NVJ_SOURCE_SYNC` and since 1.3 `NVJ_SOURCE_EFFECT_VIDEO`) and up to four parameter names (a 1.2 plugin that sets `get_parameter_info` describes its parameters there instead, see below).

**`create(source_index, host)`** makes an instance of a source and returns a pointer, or `NULL` to fail. `host` is valid until `destroy`.

**`destroy(instance)`** frees it.

**`modulation(instance, time, delta, &value)`** writes a number into `value`. It is clamped to 0 to 1, and not a number becomes 0. `time` is the seconds since the instance was created, `delta` the seconds since the last call.

**`sync_update(instance, request, state)`** (1.2, sync sources only) is called about 100 times a second. `request` carries the time, the tempo and the bar length of NyrexVJ and, when NyrexVJ wants it, a tempo or a play state to pass on. The plugin writes what it knows into `state`. See [Sync sources](#sync-sources-api-12).

**`get_parameter_info(source_index, parameter_index, out)`** and **`set_parameter(instance, parameter_index, value)`** (1.2) describe and change typed parameters. See [Typed parameters](#typed-parameters-api-12).

**`process_frame(instance, frame)`** (1.3, video effect sources only) gets the input picture and writes the output picture. See [Video effects](#video-effects-api-13).

**`frame(instance, time, delta, &image)`** writes a picture into `image.data`: 1280 x 720, 4 bytes per pixel in the order R, G, B, A, straight alpha, the first row is the top, `stride` is `width * 4`. Do not change the fields of `image`, do not write outside the buffer and do not keep the pointer after the call.

### Host functions

The `NvjHost` table has these functions. All of them may be called from the plugin's own calls and are safe to call at the rate of the source.

| Function | Gives |
| --- | --- |
| `log(context, level, message)` | A line in the NyrexVJ log, with the plugin id. At most 20 lines a second for each plugin, the rest is dropped. A line is cut at 400 characters. |
| `get_audio(context, &audio)` | `bass`, `mid`, `high`, `level` and `kick`, each 0 to 1, a snapshot of the last frame. |
| `get_beat(context, &beat)` | `beat` (the position of the beat clock), `bpm` and `beats_per_bar`. |
| `get_parameter(context, index)` | The value of the parameter `index` (0 to 3) from the sliders in Settings, 0 to 1. Default 0.5. |
| `has_capability(context, name)` | 1 if this NyrexVJ has the capability, otherwise 0 (also for a name it does not know). Since 1.1. |
| `get_limits(context, &limits)` | An `NvjLimits` struct with the numbers of the table "Limits" below, so a plugin can adapt to the program instead of guessing. Since 1.1. |
| `set_error(context, message)` | Tells the program why a call is about to fail. The text (at most 200 characters) is added to the error message if the call that follows fails, and is thrown away otherwise. Since 1.1. |

Pass `host->context` as the first argument. A plugin written for 1.1 that also wants to run on a program with API 1.0 writes `"minor": 0` in its manifest and checks `NYREXVJ_HAS_FIELD(host, NvjHost, has_capability)` (and the same for the other two functions) before it calls them.

### Capabilities

A capability is a name for something the program offers. A plugin asks at run time with `has_capability`, or says in `plugin.json` under `requires` that it cannot work without it. The names of API 1.1:

| Name | Meaning |
| --- | --- |
| `source.modulation` | Modulation sources (one number from 0 to 1 at about 60 Hz). |
| `source.frame` | Image sources (1280 x 720, about 30 Hz). |
| `frame.rgba8` | Image sources deliver 8 bit RGBA, straight alpha, top row first. |
| `host.log` | `log` works. |
| `host.audio` | `get_audio` works. |
| `host.beat` | `get_beat` works. |
| `host.parameters` | `get_parameter` works. |
| `host.limits` | `get_limits` works. |
| `host.set_error` | `set_error` works. |
| `source.sync` | Sync sources (`NVJ_SOURCE_SYNC`, `sync_update`). Since 1.2. |
| `parameters.typed` | `get_parameter_info` and `set_parameter` with typed parameters. Since 1.2. |
| `sources.dynamic` | A plugin may list up to 32 sources, each with up to 16 parameters. Since 1.2. |
| `effect.video` | Video effect sources (`NVJ_SOURCE_EFFECT_VIDEO`). Since 1.3. |
| `frame.process` | `process_frame` works: a picture goes in, a picture comes out. Since 1.3. |
| `effect.gpu.passes` | `describe_gpu_effect` is read and the passes are drawn by the program. Since 1.4. Answered with 1 only for a plugin in the program; in a process of its own it is 0. |

The name `isolation.process` is answered by the program, not offered as a feature a plugin can demand. `has_capability("isolation.process")` is 1 while the plugin runs in a process of its own (see "Process isolation") and 0 in the program itself. It tells a plugin where it runs, it is not a promise of a sandbox. A `requires` entry with this name is not supported, because the user decides where a plugin runs.

A name the program does not know is answered with 0 by `has_capability`, and a manifest that lists it under `requires` is *Not compatible* (the problem `MissingCapability`, the name is in the message) and no code of the plugin runs. The tests check this with twelve names that no version offers (`effect.gpu`, `texture.host`, `gl.context` and others, among them the names of the reserved categories), so a later version can add a name without breaking a plugin that was built before it, and a plugin that needs a name of a later version is refused instead of failing in a call.

**What a plugin uses.** Settings, Plugins shows under *Needs* a second line, *Uses*, for a plugin that is loaded. The program derives it from the sources the plugin declared: `source.modulation` for a modulation source, `source.frame` and `frame.rgba8` for an image source, `source.sync` for a sync source, `parameters.typed` when a source describes its parameters, `sources.dynamic` when a plugin lists more than 8 sources or a typed source has more than 4 parameters, `effect.video` with `frame.process` for a video effect, and `effect.gpu.passes` for a video effect whose graphics card passes were read. The list is read from the declaration, **not traced from the calls** a plugin made at run time: a plugin that asks `has_capability` for a name without using it does not show up, and a plugin that never reaches a function it declared still shows it. Every name in it is one the program answers with 1. The plugin tests check it for plugins built with the 1.0, 1.1, 1.2 and 1.3 headers, in the program and in a process of its own.

### Categories (API 1.2)

A category says what a plugin is for, so the plugin manager and the lists can group it. It is optional in `plugin.json` (`category`). A plugin that does not write one gets it from its sources: a plugin with a sync source is a `sync.provider`, one with an image source `source.video`, one with only modulation sources `control.input`. A plugin that mixes kinds is shown with every category that fits.

| Category | Runs in this version |
| --- | --- |
| `sync.provider` | Yes. Its sync source can feed the beat clock. |
| `source.video` | Yes. Image sources. |
| `control.input` | Yes. Modulation sources. |
| `effect.video` | Yes, since API 1.3. Video effects, see [Video effects](#video-effects-api-13). A manifest that says API 1.2 or lower and declares it is refused. |
| `source.audio`, `control.output`, `effect.audio`, `service.background` | No. The names are reserved so a plugin can already say what it is. A plugin that declares one is listed as *Not compatible*. |

What the categories cover, so that nothing is added twice ([ADR 0136](adr/0136-plugin-gpu-effect-pipeline-design-used-capabilities-measured-delay-and-leak-counters.md)):

| A plugin that should ... | Category | State |
| --- | --- | --- |
| deliver a controller value (a sensor, a fader, a tracker) | `control.input` | Runs: modulation sources, one number from 0 to 1 at about 60 Hz; the slots Plugin 1 to Plugin 8 take one source each. |
| receive something from the program (to drive a device) | `control.output` | Reserved. The only ways from the program to a plugin are `set_parameter` and the sync request; no channel for state or events exists. |
| change the picture of an effect slot on the processor | `effect.video` | Runs since API 1.3, with the delay described below. |
| change the picture on the graphics card | `effect.video` with `effect.gpu.passes` | Runs since API 1.4 for plugins in the program: the plugin describes shader passes and the program draws them, see [Graphics card passes](#graphics-card-passes-api-14). The processor function stays as the fallback. |
| change sound | `effect.audio` | Reserved. The program has its own chain in the clip sound (ADR 0120, KI-58), and the interface has no audio buffer (`get_audio` returns five numbers). |
| deliver sound | `source.audio` | Reserved, same reason. |
| run in the background | `service.background` | Reserved. |

### Typed parameters (API 1.2)

A plugin that sets `get_parameter_info` and `set_parameter` (and says `parameters.typed` in `requires`) describes each parameter with an `NvjParameterInfo`: a unique `id` (1 to 24 characters of `a-z`, `0-9`, `_`, `-`), a `name`, a `type`, the range (`minimum`, `maximum`) and `default_number` for numbers, `default_text` for text, up to 8 `enum_names` for a list, a `unit` and a `description`.

| Type | Value | Control in Settings, Plugins |
| --- | --- | --- |
| `NVJ_PARAM_FLOAT` | A number inside the range | Slider, the unit is shown behind the value |
| `NVJ_PARAM_INTEGER` | A whole number inside the range | Slider with whole steps |
| `NVJ_PARAM_BOOLEAN` | 0 or 1 | Check box |
| `NVJ_PARAM_ENUM` | The index of an option, 0 to `enum_count - 1` | Drop-down list |
| `NVJ_PARAM_STRING` | Text of at most 63 characters | Text field |

Rules, all checked by NyrexVJ and covered by the tests:

- Every id in a source is unique, a range has `minimum` below `maximum`, the default lies inside it, a list has 1 to 8 options. A plugin that breaks one of these is *Failed* (Load error) with the reason.
- The values are kept in `plugins/config.json` under `values`, per source and per parameter id, and come back after a restart. A value that does not fit the description any more (a plugin update changed the range, a list got shorter) is replaced by the default. A parameter id that the plugin no longer has is dropped.
- NyrexVJ sends all values to a new instance before its first call, and afterwards only the ones that changed, from the thread of the source. A change is never sent from the render thread. `set_parameter` has 20 ms. A value that the plugin refuses fails the source (Call failed) and names the parameter.
- A plugin that was written for 1.0 or 1.1 does not change. Its sources keep the four sliders from 0 to 1 and the limits of 8 sources; they are shown to the user as typed parameters with the ids `p1` to `p4` of type float, so the manager and the config use one model.
- The plugin reads the same values as before with `get_parameter(index)` for a legacy source. A typed source gets its values through `set_parameter` only.

### Sources and parameters: limits

The old limits of 8 sources per plugin and 4 parameters per source stay for a plugin that does not use the 1.2 functions, so every older plugin behaves as before. A plugin that sets API 1.2 and `get_parameter_info` may list up to **32 sources** with up to **16 parameters** each (`sources.dynamic`). Registration is bounded: ids, names, units, descriptions and text values have a maximum length, a list has at most 8 options, and a plugin that goes beyond a bound is *Failed* (Limit reached or Load error) instead of being cut. The number of running instances is limited as before (12 per plugin, 24 in total).

### Sync sources (API 1.2)

A sync source connects NyrexVJ to something that has its own clock: another program (Ableton Link, Mixxx, a DAW), a device, a network protocol. The plugin does the talking, NyrexVJ keeps the clock. A sync plugin is *not* allowed to drive the clock directly, it reports what it sees and the existing beat clock decides, with the same priority, the same smoothing, the same fallback and the same bar alignment as for every other source.

`sync_update` is called about 100 times a second on the thread of the source, with a budget of 20 ms. It must not block. The request (`NvjSyncRequest`) holds:

| Field | Meaning |
| --- | --- |
| `time`, `delta` | Seconds since the instance was created and since the last call. |
| `host_bpm`, `quantum` | The tempo of the beat clock of NyrexVJ and the bar length (Beats per bar, 1 to 16). |
| `flags` | `NVJ_SYNC_REQUEST_TEMPO` when `set_bpm` carries a tempo to pass on, `NVJ_SYNC_REQUEST_TRANSPORT` when `set_playing` carries a play or pause. |
| `set_bpm`, `set_playing` | The tempo (20 to 999 since 0.134.0, other values are not sent; with half or double time the tempo of the session, not of the clock) and the play state to pass on. Only sent when the user turned it on and the plugin said it can (below). |

The state (`NvjSyncState`) is what the plugin writes back:

| Field | Meaning |
| --- | --- |
| `status` | `NVJ_SYNC_OFFLINE` (nothing there), `NVJ_SYNC_CONNECTING`, `NVJ_SYNC_ALONE` (the session exists, no other participant) or `NVJ_SYNC_ACTIVE` (at least one other participant). A value above ACTIVE fails the plugin (Invalid result). |
| `flags` | `NVJ_SYNC_HAS_TEMPO`, `NVJ_SYNC_HAS_BEAT`, `NVJ_SYNC_HAS_TRANSPORT` say which of `bpm`, `beat`, `playing` are valid. `NVJ_SYNC_CAN_SET_TEMPO` and `NVJ_SYNC_CAN_SET_TRANSPORT` say that the plugin can take a tempo or a play state back. A plugin sets only what it really has: a source without a beat position does not set HAS_BEAT. |
| `participants` | How many take part including NyrexVJ. |
| `bpm`, `beat`, `quantum` | Tempo, the beat position (monotonic, beats since the start of the session, the bar position is `beat` modulo the quantum) and the bar length the plugin uses. A tempo that is not a number clears HAS_TEMPO for that update, it does not fail the plugin. |
| `age` | How old the data is, in seconds (the transport delay and the time since the last packet). NyrexVJ moves the time stamp back by it, so a slow link does not shift the phase, and adds the time since it received the update (up to the call interval of 10 ms plus one frame, more through a process of its own). The age you report is limited to 1 s. A plugin that cannot know the age reports 0 and its data is treated as measured when the call returned. |
| `playing` | 1 while the other side plays. |

What NyrexVJ does with it:

- **One master.** The plugin is one more source in the list of the beat clock (Automatic order: Network, Pro DJ Link, Mixxx, timecode, **Plugin**, Ableton Link, MIDI clock, audio, manual). Only the source that the clock follows sets the tempo; two sources never set it at the same time. A fixed choice in Settings, Sync, Source always wins.
- **Present only with data.** The source drives the clock only while the status is ACTIVE (at least one other participant), HAS_TEMPO is set and the data is not stale. ALONE is shown on the page and never takes the clock over, like Ableton Link without a peer. If the plugin does not change its data for 1 s (the call counter stays the same), the source is *No answer*. Automatic falls back to the next source 1.5 s after the last data (the same for an offline status, a plugin that stops calling and one that is not there; measured 1.5 s with a simulated plugin and 1.48 s with a peer process over loopback on Linux). The counter is the only thing watched: a plugin that keeps counting while it sends the same beat looks alive, and a plugin must report OFFLINE or CONNECTING itself when its peer is gone.
- **Clean switch.** When the plugin goes offline, fails, is switched off or is removed, the clock continues at its last tempo and the internal sources take over. There is no jump of the tempo and no second master.
- **Both directions.** With **Send my tempo to the plugin** (off by default) the tempo of NyrexVJ is passed to the plugin once and again at each change of 0.1 BPM or more, at most twice a second, never while the plugin itself is the active source and never when the plugin said it cannot set a tempo. With **Share play and pause** (off by default) the play state follows the plugin, and a play or pause in NyrexVJ is passed on, when the plugin said it can. The beat position of the plugin is never changed. Requests that the plugin could not take are counted and shown (*Tempo sent / transport sent*). A pause and a play that follow each other faster than the plugin answers are both passed on, and the answer to the first one is ignored for up to 2 s, so the last action wins. A call that fails with the process (a crash during `sync_update`) does not lose the tempo or the play state that was in it: they are passed on again after the restart. A state without HAS_TRANSPORT for a moment is no stop. The play state follows the plugin also while another source leads the clock, as with Ableton Link.
- **Outage and return.** A plugin that crashes in a process of its own is restarted (see "Process isolation") and the source reports again as soon as the plugin does. A plugin that is *Failed* stays off until the program is restarted, and the page offers *Try again* for a plugin that was not loaded yet. A plugin that was written before API 1.2 has no sync source: choosing one of its sources for the clock is refused with the kind of the source in the message (*the source pulse is a modulation source, but a sync source is needed here*), and nothing else about the plugin changes. Older plugins run next to an active sync plugin as before.
- **Threads.** The plugin runs on its own thread, the clock reads the last state under a short lock and never waits for the plugin. The render thread is never involved.

The page Settings, Sync, Plugin sync shows the choice of source, the quantum, the two options above and the live data: status, participants, tempo, beat in the bar, transport, mode (own process or in NyrexVJ), the time of the last call, restarts, requests sent and the joins, leaves, tempo changes and phase jumps counted by the tracker.

#### Ableton Link and Mixxx through a sync plugin

The API is built so that a Link adapter and a Mixxx adapter can be sync plugins. The Link adapter exists ([LINK_BRIDGE.md](LINK_BRIDGE.md)); NyrexVJ writes it into the plugins folder when the Link bridge is installed from Settings, Sync. A Mixxx adapter does not exist.

- **Ableton Link.** The Link SDK is licensed GPL v2 or later (see [ADR 0074](adr/0074-optional-ableton-link-beat-source.md) and [DEPENDENCIES.md](DEPENDENCIES.md)). NyrexVJ is MIT. A plugin is loaded into the NyrexVJ process or into a worker process that is the program itself, so **a plugin that contains the Link SDK would put GPL code into an MIT program. Do not build one.** The way this API supports instead: an MIT licensed adapter plugin that contains no Link code and talks over a local connection (loopback only, `127.0.0.1` or a local socket, never a network address) to a **separate bridge program** that contains the Link SDK and is published under the GPL with its complete source. The adapter maps what the bridge reports to `NvjSyncState` (`bpm`, `beat` and `quantum` of the Link session, `participants` from the peer count, HAS_TEMPO and HAS_BEAT, and HAS_TRANSPORT and CAN_SET_TRANSPORT only when start and stop sync is on) and passes `set_bpm` and `set_playing` back as requests. The bridge is a program of its own that the user installs next to NyrexVJ; it is not started by NyrexVJ and not shipped in the NyrexVJ download. Whoever distributes the bridge is responsible for the source offer and for the licence text that the GPL asks for. This text is not legal advice and **NyrexVJ does not claim that this arrangement is compatible with the GPL**; ask a lawyer if that matters to you. The adapter (`plugins/link-bridge-adapter`) and the bridge (`integrations/link-bridge`) exist now, and [LINK_BRIDGE.md](LINK_BRIDGE.md) has the protocol, the setup and the tests. They have been tried on Linux with the Link SDK itself as the only peer, **not** with Ableton Live, another computer or Windows.
- **Mixxx.** Mixxx is already read by the built-in bridge over a MIDI port ([MIXXX.md](MIXXX.md)). A Mixxx provider through this API may report only what that channel really carries: the tempo, the position inside the beat and the play state of a deck. It has no position inside the bar and cannot take a tempo or a transport command back, so such a plugin sets HAS_TEMPO and HAS_TRANSPORT, sets HAS_BEAT only if it counts beats itself and says so in its description, and never sets CAN_SET_TEMPO or CAN_SET_TRANSPORT. NyrexVJ does not assume any function that is not set in the flags: a flag that is not set means the value is not used, whatever the field holds.

### Video effects (API 1.3)

A video effect takes the picture that reaches its effect slot, changes it and gives a new picture back. It is the category `effect.video`: the manifest says `"api": { "major": 1, "minor": 3 }`, `"category": "effect.video"` and the source is declared with `NVJ_SOURCE_EFFECT_VIDEO` and a `process_frame` function. A source of this kind must use typed parameters (`get_parameter_info`), so the sliders and the settings are described.

```c
typedef struct NvjEffectFrame {
    uint32_t size;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t pixel_format;
    uint32_t flags;
    double time;
    double delta;
    const uint8_t* input;
    uint8_t* output;
} NvjEffectFrame;

int32_t (*process_frame)(void* instance, NvjEffectFrame* frame);
```

| Rule | Value |
| --- | --- |
| Pixels | 8 bit RGBA, **straight alpha**, **the first row is the top**, `stride` is `width * 4`, `pixel_format` is `NVJ_PIXEL_RGBA8_STRAIGHT` (1), `flags` is 0. The same layout as the picture of an image source. |
| Size | 1 x 1 up to 1920 x 1080. The picture of the effect slot is as large as the composition. A larger picture is **not** processed: the effect passes the picture through and says so. |
| Input and output | `input` is read only and valid during the call. `output` is zeroed before the call and has 64 guard bytes behind it. A plugin that writes behind the output, changes `size`, `width`, `height`, `stride`, `pixel_format`, `flags`, `input` or `output`, returns an error or takes longer than 100 ms is **Failed** for the session, as for an image source. |
| Time | `time` is the seconds since the instance was created, `delta` the seconds since the last call. There is no fixed rate: `process_frame` is called once for every picture that arrives, never faster than the plugin can answer, and at most 80 % of the time of its thread. |
| Parameters | The **first four** parameters of the type float, integer or boolean are the four sliders of the effect slot (0 to 1 on the slot, mapped to the range of the parameter). They are sent with `set_parameter` when they change, before the call. Every other parameter (lists, texts and number parameters from the fifth on) is set on the plugin page in Settings, Plugins and stored there. Automation and modulation of the slot reach the first four only. |
| Result | The effect shows the result of an **earlier** picture, **a few frames late** (the design value was one to three; the program now measures it, see "The delay report": two frames in every run on a software renderer when the plugin answered within a frame, nothing measured on a graphics card): the picture is read back from the graphics card without waiting, the plugin works on it on its own thread, and the result is uploaded when it is there. If the plugin is slower than the frame rate, pictures are dropped (the newest one wins) and the effect repeats its last result. Until the first result is there, and whenever the plugin is stopped or failed, the effect passes the picture through. |
| Alpha | The colour of the result is used. The alpha rule of every effect applies: an opaque picture stays opaque, and the alpha channel the plugin writes is not copied one to one. |
| Settings of the slot | Opacity, blend mode, bypass, reaction to audio and automation work as for every effect, because the plugin result is mixed by the same stage. |
| Name | `plugin:<plugin id>/<source id>`, saved in the project. A project that uses the effect keeps the slot with its values when the plugin is not loaded yet or not installed; the effect then passes the picture through and the effect list shows it as broken with the reason. |
| Instances | One instance of the plugin for each effect slot that uses it, and one more for each preview of that slot, within the limits of 12 per plugin and 24 in total. A slot that is not used for 240 frames releases its instance. |
| Not done | The offline render does not run plugin effects: the result of a plugin depends on how fast it answers, and a render has to give the same pictures every time, so the picture passes through there. The preview of a plugin effect shows the same delayed result. A picture is copied once from the graphics card (`glReadPixels` into a buffer, three buffers in a ring) and once back; this costs memory bandwidth and some time on every frame. |

In a process of its own the picture goes through shared memory (input and output, each `width * height * 4` bytes, plus 64 guard bytes behind the output), and a call that does not answer within 100 ms (plus 250 ms) stops the process. The worker protocol is version 3 (the messages `CallEffect` and `EffectReply` and an input picture in the hello message); the program and the worker are always the same file.

The example is [`plugins/example-effect`](../plugins/example-effect): the source **Tone** with the parameters *Gain*, *Invert* and *Flip upside down* (the three sliders) and *Channels* (a list, set on the plugin page).

#### The delay report

Under every plugin effect in Settings, Plugins the page shows what the program measured for it:

| Line | Meaning |
| --- | --- |
| **Plugin time** | The time the plugin needed for the last picture (until 0.110.0 this line was called *Delay*; the number is the same). |
| **Delay on screen** | How late the last result was against the picture it was made from, in frames and in milliseconds, and the largest number of frames so far. The program notes the frame number and the time when it reads a picture back and again when it puts the result of that picture into the texture of the slot; the mapping between the two is the sequence number the plugin runner already returns. It ends at the texture of the slot: the time a display needs to show the frame is not part of it. |
| **Pictures read back ...** | How many pictures were read back, how many were handed to the plugin, how many results came back, and how many frames showed an older result again because no new one was there. The self test also writes the pictures that were skipped because all three buffers were busy (`readsSkipped`) and the pictures the plugin refused because it was still busy (`refused`). |

A picture that was dropped (the newest one wins) never gets a result, so it has no delay and is not counted in it. The counters belong to the engine state of the slot: they start again when the slot is released (240 frames without use) or when the plugin host is replaced, and they go on counting when the plugin process restarts, because the sequence numbers the runner returns go on too (`testEffectSequenceAcrossRestart` checks that after a crash the sequences only grow and never exceed the pictures handed over). The self test (`--plugin-selftest` on an effect plugin) writes the same numbers into `effect.delay` of its report together with the size of the picture and the name of the renderer; on a software renderer the report says so. The lines were **not seen on a screen**.

#### Measuring a video effect on a graphics card (not run)

**Status: nicht durchgeführt.** Nobody had a graphics card or Windows when this was written. Every number the self test printed came from Mesa llvmpipe over a virtual display, in which the two frames of delay took 345 to 383 ms for the last result in nine runs, with 629 ms as the largest single value (so a frame took roughly 170 to 190 ms); those numbers show that the measurement works, and nothing about a card. The protocol is the manual test `M-PLG-3` in `tests/hardware/matrix.json`.

It answers three questions: how late is the result of a plugin video effect on a real card (frames and milliseconds), what does the effect cost on the render thread, and does a smaller picture or another read back strategy shorten the delay (open decision 3 of ADR 0136). It does not say how a plugin that does real work behaves; for that, run it with such a plugin.

Write down first: the card and the driver version, the operating system, the display and its refresh rate, the resolution of the composition, the build (version and commit), the plugin and how it was built, whether it ran in the program or in a process of its own, and which other programs ran (VRChat or not). A run on a software renderer is not a result of this protocol.

Commands, from the folder of the build (an own data folder keeps the settings of the user out):

```
NYREXVJ_DATA_DIR=scratch/plg NyrexVJ --fresh --no-update-check --no-welcome --plugin-selftest build/plugins/nyrexvj-example-effect --bench-out plg-plain.json
NYREXVJ_DATA_DIR=scratch/plg NyrexVJ --fresh --no-update-check --no-welcome --plugin-selftest build/plugins/nyrexvj-example-effect --plugin-isolated --bench-out plg-isolated.json
```

In each file read `passed`, `effect.delay` (`softwareRenderer` must be false; then `renderer`, `width`, `height`, `framesMean`, `framesMax`, `msLast`, `msMax`, `reads`, `readsSkipped`, `handed`, `refused`, `repeated`), `effect.release`, `hostRestart` and `leaks`. The self test steps the frames with a pause of 8 ms and does not run at a frame rate, so the milliseconds in it belong to that run; the frames are what is comparable.

Then run the scenarios on the running program with the output on a display, read the *Delay on screen* line and the frame time in the performance window, five minutes each, with the effect on a layer that shows a moving clip, once with the effect off and once on. Each cell is one run, not a statistic; repeat a cell three times before comparing two cells.

| Cell | Scenario | Delay in frames (mean, max) | Delay in ms | Frame time off / on (P50, P95) | Pictures read, handed, repeated | Result |
| --- | --- | --- | --- | --- | --- | --- |
| P1 | 1920 x 1080, 60 frames a second, plugin in the program | | | | | nicht durchgeführt |
| P2 | the same, plugin in a process of its own | | | | | nicht durchgeführt |
| P3 | 1920 x 1080 at 144 Hz, plugin in the program | | | | | nicht durchgeführt |
| P4 | 1280 x 720 at 60 frames a second (does a smaller picture shorten the delay?) | | | | | nicht durchgeführt |
| P5 | 960 x 540 at 60 frames a second | | | | | nicht durchgeführt |
| P6 | the effect on the master as well as on a layer | | | | | nicht durchgeführt |
| P7 | a plugin from outside that needs more than a frame (what is dropped and repeated) | | | | | nicht durchgeführt |
| P8 | the same on a card of each vendor (NVIDIA, AMD, Intel), one run each | | | | | nicht durchgeführt |

Do not turn a cell into a statement about the card of another person, and do not enter a result that came from a software renderer. A result goes into `tests/hardware/results.json` with the tester, the evidence and the conditions as for every manual test (see TESTING.md).

### Graphics card passes (API 1.4)

A video effect of API 1.4 may offer, next to `process_frame`, a description of up to four shader passes. The program compiles them and draws them in its own frame, in its own OpenGL context, with textures it owns. The plugin never sees a graphics object, a context or a pointer into the program, and no plugin code runs on the render thread. The effect has no delay in frames on this path.

**Opt-in.** The function is `describe_gpu_effect(source_index, NvjGpuEffect* out)` at the end of the function table. The program calls it once per video effect source while the plugin loads, on the loading thread, never while it draws. A plugin that does not set it, returns `NVJ_FAILED`, or reports API 1.3 or lower runs on the processor as before. `has_capability("effect.gpu.passes")` tells the plugin whether the program will read it: 1 in the program, 0 in a process of its own. `process_frame` stays required for every video effect source: it is the fallback.

**The description.** `NvjGpuEffect` has `pass_count` (1 to `NYREXVJ_PLUGIN_MAX_GPU_PASSES`, 4) and one `NvjGpuPass` per pass: `fragment` (the shader text, printable ASCII, at most `NYREXVJ_PLUGIN_MAX_GPU_SOURCE` bytes, 16384), `scale` (the size of the output of the pass as a share of the picture of the slot, 0.125 to 1) and `flags` (`NVJ_GPU_PASS_FEEDBACK` when the pass reads the result of the last frame). The text has to stay valid until the function returns; the program copies it. A description that breaks a rule is not used, the reason is shown on the plugin page and the effect runs on the processor.

**The shader text.** It defines `vec4 pass(vec2 uv)` and is compiled with `#version 330 core`, which the program writes (a `#version` or `#extension` line in the text is refused). It can use:

| Name | What it is |
| --- | --- |
| `uInput` | The picture of the effect slot, premultiplied RGBA. |
| `uPrevious` | The output of the pass before; for the first pass the picture of the slot. |
| `uFeedback` | The result of the last pass in the last frame (starts transparent black). Filled only when a pass has `NVJ_GPU_PASS_FEEDBACK`. |
| `uParam` | The four sliders of the effect slot, each from 0 to 1. Converting them to the range of a typed parameter is up to the shader. |
| `uTime`, `uDelta`, `uBeat` | Seconds (wrapping at 1024), the length of the frame, the beat position. |
| `uResolution` | The size of the output of this pass in pixels. |
| `uAudio`, `uKick` | Bass, mid, high and level, and the kick, as the effects of the program get them. |

The value `pass` returns is clamped to 0 to 1 and kept premultiplied (the colour is limited to the alpha). The output of the last pass goes through the same mix, blend mode and alpha rule as every other effect, so an opaque picture stays opaque.

**Ownership and lifetime.** Every texture belongs to the program: one per pass and one for the feedback, 8 bit RGBA. They are made when the effect is first drawn, follow the size of the picture, and are deleted when the effect slot is unused for 240 frames, when the effect is changed or removed, when the plugin host is stopped and when the path falls back to the processor. They are counted with the other graphics objects of plugin effects (`Engine::pluginGlObjects`).

**Synchronisation.** None across the boundary: the passes run on the render thread after the picture of the slot is drawn and before the effect is mixed. The sliders are read at the start of the frame.

**Fallback.** The effect goes back to `process_frame` for the rest of the life of the slot when a pass does not compile (the message of the compiler is shown), when a texture cannot be made, or when the passes take longer than 6 ms on the graphics card in three frames in a row (measured with timestamp queries, read a frame later). On a software renderer the time is shown but the limit is not applied, because its times say nothing about a card. A plugin in a process of its own always runs on the processor in this version: the description is not sent through the message channel of the worker.

**What this does not protect against.** A shader runs on the graphics card and a draw call cannot be stopped. A pass that takes seconds freezes the output for every layer before the limit can see it, and on Windows it can end in a driver reset. The limit switches an effect off after it was slow, it does not prevent the first slow frame. Only install plugins you trust (see [Trust](#trust)).

### Threads and time

Plugin code never runs on the render thread. Every plugin call happens on a thread of its own, and the render thread only reads the last result, so a plugin that is slow or stuck can not stop the picture. The rules:

| Call | Time allowed |
| --- | --- |
| `modulation` | 20 ms |
| `sync_update` (about 100 calls a second) | 20 ms |
| `set_parameter` | 20 ms |
| `frame` | 100 ms |
| `process_frame` | 100 ms |
| `create`, `destroy` | 500 ms |
| loading the library and the entry function | 1 s |

A call that is longer, that returns an error, or that breaks a rule (a changed `image`, a write behind the buffer, a wrong source table) marks the plugin as **Failed** for the rest of the session. After that NyrexVJ calls nothing of the plugin any more, not even `destroy`, so the memory of its instances stays in use until the program ends. A call that never returns is abandoned: its thread is left behind, the plugin is switched off, and the show goes on. (In a process of its own the call is not abandoned but stopped with its process, see "Process isolation".) Libraries are never unloaded, so an abandoned thread never runs into freed code. Do not use blocking system calls that can wait for ever, do not keep global state without a lock (calls of different sources and instances run on different threads at the same time), and do not start threads that outlive `destroy`.

### Lifecycle

| Step | What happens |
| --- | --- |
| Scan | The manifest of every folder is read and checked (format, id, API version, `requires`, library name). No plugin code runs. Plugins that do not pass are listed as **Not compatible** with the reason. |
| Enable | Only on the switch in Settings, Plugins. The library is loaded on a thread of its own and its entry function is called **once per plugin and per program run**. If the plugin is switched off and on again, the table from the first call is reused and the entry function is not called a second time. |
| Assign | A source in a slot creates an instance (`create`) on a runner thread. Several slots may use the same source, each with an instance of its own, within the limits below. |
| Run | `modulation` about 60 times and `frame` about 30 times per second, only while a slot uses the source. A modulation source that nobody has read for 3 s is stopped (`destroy` is called) and started again at the next read. |
| Remove | Taking the source out of its slot, or switching the plugin off, calls `destroy` on the runner thread and ends the thread. Switching off during loading is honoured, the library is then simply not used. |
| Switch on again | If instances of the plugin are still being destroyed, the plugin waits in the state *Loading* until they are done. A new instance is never created while an old one of the same plugin is still inside `destroy`. |
| Failed | The state lasts until the program is restarted. Switching off and on again does not bring a failed plugin back, because the code behind it is in an unknown state. |

### Limits

These limits protect the picture and the thread count. In the program itself they do **not** limit memory, CPU use by the plugin's own threads or anything else a plugin can do with the rights of the program. A plugin in a process of its own has a memory limit (see "Process isolation"). Every instance in its own process counts as one process, so at most 24 plugin processes run at the same time.

| Limit | Value | When it is hit |
| --- | --- | --- |
| Instances per plugin | 12 | The next instance is refused, the plugin and the other slots go on. The slot shows the reason. |
| Instances in total | 24 | Same. |
| Sources per plugin | 8 (32 with API 1.2 and typed parameters) | The plugin is Failed. |
| Parameters per source | 4 (16 with API 1.2 and typed parameters) | The plugin is Failed. |
| Options of a list parameter, length of a text value | 8 options, 63 characters | The plugin is Failed. |
| Stuck calls in this session | 16 | A plugin is not loaded any more. Every stuck call keeps a thread and its stack. Restart the program. |
| Share of one thread | 80 % | The runner of the source waits between calls. The source is *slowed down* (shown in the slot), it does not fail. |
| Log lines | 20 per second per plugin, 400 characters each | The rest is dropped. |
| Time per call | see the table above | The plugin is Failed (or abandoned if the call never returns). |

A plugin can read the numbers that apply with `get_limits` (API 1.1).

### Error messages

Every failure has a **kind** and a text. Settings, Plugins shows both, in the form *[Time budget exceeded] frame took 140 ms, the limit is 100 ms*.

| Kind | Meaning |
| --- | --- |
| Load error | The library or the entry function could not be loaded, the entry function failed, or the table the plugin filled in is wrong. |
| Not compatible | The manifest says that the plugin does not fit this program (API version, a capability from `requires` that is missing, a bad field). No code was run. |
| Call failed | A function returned an error code, or `create` returned nothing. |
| Exception | A C++ exception left a plugin function. Exceptions must never cross the C boundary, the program catches them only where the platform allows it and a plugin must not rely on that. |
| Time budget exceeded | A call took longer than allowed or never returned. |
| Invalid result | The result is not valid (a changed image description). A modulation value outside 0 to 1 is not an error, it is cut to that range, and a value that is not a number becomes 0. |
| Memory guard | The program found a write behind a table or the image buffer. The memory behind it may be damaged, so the plugin is switched off at once. |
| Limit reached | One of the limits above. |

A plugin can improve the text of a failure: it calls `set_error(context, "why")` and then returns an error code. The text (at most 200 characters, control characters replaced by spaces) is shown next to the kind. It is thrown away if the call does not fail.

### Compatibility rules

The API version has two numbers. Everything below holds for every 1.x version and is covered by the plugin tests: the headers of 1.0, 1.1, 1.2, 1.3 and 1.4 are kept unchanged in `tests/plugins/abi`, and a plugin built with each of them runs in the tests. Their SHA-256 sums are in `tests/plugins/abi/FROZEN.sha256`, and `python3 scripts/check_release.py` fails when one of those headers changes or when the current header changes after its own version was frozen. The 1.3 header was frozen with ADR 0136, before a release carried it (the plugin `nyrexvj-compat13-effect` is built against the copy, and `tests/plugins/abi_layout_v1_3.c` checks the sizes and offsets); an edit of `plugins/include/nyrexvj_plugin.h` now fails the release check until the version is raised and the new header gets its own folder. The freeze can be taken back by removing the `v1_3` folder, its line in `FROZEN.sha256` and its layout test (ADR 0136, open decision 5). The 1.4 header was frozen with ADR 0156 in the same way (`tests/plugins/abi/v1_4`, `tests/plugins/abi_layout_v1_4.c`); no plugin is built against the copy yet.

| Case | Result |
| --- | --- |
| Plugin and program have the same major version, the plugin needs the same or a lower minor version | Loads. |
| The plugin needs a higher minor version than the program | **Not compatible**, no code is run. |
| Different major version | **Not compatible**, no code is run. |
| A 1.0, 1.1 or 1.2 plugin on a 1.3 program | Loads and behaves exactly as before. A table that is smaller than the 1.3 one (no `process_frame`) is read as far as its `size` says, and a missing function is a function that is not there. The plugin tests run a plugin built with the frozen 1.2 header (`tests/plugins/abi/v1_2`) against the 1.3 program, in the program and in a process of its own, next to a video effect plugin. |
| A 1.3 plugin on a 1.3 program | Loads. The plugin tests run a video effect built with the frozen 1.3 header (`tests/plugins/abi/v1_3`) next to a plugin built with the frozen 1.2 header and a sync plugin of 1.2, in the program and in a process of its own. The version matrix of the tests covers a host of 1.3: plugins of 1.0 to 1.3 are usable, 1.4 and 1.65535 are *Newer minor*, major 2 is *Wrong major*, and `effect.video` with an API below 1.3 is refused with the text "API 1.3". |
| A 1.0 to 1.3 plugin on a 1.4 program | Loads and behaves exactly as before. A table without `describe_gpu_effect` is read as far as its `size` says; the effect runs on the processor. The plugins built with the frozen 1.0 to 1.3 headers run in the plugin tests. |
| A 1.4 plugin on a 1.4 program | Loads. A video effect with graphics card passes runs them in the program and on the processor in a process of its own. The version matrix of the tests covers a host of 1.4: plugins of 1.0 to 1.4 are usable, 1.5 and 1.65535 are *Newer minor*. |
| A 1.3 plugin on a 1.2 program | **Not compatible**, no code is run. |
| A 1.0 or 1.1 plugin on a 1.2 program | Loads and behaves exactly as before: the same limits (8 sources, 4 parameters), the same four sliders, no sync source. A table that is smaller than the 1.2 one is read as far as its `size` says. The plugin tests run a plugin built with the 1.1 header against the 1.2 program. |
| A 1.2 plugin on a 1.1 program | **Not compatible**, no code is run, because the plugin needs a minor version that the program does not have. |
| A 1.0 plugin on a 1.1 program | Loads. A table that is smaller than the 1.1 one is read as far as its `size` says. |
| A 1.1 plugin that writes `"minor": 0` on a 1.0 program | Loads, if it checks the fields it uses with `NYREXVJ_HAS_FIELD`. |
| The version in the manifest and the version the library reports differ | The plugin is Failed (Load error). |
| Fields in a struct | Only added at the end, never moved, resized or removed within 1.x. A new field is read only after a `NYREXVJ_HAS_FIELD` check. |
| Constants and error codes | Never change meaning within 1.x. |
| Names in the capability list | Never removed or changed within 1.x. New names are only added. |

A change that breaks one of these rules raises the major version.

### Process isolation

By default plugins run **in the process of NyrexVJ**, with its rights. A plugin that crashes there (a write to a wrong address, a stack overflow, an abort) ends NyrexVJ. This can not be caught reliably in the same process, so NyrexVJ writes down the plugin call, names the plugin in the crash report and puts it into safe mode at the next start (see "Crashes and safe mode").

Since 0.91.0 a plugin can run **in a process of its own** instead. It is optional, per plugin and **off by default**: Settings, Plugins, **Run in its own process**. The choice is saved as `isolated` in `plugins/config.json`. Settings files and projects from before keep working unchanged, and so do plugins that were built for API 1.0 or 1.1: the header does not change and a plugin is not rebuilt.

What a plugin process gives you:

- A crash or a hang of the plugin ends the plugin process only. NyrexVJ goes on, other plugins go on, and the plugin is **not** put into safe mode, because the program did not crash.
- A call that does not answer within its time (see the table in "Threads and time") plus 250 ms is not abandoned. The plugin process is stopped, its thread ends, and nothing is left behind. These stopped calls do not count towards the limit of 16 stuck calls.
- A process that ended on its own, by a crash or an abort, or that sent data that does not follow the protocol, is started again: at most 3 times within 60 seconds, after 0.25 s, 1 s and 2 s. A process that can not be started at all fails the plugin at once (Load error). The state inside the plugin is lost at every restart. The fourth stop within 60 seconds marks the plugin as **Failed** for the session (kind *Process stopped*) and names how the process ended. A call that returns an error, throws, takes longer than allowed or breaks the image rules is **not** restarted: that fails the plugin as it does in the program.
- The plugin process has a memory limit of 2 GiB: the address space on Linux (`RLIMIT_AS`), the committed memory on Windows (a job object). A plugin that asks for more gets no memory (`malloc` returns 0), it does not take the memory of the computer. Core files and error dialogs are switched off for the plugin process. It is stopped when NyrexVJ ends, also when NyrexVJ itself crashes.
- Loading is done in a short lived process too, so the library of a plugin in its own process is never loaded into NyrexVJ. A crash in the entry function or in `get_source` marks the plugin as Failed (kind *Process stopped*) and NyrexVJ goes on. Loading may take 3 seconds in a plugin process (1 second in the program), because a process has to start.

What it does **not** give you:

- **It is not a sandbox.** The plugin process has the same rights as NyrexVJ: it can read and write the same files, open network connections, start programs and use as much processor time as it likes. The memory limit is the only limit of resources. It protects the show from the *mistakes* of a plugin, not from a plugin that is written to do harm. The warning in Settings, Plugins stays as it is.
- It does not make a plugin faster, and it does not hide a plugin that is slow. The share of one thread (80 %) and the time budgets apply as before.
- It does not work where the program can not start a process of its own file. Then the plugin is **not loaded** and the reason is shown (*Limit reached* or *Load error*). The program never falls back to loading the plugin in itself, because then the setting would promise something that is not true.

How it works, in short: the program file itself is started with `--plugin-worker`, once per running instance and once for loading. Messages go over a socket pair on Linux and anonymous pipes on Windows. The picture of an image source is written into shared memory of 1280 x 720 x 4 bytes plus 64 guard bytes (the same size and the same guard check as in the program), and one call is on its way at a time. A message has a 16 byte header (marker, protocol version 2, type, length of at most 8 KiB, sequence number) and a fixed binary body. A message that is too long, has a wrong marker or type, or comes from another protocol version ends the connection. A protocol version that does not fit is reported as *Not compatible*. Version 2 added the messages that describe a source with its typed parameters, set a parameter and call `sync_update`; the two sides are always the same program file, so a version difference can only come from a damaged or foreign process. A sync source in a process of its own behaves like the other sources: a call that does not answer within its 20 ms (plus 250 ms) stops the process and fails the source without a restart, a crash restarts it (at most 3 times within 60 seconds) and the clock falls back while the process is down.

Differences a plugin can notice in a process of its own:

- `get_audio`, `get_beat` and `get_parameter` return the values that came with the last call (about 60 times per second for a modulation source, 30 times for an image source). A plugin that reads them from a thread of its own sees the values of the last call.
- `has_capability("isolation.process")` is 1.
- Log lines and `set_error` texts are passed on with the same limits as before.
- Memory, files and global variables of the plugin are those of its own process. Two instances of one source no longer share its global variables, and instances of different plugins never do.

Measured costs (Linux, three runs on a shared machine with 2 cores, the example plugin; the numbers and the method are in [ADR 0085](adr/0085-optional-plugin-worker-process.md)): a call to a modulation source takes about 0.19 ms at 60 Hz in a process of its own instead of a few microseconds (the 99th percentile stayed below 1.8 ms), an image source about 1 ms more per frame (one copy of the picture), a process is ready after about 5 ms, and the program and the plugin process together used about 1 to 3 percentage points of one core more than the program alone. Windows was not measured.

### Crashes and safe mode

NyrexVJ writes down which plugin call is running. If the whole program crashes during a plugin call, the crash report names the plugin (a line `plugin: <id>`). At the next start, before any plugin is loaded, that plugin is put into **safe mode**: it is listed in `plugins/disabled.json`, switched off and not loaded. Settings, Plugins shows *Safe mode: the plugin was running when NyrexVJ crashed.* and an **Enable again** button. A plugin comes back only when you ask for it.

This does not make a crash in a plugin harmless: the program still ends. It makes sure that a plugin that crashes does not crash the program at every start.

## Build the example

The example is written in C99 and has no dependency.

With CMake (the target is part of the normal build):

```
cmake -S . -B build
cmake --build build --target nyrexvj_example_plugin
```

The result is the folder `build/plugins/nyrexvj-example` with `plugin.json` and the library. Copy it into the `plugins` folder of the data folder.

By hand on Linux:

```
cc -std=c99 -O2 -fPIC -shared -fvisibility=hidden -Iplugins/include \
   plugins/example/example_plugin.c -o nyrexvj_example.so -lm
```

The example has two sources: **pulse** (modulation, parameters *Rate* and *Kick mix*) and **plasma** (image, parameters *Speed*, *Color shift* and *Zoom*).

The effect example is built the same way (target `nyrexvj_example_effect_plugin`, folder `build/plugins/nyrexvj-example-effect`). The sync example is built the same way (target `nyrexvj_example_sync_plugin`, folder `build/plugins/nyrexvj-example-sync`). It is a simulated session: one sync source, **Simulated session**, with the typed parameters *Session tempo* (float, BPM), *Other participants* (whole number) and *Connected* (switch). It counts beats at that tempo, reports ALONE or ACTIVE depending on the number of participants and OFFLINE while *Connected* is off, takes a tempo and a play state back (CAN_SET_TEMPO, CAN_SET_TRANSPORT) and has no other function. It has no connection to any real program, it exists to show the interface and to run the tests.

## Check a plugin

```
NyrexVJ --plugin-selftest plugins/nyrexvj-example
```

The build also produces `nyrexvj-legacy`, a plugin built with the 1.0 header, and `nyrexvj-compat11`, a plugin built with the 1.1 header, which the same check runs against (plain and with `--plugin-isolated`) to show that old plugins still load.

```
NyrexVJ --plugin-selftest plugins/nyrexvj-example --plugin-isolated
```

runs the same check with the plugin in a process of its own. On Linux it also ends that process from outside while the modulation source runs and checks that NyrexVJ goes on and the plugin delivers again after a restart.

```
NyrexVJ --plugin-selftest plugins/nyrexvj-example-sync
NyrexVJ --plugin-selftest plugins/nyrexvj-example-sync --plugin-isolated
```

For a sync plugin the check also opens the source as a sync provider, waits for updates, checks that the tempo and the status arrive, that the call time stays inside 20 ms and, in a process of its own, that the source comes back after the process was ended from outside.

The self test copies the plugin folder into a temporary data folder, enables it, assigns its first modulation source and its first image source, and checks that the modulation stays in range and changes, that the image has the right size and is not empty, that the call times stay inside the budget and that no thread is left behind. It exits with 1 on an error. `--bench-out FILE` writes the result as JSON. CI runs it on Linux with the example plugin.

For a video effect plugin (`nyrexvj-example-effect`, and `nyrexvj-compat13-effect`, the same effect built with the frozen 1.3 header) the check also renders a layer through the effect and writes four more blocks into the report. `effect.delay`: the delay in frames and milliseconds and the counters of the pictures (see "The delay report"); it fails when fewer than three pictures were measured, when the mean delay is outside 1 to 60 frames or when the counters contradict each other (more pictures handed than read, more results than pictures handed, more frames repeated than shown). `effect.release`: after the slot is dropped the instance, the process and every buffer, texture and fence the effect created are gone, and as many were deleted as were created. `hostRestart`: the plugin host is created, used until three results arrived, stopped and created again, three times, and the counters of threads, processes, reader threads and graphics objects are back to where they were. `leaks`: the same counters at the end of the whole check, all 0. On a software renderer these are function checks and say nothing about a graphics card.

## Command line

| Option | Effect |
| --- | --- |
| `--no-plugins` | Plugins are off for this session. Settings, Plugins says so. |
| `--plugin-selftest FOLDER` | Load the plugin in FOLDER, check it and exit (see above). |
| `--plugin-isolated` | With `--plugin-selftest`: run the plugin in a process of its own. On Linux the test also ends that process from outside and checks that the plugin delivers again. |

## Files

| File | Content |
| --- | --- |
| `plugins/<folder>/plugin.json` | The manifest of the plugin. |
| `plugins/config.json` | Which plugins are enabled, which of them run in their own process (`isolated`, only written when at least one does), which source sits in which slot, the slider values of legacy sources, the typed parameter values (`values`, per source and parameter id) and the sync choice (`sync`: `source`, `quantum`, `sendTempo`, `transport`). Format `nyrexvj-plugin-settings`, version 1. An older file without `values` and `sync` is read as it is and gets the defaults. |
| `plugins/disabled.json` | The plugins in safe mode. Format `nyrexvj-plugin-safe-list`, version 1. |

## What is not checked

- NyrexVJ does not stop a plugin from doing something harmful, only from blocking or damaging the picture by mistake.
- A plugin that writes into memory that is not its own can still crash the program or damage it. The program checks the image buffer, not the rest of the memory.
- Plugins were tried with the example plugin and a set of test plugins that break each rule on purpose, on Linux. The plugin tests also pass on Windows in CI (loading a `.dll`, the crash handler, the hang test), but nobody has used a plugin by hand on Windows.
- The header is **version 1.4 and declared stable** for every 1.x version (see "Compatibility rules"). "Stable" is a promise about the header and the rules, backed by automatic tests. Only the example plugins and the test plugins have used it so far, no plugin from outside.
- **Sync plugins were never connected to a real peer.** The clock, the tempo in both directions, the transport, an outage and a return, the crash and the hang of a sync plugin, and the switch back to the internal clock are covered by tests with the example sync plugin and test plugins. Three kinds of test ran on Linux: a simulated clock (`nvj_plugin_sync_tests`, milliseconds, with data ages, receive times, jitter, a peer that runs 0.1 % fast or slow, an answer that comes after the next action and a flag that drops for a moment), real runner threads and worker processes with a plugin that is a parameter of the test (`nvj_plugin_tests`), and a **process peer over loopback** (`nvj_plugin_peer_tests`: a separate program with its own clock, a plugin that talks UDP to it, once in the program and once in a process of its own; the peer is stopped, continued and killed, the plugin process is killed, and the datagrams are lost, delayed and doubled with a fixed seed). Measured on a Linux container with two cores (three runs, one of them with four busy loops next to the test): phase error against the peer's own clock p95 0.0001 to 0.0014 beats on an idle machine and up to 0.0037 with the busy loops, a tempo change followed within 0.017 to 0.033 s, fallback 1.48 to 1.50 s after the peer stopped or died, return within one frame, the plugin process back after 0.03 to 0.08 s. That says the chain of time stamps, age, receive time and fallback is consistent; it says nothing about the delay, the clock and the behaviour of a real network or program. The peer and the plugin share one author and one description of the datagrams, and the plugin reads the peer's time stamp against the same clock, which two computers do not share. No real Ableton Link peer, no real Mixxx and no other real program was connected through a sync plugin, because no such plugin exists yet (`M-PLG-1` stays open). The peer tests are not built on Windows. The earlier 1.2 tests ran on Linux with the memory checker, the new peer tests ran without it; the Windows build and the other tests run in CI, nobody used a sync plugin by hand on Windows.
- The peer tests measure timing, so a busy machine can make them wrong. They look at the lateness of the scheduler first and report *skipped* (exit code 77) instead of a failure when it is too high.
- A call budget of 20 ms at 100 calls a second means a sync plugin may use up to the whole budget of its thread; the 80 % share rule slows the source down instead of failing it, as for the other sources.
- Plugin memory is limited only in a process of its own, and a plugin process is **not a sandbox** (see "Process isolation"). The process isolation was tried on Linux with test plugins that crash, hang, return wrong results, ask for too much memory and break the protocol. On Windows it is built the same way (pipes, a job object, shared memory) and runs the same tests in CI, but nobody has measured it or used it by hand on Windows.
- **Video effects ran on a software renderer only.** The engine test (`NyrexVJ --plugin-selftest <folder> [--plugin-isolated]`) renders a layer through the example effect on Linux with Xvfb and Mesa llvmpipe, in the program and in a process of its own, including a killed plugin process. It checks that the effect passes the picture through until the first result, that the result differs from the bypassed picture, that a bypassed slot gives the original picture again and that the plugin process comes back. It was **not** run on a real graphics card, on Windows or with a plugin from outside. The delay is measured now (ADR 0136): the self test reported two frames in every run at 1920 x 1080 on llvmpipe, and the last result took 345 to 383 ms for its two frames in nine runs (a frame roughly 170 to 190 ms), so the milliseconds belong to the software renderer and say nothing about a real card, a driver or a plugin that does real work. The memory bandwidth and the time of the read back at 1920 x 1080 and 60 frames a second on a real card, and whether a smaller picture or another read back strategy would shorten the delay, are not measured (`M-PLG-2` and `M-PLG-3` stay open). What the program creates for an effect (buffers, textures, fences) and what a plugin leaves behind (threads, processes, reader threads, open files) is counted and tested after a stop, a host restart and a crash; the tests of the operating system (threads, open files, child processes) read `/proc` and run on Linux only. The lines of the plugin page that show the delay, the counters and *Uses* were not seen on a screen.
- **Not built, and not planned in this version:** effects for audio (`effect.audio`), a control output (`control.output`), an audio source (`source.audio`), a background service (`service.background`), plugin presets (the settings of a plugin are stored per plugin, not per effect slot or project), automation of more than the first four parameters of an effect, graphics card passes for a plugin in a process of its own, a float or 16 bit format for the passes, and pictures larger than 1920 x 1080 on the processor path. These names stay reserved or absent; `control.input` is the existing example `pulse`, nothing new.
- **Graphics card passes ran on a software renderer only.** `NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-gpu-effect` drew the example pass on Linux with Mesa llvmpipe at 1920 x 1080: the picture changed in the first frame, 12 frames on the card path, about 25 ms per frame for the pass on llvmpipe, all textures deleted after release; with `--plugin-isolated` the same plugin ran on the processor with a delay of two frames. The fallback after a failed compile and after the time limit was read from the code and not run. Nothing ran on a real graphics card or on Windows.
- The plugin tests (including the broken, hanging and fuzzed plugins) ran on Linux with the memory checker (AddressSanitizer and UndefinedBehaviorSanitizer) and on Windows in CI. They did not run on real hardware with a real graphics card.
