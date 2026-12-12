#include "check.hpp"

#include "core/float_chars.hpp"

#include <clocale>
#include <cmath>
#include <cstring>
#include <string>

namespace {

bool parses(const char* text, double expected, size_t used) {
    double value = -12345.0;
    const nvj::FloatCharsResult result = nvj::floatFromChars(text, text + std::strlen(text), value);
    return result.ec == std::errc() && std::fabs(value - expected) < 1e-12 && static_cast<size_t>(result.ptr - text) == used;
}

bool refuses(const char* text) {
    double value = 7.0;
    const nvj::FloatCharsResult result = nvj::floatFromChars(text, text + std::strlen(text), value);
    return result.ec != std::errc() && value == 7.0;
}

bool outOfRange(const char* text) {
    double value = 7.0;
    return nvj::floatFromChars(text, text + std::strlen(text), value).ec == std::errc::result_out_of_range;
}

}

int main() {
    CHECK(parses("1.5", 1.5, 3));
    CHECK(parses("-0.25", -0.25, 5));
    CHECK(parses("3e2", 300.0, 3));
    CHECK(parses("2.5abc", 2.5, 3));
    CHECK(parses("0x10", 0.0, 1));
    CHECK(parses("-0x10", 0.0, 2));
    CHECK(parses("12", 12.0, 2));
    CHECK(refuses(""));
    CHECK(refuses("+1"));
    CHECK(refuses(" 1"));
    CHECK(refuses("abc"));
    CHECK(outOfRange("1e999"));
    const std::string limited = "4.75";
    double value = 0.0;
    const nvj::FloatCharsResult part = nvj::floatFromChars(limited.data(), limited.data() + 2, value);
    CHECK(part.ec == std::errc() && value == 4.0 && part.ptr == limited.data() + 2);
    if (std::setlocale(LC_NUMERIC, "de_DE.UTF-8") != nullptr) {
        CHECK(parses("1.5", 1.5, 3));
    }
    return testing::finish();
}
