#pragma once

#include "core/i18n.hpp"
#include "media/video_path.hpp"
#include "render/gl_util.hpp"
#include "render/media_player.hpp"

#include <string>
#include <utility>
#include <vector>

namespace nvj {

inline const RendererIdentity& drawingCardIdentity() {
    static RendererIdentity identity;
    static bool read = false;
    if (!read) {
        const GLubyte* vendor = glGetString(GL_VENDOR);
        const GLubyte* renderer = glGetString(GL_RENDERER);
        if (vendor != nullptr || renderer != nullptr) {
            identity.vendor = vendor != nullptr ? reinterpret_cast<const char*>(vendor) : "";
            identity.renderer = renderer != nullptr ? reinterpret_cast<const char*>(renderer) : "";
            read = true;
        }
    }
    return identity;
}

inline const char* pathKindLabel(PathKind kind) {
    switch (kind) {
    case PathKind::Software:
        return tr("Processor decodes, the picture is uploaded from memory");
    case PathKind::HardwareReadback:
        return tr("Graphics card decodes, the picture is copied to memory and uploaded again");
    case PathKind::HapCompressed:
        return tr("Compressed HAP pictures are uploaded as they are");
    case PathKind::GpuFrame:
        return pathKindName(kind);
    default:
        return "-";
    }
}

inline const char* adapterMatchLabel(AdapterMatch match) {
    switch (match) {
    case AdapterMatch::Same:
        return tr("the same card");
    case AdapterMatch::Different:
        return tr("different cards");
    default:
        return tr("cannot be told");
    }
}

inline VideoPathReport videoPathReportOf(const MediaPlayer& player) {
    const std::vector<GpuAdapter> adapters = gpuAdaptersReady() ? gpuAdapters() : std::vector<GpuAdapter>();
    return makeVideoPathReport(player.status(), player.uploadStats(), drawingCardIdentity(), adapters);
}

inline std::string videoPathClipboardText(const std::vector<const MediaPlayer*>& videos, const char* version) {
    std::vector<std::pair<std::string, VideoPathReport>> clips;
    for (const MediaPlayer* player : videos) {
        clips.emplace_back(player->label(), videoPathReportOf(*player));
    }
    return videoPathReportText(version, pathPlatformName(currentPathPlatform()), drawingCardIdentity(), clips);
}

}
