#include "app/ui_hdr.hpp"

#include "core/hdr_metadata.hpp"
#include "core/i18n.hpp"

#include <imgui.h>

namespace nvj {

HdrNoteInput makeHdrNote(const VideoStatus& status, UploadRoute route, const std::optional<HdrToSdr>& applied, int settingPeakNits) {
    HdrNoteInput input;
    input.status = &status;
    input.route = route;
    input.toneMapOn = applied.has_value();
    input.followMetadata = applied.has_value() && applied->followMetadata;
    input.manualPeakNits = applied.has_value() ? static_cast<int>(applied->peak + 0.5) : settingPeakNits;
    return input;
}

std::string hdrHeadline(const VideoStatus& status) {
    return hdrSummaryText(status.transfer, status.primariesCode, status.hdr);
}

void drawHdrNote(const HdrNoteInput& input, float wrapPos) {
    if (input.status == nullptr) {
        return;
    }
    const VideoStatus& status = *input.status;
    ImGui::PushTextWrapPos(wrapPos);
    if (status.hdr.hasContentLight) {
        if (status.hdr.maxFall > 0) {
            ImGui::TextDisabled(tr("Brightest pixel (MaxCLL) %d nit, average picture (MaxFALL) %d nit"), status.hdr.maxCll, status.hdr.maxFall);
        } else {
            ImGui::TextDisabled(tr("Brightest pixel (MaxCLL) %d nit"), status.hdr.maxCll);
        }
    }
    if (status.hdr.hasMasteringLuminance) {
        ImGui::TextDisabled(tr("Mastering display: %s to %s nit"), formatNits(status.hdr.masteringMinNits).c_str(), formatNits(status.hdr.masteringMaxNits).c_str());
    }
    if (const std::optional<Primaries> gamut = hdrMasteringGamut(status.hdr)) {
        ImGui::TextDisabled(tr("Mastering display colours: %s"), tr(primariesLabel(*gamut)));
    }
    const double filePeak = hdrContentPeakNits(status.hdr);
    const bool fromFile = input.followMetadata && filePeak > 0.0;
    switch (hdrHandling(input.toneMapOn, input.route != UploadRoute::None, input.route == UploadRoute::GpuConvert)) {
    case HdrHandling::ShownFlat:
        ImGui::TextDisabled("%s", tr("Shown without tone mapping, so colours look flat."));
        break;
    case HdrHandling::ToneMapped:
        if (fromFile) {
            ImGui::TextDisabled(tr("Tone mapped to SDR on the graphics card, peak %d nit from the video file."), static_cast<int>(filePeak + 0.5));
        } else {
            ImGui::TextDisabled(tr("Tone mapped to SDR on the graphics card, peak %d nit from the setting."), input.manualPeakNits);
        }
        break;
    case HdrHandling::ProcessorConverted:
        ImGui::TextDisabled("%s", tr("Tone mapping is on, but the processor converts this video, so it is shown without tone mapping."));
        break;
    default:
        break;
    }
    ImGui::PopTextWrapPos();
}

}
