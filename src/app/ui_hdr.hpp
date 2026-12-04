#pragma once

#include "core/color_model.hpp"
#include "media/video_types.hpp"
#include "render/video_gpu.hpp"

#include <optional>
#include <string>

namespace nvj {

struct HdrNoteInput {
    const VideoStatus* status = nullptr;
    UploadRoute route = UploadRoute::None;
    bool toneMapOn = false;
    bool followMetadata = false;
    int manualPeakNits = 1000;
};

HdrNoteInput makeHdrNote(const VideoStatus& status, UploadRoute route, const std::optional<HdrToSdr>& applied, int settingPeakNits);
std::string hdrHeadline(const VideoStatus& status);
void drawHdrNote(const HdrNoteInput& input, float wrapPos);
void drawVideoColorNotes(const VideoStatus& status, const std::optional<HdrToSdr>& applied, float wrapPos);

}
