#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/ui_common.hpp"
#include "app/ui_hdr.hpp"
#include "app/ui_video_path.hpp"
#include "media/video_hardware.hpp"
#include "media/video_path.hpp"

#include <imgui.h>

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

std::string megabytes(unsigned long long bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

std::string signedMegabytes(long long bytes) {
    char text[40];
    std::snprintf(text, sizeof(text), "%+.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

const char* decodePathLabel(DecodePath path) {
    switch (path) {
    case DecodePath::Software:
        return tr("Software (processor)");
    case DecodePath::Hardware:
        return tr("Hardware (graphics card)");
    case DecodePath::HapGpu:
        return tr("HAP, compressed upload");
    case DecodePath::HapCpu:
        return tr("HAP, processor fallback");
    case DecodePath::HardwareGpuFrame:
        return tr("Hardware, picture stays on the graphics card");
    default:
        return "-";
    }
}

const char* uploadRouteLabel(UploadRoute route) {
    switch (route) {
    case UploadRoute::CpuRgba:
        return tr("Processor converts, plain upload");
    case UploadRoute::GpuConvert:
        return tr("Colours converted on the graphics card");
    case UploadRoute::CompressedDirect:
        return tr("Compressed texture, no conversion");
    case UploadRoute::GpuFrame:
        return tr("Copied on the graphics card, no upload");
    default:
        return "-";
    }
}

std::string backendText(const VideoStatus& status) {
    if ((status.path == DecodePath::Hardware || status.path == DecodePath::HardwareGpuFrame) && !status.backend.empty()) {
        return hardwareBackendLabel(status.backend) + (status.card.empty() ? std::string() : ", " + status.card);
    }
    return std::string();
}

void probeCell(const HardwareProbeCell& cell) {
    switch (cell.state) {
    case ProbeState::Supported:
        ImGui::TextColored(kGood, "%s", tr("Works"));
        break;
    case ProbeState::Unsupported:
        ImGui::TextDisabled("%s", tr("Not supported"));
        break;
    case ProbeState::Failed:
        ImGui::TextColored(kWarn, "%s", tr("Failed"));
        break;
    default:
        ImGui::TextDisabled("-");
        break;
    }
    if (!cell.detail.empty() && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", trMessage(cell.detail).c_str());
    }
}

}

void App::drawVideoSettings() {
    auto persist = [this]() { saveSettings(settings_); };
    const VideoGpuCaps& caps = engine_.videoCaps();

    if (ui::section(tr("Video playback"))) {
        const VideoDecodeMode mode = videoDecodeModeFromName(settings_.videoDecoder);
        const char* labels[] = {tr("Automatic"), tr("Prefer hardware"), tr("Force software")};
        const VideoDecodeMode modes[] = {VideoDecodeMode::Auto, VideoDecodeMode::PreferHardware, VideoDecodeMode::ForceSoftware};
        int selected = 0;
        for (int i = 0; i < 3; ++i) {
            if (modes[i] == mode) {
                selected = i;
            }
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::beginCombo(trId("Video decoder", "optVideoDecoder"), labels[selected])) {
            for (int i = 0; i < 3; ++i) {
                if (ImGui::Selectable(labels[i], i == selected)) {
                    settings_.videoDecoder = videoDecodeModeName(modes[i]);
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Automatic lets the graphics card decode large H.264, HEVC, AV1 and VP9 videos and keeps small ones on the processor. Prefer hardware always tries the graphics card first. Force software never uses it. If the graphics card cannot decode a video, the processor takes over by itself."));

        {
            const bool listReady = gpuAdaptersReady();
            if (!listReady && !gpuListLoad_.valid()) {
                gpuListLoad_ = std::async(std::launch::async, [] { gpuAdapters(); });
            }
            const std::vector<GpuAdapter> adapters = listReady ? gpuAdapters() : std::vector<GpuAdapter>();
            std::vector<const GpuAdapter*> cards;
            for (const GpuAdapter& adapter : adapters) {
                if (!adapter.software) {
                    cards.push_back(&adapter);
                }
            }
            const std::string choice = settings_.videoGpu.empty() ? std::string("auto") : settings_.videoGpu;
            bool known = choice == "auto" || !listReady;
            std::string current = tr("Automatic");
            for (const GpuAdapter* card : cards) {
                if (card->name == choice) {
                    current = gpuAdapterLabel(*card);
                    known = true;
                }
            }
            if (!known) {
                current = choice + " (" + tr("not found") + ")";
            }
            ImGui::SetNextItemWidth(ui::px(360.0f));
            if (ui::beginCombo(trId("Graphics card for decoding", "optVideoGpu"), current.c_str())) {
                if (ImGui::Selectable(tr("Automatic"), choice == "auto")) {
                    settings_.videoGpu = "auto";
                    persist();
                }
                for (size_t i = 0; i < cards.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(gpuAdapterLabel(*cards[i]).c_str(), cards[i]->name == choice)) {
                        settings_.videoGpu = cards[i]->name;
                        persist();
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Automatic tries every graphics card for decoding, the one with the most memory first, and takes the first one that can decode the video. A chosen card is the only one that is used: interfaces that cannot run on it are skipped, and the processor takes over if it cannot decode a video. This sets the decoder only, not the card that draws the picture. Videos that are playing reload with the new choice."));
            if (!known) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kWarn, "%s", tr("The chosen graphics card is not in this computer, Automatic is used."));
                ImGui::PopTextWrapPos();
            }
        }

        if (ImGui::Checkbox(trId("Convert video colours on the graphics card", "optVideoGpuConvert"), &settings_.videoGpuConvert)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The processor only hands over the raw picture and the graphics card turns it into colours. This saves a lot of processor time. Turn it off only if a video shows wrong colours."));

        if (ImGui::Checkbox(trId("Prepare the next clip of every layer", "optPrewarmNext"), &settings_.prewarmNext)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The next video in each layer is opened and decoded up to its first picture in the background, so a clip change does not wait for the decoder. It costs one extra decoder and one picture of graphics memory per layer. Turn it off on very weak computers."));

        ImGui::BeginDisabled(!caps.compressedTextures);
        if (ImGui::Checkbox(trId("Upload HAP videos compressed", "optHapDirect"), &settings_.hapDirect)) {
            persist();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("HAP, HAP Alpha and HAP Q videos are sent to the graphics card as they are, without unpacking them into colours first. This is the cheapest way to play videos."));
        if (!caps.compressedTextures) {
            ImGui::TextColored(kWarn, "%s", tr("This graphics card cannot take compressed textures, HAP videos use the processor."));
        }

        ImGui::BeginDisabled(!kGpuFrameBuilt);
        if (ImGui::Checkbox(trId("Keep hardware pictures on the graphics card (experimental)", "optZeroCopy"), &settings_.videoZeroCopy)) {
            persist();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Windows with Direct3D 11 decoding and NVIDIA only. An 8 bit picture that the graphics card decodes is turned into colours and handed to OpenGL on the card, without the copy through memory. Any problem switches the video back to the copy through memory. Off by default because it was not tried on a real graphics card."));
        if (!kGpuFrameBuilt) {
            ImGui::TextDisabled("%s", tr("Only built for Windows."));
        }

        if (caps.detected) {
            ImGui::TextDisabled("%s: %s", tr("Colour conversion on the graphics card"), caps.conversion ? tr("available") : tr("not available"));
            ImGui::TextDisabled("%s: %s", tr("Compressed textures (HAP)"), caps.compressedTextures ? tr("available") : tr("not available"));
            ImGui::TextDisabled("%s: %s", tr("Pixel buffers"), caps.pixelBuffers ? tr("available") : tr("not available"));
        }

        const bool running = hardwareProbe_.valid();
        if (running && hardwareProbe_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            hardwareReport_ = hardwareProbe_.get();
            hasHardwareReport_ = true;
        }
        ImGui::BeginDisabled(hardwareProbe_.valid());
        if (ImGui::Button(trId("Test hardware decoding", "optHardwareTest"))) {
            const std::string choice = settings_.videoGpu.empty() ? std::string("auto") : settings_.videoGpu;
            hardwareProbe_ = std::async(std::launch::async, [choice] {
                gpuAdapters(true);
                return probeHardwareDecoding(choice);
            });
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Tries to decode a tiny test video of each type on every graphics card interface. This only takes a moment."));
        if (hardwareProbe_.valid()) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("Testing..."));
        }

        if (!hasHardwareReport_) {
            return;
        }
        if (!hardwareReport_.ffmpegAvailable) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", hardwareReport_.problem.empty() ? tr("The FFmpeg libraries are missing, so videos cannot be tested.") : trMessage(hardwareReport_.problem).c_str());
            ImGui::PopTextWrapPos();
            return;
        }
        if (!hardwareReport_.note.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kWarn, "%s", trMessage(hardwareReport_.note).c_str());
            ImGui::PopTextWrapPos();
        }
        if (ImGui::BeginTable("##hwmatrix", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Interface"), ImGuiTableColumnFlags_WidthStretch, 1.8f);
            for (size_t i = 0; i < kProbeCodecCount; ++i) {
                ImGui::TableSetupColumn(probeCodecLabel(i));
            }
            ImGui::TableHeadersRow();
            for (const HardwareProbeRow& row : hardwareReport_.rows) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(row.backend == "software" ? tr("Processor (software)") : row.label.c_str());
                if (!row.detail.empty() && ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s", trParts(row.detail).c_str());
                }
                for (size_t i = 0; i < kProbeCodecCount; ++i) {
                    ImGui::TableSetColumnIndex(static_cast<int>(i) + 1);
                    probeCell(row.codecs[i]);
                }
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("%s", tr("Hover over an entry to see why it does not work."));
    }
}

void App::drawVideoMonitor() {
    const std::vector<const MediaPlayer*> videos = engine_.activeVideos();
    if (ui::section(tr("Videos"))) {
        if (videos.empty()) {
            ImGui::TextDisabled("%s", tr("No video is loaded right now."));
            return;
        }
        if (ImGui::BeginTable("##videos", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Clip"), ImGuiTableColumnFlags_WidthStretch, 1.6f);
            ImGui::TableSetupColumn(tr("Decoding"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
            ImGui::TableSetupColumn(tr("Decode"));
            ImGui::TableSetupColumn(tr("Upload"));
            ImGui::TableSetupColumn(tr("Dropped"));
            ImGui::TableSetupColumn(tr("Late"));
            ImGui::TableSetupColumn(tr("Memory"));
            ImGui::TableHeadersRow();
            for (const MediaPlayer* player : videos) {
                const VideoStatus status = player->status();
                const UploadStats upload = player->uploadStats();
                const VideoMemory memory = player->videoMemory();
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(player->label().c_str());
                if (ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    ImGui::Text("%s: %s", tr("Codec"), status.codec.c_str());
                    ImGui::Text("%s: %d x %d", tr("Size"), player->videoInfo().width, player->videoInfo().height);
                    if (!status.pixelFormat.empty()) {
                        ImGui::Text("%s: %s", tr("Picture format"), status.pixelFormat.c_str());
                    }
                    const VideoPathReport pathReport = videoPathReportOf(*player);
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
                    ImGui::Text("%s: %s", tr("Path"), pathKindLabel(pathReport.kind));
                    if (!pathReport.reason.empty()) {
                        ImGui::TextDisabled("%s: %s", tr("Why"), trMessage(pathReport.reason).c_str());
                    }
                    ImGui::PopTextWrapPos();
                    if (pathReport.latencyKnown) {
                        ImGui::Text("%s: %.2f ms", tr("Latency along the path"), pathReport.latencyMs);
                    }
                    if (pathReport.kind == PathKind::HardwareReadback) {
                        ImGui::Text("%s: %s", tr("Decoding card and drawing card"), adapterMatchLabel(pathReport.adapter));
                    }
                    ImGui::Text("%s: %d", tr("Decoder threads"), status.threads);
                    ImGui::Text("%s: %llu", tr("Seeks"), status.seeks);
                    if (status.firstPictureMs > 0.0) {
                        ImGui::Text("%s: %.0f ms", tr("First picture after opening"), status.firstPictureMs);
                    }
                    if (status.hardwareDownloads > 0) {
                        ImGui::Text("%s: %llu, %.2f ms", tr("Copies to memory"), status.hardwareDownloads, status.downloadMs);
                    }
                    if (status.cpuConversions > 0) {
                        ImGui::Text("%s: %llu", tr("Processor conversions"), status.cpuConversions);
                    }
                    if (status.gpuFrames > 0) {
                        ImGui::Text("%s: %llu", tr("Pictures that stayed on the graphics card"), status.gpuFrames);
                    }
                    if (!status.gpuFrameNote.empty()) {
                        ImGui::TextWrapped("%s: %s", tr("Why the copy through memory is used again"), trMessage(status.gpuFrameNote).c_str());
                    }
                    if (status.copyRoute != CopyRoute::None && status.presented > 0) {
                        ImGui::Text("%s: %s", tr("Copy route"), copyRouteName(status.copyRoute));
                        ImGui::Text("%s: %.1f", tr("Copies per picture"), status.copiesPerPicture);
                        ImGui::Text("%s: %llu, %.2f ms", tr("Copies into the upload buffer"), status.stagingCopies, status.stagingMs);
                        ImGui::Text("%s: %llu", tr("Uploads to the graphics card"), status.textureUploads);
                        if (status.conversionPasses > 0) {
                            ImGui::Text("%s: %llu", tr("Conversion passes on the graphics card"), status.conversionPasses);
                        }
                        if (status.copyRoute == CopyRoute::GpuInterop) {
                            ImGui::Text("%s: %llu", tr("Copies inside the graphics card"), status.cardCopies);
                            ImGui::TextDisabled("%s", tr("The picture stays on the graphics card. One copy inside the card remains, so this is not zero copy."));
                        } else {
                            ImGui::TextDisabled("%s", tr("Every picture is copied through memory, there is no zero copy path."));
                        }
                    }
                    if (status.vramMeasured) {
                        ImGui::Text("%s: %s", tr("Video memory change while opening"), signedMegabytes(status.vramOpenDeltaBytes).c_str());
                    } else {
                        ImGui::Text("%s: %s", tr("Video memory change while opening"), tr("not measured"));
                    }
                    if (status.reverse) {
                        ImGui::Text(tr("Playing backwards, buffer of %d pictures"), status.reverseFrames);
                    }
                    ImGui::Text("%s: %s", tr("Upload"), uploadRouteLabel(player->uploadRoute()));
                    ImGui::EndTooltip();
                }
                ImGui::TableSetColumnIndex(1);
                const bool explained = !status.fallbackReason.empty();
                const bool fallback = explained && !status.softwareOnly;
                ImGui::TextColored(fallback ? kWarn : kGood, "%s", decodePathLabel(status.path));
                std::string detail = status.decoder;
                const std::string backend = backendText(status);
                if (!backend.empty()) {
                    detail += "  (" + backend + ")";
                }
                if (!status.variant.empty() && (status.path == DecodePath::HapGpu || status.path == DecodePath::HapCpu)) {
                    detail = status.variant + (detail.empty() ? "" : "  -  " + detail);
                }
                if (!detail.empty()) {
                    ImGui::TextDisabled("%s", detail.c_str());
                }
                if (status.convertedCopy) {
                    ImGui::TextColored(kGood, "%s", tr("Converted HAP copy of the original video"));
                }
                if (!status.transfer.empty()) {
                    ImGui::TextColored(kWarn, "%s (%s)", tr("HDR video"), hdrHeadline(status).c_str());
                    drawHdrNote(makeHdrNote(status, player->uploadRoute(), engine_.hdrToSdr(), settings_.hdrPeakNits), ImGui::GetCursorPosX() + ImGui::GetFontSize() * 22.0f);
                }
                drawVideoColorNotes(status, engine_.hdrToSdr(), ImGui::GetCursorPosX() + ImGui::GetFontSize() * 22.0f);
                if (explained) {
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetFontSize() * 22.0f);
                    ImGui::TextDisabled("%s: %s", tr("Why"), trMessage(status.fallbackReason).c_str());
                    ImGui::PopTextWrapPos();
                    if (!status.fallbackDetail.empty() && ImGui::IsItemHovered()) {
                        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
                        ImGui::SetTooltip("%s", trParts(status.fallbackDetail).c_str());
                        ImGui::PopTextWrapPos();
                    }
                }
                if (!status.notice.empty()) {
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetFontSize() * 22.0f);
                    ImGui::TextColored(kWarn, "%s", trMessage(status.notice).c_str());
                    ImGui::PopTextWrapPos();
                }
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("%.2f ms", status.decodeMs);
                ImGui::TableSetColumnIndex(3);
                ImGui::Text("%.2f ms", upload.averageMs);
                if (ImGui::IsItemHovered() && upload.frames > 0) {
                    ImGui::BeginTooltip();
                    ImGui::Text("%s: %.2f ms", tr("Upload, median"), upload.p50Ms);
                    ImGui::Text("%s: %.2f ms", tr("Upload, 95th percentile"), upload.p95Ms);
                    ImGui::Text("%s: %.2f ms", tr("Upload, 99th percentile"), upload.p99Ms);
                    ImGui::Text("%s: %.2f ms", tr("Upload, worst of the last 120"), upload.maxMs);
                    ImGui::EndTooltip();
                }
                ImGui::TableSetColumnIndex(4);
                ImGui::Text("%llu", status.dropped);
                ImGui::TableSetColumnIndex(5);
                if (status.underruns > 0) {
                    ImGui::TextColored(kWarn, "%llu", status.underruns);
                } else {
                    ImGui::Text("0");
                }
                ImGui::TableSetColumnIndex(6);
                ImGui::TextUnformatted(megabytes(memory.total()).c_str());
                if (ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    ImGui::Text("%s: %s", tr("Pictures"), megabytes(memory.output).c_str());
                    ImGui::Text("%s: %s", tr("Colour planes"), megabytes(memory.planes).c_str());
                    ImGui::Text("%s: %s", tr("Compressed (HAP)"), megabytes(memory.compressed).c_str());
                    ImGui::Text("%s: %s", tr("Upload buffers"), megabytes(memory.staging).c_str());
                    ImGui::EndTooltip();
                }
            }
            ImGui::EndTable();
        }
        if (ImGui::Button(trId("Copy video path report", "videoPathCopy"))) {
            ImGui::SetClipboardText(videoPathClipboardText(videos, NYREXVJ_VERSION).c_str());
        }
        ImGui::SetItemTooltip("%s", tr("Copies the path, the copy counters, the latency and the reason of every playing video as text for a bug report."));
        ImGui::TextDisabled("%s", tr("Decode is the processor time per picture. Dropped pictures were skipped to keep up. Late means a picture was not ready in time."));
    }
}

}
