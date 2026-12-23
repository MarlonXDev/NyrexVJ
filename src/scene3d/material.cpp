#include "scene3d/material.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace nvj {

namespace {

const char* const kGlassShader = R"glsl(// nyrexvj-material 1
// name: Glass
// background: yes
// blend: replace
// param ior float 1.0 2.4 1.5 Index of refraction
// param refraction float 0 2 1 Refraction strength
// param dispersion float 0 1 0.05 Dispersion
// param fresnel float 0 1 0.5 Edge reflection
// param tint color 1 1 1 Tint
// param transmission float 0 1 0.95 Transmission
// param blur float 0 1 0 Frost

vec2 glassUv(MaterialInput m, vec3 n, float eta) {
    vec3 r = refract(-m.view, n, 1.0 / max(eta, 1.0));
    if (dot(r, r) < 1e-6) {
        r = reflect(-m.view, n);
    }
    float travel = refraction * uObjectRadius * 0.6;
    return m.screenUv + nyrexProject(m.position + r * travel) - nyrexProject(m.position - m.view * travel);
}

vec4 glassSample(vec2 uv) {
    if (blur <= 0.001) {
        return nyrexScene(uv);
    }
    vec2 s = uPixelSize * (1.0 + blur * 14.0);
    vec4 c = nyrexScene(uv) * 0.2;
    c += nyrexScene(uv + vec2(s.x, s.y)) * 0.2;
    c += nyrexScene(uv + vec2(-s.x, s.y)) * 0.2;
    c += nyrexScene(uv + vec2(s.x, -s.y)) * 0.2;
    c += nyrexScene(uv + vec2(-s.x, -s.y)) * 0.2;
    return c;
}

vec4 materialFragment(MaterialInput m) {
    vec3 n = nyrexNormalMap(m.normal, m.position, m.uv);
    float spread = dispersion * 0.08;
    vec4 red = glassSample(glassUv(m, n, ior - spread));
    vec4 green = glassSample(glassUv(m, n, ior));
    vec4 blue = glassSample(glassUv(m, n, ior + spread));
    vec4 behind = vec4(red.r, green.g, blue.b, (red.a + green.a + blue.a) / 3.0);
    float facing = clamp(dot(n, m.view), 0.0, 1.0);
    float f0 = pow((ior - 1.0) / (ior + 1.0), 2.0);
    float edge = clamp((f0 + (1.0 - f0) * pow(1.0 - facing, 5.0)) * fresnel * 2.0, 0.0, 1.0);
    vec3 passed = behind.rgb * tint * transmission;
    vec3 colour = passed * (1.0 - edge) + nyrexSky(reflect(-m.view, n)) * edge;
    float alpha = clamp(behind.a * (1.0 - edge) + edge, 0.0, 1.0);
    return vec4(alpha > 1e-4 ? colour / alpha : vec3(0.0), alpha);
}
)glsl";

const char* const kExampleShader = R"glsl(// nyrexvj-material 1
// name: Rim glow
// background: no
// blend: opaque
// param colour color 0.1 0.6 1.0 Colour
// param rim float 0 4 1.5 Rim strength
// param wobble float 0 1 0.2 Wobble on the kick

//@vertex
vec3 materialVertex(vec3 position, vec3 normal) {
    return position + normal * wobble * uKick * 0.08 * uMeshRadius;
}

//@fragment
vec4 materialFragment(MaterialInput m) {
    float facing = clamp(dot(m.normal, m.view), 0.0, 1.0);
    vec3 base = colour * (0.25 + 0.75 * facing);
    vec3 glow = colour * pow(1.0 - facing, 3.0) * rim * (1.0 + uBass);
    return vec4(base + glow, 1.0);
}
)glsl";

std::string trim(std::string_view s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return std::string(s.substr(a, b - a));
}

std::string lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) {
            ++i;
        }
        size_t j = i;
        while (j < s.size() && !std::isspace(static_cast<unsigned char>(s[j]))) {
            ++j;
        }
        if (j > i) {
            out.push_back(s.substr(i, j - i));
        }
        i = j;
    }
    return out;
}

bool readNumber(const std::string& text, float& out) {
    if (text.empty() || text.size() > 24) {
        return false;
    }
    char* end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || !std::isfinite(value)) {
        return false;
    }
    out = value;
    return true;
}

bool validParamName(const std::string& name) {
    if (name.empty() || name.size() > kMaterialMaxParamNameBytes) {
        return false;
    }
    if (!std::islower(static_cast<unsigned char>(name[0]))) {
        return false;
    }
    for (const char c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
            return false;
        }
    }
    static const char* const reserved[] = {"main", "nyrex", "gl_", "uparam", "materialfragment", "materialvertex", "materialinput", "texture", "float", "int", "vec2", "vec3", "vec4", "bool", "mat3", "mat4", "if", "else", "for", "while", "return", "in", "out", "inout", "const", "uniform", "true", "false", "void", "struct", "discard", "break", "continue", "do", "switch", "case", "default", "sampler2d", "position", "normal", "uv", "color", "view", "screenuv", "depth", "frontfacing", "m"};
    const std::string low = lower(name);
    for (const char* word : reserved) {
        const std::string w = word;
        if (w == "nyrex" || w == "gl_") {
            if (low.rfind(w, 0) == 0) {
                return false;
            }
        } else if (low == w) {
            return false;
        }
    }
    return true;
}

bool containsWord(const std::string& code, const char* word) {
    const size_t length = std::char_traits<char>::length(word);
    size_t at = code.find(word);
    while (at != std::string::npos) {
        const bool before = at == 0 || !(std::isalnum(static_cast<unsigned char>(code[at - 1])) || code[at - 1] == '_');
        const size_t after = at + length;
        const bool behind = after >= code.size() || !(std::isalnum(static_cast<unsigned char>(code[after])) || code[after] == '_');
        if (before && behind) {
            return true;
        }
        at = code.find(word, at + 1);
    }
    return false;
}

int lineOfWord(std::string_view text, const char* word) {
    const std::string code(text);
    const size_t at = code.find(word);
    if (at == std::string::npos) {
        return 0;
    }
    return static_cast<int>(std::count(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(at), '\n')) + 1;
}

MaterialShaderInfo failed(MaterialShaderInfo info, std::string message, int line) {
    info.ok = false;
    info.error = std::move(message);
    info.errorLine = line;
    return info;
}

}

bool operator==(const GlassSettings& a, const GlassSettings& b) {
    return a.ior == b.ior && a.refraction == b.refraction && a.dispersion == b.dispersion && a.fresnel == b.fresnel && a.tint == b.tint && a.transmission == b.transmission && a.blur == b.blur;
}

void clampGlass(GlassSettings& glass) {
    const auto fit = [](float value, float low, float high, float fallback) { return std::isfinite(value) ? std::clamp(value, low, high) : fallback; };
    const GlassSettings defaults;
    glass.ior = fit(glass.ior, kGlassMinIor, kGlassMaxIor, defaults.ior);
    glass.refraction = fit(glass.refraction, 0.0f, kGlassMaxRefraction, defaults.refraction);
    glass.dispersion = fit(glass.dispersion, 0.0f, 1.0f, defaults.dispersion);
    glass.fresnel = fit(glass.fresnel, 0.0f, 1.0f, defaults.fresnel);
    for (float& c : glass.tint) {
        c = fit(c, 0.0f, 1.0f, 1.0f);
    }
    glass.transmission = fit(glass.transmission, 0.0f, 1.0f, defaults.transmission);
    glass.blur = fit(glass.blur, 0.0f, 1.0f, defaults.blur);
}

const std::vector<GlassPreset>& glassPresets() {
    static const std::vector<GlassPreset> presets = {
        {"clear", "Clear Glass", {1.5f, 1.0f, 0.03f, 0.5f, {1.0f, 1.0f, 1.0f}, 0.96f, 0.0f}},
        {"crystal", "Crystal Prism", {1.7f, 1.4f, 0.35f, 0.7f, {0.95f, 0.97f, 1.0f}, 0.95f, 0.0f}},
        {"rainbow", "Rainbow Dispersion", {1.6f, 1.2f, 1.0f, 0.45f, {1.0f, 1.0f, 1.0f}, 0.97f, 0.0f}},
        {"frosted", "Frosted Glass", {1.45f, 0.8f, 0.05f, 0.35f, {0.92f, 0.95f, 1.0f}, 0.9f, 0.6f}},
    };
    return presets;
}

int glassPresetIndex(std::string_view key) {
    const std::vector<GlassPreset>& presets = glassPresets();
    for (size_t i = 0; i < presets.size(); ++i) {
        if (key == presets[i].key) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

MaterialValues glassValues(const GlassSettings& source) {
    GlassSettings glass = source;
    clampGlass(glass);
    MaterialValues values{};
    const auto put = [&](GlassSlot slot, float x, float y = 0.0f, float z = 0.0f) {
        const size_t at = static_cast<size_t>(slot) * 4;
        values[at] = x;
        values[at + 1] = y;
        values[at + 2] = z;
    };
    put(GlassSlot::Ior, glass.ior);
    put(GlassSlot::Refraction, glass.refraction);
    put(GlassSlot::Dispersion, glass.dispersion);
    put(GlassSlot::Fresnel, glass.fresnel);
    put(GlassSlot::Tint, glass.tint[0], glass.tint[1], glass.tint[2]);
    put(GlassSlot::Transmission, glass.transmission);
    put(GlassSlot::Blur, glass.blur);
    return values;
}

bool isMaterialShaderText(std::string_view text) {
    size_t i = 0;
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
    }
    if (i + 3 <= text.size() && static_cast<unsigned char>(text[i]) == 0xEF && static_cast<unsigned char>(text[i + 1]) == 0xBB && static_cast<unsigned char>(text[i + 2]) == 0xBF) {
        i += 3;
    }
    const std::string_view rest = text.substr(i);
    if (rest.rfind("//", 0) != 0) {
        return false;
    }
    const size_t end = rest.find('\n');
    const std::string first = lower(trim(rest.substr(2, end == std::string_view::npos ? std::string_view::npos : end - 2)));
    return first.rfind("nyrexvj-material", 0) == 0;
}

MaterialShaderInfo parseMaterialShader(std::string_view text) {
    MaterialShaderInfo info;
    if (text.size() > kMaterialMaxShaderBytes) {
        return failed(info, "The material shader is larger than " + std::to_string(kMaterialMaxShaderBytes / 1024) + " KiB", 0);
    }
    if (!isMaterialShaderText(text)) {
        return failed(info, "The first line must be // nyrexvj-material 1", 1);
    }
    std::vector<std::string> lines;
    size_t begin = 0;
    while (begin <= text.size()) {
        size_t end = text.find('\n', begin);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string line(text.substr(begin, end - begin));
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
        begin = end + 1;
    }
    size_t index = 0;
    while (index < lines.size() && trim(lines[index]).empty()) {
        ++index;
    }
    {
        std::string first = trim(lines[index]);
        if (first.size() >= 3 && static_cast<unsigned char>(first[0]) == 0xEF) {
            first = first.substr(3);
        }
        const std::vector<std::string> parts = words(trim(std::string_view(first).substr(2)));
        int version = 1;
        if (parts.size() >= 2) {
            float number = 0.0f;
            if (!readNumber(parts[1], number) || number < 1.0f || number != std::floor(number)) {
                return failed(info, "The version in the first line is not a whole number", static_cast<int>(index) + 1);
            }
            version = static_cast<int>(number);
        }
        if (version > kMaterialShaderVersion) {
            return failed(info, "This material shader is made for a newer NyrexVJ (version " + std::to_string(version) + ")", static_cast<int>(index) + 1);
        }
        info.version = version;
        ++index;
    }
    while (index < lines.size()) {
        const std::string line = trim(lines[index]);
        if (line.empty()) {
            ++index;
            continue;
        }
        if (line.rfind("//", 0) != 0 || line.rfind("//@", 0) == 0) {
            break;
        }
        const std::string body = trim(std::string_view(line).substr(2));
        const int lineNumber = static_cast<int>(index) + 1;
        const std::string lowBody = lower(body);
        if (lowBody.rfind("name:", 0) == 0) {
            info.name = trim(std::string_view(body).substr(5));
            if (info.name.size() > kMaterialMaxNameBytes) {
                info.name.resize(kMaterialMaxNameBytes);
            }
        } else if (lowBody.rfind("background:", 0) == 0) {
            const std::string value = lower(trim(std::string_view(body).substr(11)));
            if (value == "yes" || value == "true") {
                info.background = true;
            } else if (value == "no" || value == "false") {
                info.background = false;
            } else {
                return failed(info, "background must be yes or no", lineNumber);
            }
        } else if (lowBody.rfind("blend:", 0) == 0) {
            const std::string value = lower(trim(std::string_view(body).substr(6)));
            if (value == "opaque") {
                info.blend = MaterialBlend::Opaque;
            } else if (value == "alpha") {
                info.blend = MaterialBlend::Alpha;
            } else if (value == "replace") {
                info.blend = MaterialBlend::Replace;
            } else {
                return failed(info, "blend must be opaque, alpha or replace", lineNumber);
            }
        } else if (lowBody.rfind("param ", 0) == 0) {
            const std::vector<std::string> parts = words(body);
            if (parts.size() < 3) {
                return failed(info, "A param line needs a name and a type", lineNumber);
            }
            if (static_cast<int>(info.params.size()) >= kMaterialMaxParams) {
                return failed(info, "A material shader can have " + std::to_string(kMaterialMaxParams) + " params at most", lineNumber);
            }
            MaterialParam param;
            param.name = parts[1];
            if (!validParamName(param.name)) {
                return failed(info, "The param name '" + utf::cut(param.name, kMaterialMaxParamNameBytes) + "' is not allowed: start with a small letter, use letters, digits and _ only, and do not use GLSL words", lineNumber);
            }
            if (materialParamIndex(info, param.name) >= 0) {
                return failed(info, "The param name '" + param.name + "' is used twice", lineNumber);
            }
            const std::string type = lower(parts[2]);
            size_t labelAt = 0;
            if (type == "float") {
                if (parts.size() < 6) {
                    return failed(info, "A float param needs low, high and default values", lineNumber);
                }
                float low = 0.0f;
                float high = 0.0f;
                float value = 0.0f;
                if (!readNumber(parts[3], low) || !readNumber(parts[4], high) || !readNumber(parts[5], value) || !(high > low)) {
                    return failed(info, "The numbers of the float param '" + param.name + "' are not valid, high must be above low", lineNumber);
                }
                param.kind = MaterialParamKind::Float;
                param.low = low;
                param.high = high;
                param.fallback = {std::clamp(value, low, high), 0.0f, 0.0f, 0.0f};
                labelAt = 6;
            } else if (type == "color" || type == "colour") {
                if (parts.size() < 6) {
                    return failed(info, "A color param needs red, green and blue values", lineNumber);
                }
                std::array<float, 3> rgb{};
                for (size_t c = 0; c < 3; ++c) {
                    if (!readNumber(parts[3 + c], rgb[c])) {
                        return failed(info, "The color of the param '" + param.name + "' is not valid", lineNumber);
                    }
                    rgb[c] = std::clamp(rgb[c], 0.0f, 1.0f);
                }
                param.kind = MaterialParamKind::Color;
                param.low = 0.0f;
                param.high = 1.0f;
                param.fallback = {rgb[0], rgb[1], rgb[2], 1.0f};
                labelAt = 6;
            } else {
                return failed(info, "The param type must be float or color", lineNumber);
            }
            std::string label;
            for (size_t w = labelAt; w < parts.size(); ++w) {
                if (!label.empty()) {
                    label.push_back(' ');
                }
                label += parts[w];
            }
            param.label = label.empty() ? param.name : utf::cut(label, kMaterialMaxLabelBytes);
            info.params.push_back(std::move(param));
        }
        ++index;
    }
    enum class Section { Shared, Vertex, Fragment };
    Section section = Section::Shared;
    bool anyMarker = false;
    std::string* out = &info.shared;
    info.sharedLine = static_cast<int>(index) + 1;
    for (; index < lines.size(); ++index) {
        const std::string line = trim(lines[index]);
        const std::string low = lower(line);
        if (low == "//@vertex" || low == "//@fragment") {
            const Section next = low == "//@vertex" ? Section::Vertex : Section::Fragment;
            if ((next == Section::Vertex && info.hasVertex) || (next == Section::Fragment && !info.fragment.empty() && anyMarker && section == Section::Fragment)) {
                return failed(info, "The section " + line + " is there twice", static_cast<int>(index) + 1);
            }
            anyMarker = true;
            section = next;
            if (next == Section::Vertex) {
                info.hasVertex = true;
                info.vertexLine = static_cast<int>(index) + 2;
                out = &info.vertex;
            } else {
                info.fragmentLine = static_cast<int>(index) + 2;
                out = &info.fragment;
            }
            continue;
        }
        out->append(lines[index]);
        out->push_back('\n');
    }
    if (!anyMarker) {
        info.fragment = std::move(info.shared);
        info.shared.clear();
        info.fragmentLine = info.sharedLine;
    }
    const std::string all = info.shared + info.vertex + info.fragment;
    static const char* const banned[] = {"uniform", "layout", "attribute", "varying", "buffer", "shared", "sampler1D", "sampler3D", "samplerCube", "image2D", "imageStore", "imageLoad", "atomicAdd", "gl_FragColor", "gl_FragData"};
    for (const char* word : banned) {
        if (containsWord(all, word)) {
            int line = lineOfWord(text, word);
            return failed(info, std::string("'") + word + "' is not allowed in a material shader; NyrexVJ gives the inputs, the params and the textures", line);
        }
    }
    for (const char* directive : {"#version", "#extension", "#line", "#include"}) {
        if (all.find(directive) != std::string::npos) {
            return failed(info, std::string("'") + directive + "' is not allowed in a material shader", lineOfWord(text, directive));
        }
    }
    if (info.hasVertex && !containsWord(info.shared + info.vertex, "materialVertex")) {
        return failed(info, "The //@vertex section needs vec3 materialVertex(vec3 position, vec3 normal)", info.vertexLine);
    }
    if (!containsWord(info.shared + info.fragment, "materialFragment")) {
        return failed(info, "The shader needs vec4 materialFragment(MaterialInput m)", info.fragmentLine);
    }
    info.ok = true;
    return info;
}

int materialParamIndex(const MaterialShaderInfo& info, std::string_view name) {
    for (size_t i = 0; i < info.params.size(); ++i) {
        if (info.params[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

MaterialValues materialDefaults(const MaterialShaderInfo& info) {
    MaterialValues values{};
    for (size_t i = 0; i < info.params.size() && i < static_cast<size_t>(kMaterialMaxParams); ++i) {
        for (size_t c = 0; c < 4; ++c) {
            values[i * 4 + c] = info.params[i].fallback[c];
        }
    }
    return values;
}

float clampParamValue(const MaterialParam& param, float value) {
    if (!std::isfinite(value)) {
        return param.fallback[0];
    }
    return std::clamp(value, param.low, param.high);
}

std::string materialParamDefines(const MaterialShaderInfo& info) {
    std::string out;
    for (size_t i = 0; i < info.params.size(); ++i) {
        const MaterialParam& param = info.params[i];
        out += "#define " + param.name + " uParam[" + std::to_string(i) + "]" + (param.kind == MaterialParamKind::Color ? ".rgb" : ".x") + "\n";
    }
    return out;
}

std::string materialCompileLog(std::string_view pass, std::string_view driverLog) {
    std::string out = std::string(pass) + ":\n";
    size_t begin = 0;
    while (begin < driverLog.size()) {
        size_t end = driverLog.find('\n', begin);
        if (end == std::string_view::npos) {
            end = driverLog.size();
        }
        const std::string line = trim(driverLog.substr(begin, end - begin));
        begin = end + 1;
        if (line.empty()) {
            continue;
        }
        size_t i = 0;
        int lineNumber = 0;
        size_t restAt = std::string::npos;
        while (i < line.size()) {
            if (std::isdigit(static_cast<unsigned char>(line[i]))) {
                size_t j = i;
                while (j < line.size() && std::isdigit(static_cast<unsigned char>(line[j]))) {
                    ++j;
                }
                if (j < line.size() && (line[j] == ':' || line[j] == '(')) {
                    const char open = line[j];
                    size_t k = j + 1;
                    size_t numberStart = k;
                    while (k < line.size() && std::isdigit(static_cast<unsigned char>(line[k]))) {
                        ++k;
                    }
                    if (k > numberStart && (open == ':' || (k < line.size() && line[k] == ')'))) {
                        lineNumber = std::atoi(line.substr(numberStart, k - numberStart).c_str());
                        if (open == '(') {
                            ++k;
                        }
                        while (k < line.size() && line[k] == '(') {
                            while (k < line.size() && line[k] != ')') {
                                ++k;
                            }
                            if (k < line.size()) {
                                ++k;
                            }
                        }
                        while (k < line.size() && (line[k] == ':' || line[k] == ' ')) {
                            ++k;
                        }
                        restAt = k;
                        break;
                    }
                }
                i = j;
                continue;
            }
            ++i;
        }
        if (lineNumber > 0 && restAt != std::string::npos) {
            std::string rest = line.substr(restAt);
            const std::string lowRest = lower(rest);
            if (lowRest.rfind("error", 0) != 0 && lowRest.rfind("warning", 0) != 0) {
                const std::string lowLine = lower(line);
                rest = (lowLine.find("warning") != std::string::npos && lowLine.find("warning") < restAt ? "warning: " : "error: ") + rest;
            }
            out += "0:" + std::to_string(lineNumber) + ": " + rest + "\n";
        } else {
            out += line + "\n";
        }
    }
    return out;
}

const std::string& glassShaderText() {
    static const std::string text = kGlassShader;
    return text;
}

const std::string& exampleMaterialShaderText() {
    static const std::string text = kExampleShader;
    return text;
}

const char* materialShadingKey(MaterialShading shading) {
    switch (shading) {
    case MaterialShading::Glass:
        return "glass";
    case MaterialShading::Custom:
        return "custom";
    case MaterialShading::Standard:
        break;
    }
    return "standard";
}

bool materialShadingFromKey(std::string_view key, MaterialShading& shading) {
    for (int i = 0; i < kMaterialShadingCount; ++i) {
        if (key == materialShadingKey(static_cast<MaterialShading>(i))) {
            shading = static_cast<MaterialShading>(i);
            return true;
        }
    }
    return false;
}

const char* materialBlendKey(MaterialBlend blend) {
    switch (blend) {
    case MaterialBlend::Alpha:
        return "alpha";
    case MaterialBlend::Replace:
        return "replace";
    case MaterialBlend::Opaque:
        break;
    }
    return "opaque";
}

}
