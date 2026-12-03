#include "ableton_backend.hpp"
#include "bridge_options.hpp"
#include "bridge_server.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <timeapi.h>
#endif

#ifndef LINK_BRIDGE_VERSION
#define LINK_BRIDGE_VERSION "0"
#endif

namespace {

std::atomic<bool> gStop{false};

void handleSignal(int) {
    gStop.store(true);
}

#if defined(_WIN32)
BOOL WINAPI handleConsole(DWORD) {
    gStop.store(true);
    return TRUE;
}
#endif

const char* licenseText() {
    return "nyrexvj-link-bridge " LINK_BRIDGE_VERSION "\n"
           "This program is free software; you can redistribute it and/or modify it under the\n"
           "terms of the GNU General Public License as published by the Free Software\n"
           "Foundation; either version 2 of the License, or (at your option) any later version.\n"
           "It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY.\n"
           "It contains the Ableton Link SDK (GPL v2 or later). The complete source of this\n"
           "program is part of the NyrexVJ source: integrations/link-bridge and the header\n"
           "plugins/link-bridge-adapter/nyrexvj_link_ipc.h (MIT), https://github.com/MarlonXDev/NyrexVJ\n"
           "Ableton Link is a trademark of Ableton AG. NyrexVJ is not affiliated with Ableton.\n";
}

}

int main(int argc, char** argv) {
    std::vector<std::string> arguments;
    for (int i = 1; i < argc; ++i) {
        arguments.emplace_back(argv[i]);
    }
    linkbridge::BridgeOptions options;
    std::string error;
    if (!linkbridge::parseOptions(arguments, options, error)) {
        std::fprintf(stderr, "%s\n\n%s", error.c_str(), linkbridge::usageText().c_str());
        return 2;
    }
    if (options.help) {
        std::printf("%s", linkbridge::usageText().c_str());
        return 0;
    }
    if (options.version) {
        std::printf("nyrexvj-link-bridge %s (protocol %u, %s)\n", LINK_BRIDGE_VERSION, NVJ_LINK_IPC_VERSION, linkbridge::abletonSdkDescription());
        return 0;
    }
    if (options.license) {
        std::printf("%s", licenseText());
        return 0;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
#if defined(_WIN32)
    SetConsoleCtrlHandler(handleConsole, TRUE);
    timeBeginPeriod(1);
#endif

    std::unique_ptr<linkbridge::LinkBackend> backend = linkbridge::createAbletonBackend(options.tempo, options.startStop);
    linkbridge::ServerOptions serverOptions;
    serverOptions.port = options.port;
    serverOptions.quantum = static_cast<double>(options.quantum);
    serverOptions.allowTempo = options.allowTempo;
    serverOptions.startStop = options.startStop;
    const bool quiet = options.quiet;
    linkbridge::BridgeServer server(*backend, serverOptions, [quiet](const std::string& text) {
        if (!quiet) {
            std::fprintf(stderr, "nyrexvj-link-bridge: %s\n", text.c_str());
        }
    });
    if (!server.start(error)) {
        std::fprintf(stderr, "nyrexvj-link-bridge: %s\n", error.c_str());
        return 3;
    }
    if (!quiet) {
        std::fprintf(stderr, "nyrexvj-link-bridge %s: GPL v2 or later, see --license. Listening on 127.0.0.1:%d, tempo changes %s, start/stop %s.\n", LINK_BRIDGE_VERSION, server.port(), options.allowTempo ? "allowed" : "not allowed", options.startStop ? "on" : "off");
    }
    while (!gStop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    server.stop();
    if (!quiet) {
        std::fprintf(stderr, "nyrexvj-link-bridge: stopped\n");
    }
    return 0;
}
