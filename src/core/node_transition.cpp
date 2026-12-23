#include "core/node_transition.hpp"

#include "core/recovery.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <system_error>

namespace nvj {

namespace fs = std::filesystem;

namespace {

const char* kMarker = "// nyrexvj node transition: ";

const char* kPrelude = R"glsl(#define uAspect (uRes.x / uRes.y)

vec3 hc(float h) {
    return 0.5 + 0.5 * cos(6.28318 * (h + vec3(0.0, 0.33, 0.67)));
}

float vn(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

vec2 mrep(vec2 q) {
    return 1.0 - abs(mod(q, 2.0) - 1.0);
}

)glsl";

std::string paramLabel(const std::string& text, int index) {
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7F || c == '"' || c == '\\') {
            continue;
        }
        out.push_back(c);
    }
    if (out.empty()) {
        out = "Control " + std::to_string(index + 1);
    }
    return out;
}

std::string number(float value) {
    return formatShaderFloat(value);
}

fs::path utf8Path(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

}

const char* nodeFilePrelude() {
    return kPrelude;
}

const char* nodePersonHelper() {
    return R"glsl(uniform sampler2D uPerson;
uniform float uPersonOn;
uniform vec2 uPersonFit;

float personMask(vec2 uv) {
    vec2 q = (uv - 0.5) * uPersonFit + 0.5;
    vec2 inside = step(vec2(0.0), q) * step(q, vec2(1.0));
    return texture(uPerson, vec2(q.x, 1.0 - q.y)).r * inside.x * inside.y;
}

)glsl";
}

std::string CompiledTransition::firstError() const {
    return errors.empty() ? std::string() : errors.front().message;
}

std::string transitionMarkerLine(const std::string& stem) {
    return std::string(kMarker) + stem;
}

bool isGeneratedTransition(const std::string& text, const std::string& stem) {
    const std::string marker = transitionMarkerLine(stem);
    if (text.compare(0, marker.size(), marker) != 0) {
        return false;
    }
    return text.size() == marker.size() || text[marker.size()] == '\n' || text[marker.size()] == '\r';
}

std::string transitionShaderFileName(const std::string& stem) {
    return stem + ".glsl";
}

CompiledTransition compileTransitionGraph(const GraphDocument& graph, const std::string& stem) {
    CompiledTransition result;
    if (graph.mode != GraphMode::Transition) {
        result.errors.push_back({-1, "This graph is an effect and not a transition"});
        return result;
    }
    const CompiledGraph compiled = compileGraph(graph);
    if (!compiled.ok) {
        result.errors = compiled.errors;
        return result;
    }
    bool from = false;
    bool to = false;
    const bool grouped = hasGroupNodes(graph);
    const GraphDocument* source = &graph;
    FlatGraph flat;
    if (grouped) {
        flat = flattenGraph(graph);
        source = &flat.graph;
    }
    std::array<bool, kGraphControls> controlUsed{};
    for (const GraphNode& node : source->nodes) {
        if (std::find(compiled.usedNodes.begin(), compiled.usedNodes.end(), grouped ? flat.origin[node.id] : node.id) == compiled.usedNodes.end()) {
            continue;
        }
        from = from || node.type == "transition_from";
        to = to || node.type == "transition_to";
        if (node.type == "control" && !node.values.empty()) {
            const int index = static_cast<int>(std::lround(node.values[0])) - 1;
            if (index >= 0 && index < kGraphControls) {
                controlUsed[static_cast<size_t>(index)] = true;
            }
        }
    }
    if (!from || !to) {
        result.errors.push_back({-1, "A transition needs both From Picture and To Picture connected to the Output"});
        return result;
    }
    std::string text = transitionMarkerLine(stem) + "\n#pragma nyrexvj transition\n";
    if (!compiled.inputs.empty()) {
        text += "#pragma nyrexvj node " + nodeInputsToLine(compiled.inputs) + "\n";
    }
    int used = 0;
    std::string packed = "vec4(";
    for (int i = 0; i < kGraphControls; ++i) {
        if (controlUsed[static_cast<size_t>(i)]) {
            const GraphControl& control = graph.controls[static_cast<size_t>(i)];
            text += "#pragma nyrexvj param ctl" + std::to_string(i + 1) + " float \"" + paramLabel(control.label, i) + "\" 0 1 " + number(std::clamp(control.value, 0.0f, 1.0f)) + "\n";
            if (i < 4) {
                packed += "ctl" + std::to_string(i + 1);
            }
            ++used;
        } else if (i < 4) {
            packed += "0.0";
        }
        if (i < 4) {
            packed += i + 1 < 4 ? ", " : ")";
        }
    }
    text += kPrelude;
    text += "float paramAt(int i) {\n";
    for (int i = 0; i < kGraphControls; ++i) {
        if (controlUsed[static_cast<size_t>(i)]) {
            text += "    if (i == " + std::to_string(i) + ") {\n        return ctl" + std::to_string(i + 1) + ";\n    }\n";
        }
    }
    text += "    return 0.0;\n}\n";
    if (compiled.glsl.find("personMask") != std::string::npos || compiled.glsl.find("uPerson") != std::string::npos) {
        text += nodePersonHelper();
    }
    text += compiled.glsl;
    text += "\nvoid main() {\n    vec4 p = " + packed + ";\n    fragColor = effect(vUv, p);\n}\n";
    result.ok = true;
    result.source = std::move(text);
    result.usedNodes = compiled.usedNodes;
    result.controls = used;
    result.hash = hashText(result.source);
    return result;
}

bool saveTransitionShader(const fs::path& folder, const std::string& stem, const std::string& source, std::string& error) {
    if (stem.empty()) {
        error = "Please enter a name";
        return false;
    }
    std::error_code ec;
    fs::create_directories(folder, ec);
    const fs::path target = folder / utf8Path(transitionShaderFileName(stem));
    if (fs::exists(target, ec)) {
        std::string existing;
        if (!readWholeFile(target, existing) || !isGeneratedTransition(existing, stem)) {
            error = "A shader file with this name already exists and was not made from this transition";
            return false;
        }
        if (existing == source) {
            return true;
        }
    }
    if (!writeFileAtomic(target, source)) {
        error = "Could not write the transition shader";
        return false;
    }
    return true;
}

bool removeTransitionShader(const fs::path& folder, const std::string& stem) {
    const fs::path target = folder / utf8Path(transitionShaderFileName(stem));
    std::error_code ec;
    if (!fs::is_regular_file(target, ec)) {
        return false;
    }
    std::string existing;
    if (!readWholeFile(target, existing) || !isGeneratedTransition(existing, stem)) {
        return false;
    }
    return fs::remove(target, ec) && !ec;
}

}

namespace nvj {

namespace {

const char* kSourceMarker = "// nyrexvj node source: ";

}

std::string sourceMarkerLine(const std::string& stem) {
    return std::string(kSourceMarker) + stem;
}

bool isGeneratedSource(const std::string& text, const std::string& stem) {
    const std::string marker = sourceMarkerLine(stem);
    if (text.compare(0, marker.size(), marker) != 0) {
        return false;
    }
    return text.size() == marker.size() || text[marker.size()] == '\n' || text[marker.size()] == '\r';
}

bool saveSourceShader(const std::filesystem::path& folder, const std::string& stem, const std::string& shaderFile, std::string& error) {
    if (stem.empty()) {
        error = "Please enter a name";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::string source = sourceMarkerLine(stem) + "\n" + shaderFile;
    const std::filesystem::path target = folder / std::filesystem::path(std::u8string(stem.begin(), stem.end()) + u8".glsl");
    if (std::filesystem::exists(target, ec)) {
        std::string existing;
        if (!readWholeFile(target, existing) || !isGeneratedSource(existing, stem)) {
            error = "A shader file with this name already exists and was not made from this source";
            return false;
        }
        if (existing == source) {
            return true;
        }
    }
    if (!writeFileAtomic(target, source)) {
        error = "Could not write the source shader";
        return false;
    }
    return true;
}

bool removeSourceShader(const std::filesystem::path& folder, const std::string& stem) {
    const std::filesystem::path target = folder / std::filesystem::path(std::u8string(stem.begin(), stem.end()) + u8".glsl");
    std::error_code ec;
    if (!std::filesystem::is_regular_file(target, ec)) {
        return false;
    }
    std::string existing;
    if (!readWholeFile(target, existing) || !isGeneratedSource(existing, stem)) {
        return false;
    }
    return std::filesystem::remove(target, ec) && !ec;
}

bool saveGraphShader(const std::filesystem::path& folder, const std::string& stem, const GraphDocument& graph, std::string& error) {
    error.clear();
    if (graph.mode == GraphMode::Transition) {
        const CompiledTransition made = compileTransitionGraph(graph, stem);
        if (!made.ok) {
            error = made.firstError();
            return false;
        }
        return saveTransitionShader(folder, stem, made.source, error);
    }
    if (graph.mode == GraphMode::Source) {
        const CompiledGraph made = compileGraph(graph);
        if (!made.ok) {
            error = made.firstError();
            return false;
        }
        return saveSourceShader(folder, stem, made.shaderFile, error);
    }
    return false;
}

}
