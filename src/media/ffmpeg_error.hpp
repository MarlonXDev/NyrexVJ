#pragma once

#include "media/ffmpeg_api.hpp"

#include <cerrno>

namespace nvj {

inline int portableNetworkError(int code) {
    switch (code) {
    case -10051:
        return AVERROR(ENETUNREACH);
    case -10053:
        return AVERROR(ECONNABORTED);
    case -10054:
        return AVERROR(ECONNRESET);
    case -10060:
        return AVERROR(ETIMEDOUT);
    case -10061:
        return AVERROR(ECONNREFUSED);
    case -10065:
        return AVERROR(EHOSTUNREACH);
    default:
        return code;
    }
}

}
