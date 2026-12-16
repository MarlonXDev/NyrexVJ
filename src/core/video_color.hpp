#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kTrcBt709 = 1;
constexpr int kTrcUnspecified = 2;
constexpr int kTrcGamma22 = 4;
constexpr int kTrcGamma28 = 5;
constexpr int kTrcSmpte170m = 6;
constexpr int kTrcSmpte240m = 7;
constexpr int kTrcLinear = 8;
constexpr int kTrcLog100 = 9;
constexpr int kTrcLog316 = 10;
constexpr int kTrcXvYcc = 11;
constexpr int kTrcBt1361 = 12;
constexpr int kTrcSrgb = 13;
constexpr int kTrcBt2020Ten = 14;
constexpr int kTrcBt2020Twelve = 15;
constexpr int kTrcPq = 16;
constexpr int kTrcSmpte428 = 17;
constexpr int kTrcHlg = 18;

constexpr int kPriBt709 = 1;
constexpr int kPriUnspecified = 2;
constexpr int kPriBt470m = 4;
constexpr int kPriBt470bg = 5;
constexpr int kPriSmpte170m = 6;
constexpr int kPriSmpte240m = 7;
constexpr int kPriFilm = 8;
constexpr int kPriBt2020 = 9;
constexpr int kPriSmpte428 = 10;
constexpr int kPriSmpte431 = 11;
constexpr int kPriSmpte432 = 12;
constexpr int kPriEbu3213 = 22;

constexpr int kSpcRgb = 0;
constexpr int kSpcBt709 = 1;
constexpr int kSpcUnspecified = 2;
constexpr int kSpcFcc = 4;
constexpr int kSpcBt470bg = 5;
constexpr int kSpcSmpte170m = 6;
constexpr int kSpcSmpte240m = 7;
constexpr int kSpcYcgco = 8;
constexpr int kSpcBt2020Ncl = 9;
constexpr int kSpcBt2020Cl = 10;
constexpr int kSpcSmpte2085 = 11;
constexpr int kSpcChromaNcl = 12;
constexpr int kSpcChromaCl = 13;
constexpr int kSpcIctcp = 14;
constexpr int kSpcIptC2 = 15;
constexpr int kSpcYcgcoRe = 16;
constexpr int kSpcYcgcoRo = 17;

constexpr int kRangeJpeg = 2;

constexpr int kMatrixClass601 = 0;
constexpr int kMatrixClass709 = 1;
constexpr int kMatrixClass2020 = 2;
constexpr int kMatrixClassYcgco = 3;

enum class TransferHandling { Plain, SdrBt2020, Off, Pq, Hlg };
enum class PrimariesHandling { Plain, Wide, Off };
enum class MatrixHandling { Exact, Guessed, Off };

struct TransferInfo {
    TransferHandling handling = TransferHandling::Plain;
    const char* name = "";
    bool known = true;
};

struct PrimariesInfo {
    PrimariesHandling handling = PrimariesHandling::Plain;
    const char* name = "";
    bool known = true;
};

struct MatrixInfo {
    MatrixHandling handling = MatrixHandling::Exact;
    const char* name = "";
    bool known = true;
};

TransferInfo videoTransferInfo(int code);
PrimariesInfo videoPrimariesInfo(int code);
MatrixInfo videoMatrixInfo(int code);

int resolveMatrixClass(int colorspaceCode, int height);
bool resolveFullRange(int matrixClass, int colorRangeCode, bool jpegPixelFormat);
bool isHdrTransferCode(int code);

enum class VideoColorFinding { TransferSdrBt2020, TransferOff, PrimariesWide, PrimariesOffSdr, PrimariesAssumedHdr, MatrixOff, DolbyVision, Hdr10Plus };

struct VideoColorNote {
    VideoColorFinding finding = VideoColorFinding::TransferOff;
    int code = 0;
    std::string name;

    bool operator==(const VideoColorNote&) const = default;
};

struct VideoColorInput {
    int transfer = kTrcUnspecified;
    int primaries = kPriUnspecified;
    int matrix = kSpcUnspecified;
    bool followMetadata = false;
    bool toneMapOn = false;
    bool dolbyVision = false;
    bool hdr10Plus = false;
};

std::vector<VideoColorNote> videoColorNotes(const VideoColorInput& input);

void deinterlaceBlend(std::uint8_t* data, size_t size, int stride, int height, bool sixteenBit);

}
