#include "core/video_color.hpp"

namespace nvj {

TransferInfo videoTransferInfo(int code) {
    switch (code) {
    case kTrcBt709:
        return {TransferHandling::Plain, "BT.709", true};
    case kTrcUnspecified:
        return {TransferHandling::Plain, "unspecified", true};
    case kTrcGamma22:
        return {TransferHandling::Plain, "gamma 2.2", true};
    case kTrcGamma28:
        return {TransferHandling::Off, "gamma 2.8", true};
    case kTrcSmpte170m:
        return {TransferHandling::Plain, "SMPTE 170M", true};
    case kTrcSmpte240m:
        return {TransferHandling::Plain, "SMPTE 240M", true};
    case kTrcLinear:
        return {TransferHandling::Off, "linear", true};
    case kTrcLog100:
        return {TransferHandling::Off, "log 100:1", true};
    case kTrcLog316:
        return {TransferHandling::Off, "log 316:1", true};
    case kTrcXvYcc:
        return {TransferHandling::Off, "xvYCC", true};
    case kTrcBt1361:
        return {TransferHandling::Off, "BT.1361", true};
    case kTrcSrgb:
        return {TransferHandling::Plain, "sRGB", true};
    case kTrcBt2020Ten:
        return {TransferHandling::SdrBt2020, "BT.2020 10 bit", true};
    case kTrcBt2020Twelve:
        return {TransferHandling::SdrBt2020, "BT.2020 12 bit", true};
    case kTrcPq:
        return {TransferHandling::Pq, "PQ", true};
    case kTrcSmpte428:
        return {TransferHandling::Off, "SMPTE ST 428", true};
    case kTrcHlg:
        return {TransferHandling::Hlg, "HLG", true};
    case 0:
    case 3:
        return {TransferHandling::Off, "reserved", false};
    default:
        return {TransferHandling::Off, "unknown", false};
    }
}

PrimariesInfo videoPrimariesInfo(int code) {
    switch (code) {
    case kPriBt709:
        return {PrimariesHandling::Plain, "BT.709", true};
    case kPriUnspecified:
        return {PrimariesHandling::Plain, "unspecified", true};
    case kPriBt470m:
        return {PrimariesHandling::Off, "BT.470M", true};
    case kPriBt470bg:
        return {PrimariesHandling::Plain, "BT.470BG", true};
    case kPriSmpte170m:
        return {PrimariesHandling::Plain, "SMPTE 170M", true};
    case kPriSmpte240m:
        return {PrimariesHandling::Plain, "SMPTE 240M", true};
    case kPriFilm:
        return {PrimariesHandling::Off, "generic film", true};
    case kPriBt2020:
        return {PrimariesHandling::Wide, "BT.2020", true};
    case kPriSmpte428:
        return {PrimariesHandling::Off, "SMPTE ST 428", true};
    case kPriSmpte431:
        return {PrimariesHandling::Wide, "DCI P3", true};
    case kPriSmpte432:
        return {PrimariesHandling::Wide, "Display P3", true};
    case kPriEbu3213:
        return {PrimariesHandling::Off, "EBU 3213", true};
    case 0:
    case 3:
        return {PrimariesHandling::Off, "reserved", false};
    default:
        return {PrimariesHandling::Off, "unknown", false};
    }
}

MatrixInfo videoMatrixInfo(int code) {
    switch (code) {
    case kSpcRgb:
        return {MatrixHandling::Exact, "RGB", true};
    case kSpcBt709:
        return {MatrixHandling::Exact, "BT.709", true};
    case kSpcUnspecified:
        return {MatrixHandling::Guessed, "unspecified", true};
    case kSpcFcc:
        return {MatrixHandling::Off, "FCC", true};
    case kSpcBt470bg:
        return {MatrixHandling::Exact, "BT.470BG", true};
    case kSpcSmpte170m:
        return {MatrixHandling::Exact, "SMPTE 170M", true};
    case kSpcSmpte240m:
        return {MatrixHandling::Off, "SMPTE 240M", true};
    case kSpcYcgco:
        return {MatrixHandling::Exact, "YCgCo", true};
    case kSpcBt2020Ncl:
        return {MatrixHandling::Exact, "BT.2020", true};
    case kSpcBt2020Cl:
        return {MatrixHandling::Off, "BT.2020 constant luminance", true};
    case kSpcSmpte2085:
        return {MatrixHandling::Off, "SMPTE 2085", true};
    case kSpcChromaNcl:
        return {MatrixHandling::Off, "chroma derived", true};
    case kSpcChromaCl:
        return {MatrixHandling::Off, "chroma derived constant luminance", true};
    case kSpcIctcp:
        return {MatrixHandling::Off, "ICtCp", true};
    case kSpcIptC2:
        return {MatrixHandling::Off, "IPT-C2", true};
    case kSpcYcgcoRe:
        return {MatrixHandling::Off, "YCgCo-Re", true};
    case kSpcYcgcoRo:
        return {MatrixHandling::Off, "YCgCo-Ro", true};
    case 3:
        return {MatrixHandling::Off, "reserved", false};
    default:
        return {MatrixHandling::Off, "unknown", false};
    }
}

int resolveMatrixClass(int colorspaceCode, int height) {
    switch (colorspaceCode) {
    case kSpcYcgco:
        return kMatrixClassYcgco;
    case kSpcBt2020Ncl:
    case kSpcBt2020Cl:
        return kMatrixClass2020;
    case kSpcBt709:
        return kMatrixClass709;
    case kSpcSmpte170m:
    case kSpcBt470bg:
        return kMatrixClass601;
    default:
        return height >= 720 ? kMatrixClass709 : kMatrixClass601;
    }
}

bool resolveFullRange(int matrixClass, int colorRangeCode, bool jpegPixelFormat) {
    return matrixClass == kMatrixClassYcgco || colorRangeCode == kRangeJpeg || jpegPixelFormat;
}

bool isHdrTransferCode(int code) {
    return code == kTrcPq || code == kTrcHlg;
}

std::vector<VideoColorNote> videoColorNotes(const VideoColorInput& input) {
    std::vector<VideoColorNote> notes;
    const TransferInfo transfer = videoTransferInfo(input.transfer);
    const PrimariesInfo primaries = videoPrimariesInfo(input.primaries);
    const MatrixInfo matrix = videoMatrixInfo(input.matrix);
    const bool hdr = transfer.handling == TransferHandling::Pq || transfer.handling == TransferHandling::Hlg;
    if (transfer.handling == TransferHandling::SdrBt2020) {
        notes.push_back({VideoColorFinding::TransferSdrBt2020, input.transfer, transfer.name});
    } else if (transfer.handling == TransferHandling::Off) {
        notes.push_back({VideoColorFinding::TransferOff, input.transfer, transfer.name});
    }
    if (hdr) {
        const bool used = input.primaries == kPriBt2020 || input.primaries == kPriSmpte432 || (input.primaries == kPriBt709 && input.followMetadata);
        if (input.toneMapOn && !used) {
            notes.push_back({VideoColorFinding::PrimariesAssumedHdr, input.primaries, primaries.name});
        }
    } else if (primaries.handling == PrimariesHandling::Wide) {
        notes.push_back({VideoColorFinding::PrimariesWide, input.primaries, primaries.name});
    } else if (primaries.handling == PrimariesHandling::Off) {
        notes.push_back({VideoColorFinding::PrimariesOffSdr, input.primaries, primaries.name});
    }
    if (matrix.handling == MatrixHandling::Off) {
        notes.push_back({VideoColorFinding::MatrixOff, input.matrix, matrix.name});
    }
    if (input.dolbyVision) {
        notes.push_back({VideoColorFinding::DolbyVision, 0, "Dolby Vision"});
    }
    if (input.hdr10Plus) {
        notes.push_back({VideoColorFinding::Hdr10Plus, 0, "HDR10+"});
    }
    return notes;
}

void deinterlaceBlend(std::uint8_t* data, size_t size, int stride, int height, bool sixteenBit) {
    if (data == nullptr || stride <= 0 || height < 2 || size < static_cast<size_t>(stride) * static_cast<size_t>(height)) {
        return;
    }
    for (int y = 0; y + 1 < height; ++y) {
        std::uint8_t* row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
        const std::uint8_t* next = row + stride;
        if (sixteenBit) {
            for (int x = 0; x + 1 < stride; x += 2) {
                const unsigned a = static_cast<unsigned>(row[x]) | (static_cast<unsigned>(row[x + 1]) << 8);
                const unsigned b = static_cast<unsigned>(next[x]) | (static_cast<unsigned>(next[x + 1]) << 8);
                const unsigned m = (a + b + 1) / 2;
                row[x] = static_cast<std::uint8_t>(m & 0xFF);
                row[x + 1] = static_cast<std::uint8_t>(m >> 8);
            }
        } else {
            for (int x = 0; x < stride; ++x) {
                row[x] = static_cast<std::uint8_t>((static_cast<unsigned>(row[x]) + next[x] + 1) / 2);
            }
        }
    }
}

}
