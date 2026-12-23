#include "check.hpp"

#include "core/composition.hpp"
#include "core/effect_json.hpp"
#include "core/preset.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace nvj;

void setDataDir(const fs::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

std::string readFile(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

std::vector<std::string> tableRows(const std::string& text, const std::string& begin, const std::string& end) {
    std::vector<std::string> rows;
    const size_t from = text.find(begin);
    const size_t to = text.find(end);
    if (from == std::string::npos || to == std::string::npos || to < from) {
        return rows;
    }
    std::istringstream stream(text.substr(from + begin.size(), to - from - begin.size()));
    std::string line;
    int skipped = 0;
    while (std::getline(stream, line)) {
        while (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] != '|') {
            continue;
        }
        if (skipped < 2) {
            ++skipped;
            continue;
        }
        rows.push_back(line);
    }
    return rows;
}

std::string parameterText(const EffectDef& def) {
    std::string text;
    for (int p = 0; p < kParamCount; ++p) {
        if (!def.paramNames[static_cast<size_t>(p)]) {
            continue;
        }
        char value[32];
        std::snprintf(value, sizeof(value), "%.2f", static_cast<double>(def.defaults[static_cast<size_t>(p)]));
        if (!text.empty()) {
            text += ", ";
        }
        text += std::string(def.paramNames[static_cast<size_t>(p)]) + " " + value;
    }
    return text.empty() ? "-" : text;
}

std::string flagText(const EffectDef& def) {
    std::vector<std::string> flags;
    if (def.is3d) {
        flags.push_back("3D");
    }
    if (def.usesPrevious) {
        flags.push_back("feedback");
    }
    if (def.transformKind == 1) {
        flags.push_back("transform");
    }
    if (def.transformKind == 2) {
        flags.push_back("slice transform");
    }
    if (def.transformKind == 3) {
        flags.push_back("smooth transform");
    }
    if (def.writesAlpha) {
        flags.push_back("alpha");
    }
    std::string text;
    for (const std::string& flag : flags) {
        text += (text.empty() ? "" : ", ") + flag;
    }
    return text.empty() ? "-" : text;
}

bool builtinSource(const ClipDef& clip, std::string& kind) {
    switch (clip.kind) {
    case ClipKind::Shader:
        kind = clip.is3d ? "generator, 3D" : "generator";
        return true;
    case ClipKind::BuiltinScene:
        kind = "3D mesh scene";
        return true;
    case ClipKind::SpoutSource:
        kind = "Spout input";
        return true;
    case ClipKind::NdiSource:
        kind = "NDI input";
        return true;
    case ClipKind::CameraSource:
        kind = "camera input";
        return true;
    case ClipKind::PluginSource:
        kind = "plugin input";
        return true;
    case ClipKind::StreamSource:
        kind = "stream input";
        return true;
    case ClipKind::ParticleClip:
        kind = "particles";
        return true;
    case ClipKind::RouteSource:
        kind = "route or feedback source";
        return true;
    default:
        return false;
    }
}

std::vector<const EffectDef*> builtinEffects() {
    std::vector<const EffectDef*> result;
    for (const EffectDef& def : effectLibrary()) {
        if (!def.isIsf && !def.isGraph) {
            result.push_back(&def);
        }
    }
    return result;
}

void testLimits() {
    const std::vector<const EffectDef*> effects = builtinEffects();
    CHECK(effects.size() == 237);
    std::set<std::string> names;
    int transforms = 0;
    for (const EffectDef* def : effects) {
        CHECK(!def->name.empty());
        CHECK(names.insert(def->name).second);
        const int count = def->paramCount();
        CHECK(count >= 0 && count <= kParamCount);
        bool gap = false;
        std::set<std::string> parameterNames;
        for (int p = 0; p < kParamCount; ++p) {
            const char* name = def->paramNames[static_cast<size_t>(p)];
            if (!name) {
                gap = true;
                continue;
            }
            CHECK(!gap);
            CHECK(*name != '\0');
            CHECK(parameterNames.insert(name).second);
            const float value = def->defaults[static_cast<size_t>(p)];
            CHECK(value >= 0.0f && value <= 1.0f);
        }
        if (def->transformKind != 0) {
            ++transforms;
            CHECK(def->name == "Transform" || def->name == "Slice Transform" || def->name == "Smooth Transform");
        }
        CHECK(!def->body.empty() || def->transformKind != 0 || def->plan);
    }
    CHECK(transforms == 3);
}

void testSourceCounts() {
    int generators = 0;
    int meshes = 0;
    int particles = 0;
    int live = 0;
    int routes = 0;
    std::set<std::string> names;
    for (const ClipDef& clip : clipLibrary()) {
        std::string kind;
        if (!builtinSource(clip, kind)) {
            continue;
        }
        CHECK(names.insert(clip.name).second);
        generators += clip.kind == ClipKind::Shader ? 1 : 0;
        meshes += clip.kind == ClipKind::BuiltinScene ? 1 : 0;
        particles += clip.kind == ClipKind::ParticleClip ? 1 : 0;
        routes += clip.kind == ClipKind::RouteSource ? 1 : 0;
        live += (clip.isLive() || clip.kind == ClipKind::SpoutSource) ? 1 : 0;
    }
    CHECK(generators == 162);
    CHECK(meshes == 9);
    CHECK(particles == 9);
    CHECK(live == 20);
    CHECK(routes == 71);
    CHECK(names.size() == 271);
}

void testCatalogPage() {
    const std::string text = readFile(fs::path(NYREXVJ_DOCS_DIR) / "EFFECT_CATALOG.md");
    CHECK(!text.empty());

    const std::vector<std::string> effectRows = tableRows(text, "<!-- effects:begin -->", "<!-- effects:end -->");
    const std::vector<const EffectDef*> effects = builtinEffects();
    CHECK(effectRows.size() == effects.size());
    for (size_t i = 0; i < effects.size() && i < effectRows.size(); ++i) {
        const std::string expected = "| " + effects[i]->name + " | " + parameterText(*effects[i]) + " | " + flagText(*effects[i]) + " |";
        if (effectRows[i] != expected) {
            std::fprintf(stderr, "effect row %zu differs:\n  page: %s\n  code: %s\n", i, effectRows[i].c_str(), expected.c_str());
        }
        CHECK(effectRows[i] == expected);
    }

    std::vector<std::string> expectedSources;
    for (const ClipDef& clip : clipLibrary()) {
        std::string kind;
        if (builtinSource(clip, kind)) {
            expectedSources.push_back("| " + clip.name + " | " + kind + " |");
        }
    }
    const std::vector<std::string> sourceRows = tableRows(text, "<!-- sources:begin -->", "<!-- sources:end -->");
    CHECK(sourceRows.size() == expectedSources.size());
    for (size_t i = 0; i < expectedSources.size() && i < sourceRows.size(); ++i) {
        if (sourceRows[i] != expectedSources[i]) {
            std::fprintf(stderr, "source row %zu differs:\n  page: %s\n  code: %s\n", i, sourceRows[i].c_str(), expectedSources[i].c_str());
        }
        CHECK(sourceRows[i] == expectedSources[i]);
    }

    CHECK(text.find("237 effects") != std::string::npos);
    CHECK(text.find("271 built-in source entries") != std::string::npos);
}


const char* const kFirstEightyFive[] = {
    "Mirror", "Kaleidoscope", "Pixelate", "RGB Split", "Invert", "Glow", "Blur", "Zoom Pulse", "Rotate", "Wave Warp", "Swirl", "Glitch", "Scanlines",
    "Vignette", "Edge Detect", "Posterize", "Trails", "Strobe", "Perspective Plane", "Tunnel Map", "Fisheye", "Tile", "Hue Cycle", "Radial Blur",
    "Light Rays", "Chromatic Aberration", "VHS", "CRT", "Halftone", "Hex Mosaic", "Slice Shift", "Shockwave", "Ripple", "Polar Coordinates",
    "Infinite Zoom", "Flow Displace", "Duotone", "Solarize", "Neon Edge", "Sharpen", "Camera Shake", "Film Grain", "Threshold", "Color Echo",
    "Spectrum Warp", "Oscilloscope", "Pixel Smear", "Anamorphic Streak", "Dither", "Block Glitch", "Prism", "Sphere Map", "Cube Spin",
    "Cylinder Wrap", "Floor Reflect", "Plane 3D", "Line Art", "Mirror Fold", "Crystal Tunnel", "Mirror Corridor", "Frame Tunnel", "Crystal Facets",
    "Relief Light", "Glass Orb", "Wormhole", "Carousel", "Tilt Shift", "Parallax Stack", "Kaleido Neon", "Mandala Fold", "Hue Feedback",
    "Star Burst", "Chrome Liquid", "Image Terrain", "Hyperspace", "Shatter", "Person Key", "Frosted Glass", "Prism Glass", "Time Echo",
    "Motion Smear", "Feedback Transform", "Accumulate", "Transform", "Slice Transform",
};

std::string parameterNames(const EffectDef& def) {
    std::string text;
    for (size_t i = 0; i < 4; ++i) {
        const char* name = def.paramNames[i];
        text += name ? std::string(name) + "|" : "-|";
    }
    return text;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void testNewEffectsAreAppended() {
    const std::vector<EffectDef>& library = effectLibrary();
    constexpr size_t kOld = sizeof(kFirstEightyFive) / sizeof(kFirstEightyFive[0]);
    CHECK(kOld == 85);
    CHECK(library.size() >= kOld + 4);
    for (size_t i = 0; i < kOld && i < library.size(); ++i) {
        CHECK(library[i].name == kFirstEightyFive[i]);
        CHECK(!library[i].writesAlpha);
    }
    CHECK(effectIndexByName("Mirror") == 0);
    CHECK(effectIndexByName("Slice Transform") == 84);
    CHECK(effectIndexByName("Vibrance") == 85);
    CHECK(effectIndexByName("Channel Mask") == 86);
    CHECK(effectIndexByName("Slit Scan") == 87);
    CHECK(effectIndexByName("Smooth Transform") == 88);
    CHECK(effectIndexByName("Person Cutout") == 89);
    CHECK(effectIndexByName("Chroma Key") == 90);
    CHECK(effectIndexByName("Edge Mask") == 91);
    CHECK(effectIndexByName("Mask Blend") == 94);
    CHECK(effectIndexByName("Depth Blur") == 95);
    CHECK(effectIndexByName("Depth View") == 99);
    CHECK(library[94].writesAlpha && library[98].writesAlpha && !library[95].writesAlpha);

    const EffectDef& vibrance = library[85];
    CHECK(parameterNames(vibrance) == "Vibrance|Protect Skin|Mix|-|");
    CHECK(vibrance.defaults[0] == 0.75f && vibrance.defaults[1] == 0.0f && vibrance.defaults[2] == 1.0f);
    CHECK(!vibrance.usesPrevious && !vibrance.writesAlpha && vibrance.transformKind == 0 && !vibrance.is3d);

    const EffectDef& mask = library[86];
    CHECK(parameterNames(mask) == "Channel|Threshold|Softness|Invert|");
    CHECK(mask.defaults[0] == 0.0f && mask.defaults[1] == 0.5f && mask.defaults[3] == 0.0f);
    CHECK(mask.writesAlpha && !mask.usesPrevious && mask.transformKind == 0);

    const EffectDef& slit = library[87];
    CHECK(parameterNames(slit) == "Slit|Speed|Direction|-|");
    CHECK(slit.usesPrevious && slit.writesAlpha && slit.transformKind == 0);

    const EffectDef& smooth = library[88];
    CHECK(parameterNames(smooth) == "Glide|Position X|Position Y|Scale|" && smooth.paramCount() == 9);
    CHECK(smooth.transformKind == kSmoothTransformEffect && !smooth.usesPrevious && !smooth.writesAlpha);

    int alphaWriters = 0;
    int feedback = 0;
    for (const EffectDef& def : library) {
        alphaWriters += def.writesAlpha ? 1 : 0;
        feedback += def.usesPrevious ? 1 : 0;
    }
    const EffectDef& cutout = library[89];
    CHECK(parameterNames(cutout) == "Softness|Invert|Mask|Shrink|");
    CHECK(cutout.defaults[0] == 0.4f && cutout.defaults[1] == 0.0f);
    CHECK(cutout.writesAlpha && !cutout.usesPrevious && cutout.transformKind == 0 && !cutout.is3d);
    CHECK(alphaWriters == 24);
    CHECK(feedback == 15);

    const EffectDef& chroma = library[90];
    CHECK(chroma.name == "Chroma Key");
    CHECK(parameterNames(chroma) == "Hue|Tolerance|Softness|Invert|");
    CHECK(chroma.defaults[0] == 0.33f && chroma.defaults[1] == 0.4f && chroma.defaults[2] == 0.2f && chroma.defaults[3] == 0.0f);
    CHECK(chroma.writesAlpha && !chroma.usesPrevious && chroma.transformKind == 0 && !chroma.is3d && chroma.rateBody.empty());

    const EffectDef& edges = library[91];
    CHECK(edges.name == "Edge Mask");
    CHECK(parameterNames(edges) == "Threshold|Softness|Width|Invert|");
    CHECK(edges.defaults[0] == 0.25f && edges.defaults[1] == 0.3f && edges.defaults[2] == 0.3f && edges.defaults[3] == 0.0f);
    CHECK(edges.writesAlpha && !edges.usesPrevious && edges.transformKind == 0 && !edges.is3d && edges.rateBody.empty());
    CHECK(library.size() >= 100);
}

void testFootersStayTheSameForOldEffects() {
    const std::string standard = "float alpha = s.a >= 0.999 ? 1.0 : clamp(max(s.a, max(e.r, max(e.g, e.b))), 0.0, 1.0);";
    const std::string writing = "vec4 o = clamp(effect(vUv, uParams), 0.0, 1.0);";
    const std::vector<const EffectDef*> effects = builtinEffects();
    for (const EffectDef* def : effects) {
        const int index = effectIndexByName(def->name);
        CHECK(index >= 0);
        const std::string& source = effectFragmentSource(index);
        CHECK(contains(source, standard) == !def->writesAlpha);
        CHECK(contains(source, writing) == def->writesAlpha);
        CHECK(source == assembleEffectSource(def->body, def->writesAlpha));
        if (!def->writesAlpha) {
            CHECK(source == assembleEffectSource(def->body));
        }
    }
}

void testFilesWithOldEffectsStayTheSame() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>(defaultComposition());
    const char* const used[] = {"Mirror", "Trails", "Time Echo", "Transform", "Slice Transform", "Person Key", "Accumulate", "Hue Feedback"};
    for (size_t i = 0; i < 4; ++i) {
        setEffect(comp->layers[0].fx[i], effectIndexByName(used[i]));
    }
    for (size_t i = 0; i < 4; ++i) {
        setEffect(comp->layers[1].fx[i], effectIndexByName(used[4 + i]));
    }
    comp->layers[0].fx[0].params[1] = 0.25f;
    comp->layers[1].fx[1].opacity = 0.5f;
    setEffect(comp->master.fx[0], effectIndexByName("Glow"));
    const std::string text = compositionToJson(*comp);
    for (const char* name : {"Vibrance", "Channel Mask", "Slit Scan", "Smooth Transform", "Person Cutout", "Chroma Key", "Edge Mask"}) {
        CHECK(!contains(text, name));
    }
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(text, *back, error, &warnings));
    CHECK(warnings.empty());
    CHECK(compositionToJson(*back) == text);
    for (size_t i = 0; i < 4; ++i) {
        CHECK(back->layers[0].fx[i] == comp->layers[0].fx[i]);
        CHECK(back->layers[1].fx[i] == comp->layers[1].fx[i]);
        CHECK(back->layers[0].fx[i].effect == effectIndexByName(used[i]));
    }
}

void testFilesWithNewEffects() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>(defaultComposition());
    const char* const added[] = {"Vibrance", "Channel Mask", "Slit Scan", "Smooth Transform"};
    for (size_t i = 0; i < 4; ++i) {
        setEffect(comp->layers[2].fx[i], effectIndexByName(added[i]));
        comp->layers[2].fx[i].params[0] = 0.3f + 0.1f * static_cast<float>(i);
    }
    comp->layers[2].fx[1].opacity = 0.6f;
    const std::string text = compositionToJson(*comp);
    for (const char* name : added) {
        CHECK(contains(text, name));
    }
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(text, *back, error, &warnings));
    CHECK(warnings.empty());
    for (size_t i = 0; i < 4; ++i) {
        CHECK(back->layers[2].fx[i] == comp->layers[2].fx[i]);
        CHECK(back->layers[2].fx[i].effect == effectIndexByName(added[i]));
    }
    CHECK(compositionToJson(*back) == text);

    nlohmann::json chain = effectsToJson(comp->layers[2].fx);
    chain[1]["effect"] = "Channel Masks";
    EffectChain slots{};
    std::vector<std::string> unknown;
    effectsFromJson(chain, slots, &unknown);
    CHECK(unknown.size() == 1 && contains(unknown[0], "Unknown effect"));
    CHECK(slots[1].effect == -1);
    CHECK(slots[0].effect == effectIndexByName("Vibrance") && slots[3].effect == effectIndexByName("Smooth Transform"));
}

void testFilesWithKeyEffects() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>(defaultComposition());
    setEffect(comp->layers[1].fx[0], effectIndexByName("Chroma Key"));
    setEffect(comp->layers[1].fx[1], effectIndexByName("Edge Mask"));
    comp->layers[1].fx[0].params = {0.61f, 0.25f, 0.5f, 1.0f};
    comp->layers[1].fx[1].params = {0.7f, 0.1f, 0.9f, 0.0f};
    comp->layers[1].fx[1].opacity = 0.4f;
    comp->layers[1].fx[1].blend = 3;
    const std::string text = compositionToJson(*comp);
    CHECK(contains(text, "Chroma Key") && contains(text, "Edge Mask"));
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(text, *back, error, &warnings));
    CHECK(warnings.empty());
    CHECK(back->layers[1].fx[0] == comp->layers[1].fx[0]);
    CHECK(back->layers[1].fx[1] == comp->layers[1].fx[1]);
    CHECK(back->layers[1].fx[0].effect == 90 && back->layers[1].fx[1].effect == 91);
    CHECK(compositionToJson(*back) == text);

    nlohmann::json chain = effectsToJson(comp->layers[1].fx);
    chain[0]["effect"] = "Chroma Keys";
    EffectChain slots{};
    std::vector<std::string> unknown;
    effectsFromJson(chain, slots, &unknown);
    CHECK(unknown.size() == 1 && contains(unknown[0], "Unknown effect"));
    CHECK(slots[0].effect == -1 && slots[1].effect == 91);
}

}

int main() {
    const fs::path data = fs::temp_directory_path() / "nyrexvj_effect_catalog_test";
    std::error_code ec;
    fs::remove_all(data, ec);
    fs::create_directories(data, ec);
    setDataDir(data);
    testLimits();
    testSourceCounts();
    testCatalogPage();
    testNewEffectsAreAppended();
    testFootersStayTheSameForOldEffects();
    testFilesWithOldEffectsStayTheSame();
    testFilesWithNewEffects();
    testFilesWithKeyEffects();
    fs::remove_all(data, ec);
    return testing::finish();
}
