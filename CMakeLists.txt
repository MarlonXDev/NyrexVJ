cmake_minimum_required(VERSION 3.21)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(NyrexVJ VERSION 0.136.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC)
    enable_language(OBJCXX)
endif()

option(NYREXVJ_RELEASE "Build an official release (no -dev suffix)" OFF)
option(NYREXVJ_BUILD_TESTS "Build the unit tests" ON)
set(NYREXVJ_BUILD_NUMBER "0" CACHE STRING "Build number stamped into the program")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(NYREXVJ_SANITIZE "" CACHE STRING "Build everything with the run time checks of GCC or Clang: address (memory and undefined behaviour) or thread (data races), only for tests")
set_property(CACHE NYREXVJ_SANITIZE PROPERTY STRINGS "" address thread)
if(NYREXVJ_SANITIZE STREQUAL "address")
    set(nyrexvj_sanitizers -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=vptr -fsanitize-recover=address,undefined,float-cast-overflow)
    add_compile_definitions(_GLIBCXX_SANITIZE_VECTOR)
elseif(NYREXVJ_SANITIZE STREQUAL "thread")
    set(nyrexvj_sanitizers -fsanitize=thread)
elseif(NYREXVJ_SANITIZE)
    message(FATAL_ERROR "NYREXVJ_SANITIZE is ${NYREXVJ_SANITIZE}, it can be address, thread or empty")
endif()
if(NYREXVJ_SANITIZE)
    add_compile_options(-O1 -g1 -fno-omit-frame-pointer ${nyrexvj_sanitizers})
    add_link_options(${nyrexvj_sanitizers})
endif()

if(NYREXVJ_RELEASE)
    set(NYREXVJ_VERSION_STRING "${PROJECT_VERSION}")
else()
    set(NYREXVJ_VERSION_STRING "${PROJECT_VERSION}-dev")
endif()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/nyrexvj_build_info.h" CONTENT "#pragma once\n#ifndef NYREXVJ_VERSION\n#define NYREXVJ_VERSION \"@NYREXVJ_VERSION_STRING@\"\n#endif\n#ifndef NYREXVJ_BUILD_NUMBER\n#define NYREXVJ_BUILD_NUMBER @NYREXVJ_BUILD_NUMBER@\n#endif\n" @ONLY)

include(FetchContent)

function(nyrexvj_embed_text symbol input output)
    file(READ "${input}" content HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${content}")
    file(WRITE "${output}" "extern const unsigned char ${symbol}[];\nextern const unsigned long long ${symbol}Size;\nconst unsigned char ${symbol}[] = {${bytes}0x00};\nconst unsigned long long ${symbol}Size = sizeof(${symbol}) - 1;\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
endfunction()

function(nyrexvj_embed_transitions symbol folder output)
    file(GLOB files CONFIGURE_DEPENDS "${folder}/*.glsl")
    list(SORT files)
    set(all "")
    foreach(input IN LISTS files)
        get_filename_component(name "${input}" NAME_WE)
        string(HEX "${name}" name)
        file(READ "${input}" content HEX)
        string(APPEND all "01${name}0a${content}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
    endforeach()
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${all}")
    file(CONFIGURE OUTPUT "${output}" CONTENT "extern const unsigned char ${symbol}[];\nextern const unsigned long long ${symbol}Size;\nconst unsigned char ${symbol}[] = {${bytes}0x00};\nconst unsigned long long ${symbol}Size = sizeof(${symbol}) - 1;\n" @ONLY)
endfunction()

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.0-docking
    GIT_SHALLOW TRUE
)

option(NYREXVJ_ABLETON_LINK "Build Ableton Link as a beat source (needs the Link SDK, which is GPL v2 or later or a licence from Ableton; a binary that contains it is GPL; off by default and never part of the official releases)" OFF)
set(NYREXVJ_ABLETON_LINK_DIR "" CACHE PATH "Folder of the Ableton Link SDK (the one that contains AbletonLinkConfig.cmake and the asio-standalone submodule)")

option(NYREXVJ_MESHOPT "Read glTF files compressed with EXT_meshopt_compression (decoder of meshoptimizer, MIT license)" ON)
option(NYREXVJ_DRACO "Read glTF files compressed with KHR_draco_mesh_compression (Draco, Apache 2.0 license; large, off by default)" OFF)

if(NYREXVJ_MESHOPT)
    FetchContent_Declare(
        meshoptimizer
        GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git
        GIT_TAG v1.3
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR nyrexvj_skip_upstream_cmake
    )
    FetchContent_MakeAvailable(meshoptimizer)
    add_library(meshopt_decoder STATIC
        ${meshoptimizer_SOURCE_DIR}/src/vertexcodec.cpp
        ${meshoptimizer_SOURCE_DIR}/src/indexcodec.cpp
        ${meshoptimizer_SOURCE_DIR}/src/vertexfilter.cpp
        ${meshoptimizer_SOURCE_DIR}/src/allocator.cpp
    )
    target_include_directories(meshopt_decoder PUBLIC ${meshoptimizer_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(meshopt_decoder PRIVATE /w)
    endif()
endif()

if(APPLE)
    FetchContent_Declare(
        miniaudio
        GIT_REPOSITORY https://github.com/mackron/miniaudio.git
        GIT_TAG 0.11.26
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR nyrexvj_skip_upstream_cmake
    )
    FetchContent_MakeAvailable(miniaudio)
    option(NYREXVJ_SYPHON "Send and receive pictures with Syphon on macOS (Syphon framework, BSD license)" ON)
    if(NYREXVJ_SYPHON)
        FetchContent_Declare(
            syphon
            GIT_REPOSITORY https://github.com/Syphon/Syphon-Framework.git
            GIT_TAG f4761677a45b8034a3c2069ec0f3d2553da81fba
            SOURCE_SUBDIR nyrexvj_skip_upstream_cmake
        )
        FetchContent_MakeAvailable(syphon)
        file(GLOB NYREXVJ_SYPHON_HEADERS ${syphon_SOURCE_DIR}/*.h)
        file(COPY ${NYREXVJ_SYPHON_HEADERS} DESTINATION ${CMAKE_BINARY_DIR}/syphon_include/Syphon)
        configure_file(${syphon_SOURCE_DIR}/Syphon_Prefix.pch ${CMAKE_BINARY_DIR}/syphon_include/syphon_prefix.h COPYONLY)
        set(NYREXVJ_SYPHON_SOURCES)
        foreach(name SyphonCFMessageReceiver.m SyphonCFMessageSender.m SyphonCGL.c SyphonClientBase.m SyphonClientConnectionManager.m SyphonDispatch.c SyphonGLShader.m SyphonGLVertices.m SyphonIOSurfaceImageCore.m SyphonIOSurfaceImageLegacy.m SyphonImage.m SyphonImageBase.m SyphonMessageQueue.m SyphonMessageReceiver.m SyphonMessageSender.m SyphonMessaging.m SyphonOpenGLClient.m SyphonOpenGLFunctions.c SyphonOpenGLImage.m SyphonOpenGLServer.m SyphonPrivate.m SyphonServerBase.m SyphonServerConnectionManager.m SyphonServerDirectory.m SyphonServerGLShader.m SyphonServerGLVertices.m SyphonServerRendererCoreGL.m SyphonServerRendererGL.m SyphonServerRendererLegacyGL.m SyphonClient.m SyphonServer.m)
            list(APPEND NYREXVJ_SYPHON_SOURCES ${syphon_SOURCE_DIR}/${name})
        endforeach()
        add_library(nyrexvj_syphon STATIC ${NYREXVJ_SYPHON_SOURCES})
        target_include_directories(nyrexvj_syphon PUBLIC ${CMAKE_BINARY_DIR}/syphon_include PRIVATE ${syphon_SOURCE_DIR})
        target_compile_definitions(nyrexvj_syphon PRIVATE SYPHON_CORE_SHARE GL_SILENCE_DEPRECATION)
        target_compile_options(nyrexvj_syphon PRIVATE -w "$<$<COMPILE_LANGUAGE:OBJC>:-fobjc-arc>" "$<$<COMPILE_LANGUAGE:OBJC>:-fobjc-weak>" "SHELL:-include ${CMAKE_BINARY_DIR}/syphon_include/syphon_prefix.h")
        target_link_libraries(nyrexvj_syphon PUBLIC "-framework Cocoa" "-framework OpenGL" "-framework IOSurface" "-framework CoreVideo")
    endif()
endif()
if(NYREXVJ_DRACO)
    set(DRACO_TESTS OFF CACHE BOOL "" FORCE)
    set(DRACO_JS_GLUE OFF CACHE BOOL "" FORCE)
    set(DRACO_GLTF_BITSTREAM ON CACHE BOOL "" FORCE)
    set(DRACO_INSTALL OFF CACHE BOOL "" FORCE)
    set(DRACO_BACKWARDS_COMPATIBILITY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        draco
        GIT_REPOSITORY https://github.com/google/draco.git
        GIT_TAG 1.5.7
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(draco)
endif()

if(WIN32)
    FetchContent_Declare(
        spout2
        GIT_REPOSITORY https://github.com/leadedge/Spout2.git
        GIT_TAG 2.007.017
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR nyrexvj_skip_upstream_cmake
    )
    FetchContent_MakeAvailable(glfw imgui spout2)
else()
    FetchContent_MakeAvailable(glfw imgui)
endif()

file(READ "${imgui_SOURCE_DIR}/imgui_widgets.cpp" NYREXVJ_IMGUI_WIDGETS)
set(NYREXVJ_TAB_ORIGINAL "ImRect text_ellipsis_clip_bb(bb.Min.x + frame_padding.x, bb.Min.y + frame_padding.y, bb.Max.x - frame_padding.x, bb.Max.y);")
set(NYREXVJ_TAB_CENTRED "ImRect text_ellipsis_clip_bb(bb.Min.x + frame_padding.x + ImMax(0.0f, (bb.GetWidth() - frame_padding.x * 2.0f - label_size.x) * 0.5f), bb.Min.y + frame_padding.y, bb.Max.x - frame_padding.x, bb.Max.y);")
string(FIND "${NYREXVJ_IMGUI_WIDGETS}" "${NYREXVJ_TAB_CENTRED}" NYREXVJ_TAB_DONE)
if(NYREXVJ_TAB_DONE EQUAL -1)
    string(FIND "${NYREXVJ_IMGUI_WIDGETS}" "${NYREXVJ_TAB_ORIGINAL}" NYREXVJ_TAB_FOUND)
    if(NYREXVJ_TAB_FOUND EQUAL -1)
        message(FATAL_ERROR "The tab label line of Dear ImGui was not found. The centred tab labels need it, see docs/adr/0057-resolume-look-for-sections-tabs-effects-and-grid.md")
    endif()
    string(REPLACE "${NYREXVJ_TAB_ORIGINAL}" "${NYREXVJ_TAB_CENTRED}" NYREXVJ_IMGUI_WIDGETS "${NYREXVJ_IMGUI_WIDGETS}")
    file(WRITE "${imgui_SOURCE_DIR}/imgui_widgets.cpp" "${NYREXVJ_IMGUI_WIDGETS}")
endif()

file(READ "${imgui_SOURCE_DIR}/imgui.cpp" NYREXVJ_IMGUI_CORE)
set(NYREXVJ_TIP_ORIGINAL "void ImGui::SetItemTooltip(const char* fmt, ...)\n{\n    va_list args;\n    va_start(args, fmt);\n    if (IsItemHovered(ImGuiHoveredFlags_ForTooltip))\n        SetTooltipV(fmt, args);")
set(NYREXVJ_TIP_HOOKED "bool (*GImNyrexHelpHook)(const char* fmt, va_list args) = nullptr;\nvoid ImGui::SetItemTooltip(const char* fmt, ...)\n{\n    va_list args;\n    va_start(args, fmt);\n    bool nyrexKeep = true;\n    if (GImNyrexHelpHook && IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))\n    {\n        va_list nyrexCopy;\n        va_copy(nyrexCopy, args);\n        nyrexKeep = GImNyrexHelpHook(fmt, nyrexCopy);\n        va_end(nyrexCopy);\n    }\n    if (nyrexKeep && IsItemHovered(ImGuiHoveredFlags_ForTooltip))\n        SetTooltipV(fmt, args);")
string(FIND "${NYREXVJ_IMGUI_CORE}" "GImNyrexHelpHook" NYREXVJ_TIP_DONE)
if(NYREXVJ_TIP_DONE EQUAL -1)
    string(FIND "${NYREXVJ_IMGUI_CORE}" "${NYREXVJ_TIP_ORIGINAL}" NYREXVJ_TIP_FOUND)
    if(NYREXVJ_TIP_FOUND EQUAL -1)
        message(FATAL_ERROR "SetItemTooltip of Dear ImGui was not found. The help window under the mouse needs it.")
    endif()
    string(REPLACE "${NYREXVJ_TIP_ORIGINAL}" "${NYREXVJ_TIP_HOOKED}" NYREXVJ_IMGUI_CORE "${NYREXVJ_IMGUI_CORE}")
    file(WRITE "${imgui_SOURCE_DIR}/imgui.cpp" "${NYREXVJ_IMGUI_CORE}")
endif()

if(APPLE)
    file(READ "${glfw_SOURCE_DIR}/src/nsgl_context.m" NYREXVJ_NSGL)
    string(FIND "${NYREXVJ_NSGL}" "NYREXVJ_SOFTWARE_GL" NYREXVJ_NSGL_DONE)
    if(NYREXVJ_NSGL_DONE EQUAL -1)
        set(NYREXVJ_NSGL_ORIGINAL "    ADD_ATTRIB(NSOpenGLPFAAccelerated);\n")
        string(FIND "${NYREXVJ_NSGL}" "${NYREXVJ_NSGL_ORIGINAL}" NYREXVJ_NSGL_FOUND)
        if(NYREXVJ_NSGL_FOUND EQUAL -1)
            message(FATAL_ERROR "The accelerated pixel format line of GLFW was not found. The software OpenGL fallback on macOS needs it.")
        endif()
        string(REPLACE "${NYREXVJ_NSGL_ORIGINAL}" "    if (!getenv(\"NYREXVJ_SOFTWARE_GL\"))\n        ADD_ATTRIB(NSOpenGLPFAAccelerated);\n" NYREXVJ_NSGL "${NYREXVJ_NSGL}")
        string(REPLACE "#include <math.h>\n" "#include <math.h>\n#include <stdlib.h>\n" NYREXVJ_NSGL "${NYREXVJ_NSGL}")
        file(WRITE "${glfw_SOURCE_DIR}/src/nsgl_context.m" "${NYREXVJ_NSGL}")
    endif()
endif()

add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

option(NYREXVJ_IMGUI_TEST_ENGINE_HOOKS "Build Dear ImGui with its test engine hooks so that --id-audit and --interface-uitest can report items that share an ID (one flag test per item while the audit is off)" ON)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${CMAKE_SOURCE_DIR}/src/app/id_audit.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_include_directories(imgui PRIVATE ${CMAKE_SOURCE_DIR}/src)
if(NYREXVJ_IMGUI_TEST_ENGINE_HOOKS)
    target_compile_definitions(imgui PRIVATE IMGUI_ENABLE_TEST_ENGINE)
endif()
target_link_libraries(imgui PUBLIC glfw)

if(WIN32)
    set(SPOUT_DIR ${spout2_SOURCE_DIR}/SPOUTSDK/SpoutGL)
    add_library(spout_gl STATIC
        ${SPOUT_DIR}/Spout.cpp
        ${SPOUT_DIR}/SpoutCopy.cpp
        ${SPOUT_DIR}/SpoutDirectX.cpp
        ${SPOUT_DIR}/SpoutFrameCount.cpp
        ${SPOUT_DIR}/SpoutGL.cpp
        ${SPOUT_DIR}/SpoutGLextensions.cpp
        ${SPOUT_DIR}/SpoutSenderNames.cpp
        ${SPOUT_DIR}/SpoutSharedMemory.cpp
        ${SPOUT_DIR}/SpoutUtils.cpp
    )
    target_include_directories(spout_gl PUBLIC ${SPOUT_DIR})
    target_link_libraries(spout_gl PUBLIC opengl32 user32 gdi32 advapi32 shell32 ole32 oleaut32 uuid d3d11 dxgi d3d9 version winmm comctl32 comdlg32)
    if(MSVC)
        target_compile_options(spout_gl PRIVATE /w /utf-8)
    endif()
endif()

set(NYREXVJ_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${NYREXVJ_GENERATED_DIR})
nyrexvj_embed_text(nvjChangelogEn ${CMAKE_SOURCE_DIR}/CHANGELOG.md ${NYREXVJ_GENERATED_DIR}/changelog_en.cpp)
nyrexvj_embed_text(nvjChangelogDe ${CMAKE_SOURCE_DIR}/CHANGELOG.de.md ${NYREXVJ_GENERATED_DIR}/changelog_de.cpp)
nyrexvj_embed_text(nvjManualEn ${CMAKE_SOURCE_DIR}/docs/manual/manual.en.md ${NYREXVJ_GENERATED_DIR}/manual_en.cpp)
nyrexvj_embed_text(nvjManualDe ${CMAKE_SOURCE_DIR}/docs/manual/manual.de.md ${NYREXVJ_GENERATED_DIR}/manual_de.cpp)
nyrexvj_embed_transitions(nvjTransitionPack ${CMAKE_SOURCE_DIR}/third_party/gl-transitions/transitions ${NYREXVJ_GENERATED_DIR}/transition_pack.cpp)
nyrexvj_embed_text(nvjTransitionStills ${CMAKE_SOURCE_DIR}/resources/transitions/stills.jpg ${NYREXVJ_GENERATED_DIR}/transition_stills.cpp)
nyrexvj_embed_text(nvjTransitionStillNames ${CMAKE_SOURCE_DIR}/resources/transitions/stills.txt ${NYREXVJ_GENERATED_DIR}/transition_still_names.cpp)
foreach(icon_size 16 24 32 48 64 128 256)
    nyrexvj_embed_text(nvjWindowIcon${icon_size} ${CMAKE_SOURCE_DIR}/resources/icons/icon-${icon_size}.png ${NYREXVJ_GENERATED_DIR}/window_icon_${icon_size}.cpp)
    list(APPEND NYREXVJ_WINDOW_ICON_SOURCES ${NYREXVJ_GENERATED_DIR}/window_icon_${icon_size}.cpp)
endforeach()

set(NYREXVJ_CORE_SOURCES
    ${NYREXVJ_GENERATED_DIR}/changelog_en.cpp
    ${NYREXVJ_GENERATED_DIR}/changelog_de.cpp
    ${NYREXVJ_GENERATED_DIR}/manual_en.cpp
    ${NYREXVJ_GENERATED_DIR}/manual_de.cpp
    ${NYREXVJ_GENERATED_DIR}/transition_pack.cpp
    src/core/manual.cpp
    src/update/changelog.cpp
    src/core/i18n.cpp
    src/core/i18n_de.cpp
    src/core/i18n_es.cpp
    src/core/i18n_fr.cpp
    src/core/i18n_it.cpp
    src/core/i18n_pt.cpp
    src/core/i18n_nl.cpp
    src/core/i18n_ja.cpp
    src/core/i18n_pl.cpp
    src/core/i18n_ru.cpp
    src/core/i18n_tr.cpp
    src/core/i18n_sv.cpp
    src/core/i18n_cs.cpp
    src/core/i18n_da.cpp
    src/core/i18n_ko.cpp
    src/core/i18n_zh.cpp
    src/core/i18n_extra.cpp
    src/core/i18n_x_uk.cpp
    src/core/i18n_x_el.cpp
    src/core/i18n_x_hu.cpp
    src/core/i18n_x_ro.cpp
    src/core/i18n_x_fi.cpp
    src/core/i18n_x_nb.cpp
    src/core/i18n_x_sk.cpp
    src/core/i18n_x_sl.cpp
    src/core/i18n_x_hr.cpp
    src/core/i18n_x_sr.cpp
    src/core/i18n_x_bg.cpp
    src/core/i18n_x_lt.cpp
    src/core/i18n_x_lv.cpp
    src/core/i18n_x_et.cpp
    src/core/i18n_x_ca.cpp
    src/core/i18n_x_id.cpp
    src/core/i18n_x_ms.cpp
    src/core/i18n_x_vi.cpp
    src/core/i18n_x_fil.cpp
    src/core/i18n_x_zh_tw.cpp
    src/core/i18n_x_af.cpp
    src/core/i18n_x_sw.cpp
    src/core/i18n_x_is.cpp
    src/core/i18n_x_az.cpp
    src/core/i18n_x_kk.cpp
    src/core/i18n_x_sq.cpp
    src/core/i18n_x_hy.cpp
    src/core/i18n_x_ka.cpp
    src/core/i18n_x_be.cpp
    src/core/keyboard_layout.cpp
    src/core/clip_clock.cpp
    src/core/expression.cpp
    src/core/effect_presets.cpp
    src/core/param_animation.cpp
    src/core/wall_clock.cpp
    src/audio/audio_analyzer.cpp
    src/audio/audio_clock.cpp
    src/audio/band_power.cpp
    src/audio/drum_detector.cpp
    src/audio/section_detector.cpp
    src/audio/gap_filler.cpp
    src/audio/pitch_detect.cpp
    src/audio/power_spectrum.cpp
    src/audio/sample_math.cpp
    src/audio/offline_audio.cpp
    src/audio/audio_channels.cpp
    src/audio/audio_input.cpp
    src/audio/sound_delay.cpp
    src/audio/stereo_tap.cpp
    src/audio/live_sound.cpp
    src/audio/stream_blend.cpp
    src/audio/audio_rows.cpp
    src/audio/beat_tracker.cpp
    src/audio/audio_system.cpp
    src/audio/audio_hub.cpp
    src/audio/audio_mixer.cpp
    src/audio/rate_matcher.cpp
    src/audio/sinc_table.cpp
    src/audio/synthetic_source.cpp
    src/audio/clip_audio_types.cpp
    src/audio/clip_audio_dsp.cpp
    src/audio/clip_audio_fx.cpp
    src/audio/clip_audio_voice.cpp
    src/audio/clip_audio_mixer.cpp
    src/audio/audio_plugin_host.cpp
    src/audio/vst3_host.cpp
    src/audio/vst3_iids.cpp
    third_party/vst3/pluginterfaces/base/funknown.cpp
    third_party/vst3/pluginterfaces/base/coreiids.cpp
    src/audio/clip_audio_source.cpp
    src/audio/audio_peaks.cpp
    src/audio/clip_audio_follow.cpp
    src/audio/clip_audio_feeder.cpp
    src/audio/clip_audio_output.cpp
    src/audio/audio_routing.cpp
    src/audio/clip_audio_driver.cpp
    src/audio/output_scanner.cpp
    src/render/asset_import.cpp
    src/render/import_job.cpp
    src/render/resoport_import.cpp
    src/render/clip_library.cpp
    src/render/shader_source.cpp
    src/render/isf.cpp
    src/render/transition_library.cpp
    src/render/gl_transition.cpp
    src/render/strobe_look.cpp
    src/render/clips_extra.cpp
    src/render/clips_footage.cpp
    src/render/clips_crazy_a.cpp
    src/render/clips_crazy_b.cpp
    src/render/clips_crazy_c.cpp
    src/render/clips_crazy_d.cpp
    src/render/clips_crazy_e.cpp
    src/render/clips_crazy_f.cpp
    src/render/clips_crazy_g.cpp
    src/render/clips_crazy_h.cpp
    src/render/clips_r3.cpp
    src/render/clips_r4.cpp
    src/core/clip_pack.cpp
    src/core/show_package.cpp
    src/core/text_font.cpp
    src/core/text_bitmap.cpp
    src/core/column_pilot.cpp
    src/core/key_binding.cpp
    src/core/wav_writer.cpp
    src/core/composition_shape.cpp
    src/core/shape_targets.cpp
    src/core/text_layout.cpp
    src/core/text_tokens.cpp
    src/core/text_sources.cpp
    src/core/show_schedule.cpp
    src/core/plan_clock.cpp
    src/core/lineup.cpp
    src/core/lineup_json.cpp
    src/core/lineup_check.cpp
    src/core/record_name.cpp
    src/core/cover_settings.cpp
    src/core/signal_guard.cpp
    src/core/visible_layers.cpp
    src/core/deck_view.cpp
    src/core/scopes.cpp
    src/core/qr_code.cpp
    src/core/live_drawing.cpp
    third_party/qrcodegen/qrcodegen.cpp
    src/core/generator_files.cpp
    src/core/text_doc.cpp
    src/core/clip_list.cpp
    src/core/particles.cpp
    src/core/gpu_particles.cpp
    src/core/gpu_diag.cpp
    src/core/shader_editor.cpp
    src/core/routing.cpp
    src/core/effect_json.cpp
    src/core/effect_chain.cpp
    src/core/show_references.cpp
    src/core/show_workflow.cpp
    src/core/media_manager.cpp
    src/core/resoport.cpp
    src/core/resoport_apply.cpp
    src/core/resoport_mapping.cpp
    src/core/resoport_fields.cpp
    src/core/resoport_effect_map.cpp
    src/core/resoport_effects.cpp
    src/core/resoport_automation.cpp
    src/core/resoport_blend.cpp
    src/core/resoport_conflicts.cpp
    src/core/resoport_check.cpp
    src/core/resoport_evidence.cpp
    src/core/pack_workflow.cpp
    src/scene3d/builtin_docs.cpp
    src/scene3d/doc_build.cpp
    src/scene3d/material.cpp
    src/scene3d/geometry_graph.cpp
    src/scene3d/geometry_examples.cpp
    src/scene3d/gizmo_math.cpp
    src/scene3d/glb_writer.cpp
    src/scene3d/gltf.cpp
    src/scene3d/gltf_compression.cpp
    src/scene3d/image_decode.cpp
    src/media/tiff_decode.cpp
    src/media/svg_decode.cpp
    src/scene3d/primitives.cpp
    src/scene3d/procedural.cpp
    src/scene3d/scene_doc.cpp
    src/scene3d/scene_look.cpp
    src/scene3d/scene_model.cpp
    src/scene3d/scene_pack.cpp
    src/scene3d/text_mesh.cpp
    src/scene3d/translucent_order.cpp
    src/core/composition.cpp
    src/core/looks.cpp
    src/core/look_json.cpp
    src/core/strobe.cpp
    src/core/transition_names.cpp
    src/core/video_transition.cpp
    src/core/modulation.cpp
    src/core/knob.cpp
    src/core/knob_runner.cpp
    src/core/output_map.cpp
    src/core/monitor_id.cpp
    src/core/spatial_map.cpp
    src/core/spatial_mesh.cpp
    src/core/spatial_calibration.cpp
    src/core/spatial_depth.cpp
    src/core/color_model.cpp
    src/core/hdr_metadata.cpp
    src/core/video_color.cpp
    src/core/display_path.cpp
    src/core/linear_compose.cpp
    src/core/optical_flow.cpp
    src/core/person_mask.cpp
    src/core/onnx_lite.cpp
    src/core/onnx_lite_kernels.cpp
    src/core/person_model.cpp
    src/core/flow_synth.cpp
    src/core/color_lut.cpp
    src/core/utf.cpp
    src/core/venue_setup.cpp
    src/core/mask_images.cpp
    src/core/graph_workspace.cpp
    src/core/graph_clipboard.cpp
    src/core/node_graph.cpp
    src/core/node_catalogue.cpp
    src/core/node_compile.cpp
    src/core/node_passes.cpp
    src/core/node_inputs.cpp
    src/core/node_values.cpp
    src/core/node_edit.cpp
    src/core/node_examples.cpp
    src/core/node_files.cpp
    src/core/node_transition.cpp
    src/core/plugin_manifest.cpp
    src/core/plugin_params.cpp
    src/core/plugin_config.cpp
    src/core/dynlib.cpp
    src/core/plugin_host.cpp
    src/core/plugin_table.cpp
    src/core/official_plugins.cpp
    src/core/plugin_worker_protocol.cpp
    src/core/plugin_worker_process.cpp
    src/core/plugin_worker.cpp
    src/core/timecode.cpp
    src/core/ltc.cpp
    src/core/djlink.cpp
    src/core/stagelinq.cpp
    src/core/link_tracker.cpp
    src/core/mixxx_bridge.cpp
    src/core/midi_clock.cpp
    src/core/cue_list.cpp
    src/core/show_timeline.cpp
    src/core/timeline_follow.cpp
    src/core/timeline_grid.cpp
    src/core/beat_clock.cpp
    src/core/failover.cpp
    src/core/run_conditions.cpp
    src/core/netsync.cpp src/control/netsync_key.cpp src/control/netsync_show.cpp src/control/netsync_transport.cpp src/control/collab_net.cpp src/control/tls_session.cpp
    src/control/link_bridge_gpl.cpp src/control/link_bridge_runner.cpp src/control/link_bridge_setup.cpp src/control/tunnel_logic.cpp src/control/tunnel_setup.cpp src/control/tunnel_system.cpp src/control/ws_bridge.cpp
    src/core/ndi_runtime.cpp
    src/core/stream_url.cpp
    src/core/redact.cpp
    src/core/exposure.cpp
    src/core/stream_secrets.cpp
    src/core/stream_output.cpp
    src/core/stream_output_json.cpp
    src/core/stream_retry.cpp
    src/core/sdi_format.cpp
    src/core/stream_clock.cpp
    src/core/stoppable_thread.cpp
    src/core/ndi_receiver.cpp
    src/core/folder_watch.cpp
    src/core/path_facts.cpp
    src/core/job_pool.cpp
    src/core/frame_lease.cpp
    src/core/frame_sender.cpp
    src/core/frame_sinks.cpp
    src/core/ndi_sender.cpp
    src/core/omt_runtime.cpp
    src/core/omt_sender.cpp
    src/core/omt_receiver.cpp
    src/core/laser.cpp
    src/control/laser_output.cpp
    src/core/streamdeck.cpp
    src/control/streamdeck_system.cpp
    src/core/stage.cpp
    src/core/vrchat_chat.cpp
    src/core/dmx_input.cpp
    src/core/remote_input.cpp
    src/core/stage_json.cpp
    src/core/stage_toolkit.cpp
    src/core/stage_toolkit_json.cpp
    src/core/fixture_library.cpp
    src/core/pixel_edit.cpp
    src/core/slice_layout.cpp
    src/core/slice_edit.cpp
    src/core/slice_mask.cpp
    src/core/pixel_map.cpp
    src/core/pixel_map_json.cpp
    src/core/stage_sim.cpp
    src/core/stage_sim_json.cpp
    src/core/dj_show.cpp
    src/core/dj_show_json.cpp
    src/core/dj_show_runner.cpp
    src/core/offline_render.cpp
    src/core/offline_render_json.cpp
    src/core/collab_doc.cpp
    src/core/collab_wire.cpp
    src/core/collab_users.cpp
    src/core/collab_host.cpp
    src/core/collab_client.cpp
    src/core/collab_bridge.cpp
    src/core/edit_fields.cpp
    src/core/edit_history.cpp
    src/core/edit_clipboard.cpp
    src/core/cell_files.cpp
    src/core/ws_codec.cpp
    src/core/frame_pacer.cpp
    src/core/frame_lock.cpp
    src/core/hardware_sync.cpp
    src/core/swap_group.cpp
    src/core/genlock_status.cpp
    src/core/render_policy.cpp
    src/core/graph_plan.cpp
    src/core/frame_stats.cpp
    src/core/growth_check.cpp
    src/core/soak_plan.cpp
    src/core/frame_watch.cpp
    src/core/stall_watchdog.cpp
    src/core/memory_watch.cpp
    src/core/display_claim.cpp
    src/core/feedback_fade.cpp
    src/core/record_plan.cpp
    src/media/ffmpeg_dyn.cpp
    src/media/ffmpeg_setup.cpp
    src/media/frame_convert.cpp
    src/media/hap_convert.cpp
    src/media/convert_cache.cpp
    src/media/convert_manager.cpp
    src/media/convert_presets.cpp
    src/media/video_redirect.cpp
    src/media/live_convert.cpp
    src/media/frame_sound.cpp
    src/media/camera_capture.cpp
    src/media/stream_capture.cpp
    src/media/hap.cpp
    src/media/media_file_state.cpp
    src/media/media_image.cpp
    src/media/media_jobs.cpp
    src/media/playback_driver.cpp
    src/media/frame_luma.cpp
    src/media/flow_worker.cpp
    src/media/person_worker.cpp
    src/media/person_model_setup.cpp
    src/media/depth_model.cpp
    src/media/video_decoder.cpp
    src/media/d3d11_frames.cpp
    src/media/video_recorder.cpp
    src/media/ffmpeg_log.cpp
    src/media/stream_sender.cpp
    src/media/stream_sound.cpp
    src/media/sdi_probe.cpp
    src/media/sdi_output.cpp
    src/media/video_hardware.cpp
    src/media/copy_ledger.cpp
    src/media/video_path.cpp
    src/media/gpu_adapters.cpp
    src/media/video_probe_data.cpp
    src/core/recovery.cpp
    src/core/crash_handler.cpp
    src/render/effect_library.cpp
    src/render/effects_extra.cpp
    src/render/effects_footage.cpp
    src/render/effects_crazy_a.cpp
    src/render/effects_crazy_b.cpp
    src/render/effects_crazy_c.cpp
    src/render/effects_crazy_d.cpp
    src/render/effects_r3_a.cpp
    src/render/effects_r3_b.cpp
    src/render/effects_r4_a.cpp
    src/render/effects_feedback.cpp
    src/render/effects_transform.cpp
    src/render/effects_gaps.cpp
    src/render/ffgl_params.cpp
    src/core/factory_presets.cpp
    src/core/log.cpp
    src/core/novelty.cpp
    src/core/preset.cpp
    src/core/playhead.cpp
    src/core/live_source.cpp
    src/core/settings.cpp
    src/core/settings_saver.cpp
    src/core/workspace.cpp
    src/core/shortcuts.cpp
    src/core/text_search.cpp
    src/core/contrast.cpp
    src/core/sha256.cpp
    src/core/ed25519.cpp
    src/core/library_meta.cpp
    src/core/launch_quantizer.cpp
    src/core/clip_transport.cpp
    src/core/deck_handover.cpp
    src/core/layer_fade.cpp
    src/core/layer_strip.cpp
    src/core/mixer.cpp
    src/core/transform.cpp
    src/core/transform_control.cpp
    src/core/transform_smooth.cpp
    src/core/clip_autopilot.cpp
    src/core/archive.cpp
    src/core/resoport_pack.cpp
    src/control/control_system.cpp
    src/control/node_signals.cpp
    src/control/control_monitor.cpp
    src/control/mcp_bundle.cpp
    src/control/mdns.cpp
    src/control/djlink_input.cpp
    src/control/stagelinq_input.cpp
    src/control/link_session.cpp
    src/control/plugin_sync_session.cpp
    src/control/mixxx_input.cpp
    src/control/sync_system.cpp
    src/control/timeline_system.cpp
    src/control/knob_host.cpp
    src/control/event_graph.cpp
    src/control/event_runner.cpp
    src/control/event_system.cpp
    src/control/control_targets.cpp
    src/control/dmx_map.cpp
    src/control/dmx_receiver.cpp
    src/control/midi_map.cpp
    src/control/midi_ports.cpp
    src/control/midi_feedback.cpp
    src/control/key_map.cpp
    src/control/osc.cpp
    src/control/body_motion.cpp
    src/control/remote_inputs.cpp
    src/control/twitch_chat.cpp
    src/control/oscquery.cpp
    src/control/osc_out.cpp
    src/control/stage_out.cpp
    src/control/pixel_out.cpp
    src/control/pixel_system.cpp
    src/control/stage_sim_store.cpp
    src/control/stage_probe.cpp
    src/control/stage_profile_store.cpp
    src/control/dj_show_system.cpp
    src/control/api_hub.cpp
    src/control/api_json.cpp
    src/control/api_page.cpp
    src/control/api_page_lang.cpp
    src/control/api_router.cpp
    src/control/mcp.cpp
    src/control/api_ws.cpp
    src/control/ws_client.cpp
    src/control/api_security.cpp
    src/control/api_server.cpp
    src/control/http_client.cpp
    src/control/media_sync.cpp
    src/core/http_message.cpp
    src/core/problem_report.cpp
    src/control/midi_bytes.cpp
    src/update/update_logic.cpp
    src/update/updater.cpp
)

if(WIN32)
    list(APPEND NYREXVJ_CORE_SOURCES src/platform/platform_win.cpp src/platform/power_win.cpp src/audio/audio_input_win.cpp src/audio/program_capture_win.cpp src/audio/clip_audio_output_win.cpp src/core/hid_device_win.cpp src/control/midi_input_win.cpp src/control/midi_output_win.cpp src/control/udp_socket_win.cpp src/control/tcp_socket_win.cpp src/core/plugin_worker_process_win.cpp src/core/child_process_win.cpp src/media/gpu_adapters_win.cpp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND NYREXVJ_CORE_SOURCES src/platform/platform_other.cpp src/platform/power_linux.cpp src/platform/platform_linux_update.cpp src/audio/audio_input_linux.cpp src/audio/program_capture_linux.cpp src/audio/pulse_api_linux.cpp src/audio/clip_audio_output_linux.cpp src/core/hid_device_linux.cpp src/control/midi_input_linux.cpp src/control/midi_output_other.cpp src/control/udp_socket_posix.cpp src/control/tcp_socket_posix.cpp src/core/plugin_worker_process_linux.cpp src/core/child_process_posix.cpp src/media/gpu_adapters_linux.cpp)
elseif(APPLE)
    list(APPEND NYREXVJ_CORE_SOURCES src/platform/platform_other.cpp src/platform/platform_linux_update.cpp src/platform/platform_mac.mm src/platform/power_mac.mm src/audio/miniaudio_impl.cpp src/audio/audio_input_ma.cpp src/audio/clip_audio_output_ma.cpp src/core/hid_device_mac.cpp src/control/midi_mac.cpp src/media/camera_list_mac.mm src/control/udp_socket_posix.cpp src/control/tcp_socket_posix.cpp src/core/plugin_worker_process_linux.cpp src/core/child_process_posix.cpp src/media/gpu_adapters_other.cpp)
else()
    list(APPEND NYREXVJ_CORE_SOURCES src/platform/platform_other.cpp src/platform/power_other.cpp src/audio/audio_input_other.cpp src/audio/clip_audio_output_other.cpp src/core/hid_device_other.cpp src/control/midi_input_other.cpp src/control/midi_output_other.cpp src/control/udp_socket_posix.cpp src/control/tcp_socket_posix.cpp src/core/plugin_worker_process_other.cpp src/core/child_process_posix.cpp src/media/gpu_adapters_other.cpp)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND NYREXVJ_CORE_SOURCES src/media/tls_trust_linux.cpp)
else()
    list(APPEND NYREXVJ_CORE_SOURCES src/media/tls_trust_other.cpp)
endif()

add_library(nvj_core STATIC ${NYREXVJ_CORE_SOURCES})
if(WIN32)
    target_link_libraries(nvj_core PUBLIC d3d11 hid setupapi)
endif()
if(APPLE)
    target_include_directories(nvj_core SYSTEM PRIVATE ${miniaudio_SOURCE_DIR})
    set_source_files_properties(src/platform/platform_mac.mm src/platform/power_mac.mm src/media/camera_list_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(nvj_core PUBLIC "-framework CoreFoundation" "-framework Foundation" "-framework AppKit" "-framework CoreAudio" "-framework AudioToolbox" "-framework AudioUnit" "-framework CoreMIDI" "-framework IOKit" "-framework AVFoundation" "-framework CoreMedia")
endif()
if(NOT WIN32)
    target_link_libraries(nvj_core PUBLIC ${CMAKE_DL_LIBS})
endif()
if(NYREXVJ_MESHOPT)
    target_compile_definitions(nvj_core PUBLIC NYREXVJ_MESHOPT=1)
    target_link_libraries(nvj_core PUBLIC meshopt_decoder)
else()
    target_compile_definitions(nvj_core PUBLIC NYREXVJ_MESHOPT=0)
endif()
if(NYREXVJ_DRACO)
    target_compile_definitions(nvj_core PUBLIC NYREXVJ_DRACO=1)
    target_include_directories(nvj_core SYSTEM PUBLIC ${draco_SOURCE_DIR}/src ${CMAKE_BINARY_DIR})
    target_link_libraries(nvj_core PUBLIC draco_static)
else()
    target_compile_definitions(nvj_core PUBLIC NYREXVJ_DRACO=0)
endif()

if(NYREXVJ_ABLETON_LINK)
    add_subdirectory(cmake/AbletonLink)
    target_compile_definitions(nvj_core PUBLIC NYREXVJ_HAVE_ABLETON_LINK=1)
    target_link_libraries(nvj_core PUBLIC nvj_ableton_link)
endif()

option(NYREXVJ_VIDEO "Build video clip support (needs the FFmpeg headers; the FFmpeg libraries are loaded at run time)" ON)
set(NYREXVJ_FFMPEG_ROOT "" CACHE PATH "Folder with the FFmpeg include directory (headers only are needed)")
set(NYREXVJ_HAVE_FFMPEG OFF)
if(NYREXVJ_VIDEO)
    find_path(NYREXVJ_FFMPEG_INCLUDE libavcodec/avcodec.h
        HINTS "${NYREXVJ_FFMPEG_ROOT}/include" "$ENV{FFMPEG_ROOT}/include"
        PATH_SUFFIXES ffmpeg)
    if(NYREXVJ_FFMPEG_INCLUDE)
        set(NYREXVJ_HAVE_FFMPEG ON)
        message(STATUS "Video clips: FFmpeg headers found in ${NYREXVJ_FFMPEG_INCLUDE}")
        target_compile_definitions(nvj_core PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_core SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
        if(NOT WIN32)
            target_link_libraries(nvj_core PUBLIC ${CMAKE_DL_LIBS})
        endif()
    else()
        message(STATUS "Video clips: FFmpeg headers not found, video support is left out of this build")
    endif()
endif()
target_include_directories(nvj_core PUBLIC src plugins/include)
target_include_directories(nvj_core SYSTEM PUBLIC third_party/json third_party/clap third_party/vst3)
target_include_directories(nvj_core SYSTEM PRIVATE third_party/stb third_party/nanosvg third_party/qrcodegen ${imgui_SOURCE_DIR})
target_include_directories(nvj_core PUBLIC ${CMAKE_BINARY_DIR}/generated)

if(WIN32)
    target_link_libraries(nvj_core PUBLIC winhttp shell32 ole32 ws2_32 winmm psapi bcrypt advapi32 comdlg32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(nvj_core PUBLIC Threads::Threads)
endif()

set(NYREXVJ_APP_SOURCES
    src/main.cpp
    src/app/app.cpp
    src/app/api_system.cpp
    src/app/netsync_system.cpp src/app/netsync_selftest.cpp src/app/failover_system.cpp src/app/failover_selftest.cpp
    src/app/api_selftest.cpp
    src/app/fonts.cpp
    src/app/bench.cpp
    src/app/soak.cpp
    src/app/frame_guard.cpp
    src/app/bench_convert.cpp
    src/app/output_selftest.cpp
    src/app/color_selftest.cpp
    src/app/flow_selftest.cpp
    src/app/person_selftest.cpp
    src/app/pixelmap_selftest.cpp
    src/app/stagesim_selftest.cpp
    src/app/transport_selftest.cpp
    src/app/deck_selftest.cpp
    src/app/stagetool_selftest.cpp
    src/app/djshow_selftest.cpp
    src/app/offline_selftest.cpp
    src/app/offline_show_selftest.cpp
    src/app/collab_selftest.cpp
    src/app/record_selftest.cpp
    src/app/stream_out_selftest.cpp
    src/app/ui_stream_out.cpp
    src/app/picture_from.cpp
    src/app/shader_selftest.cpp
    src/app/node_selftest.cpp
    src/app/generator_selftest.cpp
    src/app/gpu_particle_selftest.cpp
    src/app/gpu_diag_selftest.cpp
    src/app/mix_selftest.cpp
    src/app/perf_selftest.cpp
    src/app/transform_selftest.cpp
    src/app/routing_selftest.cpp
    src/app/shader_editor_selftest.cpp
    src/app/scene_look_selftest.cpp
    src/app/scene_selftest.cpp
    src/app/theme.cpp
    src/app/shortcut_keys.cpp
    src/app/ui_interface.cpp
    src/app/ui_browser.cpp
    src/app/ui_audio.cpp
    src/app/audio_uitest.cpp
    src/app/ui_chrome.cpp
    src/app/ui_deck.cpp
    src/app/ui_deck_cells.cpp
    src/app/ui_monitors.cpp
    src/app/ui_icons.cpp
    src/app/ui_animations.cpp
    src/app/ui_show_tools.cpp
    src/app/ui_round4.cpp
    src/app/ui_layer_strip.cpp
    src/app/ui_control.cpp
    src/app/ui_creator.cpp
    src/app/color_tools.cpp
    src/app/plugin_previews.cpp
    src/app/clip_thumbs.cpp
    src/app/ui_nodes.cpp
    src/app/ui_node_panels.cpp
    src/app/canvas_tools.cpp
    src/app/node_mixers.cpp
    src/app/graph_canvas.cpp
    src/app/settings_index.cpp
    src/app/settings_reset.cpp
    src/app/settings_uitest.cpp
    src/app/ui_messages.cpp
    src/app/ui_settings.cpp
    src/app/ui_settings_audio.cpp
    src/app/ui_settings_general.cpp
    src/app/ui_settings_output.cpp
    src/app/ui_settings_performance.cpp
    src/app/ui_settings_recording.cpp
    src/app/ui_settings_updates.cpp
    src/app/ui_statusbar.cpp
    src/app/ui_windows.cpp
    src/app/ui_report.cpp
    src/app/ui_diagnostics.cpp
    src/app/ui_record.cpp
    src/app/ui_video.cpp
    src/app/ui_color.cpp
    src/app/ui_hdr.cpp
    src/app/ui_flow.cpp
    src/app/ui_person.cpp
    src/app/ui_convert.cpp
    src/app/ui_profile.cpp
    src/app/ui_panels.cpp
    src/app/ui_transform.cpp
    src/app/ui_dashboard.cpp
    src/app/ui_clip_audio.cpp
    src/app/ui_media_manager.cpp
    src/app/clip_audio_system.cpp
    src/app/clip_sound_heads.cpp
    src/app/media_manager_system.cpp
    src/app/ui_live.cpp
    src/app/ui_plugins.cpp
    src/app/ui_welcome.cpp
    src/app/ui_changelog.cpp
    src/app/ui_recovery.cpp
    src/app/ui_show.cpp
    src/app/ui_resoport.cpp
    src/app/ui_packs.cpp
    src/app/ui_generators.cpp
    src/app/ui_shader_editor.cpp
    src/app/ui_routing.cpp
    src/app/ui_failover.cpp
    src/app/ui_events.cpp
    src/app/ui_event_rules.cpp
    src/app/lineup_service.cpp
    src/app/ui_lineup.cpp
    src/app/ui_prepare.cpp
    src/app/ui_cover.cpp
    src/app/event_uitest.cpp
    src/app/shader_editor_uitest.cpp
    src/app/interface_uitest.cpp
    src/app/deck_uitest.cpp
    src/app/picture_script.cpp
    src/app/visual_uitest.cpp
    src/app/interface_light_uitest.cpp
    src/app/interface_nodes_uitest.cpp
    src/app/pack_cli.cpp
    src/app/resoport_cli.cpp
    src/render/engine.cpp
    src/render/ffgl_host.cpp
    src/render/engine_offline.cpp
    src/render/engine_nodes.cpp
    src/render/engine_node_monitor.cpp
    src/render/node_binding.cpp
    src/render/engine_timeline.cpp
    src/render/engine_transform.cpp
    src/render/routing_engine.cpp
    src/render/gpu_profiler.cpp
    src/render/gl_util.cpp
    src/render/generators.cpp
    src/render/gpu_particles.cpp
    src/render/shader_passes.cpp
    src/render/output_window.cpp
    src/render/slice_labels.cpp
    src/render/output_keys.cpp
    src/render/window_icon.cpp
    ${NYREXVJ_WINDOW_ICON_SOURCES}
    src/render/color_gpu.cpp
    src/render/color_stage.cpp
    src/render/flow_interp.cpp
    src/render/flow_session.cpp
    src/render/person_session.cpp
    src/render/texture_history.cpp
    src/render/hardware_sync_probe.cpp
    src/render/swap_group_link.cpp
    src/render/display_probe.cpp
    src/render/gpu_health.cpp
    src/render/frame_probe.cpp
    src/app/app_gpu_health.cpp
    src/app/app_frame_watch.cpp
    src/app/app_background.cpp
    src/app/output_pictures.cpp
    src/app/stress_run.cpp
    src/render/output_manager.cpp
    src/render/readback_ring.cpp
    src/render/texture_upload.cpp
    src/render/program_builder.cpp
    src/render/engine_warmup.cpp
    src/render/engine_transitions.cpp
    src/render/transition_shader.cpp
    src/render/engine_prepare.cpp
    src/render/engine_cover.cpp
    src/render/engine_handover.cpp
    src/render/engine_lineup.cpp
    src/render/ndi_output.cpp
    src/render/omt_output.cpp
    src/app/ui_laser.cpp
    src/app/ui_streamdeck.cpp
    src/render/sdi_readback.cpp
    src/render/pixel_sampler.cpp
    src/render/stage_sim_view.cpp
    src/render/recorder.cpp
    src/render/dmx_strip.cpp
    src/app/ui_outputs.cpp
    src/app/ui_files.cpp
    src/app/ui_spatial.cpp
    src/app/ui_stage.cpp
    src/app/ui_stage_light.cpp
    src/app/ui_remote_inputs.cpp
    src/app/live_controls.cpp
    src/app/look_window.cpp
    src/app/picture_size.cpp
    src/app/slice_view.cpp
    src/app/transition_check.cpp
    src/app/transition_window.cpp
    src/app/visual_tools.cpp
    ${NYREXVJ_GENERATED_DIR}/transition_stills.cpp
    ${NYREXVJ_GENERATED_DIR}/transition_still_names.cpp
    src/app/ui_pixelmap.cpp
    src/app/ui_stagesim.cpp
    src/app/ui_stagetool.cpp
    src/app/ui_djshow.cpp
    src/app/ui_offline.cpp
    src/app/offline_controls.cpp
    src/app/offline_sound.cpp
    src/app/offline_system.cpp
    src/app/collab_system.cpp
    src/app/ui_collab.cpp
    src/app/ui_link_bridge.cpp
    src/app/ui_sync.cpp

    src/app/target_writer.cpp
    src/app/timeline_blocks.cpp
    src/app/timeline_uitest.cpp
    src/app/ui_timeline.cpp
    src/app/ui_manual.cpp
    src/app/ui_scene_look.cpp
    src/render/scene_pictures_engine.cpp
    src/render/scene_player.cpp
    src/render/scene_post.cpp
    src/render/scene_renderer.cpp
    src/render/scene_shaders.cpp
    src/render/scene_shadows.cpp
    src/render/scene_targets.cpp
    src/render/scene_texts.cpp
    src/render/media_player.cpp
    src/render/video_gpu.cpp
    src/render/gl_dx_interop.cpp
    src/render/shader_playground.cpp
    src/render/live_input.cpp
    src/render/stb_impl.cpp
)

if(WIN32)
    list(APPEND NYREXVJ_APP_SOURCES src/render/spout_output_win.cpp src/render/spout_input_win.cpp)
    set(NYREXVJ_ICON_PATH "${CMAKE_SOURCE_DIR}/resources/nyrexvj.ico")
    configure_file(resources/nyrexvj.rc.in ${CMAKE_BINARY_DIR}/nyrexvj.rc @ONLY)
    list(APPEND NYREXVJ_APP_SOURCES ${CMAKE_BINARY_DIR}/nyrexvj.rc)
    if(MSVC)
        list(APPEND NYREXVJ_APP_SOURCES resources/nyrexvj.manifest)
    endif()
elseif(APPLE AND NYREXVJ_SYPHON)
    list(APPEND NYREXVJ_APP_SOURCES src/render/spout_output_mac.mm src/render/spout_input_mac.mm)
    set_source_files_properties(src/render/spout_output_mac.mm src/render/spout_input_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    list(APPEND NYREXVJ_APP_SOURCES src/render/spout_output_other.cpp src/render/spout_input_other.cpp)
endif()

add_executable(NyrexVJ ${NYREXVJ_APP_SOURCES})
if(NYREXVJ_IMGUI_TEST_ENGINE_HOOKS)
    target_compile_definitions(NyrexVJ PRIVATE NYREXVJ_ID_AUDIT_LABELS)
endif()

target_include_directories(NyrexVJ PRIVATE src third_party/stb)
target_link_libraries(NyrexVJ PRIVATE nvj_core glad imgui glfw)
if(WIN32)
    target_link_libraries(NyrexVJ PRIVATE spout_gl)
endif()
if(APPLE)
    if(NYREXVJ_SYPHON)
        target_link_libraries(NyrexVJ PRIVATE nyrexvj_syphon)
    endif()
    target_link_libraries(NyrexVJ PRIVATE "-framework OpenGL")
endif()
target_compile_definitions(NyrexVJ PRIVATE GLFW_INCLUDE_NONE)

add_library(nyrexvj_link_bridge_adapter MODULE plugins/link-bridge-adapter/link_bridge_adapter.c)
target_include_directories(nyrexvj_link_bridge_adapter PRIVATE plugins/link-bridge-adapter plugins/include)
set_target_properties(nyrexvj_link_bridge_adapter PROPERTIES PREFIX "" OUTPUT_NAME nyrexvj_link_bridge C_STANDARD 99 C_VISIBILITY_PRESET hidden LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/plugins/nyrexvj-link-bridge>" RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/plugins/nyrexvj-link-bridge>")
if(WIN32)
    target_link_libraries(nyrexvj_link_bridge_adapter PRIVATE ws2_32)
else()
    target_link_libraries(nyrexvj_link_bridge_adapter PRIVATE Threads::Threads m)
endif()
add_custom_command(TARGET nyrexvj_link_bridge_adapter POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugins/link-bridge-adapter/plugin.json $<TARGET_FILE_DIR:nyrexvj_link_bridge_adapter>/plugin.json)
set(NYREXVJ_LINK_ADAPTER_BLOB ${CMAKE_BINARY_DIR}/generated/link_adapter_blob.cpp)
add_custom_command(OUTPUT ${NYREXVJ_LINK_ADAPTER_BLOB}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/generated
    COMMAND ${CMAKE_COMMAND} -DINPUT=$<TARGET_FILE:nyrexvj_link_bridge_adapter> -DMANIFEST=${CMAKE_SOURCE_DIR}/plugins/link-bridge-adapter/plugin.json -DOUTPUT=${NYREXVJ_LINK_ADAPTER_BLOB} -P ${CMAKE_SOURCE_DIR}/cmake/embed_link_adapter.cmake
    DEPENDS nyrexvj_link_bridge_adapter ${CMAKE_SOURCE_DIR}/plugins/link-bridge-adapter/plugin.json ${CMAKE_SOURCE_DIR}/cmake/embed_link_adapter.cmake
    VERBATIM)
target_sources(NyrexVJ PRIVATE ${NYREXVJ_LINK_ADAPTER_BLOB})

if(MSVC)
    target_compile_options(NyrexVJ PRIVATE /W3 /utf-8)
    target_compile_options(nvj_core PRIVATE /W3 /utf-8)
    target_link_options(NyrexVJ PRIVATE "$<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS;/ENTRY:mainCRTStartup;/MAP:$<TARGET_FILE_DIR:NyrexVJ>/NyrexVJ.map>")
else()
    target_compile_options(NyrexVJ PRIVATE -Wall -Wextra)
    target_compile_options(nvj_core PRIVATE -Wall -Wextra)
endif()

if(NYREXVJ_BUILD_TESTS)
    enable_testing()
    add_executable(nvj_tests tests/tests.cpp)
    target_link_libraries(nvj_tests PRIVATE nvj_core)
    add_test(NAME nvj_tests COMMAND nvj_tests)
    add_test(NAME nvj_imgui_tab_patch COMMAND ${CMAKE_COMMAND} -DFILE=${imgui_SOURCE_DIR}/imgui_widgets.cpp -P ${CMAKE_SOURCE_DIR}/tests/check_imgui_patch.cmake)
    add_executable(nvj_live_tests tests/test_live.cpp)
    target_link_libraries(nvj_live_tests PRIVATE nvj_core)
    target_include_directories(nvj_live_tests PRIVATE tests)
    add_test(NAME nvj_live_tests COMMAND nvj_live_tests)
    add_executable(nvj_live_sound_tests tests/test_live_sound.cpp)
    target_link_libraries(nvj_live_sound_tests PRIVATE nvj_core)
    target_include_directories(nvj_live_sound_tests PRIVATE tests)
    if(NYREXVJ_HAVE_FFMPEG)
        target_compile_definitions(nvj_live_sound_tests PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_live_sound_tests SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
    endif()
    add_test(NAME nvj_live_sound_tests COMMAND nvj_live_sound_tests)
    add_executable(nvj_playhead_tests tests/test_playhead.cpp)
    target_link_libraries(nvj_playhead_tests PRIVATE nvj_core)
    target_include_directories(nvj_playhead_tests PRIVATE tests)
    add_test(NAME nvj_playhead_tests COMMAND nvj_playhead_tests)
    add_executable(nvj_audio_tests tests/test_audio.cpp)
    target_link_libraries(nvj_audio_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_tests PRIVATE tests)
    add_test(NAME nvj_audio_tests COMMAND nvj_audio_tests)
    add_executable(nvj_audio_hub_tests tests/test_audio_hub.cpp)
    target_link_libraries(nvj_audio_hub_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_hub_tests PRIVATE tests)
    add_test(NAME nvj_audio_hub_tests COMMAND nvj_audio_hub_tests)
    add_executable(nvj_audio_events_tests tests/test_audio_events.cpp)
    target_link_libraries(nvj_audio_events_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_events_tests PRIVATE tests)
    add_test(NAME nvj_audio_events_tests COMMAND nvj_audio_events_tests)
    add_executable(nvj_audio_stereo_tests tests/test_audio_stereo.cpp)
    target_link_libraries(nvj_audio_stereo_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_stereo_tests PRIVATE tests)
    add_test(NAME nvj_audio_stereo_tests COMMAND nvj_audio_stereo_tests)

    add_executable(nvj_audio_tracker_tests tests/test_audio_tracker.cpp)
    target_link_libraries(nvj_audio_tracker_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_tracker_tests PRIVATE tests)
    add_test(NAME nvj_audio_tracker_tests COMMAND nvj_audio_tracker_tests)
    add_executable(nvj_control_tests tests/test_control.cpp)
    target_link_libraries(nvj_control_tests PRIVATE nvj_core)
    target_include_directories(nvj_control_tests PRIVATE tests)
    add_test(NAME nvj_control_tests COMMAND nvj_control_tests)
    add_executable(nvj_scene3d_tests tests/test_scene3d.cpp)
    target_link_libraries(nvj_scene3d_tests PRIVATE nvj_core)
    target_include_directories(nvj_scene3d_tests PRIVATE tests)
    target_include_directories(nvj_scene3d_tests SYSTEM PRIVATE third_party/stb)
    target_compile_definitions(nvj_scene3d_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_scene3d_tests COMMAND nvj_scene3d_tests)
    add_executable(nvj_creator_tests tests/test_creator.cpp)
    target_link_libraries(nvj_creator_tests PRIVATE nvj_core)
    target_include_directories(nvj_creator_tests PRIVATE tests)
    target_compile_definitions(nvj_creator_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_creator_tests COMMAND nvj_creator_tests)
    add_executable(nvj_alpha3d_tests tests/test_alpha3d.cpp)
    target_link_libraries(nvj_alpha3d_tests PRIVATE nvj_core)
    target_include_directories(nvj_alpha3d_tests PRIVATE tests)
    target_compile_definitions(nvj_alpha3d_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_alpha3d_tests COMMAND nvj_alpha3d_tests)
    add_executable(nvj_translucent_order_tests tests/test_translucent_order.cpp)
    target_link_libraries(nvj_translucent_order_tests PRIVATE nvj_core)
    target_include_directories(nvj_translucent_order_tests PRIVATE tests)
    add_test(NAME nvj_translucent_order_tests COMMAND nvj_translucent_order_tests)
    add_executable(nvj_matbind_tests tests/test_matbind.cpp)
    target_link_libraries(nvj_matbind_tests PRIVATE nvj_core)
    target_include_directories(nvj_matbind_tests PRIVATE tests)
    add_test(NAME nvj_matbind_tests COMMAND nvj_matbind_tests)
    add_executable(nvj_vcam_tests tests/test_vcam.cpp)
    target_link_libraries(nvj_vcam_tests PRIVATE nvj_core)
    target_include_directories(nvj_vcam_tests PRIVATE tests)
    add_test(NAME nvj_vcam_tests COMMAND nvj_vcam_tests)
    add_executable(nvj_world_tests tests/test_world.cpp)
    target_link_libraries(nvj_world_tests PRIVATE nvj_core)
    target_include_directories(nvj_world_tests PRIVATE tests)
    target_compile_definitions(nvj_world_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_world_tests COMMAND nvj_world_tests)
    add_executable(nvj_material_tests tests/test_material.cpp)
    target_link_libraries(nvj_material_tests PRIVATE nvj_core)
    target_include_directories(nvj_material_tests PRIVATE tests)
    add_test(NAME nvj_material_tests COMMAND nvj_material_tests)
    add_executable(nvj_scene_look_tests tests/test_scene_look.cpp)
    target_link_libraries(nvj_scene_look_tests PRIVATE nvj_core)
    target_include_directories(nvj_scene_look_tests PRIVATE tests)
    add_test(NAME nvj_scene_look_tests COMMAND nvj_scene_look_tests)
    add_executable(nvj_text_mesh_tests tests/test_text_mesh.cpp)
    target_link_libraries(nvj_text_mesh_tests PRIVATE nvj_core)
    target_include_directories(nvj_text_mesh_tests PRIVATE tests)
    target_compile_definitions(nvj_text_mesh_tests PRIVATE NVJ_TEST_FONT_DIR="${imgui_SOURCE_DIR}/misc/fonts")
    add_test(NAME nvj_text_mesh_tests COMMAND nvj_text_mesh_tests)

    add_executable(nvj_geometry_tests tests/test_geometry.cpp)
    target_link_libraries(nvj_geometry_tests PRIVATE nvj_core)
    target_include_directories(nvj_geometry_tests PRIVATE tests)
    target_compile_definitions(nvj_geometry_tests PRIVATE NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_geometry_tests COMMAND nvj_geometry_tests)
    add_executable(nvj_event_tests tests/test_events.cpp)
    target_link_libraries(nvj_event_tests PRIVATE nvj_core)
    target_include_directories(nvj_event_tests PRIVATE tests)
    add_test(NAME nvj_event_tests COMMAND nvj_event_tests)
    add_executable(nvj_pixelmap_tests tests/test_pixelmap.cpp)
    target_link_libraries(nvj_pixelmap_tests PRIVATE nvj_core)
    target_include_directories(nvj_pixelmap_tests PRIVATE tests)
    add_test(NAME nvj_pixelmap_tests COMMAND nvj_pixelmap_tests)
    add_executable(nvj_stagesim_tests tests/test_stagesim.cpp)
    target_link_libraries(nvj_stagesim_tests PRIVATE nvj_core)
    target_include_directories(nvj_stagesim_tests PRIVATE tests)
    add_test(NAME nvj_stagesim_tests COMMAND nvj_stagesim_tests)
    add_executable(nvj_stagetool_tests tests/test_stagetool.cpp)
    target_link_libraries(nvj_stagetool_tests PRIVATE nvj_core)
    target_include_directories(nvj_stagetool_tests PRIVATE tests)
    add_test(NAME nvj_stagetool_tests COMMAND nvj_stagetool_tests)
    add_executable(nvj_djshow_tests tests/test_djshow.cpp)
    target_link_libraries(nvj_djshow_tests PRIVATE nvj_core)
    target_include_directories(nvj_djshow_tests PRIVATE tests)
    add_test(NAME nvj_djshow_tests COMMAND nvj_djshow_tests)
    add_executable(nvj_deck_handover_tests tests/test_deck_handover.cpp)
    target_link_libraries(nvj_deck_handover_tests PRIVATE nvj_core)
    target_include_directories(nvj_deck_handover_tests PRIVATE tests)
    add_test(NAME nvj_deck_handover_tests COMMAND nvj_deck_handover_tests)
    add_executable(nvj_lineup_tests tests/test_lineup.cpp)
    target_link_libraries(nvj_lineup_tests PRIVATE nvj_core)
    target_include_directories(nvj_lineup_tests PRIVATE tests)
    add_test(NAME nvj_lineup_tests COMMAND nvj_lineup_tests)
    add_executable(nvj_offline_tests tests/test_offline.cpp)
    target_link_libraries(nvj_offline_tests PRIVATE nvj_core)
    target_include_directories(nvj_offline_tests PRIVATE tests)
    add_test(NAME nvj_offline_tests COMMAND nvj_offline_tests)
    add_executable(nvj_collab_tests tests/test_collab.cpp)
    target_link_libraries(nvj_collab_tests PRIVATE nvj_core)
    target_include_directories(nvj_collab_tests PRIVATE tests)
    add_test(NAME nvj_collab_tests COMMAND nvj_collab_tests)
    add_executable(nvj_collab_bridge_tests tests/test_collab_bridge.cpp)
    target_link_libraries(nvj_collab_bridge_tests PRIVATE nvj_core)
    target_include_directories(nvj_collab_bridge_tests PRIVATE tests)
    add_test(NAME nvj_collab_bridge_tests COMMAND nvj_collab_bridge_tests)
    add_executable(nvj_collab_net_tests tests/test_collab_net.cpp)
    target_link_libraries(nvj_collab_net_tests PRIVATE nvj_core)
    target_include_directories(nvj_collab_net_tests PRIVATE tests)
    add_test(NAME nvj_collab_net_tests COMMAND nvj_collab_net_tests)
    add_executable(nvj_tunnel_tests tests/test_tunnel.cpp)
    target_link_libraries(nvj_tunnel_tests PRIVATE nvj_core)
    target_include_directories(nvj_tunnel_tests PRIVATE tests)
    add_test(NAME nvj_tunnel_tests COMMAND nvj_tunnel_tests)
    add_executable(nvj_link_bridge_setup_tests tests/test_link_bridge_setup.cpp)
    target_link_libraries(nvj_link_bridge_setup_tests PRIVATE nvj_core)
    target_include_directories(nvj_link_bridge_setup_tests PRIVATE tests)
    add_test(NAME nvj_link_bridge_setup_tests COMMAND nvj_link_bridge_setup_tests)
    add_executable(nvj_collab_security_tests tests/test_collab_security.cpp)
    target_link_libraries(nvj_collab_security_tests PRIVATE nvj_core)
    target_include_directories(nvj_collab_security_tests PRIVATE tests)
    add_test(NAME nvj_collab_security_tests COMMAND nvj_collab_security_tests)
    add_executable(nvj_redact_report_tests tests/test_redact_reports.cpp)
    target_link_libraries(nvj_redact_report_tests PRIVATE nvj_core)
    target_include_directories(nvj_redact_report_tests PRIVATE tests)
    target_compile_definitions(nvj_redact_report_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_redact_report_tests COMMAND nvj_redact_report_tests)
    add_executable(nvj_redact_tests tests/test_redact.cpp)
    target_link_libraries(nvj_redact_tests PRIVATE nvj_core)
    target_include_directories(nvj_redact_tests PRIVATE tests)
    add_test(NAME nvj_redact_tests COMMAND nvj_redact_tests)
    add_executable(nvj_collab_serve tests/collab_serve.cpp)
    target_link_libraries(nvj_collab_serve PRIVATE nvj_core)
    target_include_directories(nvj_collab_serve PRIVATE tests)
    add_executable(nvj_i18n_tests tests/test_i18n.cpp)
    target_link_libraries(nvj_i18n_tests PRIVATE nvj_core)
    target_include_directories(nvj_i18n_tests PRIVATE tests)
    target_compile_definitions(nvj_i18n_tests PRIVATE NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_i18n_tests COMMAND nvj_i18n_tests)
    set(NYREXVJ_UNREAL_CORE_DIR ${CMAKE_SOURCE_DIR}/integrations/unreal/NyrexVJ/Source/NyrexVJ/Private)
    add_library(nvj_unreal_core STATIC ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexOsc.cpp ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexState.cpp ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexLink.cpp ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexContract.cpp ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexSession.cpp)
    set_target_properties(nvj_unreal_core PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_include_directories(nvj_unreal_core PUBLIC ${NYREXVJ_UNREAL_CORE_DIR})
    add_executable(nvj_unreal_core_tests tests/test_unreal_core.cpp)
    target_link_libraries(nvj_unreal_core_tests PRIVATE nvj_core nvj_unreal_core)
    target_include_directories(nvj_unreal_core_tests PRIVATE tests)
    add_test(NAME nvj_unreal_core_tests COMMAND nvj_unreal_core_tests)
    add_executable(nvj_unreal_link_tests tests/test_unreal_link.cpp)
    target_link_libraries(nvj_unreal_link_tests PRIVATE nvj_core nvj_unreal_core)
    target_include_directories(nvj_unreal_link_tests PRIVATE tests)
    add_test(NAME nvj_unreal_link_tests COMMAND nvj_unreal_link_tests)
    add_executable(nvj_unreal_session_tests tests/test_unreal_session.cpp)
    target_link_libraries(nvj_unreal_session_tests PRIVATE nvj_core nvj_unreal_core)
    target_include_directories(nvj_unreal_session_tests PRIVATE tests)
    add_test(NAME nvj_unreal_session_tests COMMAND nvj_unreal_session_tests)
    add_executable(nvj_media_tests tests/test_media.cpp)
    target_link_libraries(nvj_media_tests PRIVATE nvj_core)
    target_include_directories(nvj_media_tests PRIVATE tests)
    target_compile_definitions(nvj_media_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    if(NYREXVJ_HAVE_FFMPEG)
        target_compile_definitions(nvj_media_tests PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_media_tests SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
    endif()
    add_test(NAME nvj_media_tests COMMAND nvj_media_tests)
    add_executable(nvj_hdr_meta_tests tests/test_hdr_meta.cpp)
    target_link_libraries(nvj_hdr_meta_tests PRIVATE nvj_core)
    target_include_directories(nvj_hdr_meta_tests PRIVATE tests)
    target_compile_definitions(nvj_hdr_meta_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_hdr_meta_tests COMMAND nvj_hdr_meta_tests)
    add_executable(nvj_zero_copy_tests tests/test_zero_copy.cpp)
    target_link_libraries(nvj_zero_copy_tests PRIVATE nvj_core)
    target_include_directories(nvj_zero_copy_tests PRIVATE tests)
    target_compile_definitions(nvj_zero_copy_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_zero_copy_tests COMMAND nvj_zero_copy_tests)
    add_executable(nvj_media_path_tests tests/test_media_path.cpp)
    target_link_libraries(nvj_media_path_tests PRIVATE nvj_core)
    target_include_directories(nvj_media_path_tests PRIVATE tests)
    target_compile_definitions(nvj_media_path_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    if(NYREXVJ_HAVE_FFMPEG)
        target_compile_definitions(nvj_media_path_tests PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_media_path_tests SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
    endif()
    add_test(NAME nvj_media_path_tests COMMAND nvj_media_path_tests)
    add_executable(nvj_convert_tests tests/test_convert.cpp)
    target_link_libraries(nvj_convert_tests PRIVATE nvj_core)
    target_include_directories(nvj_convert_tests PRIVATE tests)
    target_compile_definitions(nvj_convert_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_convert_tests COMMAND nvj_convert_tests)
    add_executable(nvj_output_tests tests/test_outputs.cpp)
    target_link_libraries(nvj_output_tests PRIVATE nvj_core)
    target_include_directories(nvj_output_tests PRIVATE tests)
    add_test(NAME nvj_output_tests COMMAND nvj_output_tests)
    add_executable(nvj_gpu_health_tests tests/test_gpu_health.cpp src/render/gpu_health.cpp)
    target_link_libraries(nvj_gpu_health_tests PRIVATE nvj_core glad glfw)
    target_include_directories(nvj_gpu_health_tests PRIVATE tests src)
    target_compile_definitions(nvj_gpu_health_tests PRIVATE GLFW_INCLUDE_NONE)
    add_test(NAME nvj_gpu_health_tests COMMAND nvj_gpu_health_tests)
    add_executable(nvj_beat_clock_tests tests/test_beat_clock.cpp)
    target_link_libraries(nvj_beat_clock_tests PRIVATE nvj_core)
    target_include_directories(nvj_beat_clock_tests PRIVATE tests)
    add_test(NAME nvj_beat_clock_tests COMMAND nvj_beat_clock_tests)
    add_executable(nvj_netsync_tests tests/test_netsync.cpp)
    target_link_libraries(nvj_netsync_tests PRIVATE nvj_core)
    target_include_directories(nvj_netsync_tests PRIVATE tests)
    add_test(NAME nvj_netsync_tests COMMAND nvj_netsync_tests)
    add_executable(nvj_netsync_drift_tests tests/test_netsync_drift.cpp)
    target_link_libraries(nvj_netsync_drift_tests PRIVATE nvj_core)
    target_include_directories(nvj_netsync_drift_tests PRIVATE tests)
    add_test(NAME nvj_netsync_drift_tests COMMAND nvj_netsync_drift_tests)
    add_executable(nvj_release_tests tests/test_release.cpp)
    target_link_libraries(nvj_release_tests PRIVATE nvj_core)
    target_include_directories(nvj_release_tests PRIVATE tests)
    add_test(NAME nvj_release_tests COMMAND nvj_release_tests)
    add_executable(nvj_compat_tests tests/test_compat.cpp)
    target_link_libraries(nvj_compat_tests PRIVATE nvj_core)
    target_include_directories(nvj_compat_tests PRIVATE tests)
    target_compile_definitions(nvj_compat_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_compat_tests COMMAND nvj_compat_tests)

    add_executable(nvj_compat_formats_tests tests/test_compat_formats.cpp)
    target_link_libraries(nvj_compat_formats_tests PRIVATE nvj_core)
    target_include_directories(nvj_compat_formats_tests PRIVATE tests)
    target_compile_definitions(nvj_compat_formats_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_compat_formats_tests COMMAND nvj_compat_formats_tests)

    add_executable(nvj_atomic_write_tests tests/test_atomic_write.cpp)
    target_link_libraries(nvj_atomic_write_tests PRIVATE nvj_core)
    target_include_directories(nvj_atomic_write_tests PRIVATE tests)
    add_test(NAME nvj_atomic_write_tests COMMAND nvj_atomic_write_tests)
    add_executable(nvj_interface_tests tests/test_interface.cpp)
    target_link_libraries(nvj_interface_tests PRIVATE nvj_core)
    target_include_directories(nvj_interface_tests PRIVATE tests)
    add_test(NAME nvj_interface_tests COMMAND nvj_interface_tests)
    add_executable(nvj_settings_index_tests tests/test_settings_index.cpp src/app/settings_index.cpp src/app/settings_reset.cpp)
    target_link_libraries(nvj_settings_index_tests PRIVATE nvj_core)
    target_include_directories(nvj_settings_index_tests PRIVATE tests)
    add_test(NAME nvj_settings_index_tests COMMAND nvj_settings_index_tests)
    add_executable(nvj_shortcut_key_tests tests/test_shortcut_keys.cpp src/app/shortcut_keys.cpp src/render/output_keys.cpp)
    target_link_libraries(nvj_shortcut_key_tests PRIVATE nvj_core imgui glfw)
    target_include_directories(nvj_shortcut_key_tests PRIVATE tests)
    add_test(NAME nvj_shortcut_key_tests COMMAND nvj_shortcut_key_tests)
    add_executable(nvj_theme_tests tests/test_theme.cpp src/app/theme.cpp)
    target_link_libraries(nvj_theme_tests PRIVATE nvj_core imgui)
    target_include_directories(nvj_theme_tests PRIVATE tests)
    add_test(NAME nvj_theme_tests COMMAND nvj_theme_tests)
    add_executable(nvj_ui_scale_tests tests/test_ui_scale.cpp)
    target_link_libraries(nvj_ui_scale_tests PRIVATE nvj_core)
    target_include_directories(nvj_ui_scale_tests PRIVATE tests)
    add_test(NAME nvj_ui_scale_tests COMMAND nvj_ui_scale_tests)
    add_executable(nvj_id_audit_tests tests/test_id_audit.cpp)
    target_link_libraries(nvj_id_audit_tests PRIVATE nvj_core imgui)
    target_include_directories(nvj_id_audit_tests PRIVATE tests)
    add_test(NAME nvj_id_audit_tests COMMAND nvj_id_audit_tests)
    add_executable(nvj_canvas_tests tests/test_canvas.cpp src/app/graph_canvas.cpp src/app/canvas_tools.cpp src/app/shortcut_keys.cpp)
    target_link_libraries(nvj_canvas_tests PRIVATE nvj_core imgui)
    target_include_directories(nvj_canvas_tests PRIVATE tests)
    add_test(NAME nvj_canvas_tests COMMAND nvj_canvas_tests)
    add_executable(nvj_failover_tests tests/test_failover.cpp)
    target_link_libraries(nvj_failover_tests PRIVATE nvj_core)
    target_include_directories(nvj_failover_tests PRIVATE tests)
    add_test(NAME nvj_failover_tests COMMAND nvj_failover_tests)
    add_executable(nvj_netsync_show_tests tests/test_netsync_show.cpp)
    target_link_libraries(nvj_netsync_show_tests PRIVATE nvj_core)
    target_include_directories(nvj_netsync_show_tests PRIVATE tests)
    add_test(NAME nvj_netsync_show_tests COMMAND nvj_netsync_show_tests)
    add_executable(nvj_netsync_transport_tests tests/test_netsync_transport.cpp)
    target_link_libraries(nvj_netsync_transport_tests PRIVATE nvj_core)
    target_include_directories(nvj_netsync_transport_tests PRIVATE tests)
    add_test(NAME nvj_netsync_transport_tests COMMAND nvj_netsync_transport_tests)
    add_executable(nvj_timecode_tests tests/test_timecode.cpp)
    target_link_libraries(nvj_timecode_tests PRIVATE nvj_core)
    target_include_directories(nvj_timecode_tests PRIVATE tests)
    add_test(NAME nvj_timecode_tests COMMAND nvj_timecode_tests)
    add_executable(nvj_frame_lock_tests tests/test_frame_lock.cpp)
    target_link_libraries(nvj_frame_lock_tests PRIVATE nvj_core)
    target_include_directories(nvj_frame_lock_tests PRIVATE tests)
    add_test(NAME nvj_frame_lock_tests COMMAND nvj_frame_lock_tests)
    add_executable(nvj_frame_pacing_tests tests/test_frame_pacing.cpp)
    target_link_libraries(nvj_frame_pacing_tests PRIVATE nvj_core)
    target_include_directories(nvj_frame_pacing_tests PRIVATE tests)
    add_test(NAME nvj_frame_pacing_tests COMMAND nvj_frame_pacing_tests)
    add_executable(nvj_modal_pump_tests tests/test_modal_pump.cpp)
    target_include_directories(nvj_modal_pump_tests PRIVATE tests src)
    add_test(NAME nvj_modal_pump_tests COMMAND nvj_modal_pump_tests)
    add_executable(nvj_hardware_sync_tests tests/test_hardware_sync.cpp)
    target_link_libraries(nvj_hardware_sync_tests PRIVATE nvj_core)
    target_include_directories(nvj_hardware_sync_tests PRIVATE tests)
    add_test(NAME nvj_hardware_sync_tests COMMAND nvj_hardware_sync_tests)
    add_executable(nvj_genlock_status_tests tests/test_genlock_status.cpp)
    target_link_libraries(nvj_genlock_status_tests PRIVATE nvj_core)
    target_include_directories(nvj_genlock_status_tests PRIVATE tests)
    add_test(NAME nvj_genlock_status_tests COMMAND nvj_genlock_status_tests)

    add_executable(nvj_mcp_tests tests/test_mcp.cpp)
    target_link_libraries(nvj_mcp_tests PRIVATE nvj_core)
    target_include_directories(nvj_mcp_tests PRIVATE tests)
    add_test(NAME nvj_mcp_tests COMMAND nvj_mcp_tests)
    add_executable(nvj_mdns_tests tests/test_mdns.cpp)
    target_link_libraries(nvj_mdns_tests PRIVATE nvj_core)
    target_include_directories(nvj_mdns_tests PRIVATE tests)
    add_test(NAME nvj_mdns_tests COMMAND nvj_mdns_tests)
    add_executable(nvj_sacn_tests tests/test_sacn.cpp)
    target_link_libraries(nvj_sacn_tests PRIVATE nvj_core)
    target_include_directories(nvj_sacn_tests PRIVATE tests)
    add_test(NAME nvj_sacn_tests COMMAND nvj_sacn_tests)
    add_executable(nvj_effect_presets_tests tests/test_effect_presets.cpp)
    target_link_libraries(nvj_effect_presets_tests PRIVATE nvj_core)
    target_include_directories(nvj_effect_presets_tests PRIVATE tests)
    add_test(NAME nvj_effect_presets_tests COMMAND nvj_effect_presets_tests)
    add_executable(nvj_expression_tests tests/test_expression.cpp)
    target_link_libraries(nvj_expression_tests PRIVATE nvj_core)
    target_include_directories(nvj_expression_tests PRIVATE tests)
    add_test(NAME nvj_expression_tests COMMAND nvj_expression_tests)
    add_executable(nvj_depth_model_tests tests/test_depth_model.cpp)
    target_link_libraries(nvj_depth_model_tests PRIVATE nvj_core)
    target_include_directories(nvj_depth_model_tests PRIVATE tests)
    add_test(NAME nvj_depth_model_tests COMMAND nvj_depth_model_tests)

    add_executable(nvj_ffgl_tests tests/test_ffgl.cpp)
    target_link_libraries(nvj_ffgl_tests PRIVATE nvj_core)
    target_include_directories(nvj_ffgl_tests PRIVATE tests)
    add_test(NAME nvj_ffgl_tests COMMAND nvj_ffgl_tests)
    add_executable(nvj_official_plugins_tests tests/test_official_plugins.cpp)
    target_link_libraries(nvj_official_plugins_tests PRIVATE nvj_core)
    target_include_directories(nvj_official_plugins_tests PRIVATE tests)
    add_test(NAME nvj_official_plugins_tests COMMAND nvj_official_plugins_tests)
    add_executable(nvj_tiff_tests tests/test_tiff.cpp)
    target_link_libraries(nvj_tiff_tests PRIVATE nvj_core)
    target_include_directories(nvj_tiff_tests PRIVATE tests)
    target_compile_definitions(nvj_tiff_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_tiff_tests COMMAND nvj_tiff_tests)
    add_executable(nvj_vst3_tests tests/test_vst3.cpp)
    target_link_libraries(nvj_vst3_tests PRIVATE nvj_core)
    target_include_directories(nvj_vst3_tests PRIVATE tests)
    add_test(NAME nvj_vst3_tests COMMAND nvj_vst3_tests)

    add_executable(nvj_param_animation_tests tests/test_param_animation.cpp)
    target_link_libraries(nvj_param_animation_tests PRIVATE nvj_core)
    target_include_directories(nvj_param_animation_tests PRIVATE tests)
    add_test(NAME nvj_param_animation_tests COMMAND nvj_param_animation_tests)

    add_executable(nvj_clip_clock_tests tests/test_clip_clock.cpp)
    target_link_libraries(nvj_clip_clock_tests PRIVATE nvj_core)
    target_include_directories(nvj_clip_clock_tests PRIVATE tests)
    add_test(NAME nvj_clip_clock_tests COMMAND nvj_clip_clock_tests)
    add_executable(nvj_keyboard_layout_tests tests/test_keyboard_layout.cpp)
    target_link_libraries(nvj_keyboard_layout_tests PRIVATE nvj_core)
    target_include_directories(nvj_keyboard_layout_tests PRIVATE tests)
    add_test(NAME nvj_keyboard_layout_tests COMMAND nvj_keyboard_layout_tests)
    add_executable(nvj_gizmo_tests tests/test_gizmo.cpp)
    target_link_libraries(nvj_gizmo_tests PRIVATE nvj_core)
    target_include_directories(nvj_gizmo_tests PRIVATE tests)
    add_test(NAME nvj_gizmo_tests COMMAND nvj_gizmo_tests)

    add_executable(nvj_swap_group_tests tests/test_swap_group.cpp)
    target_link_libraries(nvj_swap_group_tests PRIVATE nvj_core)
    target_include_directories(nvj_swap_group_tests PRIVATE tests)
    add_test(NAME nvj_swap_group_tests COMMAND nvj_swap_group_tests)
    add_executable(nvj_folder_watch_tests tests/test_folder_watch.cpp)
    target_link_libraries(nvj_folder_watch_tests PRIVATE nvj_core)
    target_include_directories(nvj_folder_watch_tests PRIVATE tests)
    add_test(NAME nvj_folder_watch_tests COMMAND nvj_folder_watch_tests)
    add_executable(nvj_settings_saver_tests tests/test_settings_saver.cpp)
    target_link_libraries(nvj_settings_saver_tests PRIVATE nvj_core)
    target_include_directories(nvj_settings_saver_tests PRIVATE tests)
    add_test(NAME nvj_settings_saver_tests COMMAND nvj_settings_saver_tests)
    add_executable(nvj_damaged_files_tests tests/test_damaged_files.cpp)
    target_link_libraries(nvj_damaged_files_tests PRIVATE nvj_core)
    target_include_directories(nvj_damaged_files_tests PRIVATE tests)
    target_compile_definitions(nvj_damaged_files_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_damaged_files_tests COMMAND nvj_damaged_files_tests)
    add_executable(nvj_job_pool_tests tests/test_job_pool.cpp)
    target_link_libraries(nvj_job_pool_tests PRIVATE nvj_core)
    target_include_directories(nvj_job_pool_tests PRIVATE tests)
    add_test(NAME nvj_job_pool_tests COMMAND nvj_job_pool_tests)
    if(UNIX)
        add_executable(nvj_crash_restart_tests tests/test_crash_restart.cpp)
        target_link_libraries(nvj_crash_restart_tests PRIVATE nvj_core)
        target_include_directories(nvj_crash_restart_tests PRIVATE tests)
        add_test(NAME nvj_crash_restart_tests COMMAND nvj_crash_restart_tests)
    endif()
    add_executable(nvj_frame_sender_tests tests/test_frame_sender.cpp)
    target_link_libraries(nvj_frame_sender_tests PRIVATE nvj_core)
    target_include_directories(nvj_frame_sender_tests PRIVATE tests)
    add_test(NAME nvj_frame_sender_tests COMMAND nvj_frame_sender_tests)
    add_executable(nvj_output_pictures_tests tests/test_output_pictures.cpp src/app/output_pictures.cpp src/render/readback_ring.cpp src/render/stb_impl.cpp)
    target_link_libraries(nvj_output_pictures_tests PRIVATE nvj_core glad)
    target_include_directories(nvj_output_pictures_tests PRIVATE tests)
    target_include_directories(nvj_output_pictures_tests SYSTEM PRIVATE third_party/stb)
    add_test(NAME nvj_output_pictures_tests COMMAND nvj_output_pictures_tests)
    add_executable(nvj_media_manager_system_tests tests/test_media_manager_system.cpp src/app/media_manager_system.cpp)
    target_link_libraries(nvj_media_manager_system_tests PRIVATE nvj_core)
    target_include_directories(nvj_media_manager_system_tests PRIVATE tests)
    add_test(NAME nvj_media_manager_system_tests COMMAND nvj_media_manager_system_tests)
    add_executable(nvj_soak_tests tests/test_soak.cpp)
    target_link_libraries(nvj_soak_tests PRIVATE nvj_core)
    target_include_directories(nvj_soak_tests PRIVATE tests)
    add_test(NAME nvj_soak_tests COMMAND nvj_soak_tests)
    add_executable(nvj_frame_watch_tests tests/test_frame_watch.cpp)
    target_link_libraries(nvj_frame_watch_tests PRIVATE nvj_core)
    target_include_directories(nvj_frame_watch_tests PRIVATE tests)
    add_test(NAME nvj_frame_watch_tests COMMAND nvj_frame_watch_tests)
    add_executable(nvj_live_failure_tests tests/test_live_failures.cpp)
    target_link_libraries(nvj_live_failure_tests PRIVATE nvj_core)
    target_include_directories(nvj_live_failure_tests PRIVATE tests)
    add_test(NAME nvj_live_failure_tests COMMAND nvj_live_failure_tests)
    add_executable(nvj_fade_independence_tests tests/test_fade_independence.cpp)
    target_link_libraries(nvj_fade_independence_tests PRIVATE nvj_core glad)
    target_include_directories(nvj_fade_independence_tests PRIVATE tests)
    add_test(NAME nvj_fade_independence_tests COMMAND nvj_fade_independence_tests)
    add_executable(nvj_utf_tests tests/test_utf.cpp)
    target_link_libraries(nvj_utf_tests PRIVATE nvj_core)
    target_include_directories(nvj_utf_tests PRIVATE tests)
    add_test(NAME nvj_utf_tests COMMAND nvj_utf_tests)
    add_executable(nvj_import_job_tests tests/test_import_job.cpp)
    target_link_libraries(nvj_import_job_tests PRIVATE nvj_core)
    target_include_directories(nvj_import_job_tests PRIVATE tests)
    add_test(NAME nvj_import_job_tests COMMAND nvj_import_job_tests)
    add_executable(nvj_edit_history_tests tests/test_edit_history.cpp)
    target_link_libraries(nvj_edit_history_tests PRIVATE nvj_core)
    target_include_directories(nvj_edit_history_tests PRIVATE tests)
    add_test(NAME nvj_edit_history_tests COMMAND nvj_edit_history_tests)
    add_executable(nvj_edit_clipboard_tests tests/test_edit_clipboard.cpp)
    target_link_libraries(nvj_edit_clipboard_tests PRIVATE nvj_core)
    target_include_directories(nvj_edit_clipboard_tests PRIVATE tests)
    add_test(NAME nvj_edit_clipboard_tests COMMAND nvj_edit_clipboard_tests)
    add_executable(nvj_record_tests tests/test_record.cpp)
    target_link_libraries(nvj_record_tests PRIVATE nvj_core)
    target_include_directories(nvj_record_tests PRIVATE tests)
    if(NYREXVJ_HAVE_FFMPEG)
        target_compile_definitions(nvj_record_tests PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_record_tests SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
    endif()
    add_test(NAME nvj_record_tests COMMAND nvj_record_tests)
    add_executable(nvj_api_tests tests/test_api.cpp)
    target_link_libraries(nvj_api_tests PRIVATE nvj_core)
    target_include_directories(nvj_api_tests PRIVATE tests)
    add_test(NAME nvj_api_tests COMMAND nvj_api_tests)
    add_executable(nvj_ws_tests tests/test_ws.cpp)
    target_link_libraries(nvj_ws_tests PRIVATE nvj_core)
    target_include_directories(nvj_ws_tests PRIVATE tests)
    add_test(NAME nvj_ws_tests COMMAND nvj_ws_tests)
    add_executable(nvj_ws_origin_tests tests/test_ws_origin.cpp)
    target_link_libraries(nvj_ws_origin_tests PRIVATE nvj_core)
    target_include_directories(nvj_ws_origin_tests PRIVATE tests)
    add_test(NAME nvj_ws_origin_tests COMMAND nvj_ws_origin_tests)
    add_executable(nvj_djlink_tests tests/test_djlink.cpp)
    target_link_libraries(nvj_djlink_tests PRIVATE nvj_core)
    target_include_directories(nvj_djlink_tests PRIVATE tests)
    add_test(NAME nvj_djlink_tests COMMAND nvj_djlink_tests)

    add_executable(nvj_stagelinq_tests tests/test_stagelinq.cpp)
    target_link_libraries(nvj_stagelinq_tests PRIVATE nvj_core)
    target_include_directories(nvj_stagelinq_tests PRIVATE tests)
    target_compile_definitions(nvj_stagelinq_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_stagelinq_tests COMMAND nvj_stagelinq_tests)
    add_executable(nvj_link_tests tests/test_link.cpp)
    target_link_libraries(nvj_link_tests PRIVATE nvj_core)
    target_include_directories(nvj_link_tests PRIVATE tests)
    add_test(NAME nvj_link_tests COMMAND nvj_link_tests)
    add_executable(nvj_plugin_sync_tests tests/test_plugin_sync.cpp)
    target_link_libraries(nvj_plugin_sync_tests PRIVATE nvj_core)
    target_include_directories(nvj_plugin_sync_tests PRIVATE tests)
    add_test(NAME nvj_plugin_sync_tests COMMAND nvj_plugin_sync_tests)
    add_executable(nvj_mixxx_tests tests/test_mixxx.cpp)
    target_link_libraries(nvj_mixxx_tests PRIVATE nvj_core)
    target_include_directories(nvj_mixxx_tests PRIVATE tests)
    target_compile_definitions(nvj_mixxx_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_mixxx_tests COMMAND nvj_mixxx_tests)
    find_program(NYREXVJ_NODE node)
    if(NYREXVJ_NODE)
        add_test(NAME nvj_mixxx_bridge_script COMMAND "${NYREXVJ_NODE}" "${CMAKE_SOURCE_DIR}/tests/mixxx/mixxx_sim.js" "${CMAKE_SOURCE_DIR}/integrations/mixxx/NyrexVJ-Bridge-scripts.js" --check "${CMAKE_SOURCE_DIR}/tests/data/mixxx/bridge_session.json")
        add_test(NAME nvj_mixxx_scenarios COMMAND "${NYREXVJ_NODE}" "${CMAKE_SOURCE_DIR}/tests/mixxx/check_scenarios.js" "${CMAKE_SOURCE_DIR}/integrations/mixxx/NyrexVJ-Bridge-scripts.js" "${CMAKE_SOURCE_DIR}/tests/mixxx/scenarios" "${CMAKE_SOURCE_DIR}/tests/data/mixxx")
        add_test(NAME nvj_mixxx_sim_selftest COMMAND "${NYREXVJ_NODE}" "${CMAKE_SOURCE_DIR}/tests/mixxx/sim_selftest.js" "${CMAKE_SOURCE_DIR}/tests/mixxx/mixxx_sim.js" "${CMAKE_SOURCE_DIR}/integrations/mixxx/NyrexVJ-Bridge-scripts.js" "${CMAKE_SOURCE_DIR}/tests/mixxx")
    endif()
    add_executable(nvj_mixxx_e2e_tests tests/test_mixxx_e2e.cpp)
    target_link_libraries(nvj_mixxx_e2e_tests PRIVATE nvj_core)
    target_include_directories(nvj_mixxx_e2e_tests PRIVATE tests)
    target_compile_definitions(nvj_mixxx_e2e_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME nvj_mixxx_e2e_tests COMMAND nvj_mixxx_e2e_tests)
    add_executable(nvj_mixxx_diag_tests tests/test_mixxx_diag.cpp)
    target_link_libraries(nvj_mixxx_diag_tests PRIVATE nvj_core)
    target_include_directories(nvj_mixxx_diag_tests PRIVATE tests)
    add_test(NAME nvj_mixxx_diag_tests COMMAND nvj_mixxx_diag_tests)
    add_executable(nvj_mixxx_real_tests tests/test_mixxx_real.cpp)
    target_link_libraries(nvj_mixxx_real_tests PRIVATE nvj_core)
    target_include_directories(nvj_mixxx_real_tests PRIVATE tests)
    target_compile_definitions(nvj_mixxx_real_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_mixxx_real_tests COMMAND nvj_mixxx_real_tests)
    add_executable(nvj_dj_sync_tests tests/test_dj_sync.cpp)
    target_link_libraries(nvj_dj_sync_tests PRIVATE nvj_core)
    target_include_directories(nvj_dj_sync_tests PRIVATE tests)
    add_test(NAME nvj_dj_sync_tests COMMAND nvj_dj_sync_tests)
    set_tests_properties(nvj_dj_sync_tests PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    add_executable(nvj_midi_clock_tests tests/test_midi_clock.cpp)
    target_link_libraries(nvj_midi_clock_tests PRIVATE nvj_core)
    target_include_directories(nvj_midi_clock_tests PRIVATE tests)
    add_test(NAME nvj_midi_clock_tests COMMAND nvj_midi_clock_tests)
    add_executable(nvj_sync_system_tests tests/test_sync_system.cpp)
    target_link_libraries(nvj_sync_system_tests PRIVATE nvj_core)
    target_include_directories(nvj_sync_system_tests PRIVATE tests)
    add_test(NAME nvj_sync_system_tests COMMAND nvj_sync_system_tests)
    add_executable(nvj_timeline_tests tests/test_timeline.cpp)
    target_link_libraries(nvj_timeline_tests PRIVATE nvj_core)
    target_include_directories(nvj_timeline_tests PRIVATE tests)
    add_test(NAME nvj_timeline_tests COMMAND nvj_timeline_tests)
    add_executable(nvj_timeline_follow_tests tests/test_timeline_follow.cpp)
    target_link_libraries(nvj_timeline_follow_tests PRIVATE nvj_core)
    target_include_directories(nvj_timeline_follow_tests PRIVATE tests)
    add_test(NAME nvj_timeline_follow_tests COMMAND nvj_timeline_follow_tests)
    add_executable(nvj_manual_tests tests/test_manual.cpp)
    target_link_libraries(nvj_manual_tests PRIVATE nvj_core)
    target_include_directories(nvj_manual_tests PRIVATE tests)
    target_compile_definitions(nvj_manual_tests PRIVATE "NVJ_MANUAL_FIXTURES=\"${CMAKE_SOURCE_DIR}/tests/data\"")
    add_test(NAME nvj_manual_tests COMMAND nvj_manual_tests)
    add_executable(nvj_venue_tests tests/test_venues.cpp)
    target_link_libraries(nvj_venue_tests PRIVATE nvj_core)
    target_include_directories(nvj_venue_tests PRIVATE tests)
    add_test(NAME nvj_venue_tests COMMAND nvj_venue_tests)
    add_executable(nvj_spatial_tests tests/test_spatial.cpp)
    target_link_libraries(nvj_spatial_tests PRIVATE nvj_core)
    target_include_directories(nvj_spatial_tests PRIVATE tests)
    add_test(NAME nvj_spatial_tests COMMAND nvj_spatial_tests)
    add_executable(nvj_spatial_depth_tests tests/test_spatial_depth.cpp)
    target_link_libraries(nvj_spatial_depth_tests PRIVATE nvj_core)
    target_include_directories(nvj_spatial_depth_tests PRIVATE tests)
    add_test(NAME nvj_spatial_depth_tests COMMAND nvj_spatial_depth_tests)

    add_executable(nvj_color_tests tests/test_color.cpp)
    target_link_libraries(nvj_color_tests PRIVATE nvj_core)
    target_include_directories(nvj_color_tests PRIVATE tests)
    add_test(NAME nvj_color_tests COMMAND nvj_color_tests)
    add_executable(nvj_color_reference_tests tests/test_color_reference.cpp)
    target_link_libraries(nvj_color_reference_tests PRIVATE nvj_core)
    target_include_directories(nvj_color_reference_tests PRIVATE tests)
    add_test(NAME nvj_color_reference_tests COMMAND nvj_color_reference_tests)
    add_executable(nvj_person_tests tests/test_person.cpp)
    target_link_libraries(nvj_person_tests PRIVATE nvj_core)
    target_include_directories(nvj_person_tests PRIVATE tests)
    add_test(NAME nvj_person_tests COMMAND nvj_person_tests)
    add_executable(nvj_person_model_tests tests/test_person_model.cpp)
    target_link_libraries(nvj_person_model_tests PRIVATE nvj_core)
    target_include_directories(nvj_person_model_tests PRIVATE tests)
    add_test(NAME nvj_person_model_tests COMMAND nvj_person_model_tests)
    add_executable(nvj_flow_tests tests/test_flow.cpp)
    target_link_libraries(nvj_flow_tests PRIVATE nvj_core)
    target_include_directories(nvj_flow_tests PRIVATE tests)
    add_test(NAME nvj_flow_tests COMMAND nvj_flow_tests)
    add_executable(nvj_flow_quality_tests tests/test_flow_quality.cpp)
    target_link_libraries(nvj_flow_quality_tests PRIVATE nvj_core)
    target_include_directories(nvj_flow_quality_tests PRIVATE tests)
    add_test(NAME nvj_flow_quality_tests COMMAND nvj_flow_quality_tests)
    add_executable(nvj_video_measure tests/video_measure.cpp)
    target_link_libraries(nvj_video_measure PRIVATE nvj_core)
    add_test(NAME nvj_video_measure_selftest COMMAND nvj_video_measure --selftest)
    add_executable(nvj_show_tests tests/test_show_package.cpp)
    target_link_libraries(nvj_show_tests PRIVATE nvj_core)
    target_include_directories(nvj_show_tests PRIVATE tests)
    add_test(NAME nvj_show_tests COMMAND nvj_show_tests)
    add_executable(nvj_show_workflow_tests tests/test_show_workflow.cpp)
    target_link_libraries(nvj_show_workflow_tests PRIVATE nvj_core)
    target_include_directories(nvj_show_workflow_tests PRIVATE tests)
    add_test(NAME nvj_show_workflow_tests COMMAND nvj_show_workflow_tests)
    add_executable(nvj_media_manager_tests tests/test_media_manager.cpp)
    target_link_libraries(nvj_media_manager_tests PRIVATE nvj_core)
    target_include_directories(nvj_media_manager_tests PRIVATE tests)
    add_test(NAME nvj_media_manager_tests COMMAND nvj_media_manager_tests)

    add_executable(nvj_dmx_input_tests tests/test_dmx_input.cpp)
    target_link_libraries(nvj_dmx_input_tests PRIVATE nvj_core)
    target_include_directories(nvj_dmx_input_tests PRIVATE tests)
    add_test(NAME nvj_dmx_input_tests COMMAND nvj_dmx_input_tests)

    add_executable(nvj_fixture_edit_tests tests/test_fixture_edit.cpp)
    target_link_libraries(nvj_fixture_edit_tests PRIVATE nvj_core)
    target_include_directories(nvj_fixture_edit_tests PRIVATE tests)
    add_test(NAME nvj_fixture_edit_tests COMMAND nvj_fixture_edit_tests)

    add_executable(nvj_slice_layout_tests tests/test_slice_layout.cpp)
    target_link_libraries(nvj_slice_layout_tests PRIVATE nvj_core)
    target_include_directories(nvj_slice_layout_tests PRIVATE tests)
    add_test(NAME nvj_slice_layout_tests COMMAND nvj_slice_layout_tests)

    add_executable(nvj_resoport_tests tests/test_resoport.cpp)
    target_link_libraries(nvj_resoport_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_resoport_tests COMMAND nvj_resoport_tests)

    add_executable(nvj_resoport_pack_tests tests/test_resoport_pack.cpp)
    target_link_libraries(nvj_resoport_pack_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_pack_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_pack_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_resoport_pack_tests COMMAND nvj_resoport_pack_tests)

    if(NOT WIN32)
        add_test(NAME nvj_resoport_inspect_cli COMMAND NyrexVJ --no-update-check --resoport-inspect ${CMAKE_SOURCE_DIR}/tests/data/archive_sample.zip)
        set_tests_properties(nvj_resoport_inspect_cli PROPERTIES ENVIRONMENT "NYREXVJ_DATA_DIR=${CMAKE_BINARY_DIR}/resoport_inspect_cli_data" PASS_REGULAR_EXPRESSION "Container, from the first bytes only: zip.*Listing: complete.*Entries: 4,.*pkg/bin/a.dll  66287 bytes")
        add_test(NAME nvj_resoport_inspect_cli_refused COMMAND NyrexVJ --no-update-check --resoport-inspect ${CMAKE_SOURCE_DIR}/tests/data/archive_traversal.zip)
        set_tests_properties(nvj_resoport_inspect_cli_refused PROPERTIES ENVIRONMENT "NYREXVJ_DATA_DIR=${CMAKE_BINARY_DIR}/resoport_inspect_cli_data" PASS_REGULAR_EXPRESSION "Listing: refused.*traversal.*absolute")
    endif()

    add_executable(nvj_resoport_rollback_tests tests/test_resoport_rollback.cpp)
    target_link_libraries(nvj_resoport_rollback_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_rollback_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_rollback_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_resoport_rollback_tests COMMAND nvj_resoport_rollback_tests)

    add_executable(nvj_resoport_fields_tests tests/test_resoport_fields.cpp)
    target_link_libraries(nvj_resoport_fields_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_fields_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_fields_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_resoport_fields_tests COMMAND nvj_resoport_fields_tests)

    add_executable(nvj_resoport_effects_tests tests/test_resoport_effects.cpp)
    target_link_libraries(nvj_resoport_effects_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_effects_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_effects_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_resoport_effects_tests COMMAND nvj_resoport_effects_tests)

    add_executable(nvj_resoport_automation_tests tests/test_resoport_automation.cpp)
    target_link_libraries(nvj_resoport_automation_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_automation_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_automation_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_resoport_automation_tests COMMAND nvj_resoport_automation_tests)

    add_executable(nvj_resoport_evidence_tests tests/test_resoport_evidence.cpp)
    target_link_libraries(nvj_resoport_evidence_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_evidence_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_evidence_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_resoport_evidence_tests COMMAND nvj_resoport_evidence_tests)

    add_executable(nvj_resoport_check_tests tests/test_resoport_check.cpp)
    target_link_libraries(nvj_resoport_check_tests PRIVATE nvj_core)
    target_include_directories(nvj_resoport_check_tests PRIVATE tests)
    target_compile_definitions(nvj_resoport_check_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data" NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_resoport_check_tests COMMAND nvj_resoport_check_tests)

    if(NOT WIN32)
        add_test(NAME nvj_resoport_check_cli COMMAND NyrexVJ --no-update-check --resoport-check ${CMAKE_SOURCE_DIR}/tests/data/resoport/arena-7.22.4-groups-transform-text.avc --resoport-out ${CMAKE_BINARY_DIR}/resoport_check_cli_out)
        set_tests_properties(nvj_resoport_check_cli PROPERTIES ENVIRONMENT "NYREXVJ_DATA_DIR=${CMAKE_BINARY_DIR}/resoport_check_cli_data" PASS_REGULAR_EXPRESSION "SHA-256: 02fcb23b6a8f13ec[0-9a-f]*.*Composition: 111, 3840 x 2160, 3 decks, 3 layers, 8 clips.*Automation: 2 envelopes, 3 generators.*Conflicts: 0.*Nothing was imported")
        add_test(NAME nvj_resoport_check_cli_refused COMMAND NyrexVJ --no-update-check --resoport-check ${CMAKE_BINARY_DIR}/resoport_check_cli_missing.avc --resoport-out ${CMAKE_BINARY_DIR}/resoport_check_cli_out)
        set_tests_properties(nvj_resoport_check_cli_refused PROPERTIES ENVIRONMENT "NYREXVJ_DATA_DIR=${CMAKE_BINARY_DIR}/resoport_check_cli_data" PASS_REGULAR_EXPRESSION "could not be checked: The file does not exist")
    endif()

    add_executable(nvj_pack_tests tests/test_pack.cpp)
    target_link_libraries(nvj_pack_tests PRIVATE nvj_core)
    target_include_directories(nvj_pack_tests PRIVATE tests)
    add_test(NAME nvj_pack_tests COMMAND nvj_pack_tests)
    add_executable(nvj_effect_catalog_tests tests/test_effect_catalog.cpp)
    target_link_libraries(nvj_effect_catalog_tests PRIVATE nvj_core)
    target_include_directories(nvj_effect_catalog_tests PRIVATE tests)
    target_compile_definitions(nvj_effect_catalog_tests PRIVATE NYREXVJ_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_effect_catalog_tests COMMAND nvj_effect_catalog_tests)
    add_executable(nvj_creative_tests tests/test_creative.cpp)
    target_link_libraries(nvj_creative_tests PRIVATE nvj_core)
    target_include_directories(nvj_creative_tests PRIVATE tests)
    target_compile_definitions(nvj_creative_tests PRIVATE NVJ_TEST_FONT_DIR="${imgui_SOURCE_DIR}/misc/fonts")
    add_test(NAME nvj_creative_tests COMMAND nvj_creative_tests)
    add_executable(nvj_gpuparticles_tests tests/test_gpu_particles.cpp)
    target_link_libraries(nvj_gpuparticles_tests PRIVATE nvj_core)
    target_include_directories(nvj_gpuparticles_tests PRIVATE tests)
    add_test(NAME nvj_gpuparticles_tests COMMAND nvj_gpuparticles_tests)
    add_executable(nvj_gpudiag_tests tests/test_gpu_diag.cpp)
    target_link_libraries(nvj_gpudiag_tests PRIVATE nvj_core)
    target_include_directories(nvj_gpudiag_tests PRIVATE tests)
    add_test(NAME nvj_gpudiag_tests COMMAND nvj_gpudiag_tests)
    add_executable(nvj_routing_tests tests/test_routing.cpp)
    target_link_libraries(nvj_routing_tests PRIVATE nvj_core)
    target_include_directories(nvj_routing_tests PRIVATE tests)
    add_test(NAME nvj_routing_tests COMMAND nvj_routing_tests)
    add_executable(nvj_shaderedit_tests tests/test_shader_editor.cpp)
    target_link_libraries(nvj_shaderedit_tests PRIVATE nvj_core)
    target_include_directories(nvj_shaderedit_tests PRIVATE tests)
    add_test(NAME nvj_shaderedit_tests COMMAND nvj_shaderedit_tests)
    add_executable(nvj_workflow_tests tests/test_workflow.cpp)
    target_link_libraries(nvj_workflow_tests PRIVATE nvj_core)
    target_include_directories(nvj_workflow_tests PRIVATE tests)
    add_test(NAME nvj_workflow_tests COMMAND nvj_workflow_tests)
    add_executable(nvj_transport_tests tests/test_transport.cpp)
    target_link_libraries(nvj_transport_tests PRIVATE nvj_core)
    target_include_directories(nvj_transport_tests PRIVATE tests)
    add_test(NAME nvj_transport_tests COMMAND nvj_transport_tests)
    add_executable(nvj_mixer_tests tests/test_mixer.cpp)
    target_link_libraries(nvj_mixer_tests PRIVATE nvj_core)
    target_include_directories(nvj_mixer_tests PRIVATE tests)
    add_test(NAME nvj_mixer_tests COMMAND nvj_mixer_tests)
    add_executable(nvj_layer_controls_tests tests/test_layer_controls.cpp)
    target_link_libraries(nvj_layer_controls_tests PRIVATE nvj_core)
    target_include_directories(nvj_layer_controls_tests PRIVATE tests)
    add_test(NAME nvj_layer_controls_tests COMMAND nvj_layer_controls_tests)
    add_executable(nvj_transform_tests tests/test_transform.cpp)
    target_link_libraries(nvj_transform_tests PRIVATE nvj_core)
    target_include_directories(nvj_transform_tests PRIVATE tests)
    add_test(NAME nvj_transform_tests COMMAND nvj_transform_tests)
    add_executable(nvj_knob_tests tests/test_knobs.cpp)
    target_link_libraries(nvj_knob_tests PRIVATE nvj_core)
    target_include_directories(nvj_knob_tests PRIVATE tests)
    add_test(NAME nvj_knob_tests COMMAND nvj_knob_tests)
    add_executable(nvj_clip_audio_tests tests/test_clip_audio.cpp)
    target_link_libraries(nvj_clip_audio_tests PRIVATE nvj_core)
    target_include_directories(nvj_clip_audio_tests PRIVATE tests)
    target_compile_definitions(nvj_clip_audio_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_clip_audio_tests COMMAND nvj_clip_audio_tests)

    add_executable(nvj_clip_output_tests tests/test_clip_output.cpp)
    target_link_libraries(nvj_clip_output_tests PRIVATE nvj_core)
    target_include_directories(nvj_clip_output_tests PRIVATE tests)
    add_test(NAME nvj_clip_output_tests COMMAND nvj_clip_output_tests)
    add_executable(nvj_audio_routing_tests tests/test_audio_routing.cpp)
    target_link_libraries(nvj_audio_routing_tests PRIVATE nvj_core)
    target_include_directories(nvj_audio_routing_tests PRIVATE tests)
    add_test(NAME nvj_audio_routing_tests COMMAND nvj_audio_routing_tests)

    add_executable(nvj_clip_audio_fx_tests tests/test_clip_audio_fx.cpp)
    target_link_libraries(nvj_clip_audio_fx_tests PRIVATE nvj_core)
    target_include_directories(nvj_clip_audio_fx_tests PRIVATE tests)
    target_compile_definitions(nvj_clip_audio_fx_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_clip_audio_fx_tests COMMAND nvj_clip_audio_fx_tests)
    add_executable(nvj_clip_audio_control_tests tests/test_clip_audio_control.cpp)
    target_link_libraries(nvj_clip_audio_control_tests PRIVATE nvj_core)
    target_include_directories(nvj_clip_audio_control_tests PRIVATE tests)
    target_compile_definitions(nvj_clip_audio_control_tests PRIVATE NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME nvj_clip_audio_control_tests COMMAND nvj_clip_audio_control_tests)
    add_executable(nvj_node_tests tests/test_nodes.cpp)
    target_link_libraries(nvj_node_tests PRIVATE nvj_core)
    target_include_directories(nvj_node_tests PRIVATE tests)
    target_compile_definitions(nvj_node_tests PRIVATE NYREXVJ_DOCS="${CMAKE_SOURCE_DIR}/docs")
    add_test(NAME nvj_node_tests COMMAND nvj_node_tests)
    add_executable(nvj_node_input_tests tests/test_node_inputs.cpp)
    target_link_libraries(nvj_node_input_tests PRIVATE nvj_core)
    target_include_directories(nvj_node_input_tests PRIVATE tests)
    add_test(NAME nvj_node_input_tests COMMAND nvj_node_input_tests)
    add_executable(nvj_graph_bypass_tests tests/test_graph_bypass.cpp)
    target_link_libraries(nvj_graph_bypass_tests PRIVATE nvj_core)
    target_include_directories(nvj_graph_bypass_tests PRIVATE tests)
    add_test(NAME nvj_graph_bypass_tests COMMAND nvj_graph_bypass_tests)
    add_executable(nvj_graph_workspace_tests tests/test_graph_workspace.cpp)
    target_link_libraries(nvj_graph_workspace_tests PRIVATE nvj_core)
    target_include_directories(nvj_graph_workspace_tests PRIVATE tests)
    add_test(NAME nvj_graph_workspace_tests COMMAND nvj_graph_workspace_tests)
    add_executable(nvj_laser_tests tests/test_laser.cpp)
    target_link_libraries(nvj_laser_tests PRIVATE nvj_core)
    target_include_directories(nvj_laser_tests PRIVATE tests)
    add_test(NAME nvj_laser_tests COMMAND nvj_laser_tests)
    add_executable(nvj_streamdeck_tests tests/test_streamdeck.cpp)
    target_link_libraries(nvj_streamdeck_tests PRIVATE nvj_core)
    target_include_directories(nvj_streamdeck_tests PRIVATE tests)
    target_include_directories(nvj_streamdeck_tests SYSTEM PRIVATE third_party/stb)
    add_test(NAME nvj_streamdeck_tests COMMAND nvj_streamdeck_tests)
    add_library(fake_omt SHARED tests/fake_omt.cpp)
    set_target_properties(fake_omt PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
    add_executable(nvj_omt_tests tests/test_omt.cpp)
    target_link_libraries(nvj_omt_tests PRIVATE nvj_core fake_omt)
    target_include_directories(nvj_omt_tests PRIVATE tests)
    target_compile_definitions(nvj_omt_tests PRIVATE NYREXVJ_FAKE_OMT_PATH="$<TARGET_FILE:fake_omt>")
    add_test(NAME nvj_omt_tests COMMAND nvj_omt_tests)
    add_library(fake_ndi SHARED tests/fake_ndi.cpp)
    set_target_properties(fake_ndi PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
    add_executable(nvj_ndi_tests tests/test_ndi.cpp)
    target_link_libraries(nvj_ndi_tests PRIVATE nvj_core fake_ndi)
    target_include_directories(nvj_ndi_tests PRIVATE tests)
    target_compile_definitions(nvj_ndi_tests PRIVATE NYREXVJ_FAKE_NDI_PATH="$<TARGET_FILE:fake_ndi>")
    add_test(NAME nvj_ndi_tests COMMAND nvj_ndi_tests)
    add_executable(nvj_ndi_receive_tests tests/test_ndi_receive.cpp)
    target_link_libraries(nvj_ndi_receive_tests PRIVATE nvj_core fake_ndi)
    target_include_directories(nvj_ndi_receive_tests PRIVATE tests)
    target_compile_definitions(nvj_ndi_receive_tests PRIVATE NYREXVJ_FAKE_NDI_PATH="$<TARGET_FILE:fake_ndi>")
    add_test(NAME nvj_ndi_receive_tests COMMAND nvj_ndi_receive_tests)
    add_library(fake_ndi_v3 SHARED tests/fake_ndi.cpp)
    set_target_properties(fake_ndi_v3 PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
    target_compile_definitions(fake_ndi_v3 PRIVATE FAKE_NDI_V3_ONLY)
    add_executable(nvj_ndi_v3_tests tests/test_ndi_v3.cpp)
    target_link_libraries(nvj_ndi_v3_tests PRIVATE nvj_core fake_ndi_v3)
    target_include_directories(nvj_ndi_v3_tests PRIVATE tests)
    target_compile_definitions(nvj_ndi_v3_tests PRIVATE NYREXVJ_FAKE_NDI_V3_PATH="$<TARGET_FILE:fake_ndi_v3>")
    add_test(NAME nvj_ndi_v3_tests COMMAND nvj_ndi_v3_tests)
    add_executable(nvj_stream_tests tests/test_stream.cpp)
    target_link_libraries(nvj_stream_tests PRIVATE nvj_core)
    target_include_directories(nvj_stream_tests PRIVATE tests)
    add_test(NAME nvj_stream_tests COMMAND nvj_stream_tests)
    add_executable(nvj_stream_output_tests tests/test_stream_output.cpp)
    target_link_libraries(nvj_stream_output_tests PRIVATE nvj_core)
    target_include_directories(nvj_stream_output_tests PRIVATE tests)
    add_test(NAME nvj_stream_output_tests COMMAND nvj_stream_output_tests)
    add_executable(nvj_picture_convert_tests tests/test_picture_convert.cpp)
    target_link_libraries(nvj_picture_convert_tests PRIVATE nvj_core)
    target_include_directories(nvj_picture_convert_tests PRIVATE tests)
    add_test(NAME nvj_picture_convert_tests COMMAND nvj_picture_convert_tests)
    if(NYREXVJ_HAVE_FFMPEG)
        target_compile_definitions(nvj_picture_convert_tests PRIVATE NYREXVJ_HAVE_FFMPEG=1)
        target_include_directories(nvj_picture_convert_tests SYSTEM PRIVATE "${NYREXVJ_FFMPEG_INCLUDE}")
    endif()
    add_executable(nvj_camera_tests tests/test_camera.cpp)
    target_link_libraries(nvj_camera_tests PRIVATE nvj_core)
    target_include_directories(nvj_camera_tests PRIVATE tests)
    add_test(NAME nvj_camera_tests COMMAND nvj_camera_tests)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_library(fake_pulse SHARED tests/fake_pulse.cpp)
        set_target_properties(fake_pulse PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
        add_executable(nvj_linux_audio_tests tests/test_linux_audio.cpp)
        target_link_libraries(nvj_linux_audio_tests PRIVATE nvj_core fake_pulse)
        target_include_directories(nvj_linux_audio_tests PRIVATE tests)
        target_compile_definitions(nvj_linux_audio_tests PRIVATE NYREXVJ_FAKE_PULSE_PATH="$<TARGET_FILE:fake_pulse>")
        add_test(NAME nvj_linux_audio_tests COMMAND nvj_linux_audio_tests)
        add_library(fake_alsa SHARED tests/fake_alsa.cpp)
        set_target_properties(fake_alsa PROPERTIES CXX_VISIBILITY_PRESET hidden PREFIX "")
        add_executable(nvj_linux_midi_tests tests/test_linux_midi.cpp)
        target_link_libraries(nvj_linux_midi_tests PRIVATE nvj_core fake_alsa)
        target_include_directories(nvj_linux_midi_tests PRIVATE tests)
        target_compile_definitions(nvj_linux_midi_tests PRIVATE NYREXVJ_FAKE_ALSA_PATH="$<TARGET_FILE:fake_alsa>" NYREXVJ_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
        add_test(NAME nvj_linux_midi_tests COMMAND nvj_linux_midi_tests)
        add_executable(nvj_linux_update_tests tests/test_linux_update.cpp)
        target_link_libraries(nvj_linux_update_tests PRIVATE nvj_core)
        target_include_directories(nvj_linux_update_tests PRIVATE tests)
        add_test(NAME nvj_linux_update_tests COMMAND nvj_linux_update_tests)
    endif()
    if(WIN32)
        add_executable(nvj_windows_audio_tests tests/test_windows_audio.cpp)
        target_link_libraries(nvj_windows_audio_tests PRIVATE nvj_core)
        target_include_directories(nvj_windows_audio_tests PRIVATE tests)
        add_test(NAME nvj_windows_audio_tests COMMAND nvj_windows_audio_tests)
        set_tests_properties(nvj_windows_audio_tests PROPERTIES TIMEOUT 900)
    endif()
    add_executable(nvj_crash_report_tests tests/test_crash_report.cpp)
    target_link_libraries(nvj_crash_report_tests PRIVATE nvj_core)
    target_include_directories(nvj_crash_report_tests PRIVATE tests)
    add_test(NAME nvj_crash_report_tests COMMAND nvj_crash_report_tests)
    add_executable(nvj_timer_probe tests/test_timer_probe.cpp)
    add_test(NAME nvj_timer_probe COMMAND nvj_timer_probe)
    add_executable(nvj_float_chars_tests tests/test_float_chars.cpp)
    target_link_libraries(nvj_float_chars_tests PRIVATE nvj_core)
    target_include_directories(nvj_float_chars_tests PRIVATE tests)
    add_test(NAME nvj_float_chars_tests COMMAND nvj_float_chars_tests)
    if(NOT WIN32)
        add_executable(nvj_float_chars_fallback_tests tests/test_float_chars.cpp)
        target_link_libraries(nvj_float_chars_fallback_tests PRIVATE nvj_core)
        target_include_directories(nvj_float_chars_fallback_tests PRIVATE tests)
        target_compile_definitions(nvj_float_chars_fallback_tests PRIVATE NVJ_FLOAT_CHARS_FALLBACK=1)
        add_test(NAME nvj_float_chars_fallback_tests COMMAND nvj_float_chars_fallback_tests)
    endif()
    add_executable(nvj_midi_bytes_tests tests/test_midi_bytes.cpp)
    target_link_libraries(nvj_midi_bytes_tests PRIVATE nvj_core)
    target_include_directories(nvj_midi_bytes_tests PRIVATE tests)
    add_test(NAME nvj_midi_bytes_tests COMMAND nvj_midi_bytes_tests)
    add_executable(nvj_problem_report_tests tests/test_problem_report.cpp)
    target_link_libraries(nvj_problem_report_tests PRIVATE nvj_core)
    target_include_directories(nvj_problem_report_tests PRIVATE tests)
    add_test(NAME nvj_problem_report_tests COMMAND nvj_problem_report_tests)
    add_executable(nvj_light_input_tests tests/test_light_input.cpp)
    target_link_libraries(nvj_light_input_tests PRIVATE nvj_core)
    target_include_directories(nvj_light_input_tests PRIVATE tests)
    add_test(NAME nvj_light_input_tests COMMAND nvj_light_input_tests)
    add_executable(nvj_midi_ports_tests tests/test_midi_ports.cpp)
    target_link_libraries(nvj_midi_ports_tests PRIVATE nvj_core)
    target_include_directories(nvj_midi_ports_tests PRIVATE tests)
    add_test(NAME nvj_midi_ports_tests COMMAND nvj_midi_ports_tests)
    add_executable(nvj_remote_inputs_tests tests/test_remote_inputs.cpp)
    target_link_libraries(nvj_remote_inputs_tests PRIVATE nvj_core)
    target_include_directories(nvj_remote_inputs_tests PRIVATE tests)
    add_test(NAME nvj_remote_inputs_tests COMMAND nvj_remote_inputs_tests)
    add_executable(nvj_stage_tests tests/test_stage.cpp)
    target_link_libraries(nvj_stage_tests PRIVATE nvj_core)
    target_include_directories(nvj_stage_tests PRIVATE tests)
    add_test(NAME nvj_stage_tests COMMAND nvj_stage_tests)
    add_executable(nvj_feedback_tests tests/test_feedback.cpp)
    target_link_libraries(nvj_feedback_tests PRIVATE nvj_core glad)
    target_include_directories(nvj_feedback_tests PRIVATE tests)
    add_test(NAME nvj_feedback_tests COMMAND nvj_feedback_tests)
    add_executable(nvj_graph_tests tests/test_graph.cpp)
    target_link_libraries(nvj_graph_tests PRIVATE nvj_core)
    target_include_directories(nvj_graph_tests PRIVATE tests)
    add_test(NAME nvj_graph_tests COMMAND nvj_graph_tests)
    add_executable(nvj_transition_tests tests/test_transitions.cpp)
    target_link_libraries(nvj_transition_tests PRIVATE nvj_core)
    target_include_directories(nvj_transition_tests PRIVATE tests)
    target_compile_definitions(nvj_transition_tests PRIVATE "NVJ_EXAMPLES=\"${CMAKE_SOURCE_DIR}/docs/shaders\"")
    add_test(NAME nvj_transition_tests COMMAND nvj_transition_tests)
    add_executable(nvj_gl_transitions_tests tests/test_gl_transitions.cpp)
    target_link_libraries(nvj_gl_transitions_tests PRIVATE nvj_core)
    target_include_directories(nvj_gl_transitions_tests PRIVATE tests)
    add_test(NAME nvj_gl_transitions_tests COMMAND nvj_gl_transitions_tests)
    add_executable(nvj_video_transitions_tests tests/test_video_transitions.cpp)
    target_link_libraries(nvj_video_transitions_tests PRIVATE nvj_core)
    target_include_directories(nvj_video_transitions_tests PRIVATE tests)
    add_test(NAME nvj_video_transitions_tests COMMAND nvj_video_transitions_tests)
    add_executable(nvj_looks_tests tests/test_looks.cpp)
    target_link_libraries(nvj_looks_tests PRIVATE nvj_core)
    target_include_directories(nvj_looks_tests PRIVATE tests)
    add_test(NAME nvj_looks_tests COMMAND nvj_looks_tests)
    add_executable(nvj_strobe_tests tests/test_strobe.cpp)
    target_link_libraries(nvj_strobe_tests PRIVATE nvj_core)
    target_include_directories(nvj_strobe_tests PRIVATE tests)
    add_test(NAME nvj_strobe_tests COMMAND nvj_strobe_tests)
    add_executable(nvj_slice_edit_tests tests/test_slice_edit.cpp)
    target_link_libraries(nvj_slice_edit_tests PRIVATE nvj_core)
    target_include_directories(nvj_slice_edit_tests PRIVATE tests)
    add_test(NAME nvj_slice_edit_tests COMMAND nvj_slice_edit_tests)
    add_executable(nvj_shader_tests tests/test_shaders.cpp)
    target_link_libraries(nvj_shader_tests PRIVATE nvj_core)
    target_include_directories(nvj_shader_tests PRIVATE tests)
    add_test(NAME nvj_shader_tests COMMAND nvj_shader_tests)
    add_executable(nvj_isf_tests tests/test_isf.cpp)
    target_link_libraries(nvj_isf_tests PRIVATE nvj_core)
    target_include_directories(nvj_isf_tests PRIVATE tests)
    target_compile_definitions(nvj_isf_tests PRIVATE "NVJ_ISF_EXAMPLES=\"${CMAKE_SOURCE_DIR}/docs/shaders\"")
    add_test(NAME nvj_isf_tests COMMAND nvj_isf_tests)
    function(nyrexvj_plugin_module target source output_name output_dir)
        add_library(${target} MODULE ${source})
        if(ARGN)
            target_include_directories(${target} PRIVATE ${ARGN})
        else()
            target_include_directories(${target} PRIVATE plugins/include)
        endif()
        set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME ${output_name} C_STANDARD 99 C_VISIBILITY_PRESET hidden LIBRARY_OUTPUT_DIRECTORY "$<1:${output_dir}>" RUNTIME_OUTPUT_DIRECTORY "$<1:${output_dir}>")
        if(NOT WIN32)
            target_link_libraries(${target} PRIVATE m)
        endif()
    endfunction()
    nyrexvj_plugin_module(nyrexvj_example_plugin plugins/example/example_plugin.c nyrexvj_example ${CMAKE_BINARY_DIR}/plugins/nyrexvj-example)
    add_custom_command(TARGET nyrexvj_example_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugins/example/plugin.json $<TARGET_FILE_DIR:nyrexvj_example_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_example_sync_plugin plugins/example-sync/example_sync_plugin.c nyrexvj_example_sync ${CMAKE_BINARY_DIR}/plugins/nyrexvj-example-sync)
    add_custom_command(TARGET nyrexvj_example_sync_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugins/example-sync/plugin.json $<TARGET_FILE_DIR:nyrexvj_example_sync_plugin>/plugin.json)
    set(NYREXVJ_BROKEN_PLUGINS slow:1 hang:2 fail:3 crash:4 range:5 createfail:6 entryfail:7 noentry:8 duplicate:9 mismatch:10 loadslow:11 overflow:12 imagechanged:13 slowframe:14 toomany:15 idmismatch:16 nomodulation:17 crashcreate:18 crashload:19 logspam:20 tableoverflow:21 tablesize:22 sourceoverflow:23 busyframe:24 errortext:25 entrytext:26 crashonce:27 loadhang:28 memhog:29 fine:99)
    nyrexvj_plugin_module(nvj_probe_plugin tests/plugins/probe_plugin.c probe ${CMAKE_BINARY_DIR}/test_plugins)
    nyrexvj_plugin_module(nvj_fuzz_plugin tests/plugins/fuzz_plugin.c fuzz ${CMAKE_BINARY_DIR}/test_plugins)
    nyrexvj_plugin_module(nyrexvj_legacy_plugin tests/plugins/legacy_plugin.c nyrexvj_legacy ${CMAKE_BINARY_DIR}/plugins/nyrexvj-legacy ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_0)
    add_custom_command(TARGET nyrexvj_legacy_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tests/plugins/legacy_plugin.json $<TARGET_FILE_DIR:nyrexvj_legacy_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_compat11_plugin plugins/example/example_plugin.c nyrexvj_example11 ${CMAKE_BINARY_DIR}/plugins/nyrexvj-compat11 ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_1)
    add_custom_command(TARGET nyrexvj_compat11_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tests/plugins/compat11_plugin.json $<TARGET_FILE_DIR:nyrexvj_compat11_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_compat12_plugin plugins/example/example_plugin.c nyrexvj_example12 ${CMAKE_BINARY_DIR}/plugins/nyrexvj-compat12 ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_2)
    add_custom_command(TARGET nyrexvj_compat12_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tests/plugins/compat12_plugin.json $<TARGET_FILE_DIR:nyrexvj_compat12_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_compat12_sync_plugin plugins/example-sync/example_sync_plugin.c nyrexvj_example_sync12 ${CMAKE_BINARY_DIR}/plugins/nyrexvj-compat12-sync ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_2)
    add_custom_command(TARGET nyrexvj_compat12_sync_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tests/plugins/compat12_sync_plugin.json $<TARGET_FILE_DIR:nyrexvj_compat12_sync_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_compat13_effect_plugin plugins/example-effect/example_effect_plugin.c nyrexvj_example_effect13 ${CMAKE_BINARY_DIR}/plugins/nyrexvj-compat13-effect ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_3)
    add_custom_command(TARGET nyrexvj_compat13_effect_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tests/plugins/compat13_effect_plugin.json $<TARGET_FILE_DIR:nyrexvj_compat13_effect_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_example_effect_plugin plugins/example-effect/example_effect_plugin.c nyrexvj_example_effect ${CMAKE_BINARY_DIR}/plugins/nyrexvj-example-effect)
    add_custom_command(TARGET nyrexvj_example_effect_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugins/example-effect/plugin.json $<TARGET_FILE_DIR:nyrexvj_example_effect_plugin>/plugin.json)
    nyrexvj_plugin_module(nyrexvj_example_gpu_effect_plugin plugins/example-gpu-effect/example_gpu_effect_plugin.c nyrexvj_example_gpu_effect ${CMAKE_BINARY_DIR}/plugins/nyrexvj-example-gpu-effect)
    add_custom_command(TARGET nyrexvj_example_gpu_effect_plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugins/example-gpu-effect/plugin.json $<TARGET_FILE_DIR:nyrexvj_example_gpu_effect_plugin>/plugin.json)
    nyrexvj_plugin_module(nvj_effect_plugin tests/plugins/effect_plugin.c test_effect ${CMAKE_BINARY_DIR}/test_plugins)
    nyrexvj_plugin_module(nvj_sync_plugin tests/plugins/sync_plugin.c test_sync ${CMAKE_BINARY_DIR}/test_plugins)
    nyrexvj_plugin_module(nvj_typed_plugin tests/plugins/typed_plugin.c test_typed ${CMAKE_BINARY_DIR}/test_plugins)
    add_executable(nvj_plugin_tests tests/test_plugins.cpp tests/plugins/abi_layout_v1_0.c tests/plugins/abi_layout_v1_1.c tests/plugins/abi_layout_v1_2.c tests/plugins/abi_layout_v1_3.c tests/plugins/abi_layout_v1_4.c tests/plugins/abi_layout_current.c)
    target_link_libraries(nvj_plugin_tests PRIVATE nvj_core)
    target_include_directories(nvj_plugin_tests PRIVATE tests)
    foreach(entry ${NYREXVJ_BROKEN_PLUGINS})
        string(REPLACE ":" ";" parts ${entry})
        list(GET parts 0 broken_name)
        list(GET parts 1 broken_mode)
        if(broken_name STREQUAL "toomany")
            nyrexvj_plugin_module(nvj_broken_${broken_name} tests/plugins/broken_plugin.c broken_${broken_name} ${CMAKE_BINARY_DIR}/test_plugins ${CMAKE_SOURCE_DIR}/tests/plugins/abi/v1_1)
        else()
            nyrexvj_plugin_module(nvj_broken_${broken_name} tests/plugins/broken_plugin.c broken_${broken_name} ${CMAKE_BINARY_DIR}/test_plugins)
        endif()
        target_compile_definitions(nvj_broken_${broken_name} PRIVATE NVJ_BROKEN_MODE=${broken_mode})
        string(TOUPPER ${broken_name} broken_upper)
        target_compile_definitions(nvj_plugin_tests PRIVATE "NVJ_PLUGIN_${broken_upper}=\"$<TARGET_FILE:nvj_broken_${broken_name}>\"")
        add_dependencies(nvj_plugin_tests nvj_broken_${broken_name})
    endforeach()
    target_compile_definitions(nvj_plugin_tests PRIVATE "NVJ_PLUGIN_PROBE=\"$<TARGET_FILE:nvj_probe_plugin>\"" "NVJ_PLUGIN_FUZZ=\"$<TARGET_FILE:nvj_fuzz_plugin>\"" "NVJ_PLUGIN_LEGACY=\"$<TARGET_FILE:nyrexvj_legacy_plugin>\"" "NVJ_PLUGIN_COMPAT11=\"$<TARGET_FILE:nyrexvj_compat11_plugin>\"" "NVJ_PLUGIN_COMPAT12=\"$<TARGET_FILE:nyrexvj_compat12_plugin>\"" "NVJ_PLUGIN_COMPAT12_SYNC=\"$<TARGET_FILE:nyrexvj_compat12_sync_plugin>\"" "NVJ_PLUGIN_COMPAT13_EFFECT=\"$<TARGET_FILE:nyrexvj_compat13_effect_plugin>\"" "NVJ_PLUGIN_EFFECT=\"$<TARGET_FILE:nvj_effect_plugin>\"" "NVJ_PLUGIN_SYNC=\"$<TARGET_FILE:nvj_sync_plugin>\"" "NVJ_PLUGIN_TYPED=\"$<TARGET_FILE:nvj_typed_plugin>\"")
    add_dependencies(nvj_plugin_tests nvj_probe_plugin nvj_fuzz_plugin nyrexvj_legacy_plugin nyrexvj_compat11_plugin nyrexvj_compat12_plugin nyrexvj_compat12_sync_plugin nyrexvj_compat13_effect_plugin nvj_effect_plugin nvj_sync_plugin nvj_typed_plugin)
    target_compile_definitions(nvj_plugin_tests PRIVATE "NVJ_PLUGIN_EXAMPLE=\"$<TARGET_FILE:nyrexvj_example_plugin>\"" "NVJ_PLUGIN_EXAMPLE_MANIFEST=\"${CMAKE_SOURCE_DIR}/plugins/example/plugin.json\"" "NVJ_PLUGIN_EXAMPLE_SYNC=\"$<TARGET_FILE:nyrexvj_example_sync_plugin>\"" "NVJ_PLUGIN_EXAMPLE_SYNC_MANIFEST=\"${CMAKE_SOURCE_DIR}/plugins/example-sync/plugin.json\"" "NVJ_PLUGIN_EXAMPLE_EFFECT=\"$<TARGET_FILE:nyrexvj_example_effect_plugin>\"" "NVJ_PLUGIN_EXAMPLE_EFFECT_MANIFEST=\"${CMAKE_SOURCE_DIR}/plugins/example-effect/plugin.json\"" "NVJ_PLUGIN_EXAMPLE_GPU_EFFECT=\"$<TARGET_FILE:nyrexvj_example_gpu_effect_plugin>\"")
    add_dependencies(nvj_plugin_tests nyrexvj_example_plugin nyrexvj_example_sync_plugin nyrexvj_example_effect_plugin nyrexvj_example_gpu_effect_plugin)
    add_test(NAME nvj_plugin_tests COMMAND nvj_plugin_tests)
    set_tests_properties(nvj_plugin_tests PROPERTIES TIMEOUT 300)
    if(UNIX)
        nyrexvj_plugin_module(nvj_net_sync_plugin tests/plugins/net_sync_plugin.c nyrexvj_net_sync ${CMAKE_BINARY_DIR}/test_plugins)
        add_executable(nvj_peer_sim tests/plugins/peer_sim.c)
        set_target_properties(nvj_peer_sim PROPERTIES C_STANDARD 99 RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test_plugins)
        add_executable(nvj_plugin_peer_tests tests/test_plugin_peer.cpp)
        target_link_libraries(nvj_plugin_peer_tests PRIVATE nvj_core)
        target_include_directories(nvj_plugin_peer_tests PRIVATE tests)
        target_compile_definitions(nvj_plugin_peer_tests PRIVATE "NVJ_PEER_SIM=\"$<TARGET_FILE:nvj_peer_sim>\"" "NVJ_PLUGIN_NET_SYNC=\"$<TARGET_FILE:nvj_net_sync_plugin>\"" "NVJ_PLUGIN_NET_SYNC_MANIFEST=\"${CMAKE_SOURCE_DIR}/tests/plugins/net_sync_plugin.json\"")
        add_dependencies(nvj_plugin_peer_tests nvj_peer_sim nvj_net_sync_plugin)
        add_test(NAME nvj_plugin_peer_tests COMMAND nvj_plugin_peer_tests)
        set_tests_properties(nvj_plugin_peer_tests PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE SKIP_RETURN_CODE 77)
    endif()
    add_executable(nvj_link_bridge_tests tests/test_link_bridge.cpp)
    target_link_libraries(nvj_link_bridge_tests PRIVATE nvj_core)
    target_include_directories(nvj_link_bridge_tests PRIVATE tests plugins/link-bridge-adapter plugins/include)
    target_compile_definitions(nvj_link_bridge_tests PRIVATE "NVJ_LINK_ADAPTER=\"$<TARGET_FILE:nyrexvj_link_bridge_adapter>\"" "NVJ_LINK_ADAPTER_MANIFEST=\"${CMAKE_SOURCE_DIR}/plugins/link-bridge-adapter/plugin.json\"")
    add_dependencies(nvj_link_bridge_tests nyrexvj_link_bridge_adapter)
    add_test(NAME nvj_link_bridge_tests COMMAND nvj_link_bridge_tests --plain)
    add_test(NAME nvj_link_bridge_isolated_tests COMMAND nvj_link_bridge_tests --isolated)
    set_tests_properties(nvj_link_bridge_tests nvj_link_bridge_isolated_tests PROPERTIES TIMEOUT 400)
    if(WIN32)
        add_executable(nvj_update_tests tests/test_update_replace.cpp)
        target_link_libraries(nvj_update_tests PRIVATE nvj_core)
        target_include_directories(nvj_update_tests PRIVATE tests)
        add_test(NAME nvj_update_tests COMMAND nvj_update_tests)
    endif()
    set(nyrexvj_thread_tests
        nvj_api_tests
        nvj_audio_tests
        nvj_audio_hub_tests
        nvj_audio_routing_tests
        nvj_audio_stereo_tests
        nvj_audio_tracker_tests
        nvj_camera_tests
        nvj_clip_audio_tests
        nvj_clip_audio_control_tests
        nvj_clip_audio_fx_tests
        nvj_clip_output_tests
        nvj_collab_bridge_tests
        nvj_collab_net_tests
        nvj_control_tests
        nvj_convert_tests
        nvj_creative_tests
        nvj_depth_model_tests
        nvj_dj_sync_tests
        nvj_djlink_tests
        nvj_dmx_input_tests
        nvj_edit_history_tests
        nvj_event_tests
        nvj_flow_quality_tests
        nvj_folder_watch_tests
        nvj_frame_sender_tests
        nvj_frame_watch_tests
        nvj_geometry_tests
        nvj_import_job_tests
        nvj_job_pool_tests
        nvj_laser_tests
        nvj_light_input_tests
        nvj_link_bridge_tests
        nvj_link_bridge_isolated_tests
        nvj_linux_audio_tests
        nvj_linux_midi_tests
        nvj_linux_update_tests
        nvj_live_tests
        nvj_live_sound_tests
        nvj_live_failure_tests
        nvj_mcp_tests
        nvj_mdns_tests
        nvj_media_tests
        nvj_media_path_tests
        nvj_midi_ports_tests
        nvj_mixxx_diag_tests
        nvj_ndi_receive_tests
        nvj_ndi_v3_tests
        nvj_netsync_transport_tests
        nvj_offline_tests
        nvj_omt_tests
        nvj_output_tests
        nvj_person_tests
        nvj_plugin_tests
        nvj_plugin_peer_tests
        nvj_record_tests
        nvj_remote_inputs_tests
        nvj_settings_saver_tests
        nvj_stage_tests
        nvj_stagelinq_tests
        nvj_stream_tests
        nvj_stream_output_tests
        nvj_streamdeck_tests
        nvj_transition_tests
        nvj_tunnel_tests
        nvj_ws_tests
        nvj_zero_copy_tests
    )
    get_directory_property(nyrexvj_all_tests TESTS)
    foreach(name IN LISTS nyrexvj_all_tests)
        if(NOT TARGET ${name} OR name IN_LIST nyrexvj_thread_tests OR name STREQUAL "nvj_crash_report_tests")
            continue()
        endif()
        get_target_property(sources ${name} SOURCES)
        foreach(source IN LISTS sources)
            set(starts_threads "")
            if(source MATCHES "^tests/.*[.]cpp$")
                file(STRINGS ${source} starts_threads REGEX "std::(jthread|thread|async)[^a-z_]|JobPool" LIMIT_COUNT 1)
            endif()
            if(starts_threads)
                list(APPEND nyrexvj_thread_tests ${name})
                break()
            endif()
        endforeach()
    endforeach()
    set(nyrexvj_thread_programs)
    foreach(name IN LISTS nyrexvj_thread_tests)
        if(TEST ${name})
            set_property(TEST ${name} APPEND PROPERTY LABELS threads)
        endif()
        if(TARGET ${name})
            list(APPEND nyrexvj_thread_programs ${name})
        endif()
    endforeach()
    add_custom_target(nvj_thread_tests DEPENDS ${nyrexvj_thread_programs})
endif()

if(MSVC)
    get_directory_property(nyrexvj_all_targets BUILDSYSTEM_TARGETS)
    foreach(nyrexvj_target IN LISTS nyrexvj_all_targets)
        get_target_property(nyrexvj_target_type ${nyrexvj_target} TYPE)
        if(nyrexvj_target_type STREQUAL "EXECUTABLE")
            target_link_options(${nyrexvj_target} PRIVATE "/STACK:8388608")
        endif()
    endforeach()
endif()
