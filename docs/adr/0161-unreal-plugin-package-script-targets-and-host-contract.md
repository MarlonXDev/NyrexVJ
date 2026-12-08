# ADR 0161: Unreal plugin package script, intended targets and host contract

- **Status:** Accepted (0.121.0). The core parts are tested on Linux, the package script against a fake engine folder. Nothing was compiled with Unreal Engine.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0009](0009-unreal-plugin.md), [ADR 0052](0052-unreal-link-status-and-latency.md), [UNREAL.md](../UNREAL.md), [KI-29](../KNOWN_ISSUES.md)

## Context

The plugin in `integrations/unreal/NyrexVJ` had a tested protocol core and Unreal glue that was never compiled. It had no build or package step, no licence file of its own, no stated targets, a public header that needed a module listed only as private, and no clear behaviour on a dedicated server, on a platform without sockets, or against a NyrexVJ that cannot answer pings. The task asks for build integration, module dependencies, version compatibility, a host and engine contract, separation from NyrexVJ's core, licensing, an install layout and a graceful unavailable state, without changing NyrexVJ's core architecture.

## Decision

1. **Package script outside the engine.** `scripts/package_unreal_plugin.py` has two commands. `stage` copies only the plugin's files (no examples, no caches) into a folder and writes a source zip with fixed file times; it can write an `EngineVersion` into the copy. `build` reads the engine's `Build.version`, refuses anything but Unreal Engine 5, stages the plugin for that version, runs `RunUAT BuildPlugin` on the copy and writes the log and a build record in the form UNREAL.md asks for. The folder in the repository is never changed, so it keeps working with any 5.x engine.
2. **Intended targets.** Unreal Engine 5.0 and newer, Win64, Linux and Mac. The module has a `PlatformAllowList` with these three. No `EngineVersion` in the repository's `.uplugin`. The range is written as intended, not supported, until a build is recorded.
3. **Dependencies.** `DeveloperSettings` becomes a public dependency, because a public header includes it. Nothing of NyrexVJ's own code is used by the plugin; its core stays plain C++17 in `Private/Core` and is built into NyrexVJ's tests as before.
4. **Host contract in the core.** `NyrexContract` reads the version text of `hello`. NyrexVJ before 0.58.0 gets no pings, because it cannot answer, and the status says `Host Answers Ping` false; an unreadable version counts as current. A ping whose send fails is taken back and counted as not sent.
5. **Availability.** A dedicated server does not listen unless the new setting **Run On Dedicated Server** is on; a platform without a socket subsystem is not available. Then no port is opened, no ticker is added, the getters read 0, `Is Available` is false and `Get Availability Text` says why. The rule is in the core and tested; the subsystem calls it once in `Initialize`.
6. **Licence.** The plugin folder carries NyrexVJ's MIT licence, and `Config/FilterPlugin.ini` keeps the licence and the README in a package. The plugin links only engine modules and ships none of them.
7. **Smaller fixes from the reading notes.** The send socket is non-blocking, and one spectrum band is read without copying all 32.

## Alternatives considered

- **Build the plugin in NyrexVJ's CI.** Not possible without an engine installation, and the engine's licence does not allow putting it into a public CI image here.
- **A new link state for "not available".** Rejected: the order of the link states is shared between the core and the Blueprint enum and documented; a separate flag keeps it.

## Consequences

- Someone with Unreal Engine can package and build the plugin with one command and gets a record to attach to `M-UNREAL-1`.
- Everything on the Unreal side, including the new parts, can still fail to compile. The plugin version is 0.3.0.
