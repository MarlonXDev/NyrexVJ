#include "app/ui_hdr.hpp"

#include "core/hdr_metadata.hpp"
#include "core/i18n.hpp"
#include "core/video_color.hpp"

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

void drawVideoColorNotes(const VideoStatus& status, const std::optional<HdrToSdr>& applied, float wrapPos) {
    if (!status.colorSeen) {
        return;
    }
    VideoColorInput input;
    input.transfer = status.transferCode;
    input.primaries = status.primariesCode;
    input.matrix = status.matrixCode;
    input.toneMapOn = applied.has_value();
    input.followMetadata = applied.has_value() && applied->followMetadata;
    input.dolbyVision = status.dolbyVision;
    input.hdr10Plus = status.hdr10Plus;
    const std::vector<VideoColorNote> notes = videoColorNotes(input);
    if (notes.empty()) {
        return;
    }
    const ImVec4 warn(1.0f, 0.65f, 0.2f, 1.0f);
    ImGui::PushTextWrapPos(wrapPos);
    for (const VideoColorNote& note : notes) {
        const char* name = tr(note.name.c_str());
        switch (note.finding) {
        case VideoColorFinding::TransferSdrBt2020:
            ImGui::TextDisabled(tr("SDR video with the BT.2020 curve (code %d). It is shown as SDR, the curve is the same as BT.709."), note.code);
            break;
        case VideoColorFinding::TransferOff:
            ImGui::TextColored(warn, tr("Transfer curve %s (code %d) is not handled, the video is shown as SDR and its tones may be off."), name, note.code);
            break;
        case VideoColorFinding::PrimariesWide:
            ImGui::TextColored(warn, tr("SDR video with %s colours: shown without gamut conversion, the colours look less saturated."), name);
            break;
        case VideoColorFinding::PrimariesOffSdr:
            ImGui::TextColored(warn, tr("Colour primaries %s (code %d) are not handled, the video is shown as Rec. 709."), name, note.code);
            break;
        case VideoColorFinding::PrimariesAssumedHdr:
            ImGui::TextColored(warn, tr("Colour primaries %s (code %d) are not used for this HDR video, Rec. 2020 is assumed."), name, note.code);
            break;
        case VideoColorFinding::MatrixOff:
            ImGui::TextColored(warn, tr("Colour matrix %s (code %d) is not handled exactly, the colours of this video may be off."), name, note.code);
            break;
        case VideoColorFinding::DolbyVision:
            ImGui::TextColored(warn, "%s", tr("Dolby Vision data found. It is not played back as Dolby Vision, the video is shown as its base layer."));
            break;
        case VideoColorFinding::Hdr10Plus:
            ImGui::TextDisabled("%s", tr("HDR10+ dynamic data found. It is ignored, only the static HDR data counts."));
            break;
        }
    }
    ImGui::PopTextWrapPos();
}

}
