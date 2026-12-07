#include "app/fonts.hpp"

#include <imgui.h>

#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

std::vector<FontFile> candidateFonts(FontScript script) {
    std::vector<FontFile> fonts;
    auto add = [&fonts](const std::string& path, int face = 0) {
        fonts.push_back(FontFile{path, face});
    };
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    const std::string root = std::string(windir && *windir ? windir : "C:\\Windows") + "\\Fonts\\";
    if (script == FontScript::Korean) {
        for (const char* name : {"malgun.ttf", "malgunsl.ttf", "gulim.ttc", "batang.ttc"}) {
            add(root + name);
        }
    } else if (script == FontScript::Chinese) {
        for (const char* name : {"msyh.ttc", "msyh.ttf", "simsun.ttc", "simhei.ttf", "Deng.ttf"}) {
            add(root + name);
        }
    } else {
        for (const char* name : {"YuGothR.ttc", "YuGothM.ttc", "meiryo.ttc", "msgothic.ttc", "YuGothL.ttc", "YuGothB.ttc"}) {
            add(root + name);
        }
    }
#elif defined(__APPLE__)
    if (script == FontScript::Korean) {
        add("/System/Library/Fonts/AppleSDGothicNeo.ttc");
        add("/System/Library/Fonts/Supplemental/AppleGothic.ttf");
    } else if (script == FontScript::Chinese) {
        add("/System/Library/Fonts/PingFang.ttc");
        add("/System/Library/Fonts/STHeiti Light.ttc");
        add("/System/Library/Fonts/Hiragino Sans GB.ttc");
    } else {
        add("/System/Library/Fonts/Hiragino Sans GB.ttc");
        add("/System/Library/Fonts/\xE3\x83\x92\xE3\x83\xA9\xE3\x82\xAE\xE3\x83\x8E\xE8\xA7\x92\xE3\x82\xB4\xE3\x82\xB7\xE3\x83\x83\xE3\x82\xAF W3.ttc");
    }
    add("/Library/Fonts/Arial Unicode.ttf");
#else
    const int notoFace = script == FontScript::Korean ? 1 : (script == FontScript::Chinese ? 2 : 0);
    for (const char* path : {"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc", "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/OTF/NotoSansCJK-Regular.ttc"}) {
        add(path, notoFace);
    }
    if (script == FontScript::Korean) {
        add("/usr/share/fonts/truetype/nanum/NanumGothic.ttf");
        add("/usr/share/fonts/truetype/unfonts-core/UnDotum.ttf");
        add("/usr/share/fonts/truetype/baekmuk/dotum.ttf");
    } else if (script == FontScript::Chinese) {
        add("/usr/share/fonts/truetype/wqy/wqy-microhei.ttc");
        add("/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc");
        add("/usr/share/fonts/wenquanyi/wqy-zenhei/wqy-zenhei.ttc");
        add("/usr/share/fonts/wqy-microhei/wqy-microhei.ttc");
    } else {
        add("/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf");
        add("/usr/share/fonts/truetype/takao-gothic/TakaoGothic.ttf");
        add("/usr/share/fonts/truetype/fonts-japanese-gothic.ttf");
    }
    add("/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf");
#endif
    return fonts;
}


std::vector<std::string> sansCandidates() {
    std::vector<std::string> paths;
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    const std::string root = std::string(windir && *windir ? windir : "C:\\Windows") + "\\Fonts\\";
    for (const char* name : {"segoeui.ttf", "tahoma.ttf", "arial.ttf"}) {
        paths.push_back(root + name);
    }
#elif defined(__APPLE__)
    paths.push_back("/System/Library/Fonts/Supplemental/Arial.ttf");
    paths.push_back("/Library/Fonts/Arial.ttf");
    paths.push_back("/System/Library/Fonts/Helvetica.ttc");
#else
    paths.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
    paths.push_back("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf");
    paths.push_back("/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf");
    paths.push_back("/usr/share/fonts/noto/NotoSans-Regular.ttf");
    paths.push_back("/usr/share/fonts/TTF/DejaVuSans.ttf");
    paths.push_back("/usr/share/fonts/dejavu/DejaVuSans.ttf");
#endif
    return paths;
}

constexpr float kBaseFontSize = 13.0f;

ImFont* sansFont = nullptr;
std::vector<FontFile> mergedFonts;

bool mergeInto(ImFont* font, const FontFile& file) {
    ImFontConfig config;
    config.MergeMode = true;
    config.DstFont = font;
    config.FontNo = file.face;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(file.path.c_str(), 0.0f, &config) != nullptr;
}

}

std::string findSansFontPath() {
    for (const std::string& path : sansCandidates()) {
        std::error_code error;
        if (std::filesystem::is_regular_file(std::filesystem::path(path), error)) {
            return path;
        }
    }
    return std::string();
}

bool useSansFont(bool enable) {
    ImGuiIO& io = ImGui::GetIO();
    if (!enable) {
        io.FontDefault = nullptr;
        setScriptAvailable(FontScript::Extended, false);
        return true;
    }
    if (!sansFont) {
        const std::string path = findSansFontPath();
        if (path.empty()) {
            setScriptAvailable(FontScript::Extended, false);
            return false;
        }
        if (io.Fonts->Fonts.Size == 0) {
            io.Fonts->AddFontDefault();
        }
        ImFontConfig config;
        sansFont = io.Fonts->AddFontFromFileTTF(path.c_str(), kBaseFontSize, &config);
        if (!sansFont) {
            setScriptAvailable(FontScript::Extended, false);
            return false;
        }
        for (const FontFile& merged : mergedFonts) {
            mergeInto(sansFont, merged);
        }
    }
    io.FontDefault = sansFont;
    setScriptAvailable(FontScript::Extended, true);
    return true;
}

FontFile findCjkFont(FontScript script) {
    for (const FontFile& font : candidateFonts(script)) {
        std::error_code error;
        if (std::filesystem::is_regular_file(std::filesystem::path(font.path), error)) {
            return font;
        }
    }
    return FontFile();
}

bool mergeCjkFont(const FontFile& font) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.Fonts->Fonts.Size == 0) {
        io.Fonts->AddFontDefault();
    }
    mergedFonts.push_back(font);
    const bool base = mergeInto(io.Fonts->Fonts[0], font);
    if (sansFont) {
        mergeInto(sansFont, font);
    }
    return base;
}

}
