#pragma once

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_MP3

#include <miniaudio.h>

#include <string>

namespace nvj::ma {

inline std::string deviceKey(const ma_context& context, const ma_device_id& id) {
    switch (context.backend) {
    case ma_backend_coreaudio:
        return std::string(id.coreaudio);
    case ma_backend_pulseaudio:
        return std::string(id.pulse);
    case ma_backend_alsa:
        return std::string(id.alsa);
    case ma_backend_jack:
        return std::to_string(id.jack);
    case ma_backend_null:
        return "null:" + std::to_string(id.nullbackend);
    default:
        return std::string();
    }
}

inline std::string deviceName(const ma_device_info& info) {
    return std::string(info.name);
}

}
