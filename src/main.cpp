#include "app/api_selftest.hpp"
#include "nyrexvj_build_info.h"
#include "app/app.hpp"
#include "app/bench.hpp"
#include "app/soak_watch.hpp"
#include "app/bench_convert.hpp"
#include "app/generator_selftest.hpp"
#include "app/gpu_diag_selftest.hpp"
#include "app/id_audit.hpp"
#include "app/mix_selftest.hpp"
#include "app/perf_selftest.hpp"
#include "app/transform_selftest.hpp"
#include "app/transition_check.hpp"
#include "app/routing_selftest.hpp"
#include "app/shader_editor_selftest.hpp"
#include "app/gpu_particle_selftest.hpp"
#include "app/color_selftest.hpp"
#include "app/flow_selftest.hpp"
#include "app/person_selftest.hpp"
#include "app/pixelmap_selftest.hpp"
#include "app/stagesim_selftest.hpp"
#include "app/transport_selftest.hpp"
#include "app/stagetool_selftest.hpp"
#include "app/djshow_selftest.hpp"
#include "app/offline_selftest.hpp"
#include "app/collab_selftest.hpp"
#include "app/failover_selftest.hpp"
#include "app/netsync_selftest.hpp"
#include "app/output_selftest.hpp"
#include "app/pack_cli.hpp"
#include "app/resoport_cli.hpp"
#include "app/record_selftest.hpp"
#include "app/stream_out_selftest.hpp"
#include "app/scene_selftest.hpp"
#include "app/shader_selftest.hpp"
#include "control/link_bridge_setup.hpp"
#include "control/netsync_show.hpp"
#include "core/ui_scale.hpp"
#include "core/exit_guard.hpp"
#include "core/frame_pacer.hpp"
#include "core/frame_stats.hpp"
#include "core/library_kind.hpp"
#include "core/log.hpp"
#include "core/plugin_worker.hpp"
#include "core/resoport_pack.hpp"
#include "platform/platform.hpp"
#include "platform/power.hpp"
#include "core/settings.hpp"
#include "core/settings_saver.hpp"
#include "render/gpu_health.hpp"
#include "render/spout_input.hpp"
#include "render/window_icon.hpp"
#include "scene3d/scene_pack.hpp"
#include "app/theme.hpp"

#include <glad/gl.h>
#include "app/color_tools.hpp"

#include <GLFW/glfw3.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <stb_image_write.h>

#include <cstdio>
#include <algorithm>
#include <csignal>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace {

struct Options {
    int frames = 0;
    bool checkShaders = false;
    std::string transitionStills;
    std::string screenshot;
    std::string dumpOutput;
    std::string dumpOutputs;
    std::string benchScene;
    std::string benchVideo;
    std::string benchConvert;
    std::string packBuildFolder;
    std::string packBuildFile;
    std::string packInfoFile;
    std::string packRemoveId;
    std::string resoportInspectFile;
    std::string resoportCheckFile;
    std::vector<std::string> resoportMedia;
    std::string resoportOut;
    nvj::PackInstallArgs packInstall;
    bool packOverwrite = false;
    std::string convertFormat;
    std::string convertKeep;
    std::string benchSwitch;
    std::string benchLive;
    std::string streamSelfTest;
    std::string streamOutSelfTest;
    std::string benchRecord;
    bool recordSelfTest = false;
    bool apiSelfTest = false;
    std::string benchApi;
    bool liveSelfTest = false;
    bool shaderSelfTest = false;
    bool generatorSelfTest = false;
    int generatorSelfTestBench = 0;
    bool gpuParticleSelfTest = false;
    int gpuParticleSelfTestBench = 0;
    bool gpuDiagSelfTest = false;
    bool routingSelfTest = false;
    bool mixSelfTest = false;
    int mixSelfTestBench = 0;
    bool perfSelfTest = false;
    bool transformSelfTest = false;
    int transformSelfTestBench = 0;
    bool netSyncSelfTest = false;
    bool failoverSelfTest = false;
    std::string failoverReport;
    double failoverTakeoverAt = 0.0;
    double runSeconds = 0.0;
    std::string netSyncReport;
    bool routingDemo = false;
    double stressSeconds = 0.0;
    unsigned stressSeed = 1;
    int routingSelfTestBench = 0;
    int gpuDiagSelfTestBench = 0;
    bool shaderEditorSelfTest = false;
    bool shaderEditorUiTest = false;
    bool interfaceUiTest = false;
    bool idAudit = false;
    int shaderEditorSelfTestBench = 0;
    int shaderSelfTestBench = 0;
    std::string invalidArgument;
    std::string pluginSelfTest;
    bool pluginIsolated = false;
    bool outputSelfTest = false;
    bool colorSelfTest = false;
    std::string colorSelfTestDirectory = "tests/data";
    bool flowSelfTest = false;
    bool personSelfTest = false;
    bool pixelMapSelfTest = false;
    bool stageSimSelfTest = false;
    bool transportSelfTest = false;
    bool stageToolSelfTest = false;
    bool djShowSelfTest = false;
    bool offlineSelfTest = false;
    bool collabSelfTest = false;
    bool modalSelfTest = false;
    std::string flowSelfTestDirectory = "tests/data";
    bool noPrewarm = false;
    std::string videoSelfTest;
    std::string sceneSelfTest;
    std::string videoMode;
    bool noHapDirect = false;
    bool noGpuConvert = false;
    double frameReport = 0.0;
    int benchComp = 0;
    double benchBudget = 0.0;
    bool benchAll = false;
    bool profile = false;
    bool benchMemory = false;
    std::string soak;
    std::string soakMedia;
    std::string soakWatch;
    std::string soakFault;
    int benchShaders = 0;
    int benchNodes = 0;
    std::string benchOut;
    std::vector<std::pair<int, int>> switches;
    std::vector<std::pair<int, std::string>> dumps;
    std::vector<std::pair<int, nvj::MidiMessage>> midi;
    nvj::StartOptions start;
};

void resetGraphicsState() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glActiveTexture(GL_TEXTURE0);
    for (const GLenum capability : {GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE}) {
        glDisable(capability);
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        bool hasValue = i + 1 < argc;
        if (arg == "--frames" && hasValue) {
            options.frames = std::atoi(argv[++i]);
        } else if (arg == "--column" && hasValue) {
            options.start.column = std::atoi(argv[++i]) - 1;
        } else if (arg == "--screenshot" && hasValue) {
            options.screenshot = argv[++i];
        } else if (arg == "--dump-output" && hasValue) {
            options.dumpOutput = argv[++i];
        } else if (arg == "--dump-outputs" && hasValue) {
            options.dumpOutputs = argv[++i];
        } else if (arg == "--ndi" && hasValue) {
            options.start.ndiName = argv[++i];
        } else if (arg == "--output-pattern") {
            options.start.outputPattern = true;
        } else if (arg == "--select-output" && hasValue) {
            options.start.selectOutput = std::atoi(argv[++i]) - 1;
        } else if (arg == "--bench-scene" && hasValue) {
            options.benchScene = argv[++i];
        } else if (arg == "--frame-report" && hasValue) {
            options.frameReport = std::atof(argv[++i]);
        } else if (arg == "--bench-video" && hasValue) {
            options.benchVideo = argv[++i];
        } else if (arg == "--bench-convert" && hasValue) {
            options.benchConvert = argv[++i];
        } else if (arg == "--convert-format" && hasValue) {
            options.convertFormat = argv[++i];
        } else if (arg == "--convert-keep" && hasValue) {
            options.convertKeep = argv[++i];
        } else if (arg == "--bench-switch" && hasValue) {
            options.benchSwitch = argv[++i];
        } else if (arg == "--bench-live" && hasValue) {
            options.benchLive = argv[++i];
        } else if (arg == "--bench-record") {
            options.benchRecord = "all";
            if (hasValue && argv[i + 1][0] != '-') {
                options.benchRecord = argv[++i];
            }
        } else if (arg == "--record-selftest") {
            options.recordSelfTest = true;
        } else if (arg == "--api-selftest") {
            options.apiSelfTest = true;
        } else if (arg == "--bench-api") {
            options.benchApi = "240";
            if (hasValue && argv[i + 1][0] != '-') {
                options.benchApi = argv[++i];
            }
        } else if (arg == "--plugin-selftest" && hasValue) {
            options.pluginSelfTest = argv[++i];
        } else if (arg == "--plugin-isolated") {
            options.pluginIsolated = true;
        } else if (arg == "--live-selftest") {
            options.liveSelfTest = true;
        } else if (arg == "--stream-selftest" && hasValue) {
            options.streamSelfTest = argv[++i];
        } else if (arg == "--stream-out-selftest" && hasValue) {
            options.streamOutSelfTest = argv[++i];
        } else if (arg == "--shader-selftest") {
            options.shaderSelfTest = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.shaderSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--generator-selftest") {
            options.generatorSelfTest = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.generatorSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--gpu-particle-selftest") {
            options.gpuParticleSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.gpuParticleSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--gpu-diag-selftest") {
            options.gpuDiagSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.gpuDiagSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--netsync-selftest") {
            options.netSyncSelfTest = true;
        } else if (arg == "--failover-selftest") {
            options.failoverSelfTest = true;
        } else if (arg == "--failover-report" && hasValue) {
            options.failoverReport = argv[++i];
        } else if (arg == "--failover-takeover-at" && hasValue) {
            options.failoverTakeoverAt = std::max(0.0, std::atof(argv[++i]));
        } else if (arg == "--netsync-report" && hasValue) {
            options.netSyncReport = argv[++i];
        } else if (arg == "--run-seconds" && hasValue) {
            options.runSeconds = std::max(0.0, std::atof(argv[++i]));
        } else if (arg == "--stress" && hasValue) {
            const std::string spec = argv[++i];
            options.stressSeconds = std::max(0.0, std::atof(spec.c_str()));
            const size_t comma = spec.find(',');
            if (comma != std::string::npos) {
                options.stressSeed = static_cast<unsigned>(std::strtoul(spec.c_str() + comma + 1, nullptr, 10));
            }
            if (!(options.stressSeconds > 0.0)) {
                options.invalidArgument = "--stress needs a number of seconds, for example 600 or 600,7";
            } else if (std::string(std::getenv("NYREXVJ_DATA_DIR") ? std::getenv("NYREXVJ_DATA_DIR") : "").empty()) {
                options.invalidArgument = "--stress changes the show and the settings, so it needs NYREXVJ_DATA_DIR to point at a scratch folder";
            }
        } else if (arg == "--routing-demo") {
            options.routingDemo = true;
        } else if (arg == "--routing-selftest") {
            options.routingSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.routingSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--mix-selftest") {
            options.mixSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.mixSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--perf-selftest") {
            options.perfSelfTest = true;
        } else if (arg == "--transform-selftest") {
            options.transformSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.transformSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--shader-editor-selftest") {
            options.shaderEditorSelfTest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                options.shaderEditorSelfTestBench = std::max(0, std::atoi(argv[++i]));
            }
        } else if (arg == "--output-selftest") {
            options.outputSelfTest = true;
        } else if (arg == "--color-selftest") {
            options.colorSelfTest = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.colorSelfTestDirectory = argv[++i];
            }
        } else if (arg == "--flow-selftest") {
            options.flowSelfTest = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.flowSelfTestDirectory = argv[++i];
            }
        } else if (arg == "--person-selftest") {
            options.personSelfTest = true;
        }
        if (arg == "--pixelmap-selftest") {
            options.pixelMapSelfTest = true;
        } else if (arg == "--stagesim-selftest") {
            options.stageSimSelfTest = true;
        } else if (arg == "--transport-selftest") {
            options.transportSelfTest = true;
        } else if (arg == "--stagetool-selftest") {
            options.stageToolSelfTest = true;
        } else if (arg == "--djshow-selftest") {
            options.djShowSelfTest = true;
        } else if (arg == "--offline-selftest") {
            options.offlineSelfTest = true;
        } else if (arg == "--collab-selftest") {
            options.collabSelfTest = true;
        } else if (arg == "--modal-selftest") {
            options.modalSelfTest = true;
        } else if (arg == "--no-prewarm") {
            options.noPrewarm = true;
        } else if (arg == "--video-selftest" && hasValue) {
            options.videoSelfTest = argv[++i];
        } else if (arg == "--scene-selftest" && hasValue) {
            options.sceneSelfTest = argv[++i];
        } else if (arg == "--video-mode" && hasValue) {
            options.videoMode = argv[++i];
        } else if (arg == "--no-hap-direct") {
            options.noHapDirect = true;
        } else if (arg == "--no-gpu-convert") {
            options.noGpuConvert = true;
        } else if (arg == "--bench-comp" && hasValue) {
            options.benchComp = std::atoi(argv[++i]);
        } else if (arg == "--bench-budget" && hasValue) {
            options.benchBudget = std::atof(argv[++i]);
        } else if (arg == "--bench-nodes" && hasValue) {
            options.benchNodes = std::atoi(argv[++i]);
        } else if (arg == "--bench-shaders" && hasValue) {
            options.benchShaders = std::atoi(argv[++i]);
        } else if (arg == "--bench-memory") {
            options.benchMemory = true;
        } else if (arg == "--soak" && hasValue) {
            options.soak = argv[++i];
        } else if (arg == "--soak-media" && hasValue) {
            options.soakMedia = argv[++i];
        } else if (arg == "--soak-watch" && hasValue) {
            options.soakWatch = argv[++i];
        } else if (arg == "--soak-fault" && hasValue) {
            options.soakFault = argv[++i];
        } else if (arg == "--quality" && hasValue) {
            options.start.quality = std::atoi(argv[++i]);
        } else if (arg == "--profile") {
            options.profile = true;
        } else if (arg == "--bench-all") {
            options.benchAll = true;
        } else if (arg == "--bench-out" && hasValue) {
            options.benchOut = argv[++i];
        } else if (arg == "--decks" && hasValue) {
            options.start.decks = argv[++i];
        } else if (arg == "--transition" && hasValue) {
            options.start.transition = argv[++i];
        } else if (arg == "--transition-seconds" && hasValue) {
            options.start.transitionSeconds = static_cast<float>(std::atof(argv[++i]));
        } else if (arg == "--switch-deck" && hasValue) {
            const std::string value = argv[++i];
            const size_t colon = value.find(':');
            if (colon != std::string::npos) {
                options.switches.emplace_back(std::atoi(value.substr(0, colon).c_str()), std::atoi(value.substr(colon + 1).c_str()) - 1);
            }
        } else if (arg == "--dump-at" && hasValue) {
            const std::string value = argv[++i];
            const size_t colon = value.find(':');
            if (colon != std::string::npos) {
                options.dumps.emplace_back(std::atoi(value.substr(0, colon).c_str()), value.substr(colon + 1));
            }
        } else if (arg == "--osc-port" && hasValue) {
            options.start.oscPort = std::atoi(argv[++i]);
        } else if (arg == "--midi-inject" && hasValue) {
            std::vector<int> parts;
            std::string value = argv[++i];
            size_t from = 0;
            while (from <= value.size()) {
                const size_t colon = value.find(':', from);
                parts.push_back(std::atoi(value.substr(from, colon == std::string::npos ? std::string::npos : colon - from).c_str()));
                if (colon == std::string::npos) {
                    break;
                }
                from = colon + 1;
            }
            if (parts.size() == 4) {
                options.midi.push_back({parts[0], {parts[1], parts[2], parts[3]}});
            }
        } else if (arg == "--demo-update" && hasValue) {
            options.start.demoUpdate = argv[++i];
        } else if (arg == "--settings" && hasValue) {
            options.start.settingsPage = std::atoi(argv[++i]);
        } else if (arg == "--preset" && hasValue) {
            options.start.preset = argv[++i];
        } else if (arg == "--clip" && hasValue) {
            options.start.clip = argv[++i];
        } else if (arg == "--effect" && hasValue) {
            options.start.effect = argv[++i];
        } else if (arg == "--resolution" && hasValue) {
            const std::string size = argv[++i];
            const size_t cross = size.find('x');
            options.start.resolution = cross == std::string::npos ? std::atoi(size.c_str()) : nvj::resolutionFor(std::atoi(size.c_str()), std::atoi(size.c_str() + cross + 1));
        } else if (arg == "--select-layer" && hasValue) {
            options.start.selectLayer = std::atoi(argv[++i]) - 1;
        } else if (arg == "--tab" && hasValue) {
            options.start.tab = std::atoi(argv[++i]);
        }
        if (arg == "--trigger-tab") {
            options.start.triggerTab = true;
        } else if (arg == "--venue" && hasValue) {
            options.start.venue = argv[++i];
        } else if (arg == "--output") {
            options.start.openOutput = true;
        } else if (arg == "--crash-test") {
            options.start.crashTest = true;
        } else if (arg == "--after-crash") {
            options.start.afterCrash = true;
        } else if (arg == "--restart-delay" && hasValue) {
            options.start.restartDelay = std::clamp(std::atoi(argv[++i]), 0, 120);
        } else if (arg == "--restart-count" && hasValue) {
            options.start.restartCount = std::clamp(std::atoi(argv[++i]), 0, 1000);
        } else if (arg == "--fresh") {
            options.start.fresh = true;
        } else if (arg == "--no-plugins") {
            options.start.noPlugins = true;
        } else if (arg == "--no-update-check") {
            options.start.skipUpdateCheck = true;
        } else if (arg == "--check-shaders") {
            options.checkShaders = true;
        } else if (arg == "--transition-stills" && hasValue) {
            options.transitionStills = argv[++i];
        } else if (arg == "--lang" && hasValue) {
            options.start.language = argv[++i];
        } else if (arg == "--audio-demo") {
            options.start.audioDemo = true;
        } else if (arg == "--library-mode" && hasValue) {
            options.start.libraryMode = std::atoi(argv[++i]);
        } else if (arg == "--library-kind") {
            int kind = -1;
            if (hasValue && nvj::parseLibraryKind(argv[i + 1], kind)) {
                options.start.libraryKind = kind;
            } else if (options.invalidArgument.empty()) {
                options.invalidArgument = std::string("--library-kind needs a number from 0 to ") + std::to_string(nvj::kLibraryKindCount - 1) + (hasValue ? std::string(", got \"") + argv[i + 1] + "\"" : std::string(", got nothing"));
            }
            if (hasValue) {
                ++i;
            }
        } else if (arg == "--creator") {
            options.start.openCreator = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.creator = argv[++i];
            }
        } else if (arg == "--node-editor") {
            options.start.openNodes = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.nodeEffect = argv[++i];
            }
        } else if (arg == "--timeline") {
            options.start.openTimeline = true;
        } else if (arg == "--manual") {
            options.start.openManual = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.manualChapter = argv[++i];
            }
        } else if (arg == "--show-packages") {
            options.start.showPackageTab = 0;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.showPackageTab = std::atoi(argv[++i]) > 0 ? 1 : 0;
            }
        } else if (arg == "--community-packages") {
            options.start.packageTab = 0;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.packageTab = std::clamp(std::atoi(argv[++i]), 0, 2);
            }
        } else if (arg == "--generators") {
            options.start.generatorTab = 0;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.generatorTab = std::clamp(std::atoi(argv[++i]), 0, 1);
            }
        } else if (arg == "--shader-editor-uitest") {
            options.shaderEditorUiTest = true;
            options.start.keepInterfaceScale = true;
            options.start.shaderEditor = true;
        } else if (arg == "--interface-uitest") {
            options.interfaceUiTest = true;
            options.start.keepInterfaceScale = true;
        } else if (arg == "--id-audit") {
            options.idAudit = true;
        } else if (arg == "--reset-layout") {
            options.start.resetLayout = true;
        } else if (arg == "--reset-interface") {
            options.start.resetInterface = true;
        } else if (arg == "--shader-editor") {
            options.start.shaderEditor = true;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.shaderEditorFile = argv[++i];
            }
        } else if (arg == "--chains") {
            options.start.chainTarget = 0;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.chainTarget = std::clamp(std::atoi(argv[++i]), 0, 4);
            }
        } else if (arg == "--generator-select" && hasValue) {
            options.start.generatorSelect = argv[++i];
        } else if (arg == "--gpu-particles") {
            options.start.gpuParticles = 1;
            if (hasValue && argv[i + 1][0] != '-') {
                options.start.gpuParticles = std::atoi(argv[++i]) != 0 ? 1 : 0;
            }
        } else if (arg == "--chain-select" && hasValue) {
            options.start.chainSelect = argv[++i];
        } else if (arg == "--pack-file" && hasValue) {
            options.start.packageFile = argv[++i];
            if (options.start.packageTab < 0) {
                options.start.packageTab = 1;
            }
        } else if (arg == "--pack-build" && i + 2 < argc) {
            options.packBuildFolder = argv[++i];
            options.packBuildFile = argv[++i];
        } else if (arg == "--pack-info" && hasValue) {
            options.packInfoFile = argv[++i];
        } else if (arg == "--pack-install" && hasValue) {
            options.packInstall.file = argv[++i];
        } else if (arg == "--pack-remove" && hasValue) {
            options.packRemoveId = argv[++i];
        } else if (arg == "--resoport-inspect" && hasValue) {
            options.resoportInspectFile = argv[++i];
        } else if (arg == "--resoport-check" && hasValue) {
            options.resoportCheckFile = argv[++i];
        } else if (arg == "--resoport-media" && hasValue) {
            options.resoportMedia.push_back(argv[++i]);
        } else if (arg == "--resoport-out" && hasValue) {
            options.resoportOut = argv[++i];
        } else if (arg == "--pack-accept-plugin") {
            options.packInstall.acceptPlugin = true;
        } else if (arg == "--pack-allow-downgrade") {
            options.packInstall.allowDowngrade = true;
        } else if (arg == "--pack-keep-mine") {
            options.packInstall.conflict = 1;
        } else if (arg == "--pack-replace") {
            options.packInstall.conflict = 2;
        } else if (arg == "--pack-overwrite") {
            options.packOverwrite = true;
        } else if (arg == "--spout-test-pattern") {
            nvj::SpoutInput::setTestPattern(true);
        } else if (arg == "--welcome") {
            options.start.forceWelcome = true;
        } else if (arg == "--no-welcome") {
            options.start.skipWelcome = true;
        } else if (!arg.empty() && arg[0] != '-' && options.start.resoPortFile.empty()) {
            const nvj::resoport_pack::Extension kind = nvj::resoport_pack::classifyExtension(std::filesystem::path(arg));
            if (kind == nvj::resoport_pack::Extension::Archive || kind == nvj::resoport_pack::Extension::Unverified) {
                options.start.resoPortFile = nvj::pathToUtf8(std::filesystem::path(arg));
            }
        }
    }
    if (options.frames > 0) {
        options.start.skipUpdateCheck = true;
        if (!options.start.forceWelcome) {
            options.start.skipWelcome = true;
        }
    }
    return options;
}

nvj::windowgeo::Tracker* gWindowTracker = nullptr;

void onWindowSize(GLFWwindow*, int width, int height) {
    if (gWindowTracker != nullptr) {
        gWindowTracker->onSize(width, height, glfwGetTime());
    }
}

void onWindowPosition(GLFWwindow*, int x, int y) {
    if (gWindowTracker != nullptr) {
        gWindowTracker->onPosition(x, y, glfwGetTime());
    }
}

void onWindowMaximize(GLFWwindow*, int maximized) {
    if (gWindowTracker != nullptr) {
        gWindowTracker->onMaximize(maximized != 0);
    }
}

void onWindowIconify(GLFWwindow*, int iconified) {
    if (gWindowTracker != nullptr) {
        gWindowTracker->onIconify(iconified != 0);
    }
}

nvj::windowgeo::State restoredWindowState(bool ignoreSaved) {
    nvj::windowgeo::State state;
    nvj::Settings stored;
    if (!ignoreSaved && nvj::loadSettings(stored)) {
        state.width = stored.windowWidth;
        state.height = stored.windowHeight;
        state.maximized = stored.windowMaximized;
        if (stored.uiRememberWindowPosition && stored.windowPlaced) {
            state.hasPosition = true;
            state.x = stored.windowX;
            state.y = stored.windowY;
        }
    }
    std::vector<nvj::windowgeo::Rect> areas;
    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    for (int i = 0; monitors != nullptr && i < count; ++i) {
        nvj::windowgeo::Rect area;
        glfwGetMonitorWorkarea(monitors[i], &area.x, &area.y, &area.width, &area.height);
        if (area.width > 0 && area.height > 0) {
            areas.push_back(area);
        }
    }
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float recommended = 1.0f;
    if (GLFWmonitor* primary = glfwGetPrimaryMonitor()) {
        glfwGetMonitorContentScale(primary, &scaleX, &scaleY);
        const GLFWvidmode* mode = glfwGetVideoMode(primary);
        if (mode != nullptr) {
            recommended = nvj::uiscale::recommended(static_cast<float>(mode->height), scaleY);
        }
    }
    state = nvj::windowgeo::scaleDefaultSize(state, scaleX * recommended);
    return nvj::windowgeo::fit(state, areas);
}

void onGlfwError(int code, const char* message) {
    static std::string last;
    static unsigned long repeats = 0;
    const std::string line = "GLFW error " + std::to_string(code) + ": " + (message ? message : "");
    if (line == last) {
        ++repeats;
        if (repeats == 1) {
            nvj::logLine(line + " (again; further copies of this error are not logged)");
        }
        return;
    }
    if (repeats > 1) {
        nvj::logLine("The previous GLFW error came " + std::to_string(repeats + 1) + " times in a row");
    }
    last = line;
    repeats = 0;
    nvj::logLine(line);
}

bool saveScreenshot(const std::string& path, int width, int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 3u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(path.c_str(), width, height, 3, pixels.data(), width * 3) != 0;
}

bool saveOutput(const std::string& path, nvj::Engine& engine) {
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    if (!engine.readOutput(pixels, width, height)) {
        return false;
    }
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(path.c_str(), width, height, 4, pixels.data(), width * 4) != 0;
}

}

int main(int argc, char** argv) {
    if (nvj::worker::isWorkerCommand(argc, argv)) {
        return nvj::worker::runPluginWorker(argc, argv);
    }
    int helperExit = 0;
    if (nvj::platform::handleUpdateHelper(argc, argv, helperExit)) {
        return helperExit;
    }

    Options options = parseOptions(argc, argv);

#ifdef __APPLE__
    std::signal(SIGPIPE, SIG_IGN);
    nvj::platform::preventAppNap();
#endif
    nvj::platform::cleanupOldBinary();
    nvj::logInit();
    if (!nvj::linkbridge::prepareAccessToken()) {
        nvj::logLine("link bridge: no random access token could be made, the bridge runs without an access check");
    }
    nvj::logLine(std::string("NyrexVJ ") + NYREXVJ_VERSION);
    nvj::platform::tuneProcessForLive();

    if (options.idAudit && !nvj::idaudit::compiledIn()) {
        options.invalidArgument = "--id-audit needs a build with NYREXVJ_IMGUI_TEST_ENGINE_HOOKS on";
    }
    if (!options.invalidArgument.empty()) {
        nvj::logLine("Invalid start option: " + options.invalidArgument);
        return 2;
    }

    if (!options.packBuildFolder.empty()) {
        return nvj::runPackBuild(options.packBuildFolder, options.packBuildFile, options.packOverwrite);
    }
    if (!options.packInfoFile.empty()) {
        return nvj::runPackInfo(options.packInfoFile);
    }
    if (!options.packInstall.file.empty()) {
        return nvj::runPackInstall(options.packInstall);
    }
    if (!options.packRemoveId.empty()) {
        return nvj::runPackRemove(options.packRemoveId);
    }
    if (!options.resoportInspectFile.empty()) {
        return nvj::resoport_pack::inspectCommand(std::filesystem::path(options.resoportInspectFile), std::filesystem::path(nvj::userDataDir()) / "resoport-staging", stdout);
    }
    if (!options.resoportCheckFile.empty()) {
        return nvj::runResoPortCheck(options.resoportCheckFile, options.resoportMedia, options.resoportOut);
    }

    if (!options.benchConvert.empty()) {
        return nvj::runConvertBenchmark(options.benchConvert, options.convertFormat, options.convertKeep, options.benchOut);
    }

    glfwSetErrorCallback(onGlfwError);
    if (options.start.afterCrash && options.start.restartDelay > 0) {
        nvj::logLine("Started again after a crash, waiting " + std::to_string(options.start.restartDelay) + " seconds");
        std::this_thread::sleep_for(std::chrono::seconds(options.start.restartDelay));
    }
    if (!glfwInit()) {
        nvj::logLine("GLFW initialisation failed");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    {
        nvj::Settings hintSettings;
        nvj::loadSettings(hintSettings);
        nvj::setSharedContextRobustness(hintSettings.gpuResetDetection);
    }
    nvj::applySharedContextHints();

    const bool restoreWindow = options.frames <= 0 && !options.interfaceUiTest && !options.shaderEditorUiTest;
    nvj::windowgeo::State windowState;
    if (restoreWindow) {
        windowState = restoredWindowState(options.start.resetInterface);
    }
    const auto createMainWindow = [&windowState]() {
        glfwWindowHint(GLFW_MAXIMIZED, windowState.maximized ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_POSITION_X, windowState.hasPosition ? windowState.x : GLFW_ANY_POSITION);
        glfwWindowHint(GLFW_POSITION_Y, windowState.hasPosition ? windowState.y : GLFW_ANY_POSITION);
        GLFWwindow* created = glfwCreateWindow(windowState.width, windowState.height, (std::string("NyrexVJ ") + NYREXVJ_VERSION).c_str(), nullptr, nullptr);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);
        glfwWindowHint(GLFW_POSITION_X, GLFW_ANY_POSITION);
        glfwWindowHint(GLFW_POSITION_Y, GLFW_ANY_POSITION);
        return created;
    };
    GLFWwindow* window = createMainWindow();
    if (!window && nvj::sharedContextRobustness()) {
        nvj::logLine("The graphics driver refused a context with reset notification, starting without GPU reset detection");
        nvj::relaxSharedContextHints();
        window = createMainWindow();
    }
#ifdef __APPLE__
    if (!window && std::getenv("NYREXVJ_SOFTWARE_GL") == nullptr) {
        nvj::logLine("No graphics card answered with OpenGL 3.3, trying the software renderer of macOS");
        ::setenv("NYREXVJ_SOFTWARE_GL", "1", 1);
        window = createMainWindow();
    }
#endif
    if (!window) {
        nvj::logLine("Could not create a window with an OpenGL 3.3 core context");
        glfwTerminate();
        return 1;
    }

    nvj::applyWindowIcon(window);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(options.frames > 0 ? 0 : 1);

    std::unique_ptr<nvj::windowgeo::Tracker> windowTracker;
    {
        int shownWidth = 0;
        int shownHeight = 0;
        glfwGetWindowSize(window, &shownWidth, &shownHeight);
        nvj::logLine("Window " + std::to_string(shownWidth) + "x" + std::to_string(shownHeight) + (windowState.hasPosition ? " at " + std::to_string(windowState.x) + "," + std::to_string(windowState.y) : std::string()) + (windowState.maximized ? ", maximized" : std::string()) + (restoreWindow ? ", placed on the work area of the screen" : ", test run, not restored or saved"));
    }
    if (restoreWindow) {
        windowTracker = std::make_unique<nvj::windowgeo::Tracker>(windowState);
        gWindowTracker = windowTracker.get();
        glfwSetWindowSizeCallback(window, onWindowSize);
        glfwSetWindowPosCallback(window, onWindowPosition);
        glfwSetWindowMaximizeCallback(window, onWindowMaximize);
        glfwSetWindowIconifyCallback(window, onWindowIconify);
    }

    if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress))) {
        nvj::logLine("OpenGL loader failed");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    nvj::logLine(std::string("OpenGL ") + reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    nvj::logLine(std::string("Renderer ") + reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;
    io.ConfigDragClickToInputText = true;
    io.ConfigDebugHighlightIdConflicts = options.interfaceUiTest;
    nvj::idaudit::attach(ImGui::GetCurrentContext(), options.interfaceUiTest || options.idAudit);

    nvj::applyTheme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    auto appStore = std::make_unique<nvj::App>();
    nvj::App& app = *appStore;
    if (!app.init(window, options.start)) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    if (options.profile) {
        app.engine().setProfiling(true);
    }
    if (options.frames <= 0) {
        glfwSwapInterval(app.wantsVsync() ? 1 : 0);
    }

    double last = glfwGetTime();
    int frameCount = 0;
    int exitCode = 0;
    if (options.modalSelfTest && options.runSeconds <= 0.0) {
        options.runSeconds = 6.0;
    }

    if (!options.benchScene.empty() || !options.benchVideo.empty() || !options.benchSwitch.empty() || !options.benchLive.empty() || !options.streamSelfTest.empty() || !options.streamOutSelfTest.empty() || !options.benchRecord.empty() || options.recordSelfTest || options.apiSelfTest || !options.benchApi.empty() || options.liveSelfTest || options.shaderSelfTest || options.generatorSelfTest || options.gpuParticleSelfTest || options.gpuDiagSelfTest || options.routingSelfTest || options.mixSelfTest || options.perfSelfTest || options.transformSelfTest || options.netSyncSelfTest || options.failoverSelfTest || options.shaderEditorSelfTest || !options.pluginSelfTest.empty() || options.outputSelfTest || options.colorSelfTest || options.flowSelfTest || options.personSelfTest || options.pixelMapSelfTest || options.stageSimSelfTest || options.transportSelfTest || options.stageToolSelfTest || options.djShowSelfTest || options.offlineSelfTest || options.collabSelfTest || !options.videoSelfTest.empty() || !options.sceneSelfTest.empty() || options.benchComp > 0 || options.benchShaders > 0 || options.benchNodes > 0 || options.benchMemory || !options.soak.empty()) {
        glfwSwapInterval(0);
        int benchExit = 0;
        app.engine().setVideoSettings(nvj::videoDecodeModeFromName(options.videoMode), !options.noHapDirect, !options.noGpuConvert);
        app.engine().prewarmNext = !options.noPrewarm;
        if (options.apiSelfTest) {
            benchExit = nvj::runApiSelfTest(app, options.benchOut);
        } else if (!options.benchApi.empty()) {
            benchExit = nvj::runApiBenchmark(app, options.benchApi, options.benchOut);
        } else if (options.recordSelfTest) {
            benchExit = nvj::runRecordSelfTest(app.engine(), options.benchOut);
        } else if (!options.benchRecord.empty()) {
            benchExit = nvj::runRecordBenchmark(app.engine(), options.benchRecord, options.benchOut);
        } else if (options.outputSelfTest) {
            benchExit = nvj::runOutputSelfTest(window);
        } else if (options.colorSelfTest) {
            benchExit = nvj::runColorSelfTest(app.engine(), options.colorSelfTestDirectory, options.benchOut);
        } else if (options.flowSelfTest) {
            benchExit = nvj::runFlowSelfTest(app.engine(), options.flowSelfTestDirectory, options.benchOut);
        } else if (options.personSelfTest) {
            benchExit = nvj::runPersonSelfTest(app.engine(), options.benchOut);
        } else if (options.pixelMapSelfTest) {
            benchExit = nvj::runPixelMapSelfTest(app.engine(), options.benchOut);
        } else if (options.stageSimSelfTest) {
            benchExit = nvj::runStageSimSelfTest(app.engine(), options.benchOut);
        } else if (options.transportSelfTest) {
            benchExit = nvj::runTransportSelfTest(app.engine(), options.benchOut);
        } else if (options.stageToolSelfTest) {
            benchExit = nvj::runStageToolSelfTest(app.engine(), options.benchOut);
        } else if (options.djShowSelfTest) {
            benchExit = nvj::runDjShowSelfTest(app, options.benchOut);
        } else if (options.offlineSelfTest) {
            benchExit = nvj::runOfflineSelfTest(app, options.benchOut);
        } else if (options.collabSelfTest) {
            benchExit = nvj::runCollabSelfTest(app, options.benchOut);
        } else if (!options.pluginSelfTest.empty()) {
            benchExit = nvj::runPluginSelfTest(app.engine(), options.pluginSelfTest, options.benchOut, options.pluginIsolated);
        } else if (options.shaderSelfTest) {
            benchExit = nvj::runShaderSelfTest(app.engine(), options.shaderSelfTestBench, options.benchOut);
        } else if (options.generatorSelfTest) {
            benchExit = nvj::runGeneratorSelfTest(app.engine(), options.generatorSelfTestBench, options.benchOut);
        } else if (options.gpuParticleSelfTest) {
            benchExit = nvj::runGpuParticleSelfTest(app.engine(), options.gpuParticleSelfTestBench, options.benchOut);
        } else if (options.gpuDiagSelfTest) {
            benchExit = nvj::runGpuDiagSelfTest(app.engine(), options.gpuDiagSelfTestBench, options.benchOut);
        } else if (options.netSyncSelfTest) {
            benchExit = nvj::runNetSyncSelfTest(app, options.benchOut);
        } else if (options.failoverSelfTest) {
            benchExit = nvj::runFailoverSelfTest(app, options.benchOut);
        } else if (options.routingSelfTest) {
            benchExit = nvj::runRoutingSelfTest(app.engine(), options.routingSelfTestBench, options.benchOut);
        } else if (options.perfSelfTest) {
            benchExit = nvj::runPerfSelfTest(app.engine(), options.benchOut);
        } else if (options.mixSelfTest) {
            benchExit = nvj::runMixSelfTest(app.engine(), options.mixSelfTestBench, options.benchOut);
        } else if (options.transformSelfTest) {
            benchExit = nvj::runTransformSelfTest(app.engine(), options.transformSelfTestBench, options.benchOut);
        } else if (options.shaderEditorSelfTest) {
            benchExit = nvj::runShaderEditorSelfTest(app.engine(), options.shaderEditorSelfTestBench, options.benchOut);
        } else if (options.liveSelfTest) {
            benchExit = nvj::runLiveSelfTest(app.engine(), options.benchOut);
        } else if (!options.streamSelfTest.empty()) {
            benchExit = nvj::runStreamSelfTest(app.engine(), options.streamSelfTest, options.benchOut);
        } else if (!options.streamOutSelfTest.empty()) {
            benchExit = nvj::runStreamOutSelfTest(app.engine(), options.streamOutSelfTest, options.benchOut);
        } else if (!options.benchLive.empty()) {
            benchExit = nvj::runLiveBenchmark(app.engine(), options.benchLive, options.benchOut);
        } else if (!options.benchSwitch.empty()) {
            benchExit = nvj::runSwitchBenchmark(app.engine(), options.benchSwitch, options.benchOut);
        } else if (!options.videoSelfTest.empty()) {
            benchExit = nvj::runVideoSelfTest(app.engine(), options.videoSelfTest, options.benchOut);
        } else if (!options.sceneSelfTest.empty()) {
            benchExit = nvj::runSceneSelfTest(app.engine(), options.sceneSelfTest, options.benchOut);
        } else if (!options.soak.empty()) {
            nvj::setSoakWatchOptions(options.soakWatch, options.soakFault);
            benchExit = nvj::runSoakTest(app.engine(), options.soak, options.benchOut, options.soakMedia);
        } else if (options.benchMemory) {
            benchExit = nvj::runMemoryBenchmark(app.engine(), options.benchOut);
        } else if (options.benchShaders > 0) {
            benchExit = nvj::runShaderBenchmark(app.engine(), options.benchShaders, options.benchOut);
        } else if (options.benchNodes > 0) {
            benchExit = nvj::runNodeBenchmark(app.engine(), options.benchNodes, options.benchOut);
        } else if (!options.benchScene.empty()) {
            benchExit = nvj::runSceneBenchmark(app.engine(), options.benchScene, options.benchOut);
        } else if (!options.benchVideo.empty()) {
            benchExit = nvj::runVideoBenchmark(app.engine(), options.benchVideo, options.benchOut);
        } else {
            app.engine().setProfiling(options.profile);
            benchExit = nvj::runCompositionBenchmark(app.engine(), options.benchComp, options.benchBudget, options.benchAll, options.benchOut);
        }
        app.shutdown();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return benchExit;
    }

    if (!options.transitionStills.empty()) {
        const bool written = nvj::writeTransitionStills(app.engine(), options.transitionStills);
        app.shutdown();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return written ? 0 : 1;
    }

    if (options.checkShaders || options.frames > 0) {
        std::string report;
        const int failed = app.engine().prepareAll(report);
        const int offTransitions = options.checkShaders ? nvj::reportTransitions(app.engine(), report) : 0;
        if (failed > 0) {
            nvj::logLine("Shader failures: " + std::to_string(failed) + "\n" + report);
        } else if (offTransitions > 0) {
            nvj::logLine("Transitions that do not start or end exactly: " + std::to_string(offTransitions) + "\n" + report);
        } else if (options.checkShaders) {
            nvj::logLine("All shaders compiled");
        }
        if (options.checkShaders) {
            app.shutdown();
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            glfwDestroyWindow(window);
            glfwTerminate();
            return failed > 0 ? 1 : (offTransitions > 0 ? 2 : 0);
        }
    }

    app.engine().setAsyncPrograms(options.frames <= 0);
    nvj::settingsSaver().start();

    nvj::FramePacer pacer;
    nvj::FrameStats reportStats(200000);
    const double reportStart = glfwGetTime();
    double reportLast = -1.0;
    const double loopStart = glfwGetTime();
    app.netSync().recordSamples(!options.netSyncReport.empty());
    double reportSlept = 0.0;
    double failoverReportLast = -1.0;
    double failoverRequestedAt = -1.0;
    bool failoverConfirmed = false;
    auto writeFailoverReport = [&]() {
        nlohmann::json failoverJson = app.failover().json(nvj::steadyNowSeconds());
        failoverJson["netsync"] = app.netSync().report();
        nlohmann::json failoverControls = nlohmann::json::object();
        const nvj::netsync::ShowLayout& failoverShow = nvj::netsync::ShowLayout::get();
        for (size_t i = 0; i < failoverShow.targets.size(); ++i) {
            failoverControls[failoverShow.ids[i + 1]] = app.control().router().value(failoverShow.targets[i]);
        }
        failoverJson["controls"] = failoverControls;
        failoverJson["blackout"] = app.engine().blackout;
        const std::string temporary = options.failoverReport + ".tmp";
        {
            std::ofstream file(temporary);
            file << failoverJson.dump(1) << '\n';
        }
        std::error_code renameError;
        std::filesystem::rename(temporary, options.failoverReport, renameError);
    };
    bool frameBusy = true;
    int failedFrames = 0;
    const auto guardedFrame = [&](double step, bool drawUi) {
        ImGuiErrorRecoveryState before;
        const float alpha = ImGui::GetStyle().Alpha;
        if (drawUi) {
            ImGui::ErrorRecoveryStoreState(&before);
        }
        std::string problem;
        try {
            app.frame(step, drawUi);
            failedFrames = 0;
            return;
        } catch (const std::exception& error) {
            problem = error.what();
        } catch (...) {
            problem = "unknown error";
        }
        glfwMakeContextCurrent(window);
        resetGraphicsState();
        if (drawUi) {
            ImGui::ErrorRecoveryTryToRecoverState(&before);
            ImGui::GetStyle().Alpha = alpha;
        }
        ++failedFrames;
        app.noteFrameFailure(problem, failedFrames);
    };
    const auto drawMainFrame = [&](double step, int& framebufferWidth, int& framebufferHeight) {
        app.applyPendingFonts();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        guardedFrame(step, true);

        ImGui::Render();

        glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, framebufferWidth, framebufferHeight);
        glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        nvj::colortools::afterRender(framebufferWidth, framebufferHeight);
    };
    const auto presentMainFrame = [&]() {
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            GLFWwindow* backup = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backup);
        }
        glfwSwapBuffers(window);
    };
    const auto modalFrame = [&]() {
        if (frameBusy) {
            return;
        }
        frameBusy = true;
        const double stamp = glfwGetTime();
        const double step = std::clamp(stamp - last, 0.0, 0.25);
        last = stamp;
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
            guardedFrame(step, false);
            glFlush();
        } else {
            int width = 0;
            int height = 0;
            drawMainFrame(step, width, height);
            presentMainFrame();
        }
        frameBusy = false;
    };
    int modalInjected = 0;
    const double modalStart = glfwGetTime();
    const double modalEngineStart = app.engine().time();
    void* nativeWindow = nullptr;
#ifdef _WIN32
    nativeWindow = glfwGetWin32Window(window);
#endif
    nvj::platform::setModalLoopTick(nativeWindow, modalFrame);
    while (!glfwWindowShouldClose(window)) {
        frameBusy = false;
        glfwPollEvents();
        frameBusy = true;
        if (windowTracker) {
            windowTracker->tick(glfwGetTime());
        }
        const bool minimised = glfwGetWindowAttrib(window, GLFW_ICONIFIED) || app.stressMinimised();
        if (minimised) {
            const double stamp = glfwGetTime();
            const double step = std::clamp(stamp - last, 0.0, 0.25);
            last = stamp;
            guardedFrame(step, false);
            glFlush();
            app.checkGpuHealth(frameCount);
            GLFWmonitor* display = glfwGetPrimaryMonitor();
            const GLFWvidmode* mode = display != nullptr ? glfwGetVideoMode(display) : nullptr;
            const int refresh = mode != nullptr && mode->refreshRate >= 24 && mode->refreshRate <= 240 ? mode->refreshRate : 60;
            pacer.setTargetFps(app.fpsLimit() > 0 ? app.fpsLimit() : refresh);
            const double finished = glfwGetTime();
            const double deadline = pacer.nextDeadline(finished);
            if (deadline > finished) {
                nvj::platform::sleepPrecise(deadline - finished);
            }
            if (options.stressSeconds > 0.0) {
                app.tickStressTest(step);
            }
            if (options.runSeconds > 0.0 && glfwGetTime() - loopStart >= options.runSeconds) {
                break;
            }
            continue;
        }

        double now = glfwGetTime();
        double dt = options.frames > 0 ? 1.0 / 60.0 : now - last;
        last = now;

        int framebufferWidth = 0;
        int framebufferHeight = 0;
        drawMainFrame(dt, framebufferWidth, framebufferHeight);
        app.checkGpuHealth(frameCount);

        ++frameCount;
        if (options.routingDemo && frameCount == 2) {
            app.startRoutingDemo();
        }
        if (options.stressSeconds > 0.0) {
            if (frameCount == 2) {
                app.startStressTest(options.stressSeconds, options.stressSeed);
            }
            const int state = app.tickStressTest(dt);
            if (state != 0) {
                exitCode = state == 1 ? 0 : 1;
                if (!options.benchOut.empty()) {
                    std::ofstream out(options.benchOut);
                    out << app.stressReport() << '\n';
                }
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }
        if (options.interfaceUiTest) {
            if (frameCount == 1) {
                app.startInterfaceTest();
            }
            const int state = app.tickInterfaceTest();
            if (state != 0) {
                exitCode = state == 1 ? 0 : 1;
                const std::string report = app.interfaceTestReport();
                nvj::logLine("Interface UI test result:\n" + report);
                if (!options.benchOut.empty()) {
                    std::ofstream out(options.benchOut);
                    out << report << '\n';
                }
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }
        if (options.shaderEditorUiTest) {
            if (frameCount == 1) {
                app.startShaderEditorTest();
            }
            const int state = app.tickShaderEditorTest();
            if (state != 0) {
                exitCode = state == 1 ? 0 : 1;
                const std::string report = app.shaderEditorTestReport();
                nvj::logLine("Shader editor UI test result:\n" + report);
                if (!options.benchOut.empty()) {
                    std::ofstream out(options.benchOut);
                    out << report << '\n';
                }
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }
        for (const auto& entry : options.dumps) {
            if (entry.first == frameCount) {
                saveOutput(entry.second, app.engine());
            }
        }
        for (const auto& entry : options.midi) {
            if (entry.first == frameCount) {
                app.control().injectMidi(entry.second);
            }
        }
        for (const auto& entry : options.switches) {
            if (entry.first == frameCount) {
                app.engine().switchDeck(entry.second);
            }
        }
        if (options.frames > 0 && frameCount >= options.frames) {
            if (!options.screenshot.empty()) {
                if (saveScreenshot(options.screenshot, framebufferWidth, framebufferHeight)) {
                    nvj::logLine("Screenshot saved to " + options.screenshot);
                } else {
                    nvj::logLine("Screenshot failed");
                    exitCode = 1;
                }
            }
            if (!options.dumpOutputs.empty() && app.dumpOutputs(options.dumpOutputs) == 0) {
                nvj::logLine("Outputs dump failed");
                exitCode = 1;
            }
            if (!options.dumpOutput.empty()) {
                if (saveOutput(options.dumpOutput, app.engine())) {
                    nvj::logLine("Output saved to " + options.dumpOutput);
                } else {
                    nvj::logLine("Output dump failed");
                    exitCode = 1;
                }
            }
            break;
        }

        presentMainFrame();

        if (options.modalSelfTest) {
            frameBusy = false;
            modalFrame();
            frameBusy = true;
            ++modalInjected;
        }

        if (options.frames <= 0) {
            pacer.setTargetFps(app.fpsLimit());
            if (pacer.limited()) {
                const double finished = glfwGetTime();
                const double deadline = pacer.nextDeadline(finished);
                if (deadline > finished) {
                    nvj::platform::sleepPrecise(deadline - finished);
                    reportSlept += deadline - finished;
                }
            }
        }

        if (options.failoverTakeoverAt > 0.0 && !failoverConfirmed && glfwGetTime() - loopStart >= options.failoverTakeoverAt) {
            const double steady = nvj::steadyNowSeconds();
            if (failoverRequestedAt < 0.0) {
                if (app.failover().requestTakeover(steady)) {
                    failoverRequestedAt = steady;
                }
            } else if (steady - failoverRequestedAt >= 0.7) {
                failoverConfirmed = app.failover().confirmTakeover(steady);
                if (!failoverConfirmed) {
                    failoverRequestedAt = -1.0;
                }
            }
        }
        if (!options.failoverReport.empty() && glfwGetTime() - failoverReportLast >= 0.5) {
            failoverReportLast = glfwGetTime();
            writeFailoverReport();
        }

        if (options.runSeconds > 0.0 && glfwGetTime() - loopStart >= options.runSeconds) {
            break;
        }

        if (options.frameReport > 0.0) {
            const double stamp = glfwGetTime();
            if (reportLast >= 0.0) {
                reportStats.add((stamp - reportLast) * 1000.0);
            }
            reportLast = stamp;
            if (stamp - reportStart >= options.frameReport) {
                const nvj::FrameSummary summary = reportStats.summary();
                const int limit = app.fpsLimit();
                const double target = limit > 0 ? 1000.0 / static_cast<double>(limit) : 0.0;
                char line[400];
                std::snprintf(line, sizeof(line), "Frame report: limit %s, VSync %s, %d frames in %.1f s (%.1f FPS), interval avg %.2f ms, median %.2f ms, p95 %.2f ms, p99 %.2f ms, max %.2f ms, limiter idle %.2f ms per frame%s", limit > 0 ? (std::to_string(limit) + " FPS").c_str() : "unlimited", app.wantsVsync() ? "on" : "off", summary.count + 1, stamp - reportStart, summary.avg > 0.0 ? 1000.0 / summary.avg : 0.0, summary.avg, summary.p50, summary.p95, summary.p99, summary.max, reportSlept * 1000.0 / static_cast<double>(summary.count + 1), target > 0.0 ? (std::string(", target ") + std::to_string(target).substr(0, 5) + " ms").c_str() : "");
                nvj::logLine(line);
                break;
            }
        }
    }

    nvj::platform::setModalLoopTick(nullptr, nullptr);

    if (options.modalSelfTest) {
        const double elapsed = glfwGetTime() - modalStart;
        const double advanced = app.engine().time() - modalEngineStart;
        const double ratio = elapsed > 0.0 ? advanced / elapsed : 0.0;
        const GLenum glProblem = glGetError();
        const bool timeOk = ratio > 0.4 && ratio < 1.15;
        const bool ran = modalInjected >= 5 && frameCount >= 5;
        const bool passed = timeOk && ran && glProblem == GL_NO_ERROR;
        nlohmann::json modalReport;
        modalReport["passed"] = passed;
        modalReport["frames"] = frameCount;
        modalReport["injected"] = modalInjected;
        modalReport["elapsedSeconds"] = elapsed;
        modalReport["engineSeconds"] = advanced;
        modalReport["ratio"] = ratio;
        modalReport["glError"] = static_cast<int>(glProblem);
        nvj::logLine("Modal frame self test " + std::string(passed ? "passed" : "FAILED") + ": " + modalReport.dump());
        if (!options.benchOut.empty()) {
            std::ofstream out(options.benchOut);
            out << modalReport.dump(2) << '\n';
        }
        exitCode = passed ? 0 : 1;
    }

    if (!options.netSyncReport.empty()) {
        nlohmann::json report = app.netSync().report();
        nlohmann::json controls = nlohmann::json::object();
        const nvj::netsync::ShowLayout& show = nvj::netsync::ShowLayout::get();
        for (size_t i = 0; i < show.targets.size(); ++i) {
            controls[show.ids[i + 1]] = app.control().router().value(show.targets[i]);
        }
        report["controls"] = controls;
        report["activeDeck"] = app.engine().comp.activeDeck;
        nlohmann::json columns = nlohmann::json::array();
        nlohmann::json triggers = nlohmann::json::array();
        for (int layer = 0; layer < nvj::kLayerCount; ++layer) {
            columns.push_back(app.engine().comp.layers[static_cast<size_t>(layer)].activeColumn);
            triggers.push_back(app.engine().triggerCount(layer));
        }
        report["activeColumns"] = columns;
        report["triggerCounts"] = triggers;
        report["blackout"] = app.engine().blackout;
        report["paused"] = app.engine().paused;
        report["samples"] = app.netSync().samples();
        std::ofstream file(options.netSyncReport);
        file << report.dump(1) << '\n';
    }

    if (!options.failoverReport.empty()) {
        writeFailoverReport();
    }

    if (windowTracker) {
        app.rememberWindowGeometry(windowTracker->result());
        gWindowTracker = nullptr;
    }
    if (options.idAudit) {
        const std::vector<nvj::idaudit::Duplicate>& duplicates = nvj::idaudit::duplicates();
        nvj::logLine("ID audit: " + std::to_string(nvj::idaudit::itemsSeen()) + " items in " + std::to_string(nvj::idaudit::framesSeen()) + " frames, " + std::to_string(duplicates.size()) + " item ID(s) used more than once");
        for (const nvj::idaudit::Duplicate& duplicate : duplicates) {
            nvj::logLine("ID audit: " + nvj::idaudit::describe(duplicate));
        }
        if (!duplicates.empty() && exitCode == 0) {
            exitCode = 1;
        }
    }
    app.shutdown();
    nvj::endProcessAfter(10.0, exitCode);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    if (app.wantsRestart()) {
        nvj::platform::relaunchSelf();
    }
    return exitCode;
}
