#include "check.hpp"

#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/transition_names.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/gl_transition.hpp"
#include "render/shader_source.hpp"
#include "render/transition_library.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace fs = std::filesystem;

namespace {

const char* kSample = R"glsl(// Author: Some One
// License: MIT
// Description: Slides with a colour
// Tags: slide, colour
// @range(0.0, 2.0)
uniform float uStrength; // = 1.5
uniform ivec2 grid; // = ivec2(8, 5)
uniform vec3 tint /* = vec3(0.2, 0.4, 1.0) */;
uniform bool reverse; // = true
uniform vec2 direction; // = vec2(-1.0, 1.0)
vec4 transition (vec2 uv) {
    float shift = reverse ? progress : 1.0 - progress;
    vec4 mixed = mix(getFromColor(uv + direction * shift * uStrength * 0.01), getToColor(uv), progress);
    return vec4(mixed.rgb * mix(vec3(1.0), tint, 0.0) + float(grid.x) * 0.0 * ratio, mixed.a);
}
)glsl";

void setDataDir(const std::string& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
#endif
}

void writeFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

const nvj::ShaderParam* paramNamed(const nvj::ShaderPlan& plan, const std::string& label) {
    for (const nvj::ShaderParam& param : plan.params) {
        if (param.label == label) {
            return &param;
        }
    }
    return nullptr;
}

void testInfo() {
    CHECK(nvj::looksLikeGlTransition(kSample));
    CHECK(!nvj::looksLikeGlTransition("void main() { fragColor = vec4(1.0); }"));
    CHECK(!nvj::looksLikeGlTransition("// vec4 transition(vec2 uv) uses getToColor\nvoid main() {}"));
    const nvj::ShaderInfo info = nvj::readGlTransitionInfo(kSample);
    CHECK(info.credit == "Some One" && info.license == "MIT" && info.description == "Slides with a colour");
    CHECK(info.categories.size() == 2);
    CHECK(nvj::spacedName("DirectionalWarp") == "Directional Warp");
    CHECK(nvj::spacedName("angular") == "Angular");
    CHECK(nvj::spacedName("GridFlip") == "Grid Flip");
}

void testControls() {
    const nvj::ShaderSource source = nvj::prepareShaderSource(kSample);
    CHECK(source.ok && source.plan && source.plan->transition);
    if (!source.plan) {
        std::fprintf(stderr, "%s\n", source.error.c_str());
        return;
    }
    const nvj::ShaderPlan& plan = *source.plan;
    CHECK(plan.info.credit == "Some One" && plan.info.license == "MIT");
    CHECK(plan.params.size() == 5);
    const nvj::ShaderParam* strength = paramNamed(plan, "Strength");
    CHECK(strength && strength->kind == nvj::ShaderParamKind::Float && strength->def[0] == 1.5f && strength->min[0] == 0.0f && strength->max[0] == 2.0f);
    const nvj::ShaderParam* grid = paramNamed(plan, "Grid");
    CHECK(grid && grid->kind == nvj::ShaderParamKind::Point && grid->def[0] == 8.0f && grid->def[1] == 5.0f);
    const nvj::ShaderParam* tint = paramNamed(plan, "Tint");
    CHECK(tint && tint->kind == nvj::ShaderParamKind::Color && std::fabs(tint->def[2] - 1.0f) < 1e-6f);
    const nvj::ShaderParam* reverse = paramNamed(plan, "Reverse");
    CHECK(reverse && reverse->kind == nvj::ShaderParamKind::Bool && reverse->def[0] == 1.0f);
    const std::string text = nvj::planPassFragmentSource(plan, source.shadertoy, 0);
    CHECK(contains(text, "getFromColor") && contains(text, "uOpaque"));
}

void testRefusals() {
    const nvj::ShaderSource picture = nvj::prepareShaderSource("uniform sampler2D luma;\nvec4 transition(vec2 uv) { return mix(getFromColor(uv), getToColor(uv), texture2D(luma, uv).r); }\n");
    CHECK(!picture.ok && contains(picture.error, "luma"));
    std::string many;
    for (int i = 0; i < 70; ++i) {
        many += "uniform float p" + std::to_string(i) + "; // = 1.0\n";
    }
    CHECK(!nvj::prepareShaderSource(many + "vec4 transition(vec2 uv) { return mix(getFromColor(uv), getToColor(uv), progress); }\n").ok);
}

void testDesktopFiles() {
    const std::string body = "vec4 transition(vec2 uv) { return mix(getFromColor(uv), getToColor(uv), progress); }\n";
    const nvj::ShaderSource source = nvj::prepareShaderSource("uniform float size = 0.25;\nuniform vec2 centre = vec2(0.5, 0.75), shift = vec2(\n0.125);\nuniform bool turned = true; // = false\nuniform float wide /* = 2.0 */ = 3.0;\n" + body);
    CHECK(source.ok && source.plan && source.plan->params.size() == 5);
    if (source.plan) {
        const nvj::ShaderParam* size = paramNamed(*source.plan, "Size");
        const nvj::ShaderParam* centre = paramNamed(*source.plan, "Centre");
        const nvj::ShaderParam* shift = paramNamed(*source.plan, "Shift");
        const nvj::ShaderParam* turned = paramNamed(*source.plan, "Turned");
        const nvj::ShaderParam* wide = paramNamed(*source.plan, "Wide");
        CHECK(size && size->def[0] == 0.25f);
        CHECK(centre && centre->def[0] == 0.5f && centre->def[1] == 0.75f);
        CHECK(shift && shift->def[0] == 0.125f && shift->def[1] == 0.125f);
        CHECK(turned && turned->def[0] == 1.0f);
        CHECK(wide && wide->def[0] == 3.0f);
    }
    const nvj::ShaderSource list = nvj::prepareShaderSource("uniform float weights[4];\n" + body);
    CHECK(!list.ok && contains(list.error, "weights") && contains(list.error, "float[]"));
    const nvj::ShaderSource other = nvj::prepareShaderSource("uniform vec2[2] points;\n" + body);
    CHECK(!other.ok && contains(other.error, "points") && contains(other.error, "vec2[]"));
    CHECK(!nvj::prepareShaderSource("uniform float open = vec2(1.0").ok);
    CHECK(!nvj::prepareShaderSource("uniform float open[" + body).ok);
}

void testCollection() {
    const std::vector<nvj::TransitionDef>& library = nvj::transitionLibrary();
    size_t shipped = 0;
    std::set<std::string> titles;
    for (size_t i = 0; i < library.size(); ++i) {
        if (library[i].origin != nvj::TransitionOrigin::Collection) {
            continue;
        }
        ++shipped;
        const bool clear = contains(library[i].about.license, "MIT") || contains(library[i].about.license, "BSD");
        CHECK(clear);
        CHECK(!library[i].about.credit.empty());
        CHECK(nvj::isTransitionLibraryName(library[i].name));
        const bool loaded = nvj::loadTransitionPlan(i);
        if (!loaded || !clear) {
            std::fprintf(stderr, "%s: %s\n", library[i].name.c_str(), library[i].error.c_str());
        }
        CHECK(loaded && library[i].usable());
        titles.insert(library[i].title);
    }
    CHECK(shipped >= 100);
    CHECK(titles.size() == shipped);
}

void testNames() {
    const int type = nvj::namedTransition("Transition: gl/Wind");
    CHECK(nvj::isNamedTransition(type) && nvj::namedTransition("Transition: gl/Wind") == type);
    CHECK(std::string(nvj::transitionName(type)) == "Transition: gl/Wind" && nvj::transitionFromName("Transition: gl/Wind") == type);
    CHECK(nvj::namedTransition("Wind") < 0 && !nvj::knownTransition(-1) && !nvj::knownTransition(999));
    nvj::Composition comp;
    comp.layers[0].transitionType = type;
    comp.layers[0].transitionSeconds = 1.0f;
    comp.layers[1].setCell(2, 0);
    comp.layers[1].transport[2].transition = nvj::namedTransition("Transition: video/Logo");
    nvj::normalizeDecks(comp);
    std::string error;
    nvj::Composition back;
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(comp), back, error));
    CHECK(back.layers[0].transitionType == type);
    CHECK(back.layers[1].transport[2].transition == comp.layers[1].transport[2].transition);
}

void testSetups() {
    nvj::DeckSettings settings;
    nvj::chooseDeckTransition(settings, "Transition: a");
    settings.transitionValues[0] = 0.25f;
    nvj::chooseDeckTransition(settings, "Transition: b");
    CHECK(settings.transitionValues[0] == nvj::kClipValueUnset);
    settings.transitionValues[1] = 0.5f;
    CHECK(nvj::transitionValuesOf(settings, "Transition: a")[0] == 0.25f);
    nvj::chooseDeckTransition(settings, "Transition: a");
    CHECK(settings.transitionValues[0] == 0.25f && nvj::transitionValuesOf(settings, "Transition: b")[1] == 0.5f);
    nvj::editTransitionValues(settings, "Transition: c")[2] = 3.0f;
    nvj::Composition comp;
    comp.deckSettings = settings;
    nvj::normalizeDecks(comp);
    std::string error;
    nvj::Composition back;
    CHECK(nvj::compositionFromJson(nvj::compositionToJson(comp), back, error));
    CHECK(back.deckSettings == comp.deckSettings);
}

void testFolder() {
    const fs::path root = fs::temp_directory_path() / "nvj_gl_transition_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "in", ec);
    setDataDir((root / "data").string());
    writeFile(root / "in" / "OwnSlide.glsl", kSample);
    const nvj::ImportResult imported = nvj::importAsset((root / "in" / "OwnSlide.glsl").string());
    CHECK(imported.kind == nvj::ImportKind::Shader && imported.added);
    CHECK(fs::exists(root / "data" / "transitions" / "OwnSlide.glsl"));
    writeFile(root / "in" / "Plain.glsl", "void main() { fragColor = vec4(1.0); }\n");
    nvj::importAsset((root / "in" / "Plain.glsl").string());
    CHECK(fs::exists(root / "data" / "shaders" / "Plain.glsl"));
    writeFile(root / "data" / "transitions" / "Logo.nyxwipe", "{\"format\": \"nyrexvj-video-transition\", \"version\": 1, \"kind\": \"stinger\", \"clip\": \"Video: logo\"}");
    writeFile(root / "data" / "transitions" / "NoTransition.glsl", "void main() { fragColor = vec4(1.0); }\n");

    const nvj::TransitionNews news = nvj::readTransitionNews(nvj::transitionSnapshot());
    CHECK(news.read.size() == 3);
    const nvj::TransitionScan scan = nvj::adoptTransitionNews(news);
    CHECK(scan.added == 3);
    const int own = nvj::customTransitionIndex("Transition: OwnSlide");
    const int logo = nvj::customTransitionIndex("Transition: video/Logo");
    const int wrong = nvj::customTransitionIndex("Transition: NoTransition");
    CHECK(own >= 0 && logo >= 0 && wrong >= 0);
    if (own >= 0 && logo >= 0 && wrong >= 0) {
        const std::vector<nvj::TransitionDef>& library = nvj::transitionLibrary();
        CHECK(library[static_cast<size_t>(own)].usable() && library[static_cast<size_t>(own)].title == "Own Slide" && library[static_cast<size_t>(own)].about.credit == "Some One");
        CHECK(library[static_cast<size_t>(logo)].video && library[static_cast<size_t>(logo)].video->clip == "Video: logo");
        CHECK(!library[static_cast<size_t>(wrong)].usable() && contains(library[static_cast<size_t>(wrong)].error, "not a transition"));
    }
    CHECK(!nvj::readTransitionNews(nvj::transitionSnapshot()).any());
    fs::remove(root / "data" / "transitions" / "Logo.nyxwipe", ec);
    nvj::refreshCustomTransitions();
    CHECK(logo >= 0 && !nvj::transitionLibrary()[static_cast<size_t>(logo)].usable());
    fs::remove_all(root, ec);
}

}

int main() {
    testInfo();
    testControls();
    testRefusals();
    testDesktopFiles();
    testCollection();
    testNames();
    testSetups();
    testFolder();
    return testing::finish();
}
