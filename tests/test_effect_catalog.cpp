#include "check.hpp"

#include "core/composition.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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
    CHECK(effects.size() == 85);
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
            CHECK(def->name == "Transform" || def->name == "Slice Transform");
        }
        CHECK(!def->body.empty() || def->transformKind != 0);
    }
    CHECK(transforms == 2);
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
    CHECK(generators == 43);
    CHECK(meshes == 7);
    CHECK(particles == 9);
    CHECK(live == 20);
    CHECK(routes == 13);
    CHECK(names.size() == 92);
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

    CHECK(text.find("85 effects") != std::string::npos);
    CHECK(text.find("92 built-in source entries") != std::string::npos);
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
    fs::remove_all(data, ec);
    return testing::finish();
}
