#include "check.hpp"
#include "render/ffgl_params.hpp"

#include <cmath>
#include <limits>
#include <string>

using namespace nvj::ffgl;

int main() {
    CHECK(isMappableType(kTypeStandard));
    CHECK(isMappableType(kTypeBoolean));
    CHECK(isMappableType(kTypeOption));
    CHECK(!isMappableType(kTypeText));
    CHECK(!isMappableType(kTypeFile));
    CHECK(!isMappableType(kTypeEvent));
    CHECK(!isMappableType(kTypeBuffer));

    std::vector<ParamInfo> params(7);
    params[0].type = kTypeText;
    params[1].type = kTypeStandard;
    params[2].type = kTypeEvent;
    params[3].type = kTypeBoolean;
    params[4].type = kTypeOption;
    params[5].type = kTypeStandard;
    params[6].type = kTypeStandard;
    const auto map = mapParams(params);
    CHECK(map[0] == 1 && map[1] == 3 && map[2] == 4 && map[3] == 5);
    const auto none = mapParams({});
    CHECK(none[0] == -1 && none[3] == -1);
    std::vector<ParamInfo> two(2);
    const auto partial = mapParams(two);
    CHECK(partial[0] == 0 && partial[1] == 1 && partial[2] == -1);

    ParamInfo standard;
    CHECK(toPluginValue(standard, 0.25f) == 0.25f);
    CHECK(toPluginValue(standard, 5.0f) == 1.0f);
    CHECK(toPluginValue(standard, std::numeric_limits<float>::quiet_NaN()) == 0.0f);
    ParamInfo flag;
    flag.type = kTypeBoolean;
    CHECK(toPluginValue(flag, 0.49f) == 0.0f && toPluginValue(flag, 0.5f) == 1.0f);
    ParamInfo option;
    option.type = kTypeOption;
    option.low = 0.0f;
    option.high = 4.0f;
    CHECK(toPluginValue(option, 0.5f) == 2.0f);
    CHECK(toPluginValue(option, 0.3f) == 1.0f);
    CHECK(std::fabs(toUnitValue(option, 2.0f) - 0.5f) < 1e-6f);
    CHECK(toUnitValue(option, 99.0f) == 1.0f);
    ParamInfo flat;
    flat.low = flat.high = 3.0f;
    CHECK(toUnitValue(flat, 3.0f) == 0.0f);
    CHECK(toUnitValue(standard, std::numeric_limits<float>::infinity()) == 0.0f);

    const char raw[16] = {'G', 'l', 'o', 'w', ' ', ' ', '\t', 'x'};
    CHECK(cleanName(raw, 16) == "Glow   x");
    const char full[4] = {'A', 'B', 'C', 'D'};
    CHECK(cleanName(full, 4) == "ABCD");
    CHECK(cleanName(nullptr, 10).empty());
    CHECK(cleanName("  Pad  ", 64) == "Pad");

#if defined(_WIN32)
    CHECK(isPluginFileName("Blur.DLL"));
    CHECK(!isPluginFileName("Blur.so"));
#elif defined(__APPLE__)
    CHECK(isPluginFileName("Blur.dylib"));
#else
    CHECK(isPluginFileName("libblur.so"));
    CHECK(!isPluginFileName("blur.dll"));
    CHECK(!isPluginFileName(".so"));
#endif
    return testing::finish();
}
