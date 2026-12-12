#pragma once

#include <charconv>
#include <system_error>
#include <version>

#if (defined(__APPLE__) && !defined(__cpp_lib_to_chars)) || defined(NVJ_FLOAT_CHARS_FALLBACK)
#define NVJ_FLOAT_CHARS_USE_STRTOD 1
#include <cctype>
#include <cerrno>
#include <clocale>
#include <cstdlib>
#include <locale.h>
#include <string>
#if defined(__APPLE__)
#include <xlocale.h>
#endif
#endif

namespace nvj {

struct FloatCharsResult {
    const char* ptr = nullptr;
    std::errc ec = std::errc();
};

inline FloatCharsResult floatFromChars(const char* first, const char* last, double& value) {
#ifdef NVJ_FLOAT_CHARS_USE_STRTOD
    if (first == last || *first == '+' || std::isspace(static_cast<unsigned char>(*first)) != 0) {
        return {first, std::errc::invalid_argument};
    }
    const std::string text(first, last);
    const char* start = text.c_str();
    const char* digits = start + (*start == '-' ? 1 : 0);
    if (digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
        value = *start == '-' ? -0.0 : 0.0;
        return {first + (digits - start) + 1, std::errc()};
    }
    static const locale_t cLocale = newlocale(LC_ALL_MASK, "C", static_cast<locale_t>(nullptr));
    char* end = nullptr;
    errno = 0;
    const double parsed = strtod_l(start, &end, cLocale);
    if (end == start) {
        return {first, std::errc::invalid_argument};
    }
    const FloatCharsResult result{first + (end - start), errno == ERANGE ? std::errc::result_out_of_range : std::errc()};
    if (result.ec == std::errc()) {
        value = parsed;
    }
    return result;
#else
    const std::from_chars_result result = std::from_chars(first, last, value);
    return {result.ptr, result.ec};
#endif
}

}
