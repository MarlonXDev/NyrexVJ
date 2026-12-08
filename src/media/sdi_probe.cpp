#include "media/sdi_probe.hpp"

#ifdef NYREXVJ_HAVE_FFMPEG

#include "media/ffmpeg_api.hpp"

namespace nvj {

SdiProbe probeSdi() {
    SdiProbe probe;
    std::string problem;
    const FfmpegApi* api = ffmpegApi(problem);
    if (api == nullptr) {
        probe.problem = problem;
        return probe;
    }
    probe.ffmpegLoaded = true;
    std::string deviceProblem;
    ffmpegDeviceApi(deviceProblem);
    AVFormatContext* context = nullptr;
    const int created = api->avformat_alloc_output_context2(&context, nullptr, "decklink", "NyrexVJ");
    if (created >= 0 && context != nullptr) {
        probe.decklinkFormat = true;
        api->avformat_free_context(context);
    }
    return probe;
}

}

#else

namespace nvj {

SdiProbe probeSdi() {
    SdiProbe probe;
    probe.problem = "This build of NyrexVJ was made without video support";
    return probe;
}

}

#endif
