#pragma once

#include "core/i18n.hpp"

#include <string>

namespace nvj {

struct FontFile {
    std::string path;
    int face = 0;
};

FontFile findCjkFont(FontScript script);
bool mergeCjkFont(const FontFile& font);
std::string findSansFontPath();
bool useSansFont(bool enable);

}
