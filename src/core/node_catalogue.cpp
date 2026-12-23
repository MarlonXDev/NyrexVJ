#include "core/node_graph.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

PortSpec fin(const char* name, float value, float minimum = -16.0f, float maximum = 16.0f) {
    PortSpec port;
    port.name = name;
    port.type = PortType::Float;
    port.value = value;
    port.minimum = minimum;
    port.maximum = maximum;
    return port;
}

PortSpec gin(const char* name, float value, float minimum = -16.0f, float maximum = 16.0f) {
    PortSpec port = fin(name, value, minimum, maximum);
    port.generic = true;
    return port;
}

PortSpec vin(const char* name, PortType type, const char* expression) {
    PortSpec port;
    port.name = name;
    port.type = type;
    port.expression = expression;
    return port;
}

PortSpec out(const char* name, PortType type) {
    PortSpec port;
    port.name = name;
    port.type = type;
    return port;
}

PortSpec gout(const char* name) {
    PortSpec port;
    port.name = name;
    port.type = PortType::Float;
    port.generic = true;
    return port;
}

ConstSpec cst(const char* name, float value, float minimum, float maximum, bool integer = false, const char* choices = nullptr) {
    ConstSpec spec;
    spec.name = name;
    spec.value = value;
    spec.minimum = minimum;
    spec.maximum = maximum;
    spec.integer = integer;
    spec.choices = choices;
    return spec;
}

NodeSpec make(const char* id, const char* title, const char* category, std::vector<PortSpec> inputs, std::vector<PortSpec> outputs, std::vector<ConstSpec> consts, const char* code) {
    NodeSpec spec;
    spec.id = id;
    spec.title = title;
    spec.category = category;
    spec.inputs = std::move(inputs);
    spec.outputs = std::move(outputs);
    spec.consts = std::move(consts);
    spec.code = code;
    return spec;
}

const char* kUv = "uv";
const char* kChannels = "All,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16";
const char* kStarts = "Keep running,Reset on clip start";
const char* kCentered = "(uv - 0.5) * vec2(uAspect, 1.0)";

std::vector<NodeSpec> buildCatalogue() {
    std::vector<NodeSpec> n;
    const PortType F = PortType::Float;
    const PortType V2 = PortType::Vec2;
    const PortType V3 = PortType::Vec3;
    const PortType V4 = PortType::Vec4;

    {
        NodeSpec s = make("picture", "Picture", "Input", {}, {out("Colour", V4)}, {}, "{o0} = texture(uTex, uv);");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("previous", "Previous Picture", "Input", {}, {out("Colour", V4)}, {}, "{o0} = texture(uPrev, uv);");
        s.reads = 1;
        s.scope = 3;
        s.usesPrevious = true;
        n.push_back(s);
    }
    n.push_back(make("uv", "UV", "Input", {}, {out("UV", V2)}, {}, "{o0} = uv;"));
    n.push_back(make("centered", "Centered UV", "Input", {}, {out("UV", V2)}, {}, "{o0} = (uv - 0.5) * vec2(uAspect, 1.0);"));
    n.push_back(make("time", "Time", "Input", {}, {out("Seconds", F)}, {}, "{o0} = uTime;"));
    n.push_back(make("beat", "Beat", "Input", {}, {out("Beats", F)}, {}, "{o0} = uBeat;"));
    n.push_back(make("audio", "Audio", "Input", {}, {out("Bass", F), out("Mid", F), out("High", F), out("Level", F), out("Kick", F)}, {},
                     "{o0} = uAudio.x;\n{o1} = uAudio.y;\n{o2} = uAudio.z;\n{o3} = uAudio.w;\n{o4} = uKick;"));
    n.push_back(make("spectrum", "Spectrum", "Input", {fin("Position", 0.5f, 0.0f, 1.0f)}, {out("Value", F)}, {}, "{o0} = spec({i0});"));
    n.push_back(make("waveform", "Waveform", "Input", {fin("Position", 0.5f, 0.0f, 1.0f)}, {out("Value", F)}, {}, "{o0} = wave({i0});"));
    n.push_back(make("control", "Control", "Input", {}, {out("Value", F)}, {cst("Control", 1.0f, 1.0f, 16.0f, true)}, "{o0} = paramAt({c0i} - 1);"));
    n.push_back(make("macro", "Macro", "Input", {}, {out("Value", F)}, {cst("Macro", 1.0f, 1.0f, 64.0f, true)}, "{o0} = {s}.x;"));
    {
        NodeSpec s = make("lfo", "LFO", "Input", {}, {out("Value", F)}, {cst("Shape", 0.0f, 0.0f, 3.0f, true, "Sine,Triangle,Saw,Square"), cst("Beats per cycle", 4.0f, 0.25f, 64.0f)}, "{o0} = nfxLfo(uBeat / {c1}, {c0i});");
        s.helpers = "nfxLfo";
        n.push_back(s);
    }
    n.push_back(make("number", "Number", "Input", {}, {out("Value", F)}, {cst("Value", 1.0f, -16.0f, 16.0f)}, "{o0} = {c0};"));
    n.push_back(make("colour", "Colour", "Input", {}, {out("Colour", V3)}, {cst("Red", 1.0f, 0.0f, 1.0f), cst("Green", 1.0f, 0.0f, 1.0f), cst("Blue", 1.0f, 0.0f, 1.0f)}, "{o0} = vec3({c0}, {c1}, {c2});"));
    n.push_back(make("vector2", "Vector 2", "Input", {}, {out("Vector", V2)}, {cst("X", 0.0f, -2.0f, 2.0f), cst("Y", 0.0f, -2.0f, 2.0f)}, "{o0} = vec2({c0}, {c1});"));

    n.push_back(make("add", "Add", "Maths", {gin("A", 0.0f), gin("B", 0.0f)}, {gout("Result")}, {}, "{o0} = {i0} + {i1};"));
    n.push_back(make("subtract", "Subtract", "Maths", {gin("A", 0.0f), gin("B", 0.0f)}, {gout("Result")}, {}, "{o0} = {i0} - {i1};"));
    n.push_back(make("multiply", "Multiply", "Maths", {gin("A", 1.0f), gin("B", 1.0f)}, {gout("Result")}, {}, "{o0} = {i0} * {i1};"));
    n.push_back(make("divide", "Divide", "Maths", {gin("A", 1.0f), gin("B", 1.0f)}, {gout("Result")}, {},
                     "{T} d{id} = {i1};\n{o0} = {i0} / (d{id} + {T}(0.00001) * (1.0 - step({T}(0.00001), abs(d{id}))));"));
    n.push_back(make("min", "Minimum", "Maths", {gin("A", 0.0f), gin("B", 1.0f)}, {gout("Result")}, {}, "{o0} = min({i0}, {i1});"));
    n.push_back(make("max", "Maximum", "Maths", {gin("A", 0.0f), gin("B", 1.0f)}, {gout("Result")}, {}, "{o0} = max({i0}, {i1});"));
    n.push_back(make("mix", "Mix", "Maths", {gin("A", 0.0f), gin("B", 1.0f), fin("Amount", 0.5f, 0.0f, 1.0f)}, {gout("Result")}, {}, "{o0} = mix({i0}, {i1}, {i2});"));
    n.push_back(make("clamp", "Clamp", "Maths", {gin("Value", 0.5f), fin("Lowest", 0.0f), fin("Highest", 1.0f)}, {gout("Result")}, {},
                     "{o0} = clamp({i0}, min({i1}, {i2}), max({i1}, {i2}));"));
    n.push_back(make("abs", "Absolute", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = abs({i0});"));
    n.push_back(make("negate", "Negate", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = -{i0};"));
    n.push_back(make("fract", "Fraction", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = fract({i0});"));
    n.push_back(make("floor", "Floor", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = floor({i0});"));
    n.push_back(make("sine", "Sine", "Maths", {gin("Radians", 0.0f)}, {gout("Result")}, {}, "{o0} = sin({i0});"));
    n.push_back(make("cosine", "Cosine", "Maths", {gin("Radians", 0.0f)}, {gout("Result")}, {}, "{o0} = cos({i0});"));
    n.push_back(make("power", "Power", "Maths", {gin("Base", 1.0f), gin("Exponent", 2.0f)}, {gout("Result")}, {}, "{o0} = pow(max({i0}, {T}(0.00001)), {i1});"));
    n.push_back(make("smoothstep", "Smooth Step", "Maths", {fin("From", 0.0f), fin("To", 1.0f), gin("Value", 0.5f)}, {gout("Result")}, {},
                     "{o0} = smoothstep({i0}, max({i1}, {i0} + 0.00001), {i2});"));
    n.push_back(make("step", "Step", "Maths", {fin("Edge", 0.5f), gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = step({i0}, {i1});"));
    n.push_back(make("length", "Length", "Maths", {gin("Value", 0.0f)}, {out("Length", F)}, {}, "{o0} = length({i0});"));
    n.push_back(make("remap", "Map Range", "Maths", {gin("Value", 0.5f), fin("From low", 0.0f), fin("From high", 1.0f), fin("To low", 0.0f), fin("To high", 1.0f)}, {gout("Result")}, {},
                     "{o0} = {i3} + clamp(({i0} - {i1}) / (abs({i2} - {i1}) < 0.00001 ? 0.00001 : ({i2} - {i1})), {T}(0.0), {T}(1.0)) * ({i4} - {i3});"));

    n.push_back(make("makevec2", "Make Vector 2", "Vector", {fin("X", 0.0f), fin("Y", 0.0f)}, {out("Vector", V2)}, {}, "{o0} = vec2({i0}, {i1});"));
    n.push_back(make("makecolour", "Make Colour", "Vector", {fin("Red", 0.0f, 0.0f, 1.0f), fin("Green", 0.0f, 0.0f, 1.0f), fin("Blue", 0.0f, 0.0f, 1.0f)}, {out("Colour", V3)}, {}, "{o0} = vec3({i0}, {i1}, {i2});"));
    {
        NodeSpec s = make("code", "Shader Code", "Utility", {vin("UV", V2, kUv), vin("Colour", V4, "p"), fin("A", 0.5f, -16.0f, 16.0f), fin("B", 0.5f, -16.0f, 16.0f)}, {out("Colour", V4)}, {cst("Value 1", 0.5f, 0.0f, 1.0f), cst("Value 2", 0.5f, 0.0f, 1.0f), cst("Value 3", 0.5f, 0.0f, 1.0f), cst("Value 4", 0.5f, 0.0f, 1.0f)}, "{o0} = nodeCode{id}({i0}, {i1}, {i2}, {i3});");
        s.reads = 2;
        n.push_back(s);
    }
    n.push_back(make("makecoloura", "Add Alpha", "Vector", {vin("Colour", V3, "vec3(0.0)"), fin("Alpha", 1.0f, 0.0f, 1.0f)}, {out("Colour", V4)}, {}, "{o0} = vec4({i0}, {i1});"));
    n.push_back(make("split", "Split Colour", "Vector", {vin("Colour", V4, "vec4(0.0, 0.0, 0.0, 1.0)")}, {out("Red", F), out("Green", F), out("Blue", F), out("Alpha", F)}, {},
                     "{o0} = {i0}.r;\n{o1} = {i0}.g;\n{o2} = {i0}.b;\n{o3} = {i0}.a;"));
    n.push_back(make("splitvec2", "Split Vector 2", "Vector", {vin("Vector", V2, "vec2(0.0)")}, {out("X", F), out("Y", F)}, {}, "{o0} = {i0}.x;\n{o1} = {i0}.y;"));

    {
        NodeSpec s = make("hue", "Hue Shift", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Amount", 0.0f, -1.0f, 1.0f)}, {out("Colour", V3)}, {}, "{o0} = nfxHue({i0}, {i1});");
        s.helpers = "nfxHue";
        n.push_back(s);
    }
    n.push_back(make("saturation", "Saturation", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Amount", 1.0f, 0.0f, 3.0f)}, {out("Colour", V3)}, {}, "{o0} = mix(vec3(luma({i0})), {i0}, {i1});"));
    n.push_back(make("contrast", "Brightness Contrast", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Brightness", 0.0f, -1.0f, 1.0f), fin("Contrast", 1.0f, 0.0f, 3.0f)}, {out("Colour", V3)}, {},
                     "{o0} = max(({i0} - 0.5) * {i2} + 0.5 + {i1}, 0.0);"));
    n.push_back(make("invert", "Invert", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Amount", 1.0f, 0.0f, 1.0f)}, {out("Colour", V3)}, {}, "{o0} = mix({i0}, 1.0 - {i0}, {i1});"));
    n.push_back(make("luma", "Luminance", "Colour", {vin("Colour", V3, "vec3(1.0)")}, {out("Luminance", F)}, {}, "{o0} = luma({i0});"));
    n.push_back(make("palette", "Rainbow Palette", "Colour", {fin("Position", 0.0f)}, {out("Colour", V3)}, {}, "{o0} = hc({i0});"));
    n.push_back(make("blend", "Blend", "Colour", {vin("Base", V3, "vec3(0.0)"), vin("Top", V3, "vec3(1.0)"), fin("Amount", 1.0f, 0.0f, 1.0f)}, {out("Colour", V3)},
                     {cst("Mode", 0.0f, 0.0f, 4.0f, true, "Mix,Add,Multiply,Screen,Difference")},
                     "vec3 b{id} = {i0};\nvec3 t{id} = {i1};\nvec3 r{id} = t{id};\nif ({c0i} == 1) r{id} = b{id} + t{id};\nelse if ({c0i} == 2) r{id} = b{id} * t{id};\nelse if ({c0i} == 3) r{id} = 1.0 - (1.0 - b{id}) * (1.0 - t{id});\nelse if ({c0i} == 4) r{id} = abs(b{id} - t{id});\n{o0} = mix(b{id}, r{id}, {i2});"));

    n.push_back(make("rotate", "Rotate", "Distort", {vin("UV", V2, kUv), fin("Angle", 0.0f, -2.0f, 2.0f)}, {out("UV", V2)}, {}, "{o0} = nfxRotate({i0}, {i1});"));
    n.back().helpers = "nfxRotate";
    n.push_back(make("zoom", "Zoom", "Distort", {vin("UV", V2, kUv), fin("Amount", 1.0f, 0.05f, 8.0f)}, {out("UV", V2)}, {}, "{o0} = ({i0} - 0.5) / max({i1}, 0.01) + 0.5;"));
    n.push_back(make("move", "Move", "Distort", {vin("UV", V2, kUv), fin("X", 0.0f, -2.0f, 2.0f), fin("Y", 0.0f, -2.0f, 2.0f)}, {out("UV", V2)}, {}, "{o0} = {i0} - vec2({i1}, {i2});"));
    n.push_back(make("mirror", "Mirror", "Distort", {vin("UV", V2, kUv)}, {out("UV", V2)}, {cst("Mirror left to right", 1.0f, 0.0f, 1.0f, true), cst("Mirror top to bottom", 0.0f, 0.0f, 1.0f, true)},
                     "{o0} = {i0};\nif ({c0i} != 0) {o0}.x = 0.5 - abs(0.5 - {o0}.x);\nif ({c1i} != 0) {o0}.y = 0.5 - abs(0.5 - {o0}.y);"));
    n.push_back(make("kaleidoscope", "Kaleidoscope", "Distort", {vin("UV", V2, kUv), fin("Segments", 6.0f, 2.0f, 32.0f), fin("Rotation", 0.0f, -2.0f, 2.0f)}, {out("UV", V2)}, {},
                     "vec2 c{id} = ({i0} - 0.5) * vec2(uAspect, 1.0);\nfloat n{id} = clamp(floor({i1} + 0.5), 2.0, 32.0);\nfloat seg{id} = PI / n{id};\nfloat a{id} = atan(c{id}.y, c{id}.x + 0.000001) + {i2} * 6.2831853;\na{id} = abs(mod(a{id}, seg{id} * 2.0) - seg{id});\n{o0} = vec2(cos(a{id}), sin(a{id})) * length(c{id}) / vec2(uAspect, 1.0) + 0.5;"));
    n.push_back(make("swirl", "Swirl", "Distort", {vin("UV", V2, kUv), fin("Amount", 0.5f, -4.0f, 4.0f), fin("Radius", 0.5f, 0.01f, 2.0f)}, {out("UV", V2)}, {},
                     "vec2 c{id} = ({i0} - 0.5) * vec2(uAspect, 1.0);\nfloat k{id} = (1.0 - smoothstep(0.0, max({i2}, 0.01), length(c{id}))) * {i1} * 6.2831853;\nc{id} = rot(k{id}) * c{id};\n{o0} = c{id} / vec2(uAspect, 1.0) + 0.5;"));
    n.push_back(make("wave", "Wave", "Distort", {vin("UV", V2, kUv), fin("Amount", 0.02f, -1.0f, 1.0f), fin("Frequency", 10.0f, 0.0f, 64.0f), fin("Speed", 1.0f, -8.0f, 8.0f)}, {out("UV", V2)}, {},
                     "{o0} = {i0} + vec2(sin({i0}.y * {i2} + uTime * {i3}), cos({i0}.x * {i2} + uTime * {i3})) * {i1};"));
    n.push_back(make("pixelate", "Pixelate", "Distort", {vin("UV", V2, kUv), fin("Cells", 48.0f, 1.0f, 512.0f)}, {out("UV", V2)}, {},
                     "float n{id} = max(floor({i1}), 1.0);\n{o0} = (floor({i0} * n{id}) + 0.5) / n{id};"));
    n.push_back(make("polar", "Polar", "Distort", {vin("UV", V2, kUv)}, {out("UV", V2)}, {},
                     "vec2 c{id} = ({i0} - 0.5) * vec2(uAspect, 1.0);\n{o0} = vec2(atan(c{id}.y, c{id}.x + 0.000001) / 6.2831853 + 0.5, length(c{id}));"));
    n.push_back(make("tile", "Tile", "Distort", {vin("UV", V2, kUv), fin("Count", 2.0f, 1.0f, 32.0f)}, {out("UV", V2)}, {}, "{o0} = mrep({i0} * max({i1}, 1.0));"));
    n.push_back(make("lens", "Lens", "Distort", {vin("UV", V2, kUv), fin("Strength", 0.3f, -2.0f, 2.0f)}, {out("UV", V2)}, {},
                     "vec2 c{id} = {i0} - 0.5;\n{o0} = c{id} * (1.0 + {i1} * dot(c{id}, c{id}) * 4.0) + 0.5;"));
    {
        NodeSpec s = make("sample", "Sample Picture", "Distort", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {cst("Edges", 0.0f, 0.0f, 2.0f, true, "Clamp,Repeat,Mirror")},
                          "vec2 q{id} = {i0};\nif ({c0i} == 1) q{id} = fract(q{id});\nelse if ({c0i} == 2) q{id} = mrep(q{id});\nelse q{id} = clamp(q{id}, 0.0, 1.0);\n{o0} = texture(uTex, q{id});");
        s.reads = 1;
        n.push_back(s);
    }

    {
        NodeSpec s = make("noise", "Noise", "Noise", {vin("UV", V2, kUv), fin("Scale", 6.0f, 0.0f, 64.0f), fin("Speed", 0.2f, -4.0f, 4.0f)}, {out("Value", F)}, {}, "{o0} = vn({i0} * {i1} + vec2(uTime * {i2}, 0.0));");
        n.push_back(s);
    }
    {
        NodeSpec s = make("fbm", "Fractal Noise", "Noise", {vin("UV", V2, kUv), fin("Scale", 4.0f, 0.0f, 64.0f), fin("Speed", 0.1f, -4.0f, 4.0f)}, {out("Value", F)}, {cst("Octaves", 3.0f, 1.0f, 5.0f, true)},
                          "{o0} = nfxFbm({i0} * {i1} + vec2(uTime * {i2}, 0.0), {c0i});");
        s.helpers = "nfxFbm";
        n.push_back(s);
    }
    {
        NodeSpec s = make("cells", "Cells", "Noise", {vin("UV", V2, kUv), fin("Scale", 6.0f, 0.0f, 64.0f), fin("Speed", 0.1f, -4.0f, 4.0f)}, {out("Distance", F)}, {},
                          "{o0} = nfxCells({i0} * {i1} + vec2(uTime * {i2}, 0.0));");
        s.helpers = "nfxCells";
        n.push_back(s);
    }

    n.push_back(make("circle", "Circle", "Shape", {vin("Position", V2, kCentered), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "{o0} = 1.0 - smoothstep({i1} - {i2}, {i1} + {i2} + 0.00001, length({i0}));"));
    n.push_back(make("box", "Box", "Shape", {vin("Position", V2, kCentered), fin("Width", 0.4f, 0.0f, 2.0f), fin("Height", 0.25f, 0.0f, 2.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 d{id} = abs({i0}) - vec2({i1}, {i2});\nfloat s{id} = length(max(d{id}, 0.0)) + min(max(d{id}.x, d{id}.y), 0.0);\n{o0} = 1.0 - smoothstep(-{i3}, {i3} + 0.00001, s{id});"));
    n.push_back(make("rings", "Rings", "Shape", {vin("Position", V2, kCentered), fin("Frequency", 8.0f, 0.0f, 64.0f), fin("Speed", 0.3f, -8.0f, 8.0f)}, {out("Value", F)}, {},
                     "{o0} = 0.5 + 0.5 * sin(length({i0}) * {i1} * 6.2831853 - uTime * {i2} * 6.2831853);"));
    n.push_back(make("gradient", "Gradient", "Shape", {vin("UV", V2, kUv), fin("Angle", 0.0f, -2.0f, 2.0f)}, {out("Value", F)}, {},
                     "vec2 c{id} = rot({i1} * 6.2831853) * ({i0} - 0.5);\n{o0} = clamp(c{id}.x + 0.5, 0.0, 1.0);"));

    {
        NodeSpec s = make("blur", "Blur", "Filter", {vin("UV", V2, kUv), fin("Radius", 0.01f, 0.0f, 0.2f)}, {out("Colour", V4)}, {cst("Samples", 8.0f, 2.0f, 16.0f, true)},
                          "vec4 acc{id} = vec4(0.0);\nfor (int i = 0; i < {c0i}; ++i) {\n    float t{id} = (float(i) + 0.5) / float({c0i});\n    float r{id} = sqrt(t{id}) * {i1};\n    float a{id} = float(i) * 2.39996323;\n    acc{id} += texture(uTex, clamp({i0} + vec2(cos(a{id}), sin(a{id})) * r{id} * vec2(1.0 / uAspect, 1.0), 0.0, 1.0));\n}\n{o0} = acc{id} / float({c0i});");
        s.readsConst = 0;
        n.push_back(s);
    }
    {
        NodeSpec s = make("edges", "Edges", "Filter", {vin("UV", V2, kUv), fin("Strength", 1.0f, 0.0f, 8.0f)}, {out("Value", F)}, {},
                          "vec2 px{id} = 1.0 / uRes;\nfloat l{id} = luma(texture(uTex, clamp({i0} - vec2(px{id}.x, 0.0), 0.0, 1.0)).rgb);\nfloat r{id} = luma(texture(uTex, clamp({i0} + vec2(px{id}.x, 0.0), 0.0, 1.0)).rgb);\nfloat d{id} = luma(texture(uTex, clamp({i0} - vec2(0.0, px{id}.y), 0.0, 1.0)).rgb);\nfloat u{id} = luma(texture(uTex, clamp({i0} + vec2(0.0, px{id}.y), 0.0, 1.0)).rgb);\n{o0} = clamp(length(vec2(r{id} - l{id}, u{id} - d{id})) * {i1} * 4.0, 0.0, 1.0);");
        s.reads = 4;
        n.push_back(s);
    }

    n.push_back(make("modulo", "Modulo", "Maths", {gin("Value", 0.0f), fin("Divisor", 1.0f)}, {gout("Result")}, {}, "{o0} = mod({i0}, max(abs({i1}), 0.00001));"));
    n.push_back(make("sign", "Sign", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = sign({i0});"));
    n.push_back(make("sqrt", "Square Root", "Maths", {gin("Value", 1.0f)}, {gout("Result")}, {}, "{o0} = sqrt(max({i0}, {T}(0.0)));"));
    n.push_back(make("round", "Round", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = floor({i0} + 0.5);"));
    n.push_back(make("ceil", "Ceiling", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = ceil({i0});"));
    n.push_back(make("tan", "Tangent", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = clamp(tan({i0}), {T}(-1000.0), {T}(1000.0));"));
    n.push_back(make("exp", "Exponent", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = exp(clamp({i0}, {T}(-16.0), {T}(16.0)));"));
    n.push_back(make("log", "Logarithm", "Maths", {gin("Value", 1.0f)}, {gout("Result")}, {}, "{o0} = log(max({i0}, {T}(0.00001)));"));
    n.push_back(make("pingpong", "Ping Pong", "Maths", {gin("Value", 0.0f)}, {gout("Result")}, {}, "{o0} = {T}(1.0) - abs({T}(1.0) - 2.0 * fract({i0} * 0.5));"));
    n.push_back(make("atan2", "Angle", "Maths", {fin("Y", 0.0f), fin("X", 1.0f)}, {out("Turns", F)}, {}, "{o0} = atan({i0}, abs({i1}) < 0.000001 ? 0.000001 : {i1}) / 6.2831853;"));
    n.push_back(make("compare", "Compare", "Maths", {fin("A", 0.0f), fin("B", 0.5f)}, {out("Result", F)}, {cst("Test", 0.0f, 0.0f, 2.0f, true, "A greater than B,A less than B,A about B")},
                     "if ({c0i} == 1) {o0} = {i0} < {i1} ? 1.0 : 0.0;\nelse if ({c0i} == 2) {o0} = abs({i0} - {i1}) < 0.01 ? 1.0 : 0.0;\nelse {o0} = {i0} > {i1} ? 1.0 : 0.0;"));
    n.push_back(make("switch", "Switch", "Maths", {gin("A", 0.0f), gin("B", 1.0f), fin("Choose B", 0.0f, 0.0f, 1.0f)}, {gout("Result")}, {}, "{o0} = {i2} >= 0.5 ? {i1} : {i0};"));
    n.push_back(make("random", "Random", "Maths", {vin("UV", V2, kUv), fin("Seed", 0.0f, -100.0f, 100.0f)}, {out("Value", F)}, {}, "{o0} = fract(sin(dot({i0} + {i1}, vec2(12.9898, 78.233))) * 43758.5453);"));

    n.push_back(make("polygon", "Polygon", "Shape", {vin("Position", V2, kCentered), fin("Sides", 5.0f, 3.0f, 12.0f), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 polyPos{id} = {i0};\nfloat polyAngle{id} = atan(polyPos{id}.x, polyPos{id}.y) + PI;\nfloat polySides{id} = clamp(floor({i1} + 0.5), 3.0, 12.0);\nfloat polyStep{id} = 6.2831853 / polySides{id};\nfloat polyDist{id} = cos(floor(0.5 + polyAngle{id} / polyStep{id}) * polyStep{id} - polyAngle{id}) * length(polyPos{id});\n{o0} = 1.0 - smoothstep({i2} - {i3}, {i2} + {i3} + 0.00001, polyDist{id});"));
    n.push_back(make("star", "Star", "Shape", {vin("Position", V2, kCentered), fin("Points", 5.0f, 2.0f, 16.0f), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Inner", 0.45f, 0.05f, 1.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 starPos{id} = {i0};\nfloat starPoints{id} = clamp(floor({i1} + 0.5), 2.0, 16.0);\nfloat starSeg{id} = PI / starPoints{id};\nfloat starAngle{id} = atan(starPos{id}.x, starPos{id}.y) + PI;\nfloat starMix{id} = abs(mod(starAngle{id}, starSeg{id} * 2.0) - starSeg{id}) / starSeg{id};\nfloat starEdge{id} = mix({i2}, {i2} * {i3}, starMix{id});\n{o0} = 1.0 - smoothstep(starEdge{id} - {i4}, starEdge{id} + {i4} + 0.00001, length(starPos{id}));"));
    n.push_back(make("ring", "Ring", "Shape", {vin("Position", V2, kCentered), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Thickness", 0.03f, 0.0f, 1.0f), fin("Softness", 0.01f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "float d{id} = abs(length({i0}) - {i1});\n{o0} = 1.0 - smoothstep({i2} - {i3}, {i2} + {i3} + 0.00001, d{id});"));
    n.push_back(make("line", "Line", "Shape", {vin("Position", V2, kCentered), fin("Angle", 0.0f, -2.0f, 2.0f), fin("Width", 0.02f, 0.0f, 1.0f), fin("Softness", 0.01f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 q{id} = rot({i1} * 6.2831853) * {i0};\n{o0} = 1.0 - smoothstep({i2} - {i3}, {i2} + {i3} + 0.00001, abs(q{id}.y));"));
    n.push_back(make("checker", "Checker", "Shape", {vin("UV", V2, kUv), fin("Cells", 8.0f, 1.0f, 256.0f)}, {out("Value", F)}, {},
                     "vec2 q{id} = floor({i0} * vec2(uAspect, 1.0) * max({i1}, 1.0));\n{o0} = mod(q{id}.x + q{id}.y, 2.0);"));
    n.push_back(make("stripes", "Stripes", "Shape", {vin("UV", V2, kUv), fin("Frequency", 10.0f, 0.0f, 128.0f), fin("Angle", 0.0f, -2.0f, 2.0f), fin("Speed", 0.0f, -8.0f, 8.0f)}, {out("Value", F)}, {},
                     "vec2 q{id} = rot({i2} * 6.2831853) * (({i0} - 0.5) * vec2(uAspect, 1.0));\n{o0} = 0.5 + 0.5 * sin((q{id}.x * {i1} + uTime * {i3}) * 6.2831853);"));

    n.push_back(make("static", "Static", "Noise", {vin("UV", V2, kUv), fin("Speed", 1.0f, 0.0f, 4.0f)}, {out("Value", F)}, {},
                     "{o0} = fract(sin(dot(floor({i0} * uRes) + floor(uTime * {i1} * 30.0) * 17.0, vec2(12.9898, 78.233))) * 43758.5453);"));
    {
        NodeSpec s = make("ridged", "Ridged Noise", "Noise", {vin("UV", V2, kUv), fin("Scale", 4.0f, 0.0f, 64.0f), fin("Speed", 0.1f, -4.0f, 4.0f)}, {out("Value", F)}, {cst("Octaves", 3.0f, 1.0f, 5.0f, true)},
                          "{o0} = 1.0 - abs(nfxFbm({i0} * {i1} + vec2(uTime * {i2}, 0.0), {c0i}) * 2.0 - 1.0);");
        s.helpers = "nfxFbm";
        n.push_back(s);
    }

    n.push_back(make("posterize", "Posterize", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Levels", 4.0f, 2.0f, 64.0f)}, {out("Colour", V3)}, {},
                     "float l{id} = max(floor({i1}), 2.0);\n{o0} = min(floor(max({i0}, 0.0) * l{id}), l{id} - 1.0) / (l{id} - 1.0);"));
    n.push_back(make("threshold", "Threshold", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Level", 0.5f, 0.0f, 1.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "{o0} = smoothstep({i1} - {i2}, {i1} + {i2} + 0.00001, luma({i0}));"));
    n.push_back(make("gamma", "Gamma", "Colour", {vin("Colour", V3, "vec3(1.0)"), fin("Gamma", 1.0f, 0.1f, 4.0f)}, {out("Colour", V3)}, {}, "{o0} = pow(max({i0}, 0.0), vec3(1.0 / max({i1}, 0.01)));"));
    n.push_back(make("tint", "Tint", "Colour", {vin("Colour", V3, "vec3(1.0)"), vin("Tint", V3, "vec3(1.0, 0.6, 0.2)"), fin("Amount", 1.0f, 0.0f, 1.0f)}, {out("Colour", V3)}, {},
                     "{o0} = mix({i0}, luma({i0}) * {i1}, {i2});"));
    n.push_back(make("ramp", "Colour Ramp", "Colour", {fin("Position", 0.0f, 0.0f, 1.0f), vin("First", V3, "vec3(0.0, 0.0, 0.2)"), vin("Middle", V3, "vec3(0.9, 0.2, 0.5)"), vin("Last", V3, "vec3(1.0, 0.9, 0.3)"), fin("Middle at", 0.5f, 0.01f, 0.99f)}, {out("Colour", V3)}, {},
                     "float t{id} = clamp({i0}, 0.0, 1.0);\nfloat m{id} = clamp({i4}, 0.01, 0.99);\n{o0} = t{id} < m{id} ? mix({i1}, {i2}, t{id} / m{id}) : mix({i2}, {i3}, (t{id} - m{id}) / (1.0 - m{id}));"));
    n.push_back(make("hsv", "Hue Saturation Value", "Colour", {fin("Hue", 0.0f), fin("Saturation", 1.0f, 0.0f, 1.0f), fin("Value", 1.0f, 0.0f, 4.0f)}, {out("Colour", V3)}, {},
                     "vec3 k{id} = clamp(abs(mod({i0} * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);\n{o0} = {i2} * mix(vec3(1.0), k{id}, clamp({i1}, 0.0, 1.0));"));

    n.push_back(make("shear", "Shear", "Distort", {vin("UV", V2, kUv), fin("X", 0.0f, -4.0f, 4.0f), fin("Y", 0.0f, -4.0f, 4.0f)}, {out("UV", V2)}, {},
                     "{o0} = {i0} + vec2(({i0}.y - 0.5) * {i1}, ({i0}.x - 0.5) * {i2});"));
    n.push_back(make("ripple", "Ripple", "Distort", {vin("UV", V2, kUv), fin("Amount", 0.02f, -0.5f, 0.5f), fin("Frequency", 20.0f, 0.0f, 128.0f), fin("Speed", 2.0f, -16.0f, 16.0f)}, {out("UV", V2)}, {},
                     "vec2 c{id} = ({i0} - 0.5) * vec2(uAspect, 1.0);\nfloat l{id} = length(c{id});\nvec2 dir{id} = l{id} > 0.00001 ? c{id} / l{id} : vec2(0.0);\n{o0} = {i0} + dir{id} / vec2(uAspect, 1.0) * sin(l{id} * {i2} - uTime * {i3}) * {i1};"));
    n.push_back(make("displace", "Displace", "Distort", {vin("UV", V2, kUv), fin("Value", 0.5f, 0.0f, 1.0f), fin("Direction", 0.0f, -2.0f, 2.0f), fin("Amount", 0.05f, -1.0f, 1.0f)}, {out("UV", V2)}, {},
                     "{o0} = {i0} + vec2(cos({i2} * 6.2831853), sin({i2} * 6.2831853)) * ({i1} - 0.5) * {i3};"));
    n.push_back(make("scroll", "Scroll", "Distort", {vin("UV", V2, kUv), fin("Speed X", 0.1f, -4.0f, 4.0f), fin("Speed Y", 0.0f, -4.0f, 4.0f)}, {out("UV", V2)}, {},
                     "{o0} = fract({i0} + vec2({i1}, {i2}) * uTime);"));
    n.push_back(make("flip", "Flip", "Distort", {vin("UV", V2, kUv)}, {out("UV", V2)}, {cst("Flip left to right", 1.0f, 0.0f, 1.0f, true), cst("Flip top to bottom", 0.0f, 0.0f, 1.0f, true)},
                     "{o0} = {i0};\nif ({c0i} != 0) {o0}.x = 1.0 - {o0}.x;\nif ({c1i} != 0) {o0}.y = 1.0 - {o0}.y;"));

    {
        NodeSpec s = make("sharpen", "Sharpen", "Filter", {vin("UV", V2, kUv), fin("Amount", 1.0f, 0.0f, 4.0f)}, {out("Colour", V4)}, {},
                          "vec2 px{id} = 1.0 / max(uRes, vec2(1.0));\nvec4 c{id} = texture(uTex, {i0});\nvec4 b{id} = (texture(uTex, {i0} + vec2(px{id}.x, 0.0)) + texture(uTex, {i0} - vec2(px{id}.x, 0.0)) + texture(uTex, {i0} + vec2(0.0, px{id}.y)) + texture(uTex, {i0} - vec2(0.0, px{id}.y))) * 0.25;\n{o0} = vec4(max(c{id}.rgb + (c{id}.rgb - b{id}.rgb) * {i1}, 0.0), c{id}.a);");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("chroma", "Colour Split", "Filter", {vin("UV", V2, kUv), fin("Amount", 0.005f, -0.1f, 0.1f), fin("Angle", 0.0f, -2.0f, 2.0f)}, {out("Colour", V4)}, {},
                          "vec2 d{id} = vec2(cos({i2} * 6.2831853), sin({i2} * 6.2831853)) * {i1};\nvec4 g{id} = texture(uTex, {i0});\n{o0} = vec4(texture(uTex, clamp({i0} + d{id}, 0.0, 1.0)).r, g{id}.g, texture(uTex, clamp({i0} - d{id}, 0.0, 1.0)).b, g{id}.a);");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("glow", "Glow", "Filter", {vin("UV", V2, kUv), fin("Radius", 0.02f, 0.0f, 0.2f), fin("Strength", 0.8f, 0.0f, 4.0f), fin("Threshold", 0.6f, 0.0f, 1.0f)}, {out("Colour", V4)}, {},
                          "vec4 base{id} = texture(uTex, {i0});\nvec3 acc{id} = vec3(0.0);\nfor (int i = 0; i < 12; ++i) {\n    float t{id} = (float(i) + 0.5) / 12.0;\n    float a{id} = float(i) * 2.39996323;\n    vec3 s{id} = texture(uTex, clamp({i0} + vec2(cos(a{id}), sin(a{id})) * sqrt(t{id}) * {i1} * vec2(1.0 / uAspect, 1.0), 0.0, 1.0)).rgb;\n    acc{id} += max(s{id} - {i3}, 0.0);\n}\n{o0} = vec4(base{id}.rgb + acc{id} / 12.0 * {i2}, base{id}.a);");
        s.reads = 1;
        n.push_back(s);
    }

    {
        NodeSpec s = make("transition_from", "From Picture", "Transition", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {}, "{o0} = colFrom({i0});");
        s.reads = 1;
        s.scope = 2;
        n.push_back(s);
    }
    {
        NodeSpec s = make("transition_to", "To Picture", "Transition", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {}, "{o0} = colTo({i0});");
        s.reads = 1;
        s.scope = 2;
        n.push_back(s);
    }
    {
        NodeSpec s = make("transition_progress", "Progress", "Transition", {}, {out("Progress", F)}, {}, "{o0} = uProgress;");
        s.scope = 2;
        n.push_back(s);
    }

    n.push_back(make("sub_in_float", "Group Input (Number)", "Group", {}, {out("Value", F)}, {cst("Default", 0.0f, -16.0f, 16.0f)}, "{o0} = {c0};"));
    n.push_back(make("sub_in_vec2", "Group Input (Vector 2)", "Group", {}, {out("Value", V2)}, {}, "{o0} = vec2(0.0);"));
    n.push_back(make("sub_in_vec3", "Group Input (Colour)", "Group", {}, {out("Value", V3)}, {}, "{o0} = vec3(0.0);"));
    n.push_back(make("sub_in_vec4", "Group Input (Colour with alpha)", "Group", {}, {out("Value", V4)}, {}, "{o0} = vec4(0.0);"));
    n.push_back(make("sub_out_float", "Group Output (Number)", "Group", {fin("Value", 0.0f)}, {}, {}, "float group{id} = {i0};"));
    n.push_back(make("sub_out_vec2", "Group Output (Vector 2)", "Group", {vin("Value", V2, "vec2(0.0)")}, {}, {}, "vec2 group{id} = {i0};"));
    n.push_back(make("sub_out_vec3", "Group Output (Colour)", "Group", {vin("Value", V3, "vec3(0.0)")}, {}, {}, "vec3 group{id} = {i0};"));
    n.push_back(make("sub_out_vec4", "Group Output (Colour with alpha)", "Group", {vin("Value", V4, "vec4(0.0)")}, {}, {}, "vec4 group{id} = {i0};"));

    {
        NodeSpec s = make("spectrum_range", "Spectrum Range", "Spectrum", {fin("From", 0.0f, 0.0f, 1.0f), fin("To", 0.25f, 0.0f, 1.0f)}, {out("Level", F), out("Peak", F)}, {},
                          "float sum{id} = 0.0;\nfloat top{id} = 0.0;\nfor (int i = 0; i < 16; ++i) {\n    float s{id} = spec(mix({i0}, {i1}, (float(i) + 0.5) / 16.0));\n    sum{id} += s{id};\n    top{id} = max(top{id}, s{id});\n}\n{o0} = sum{id} / 16.0;\n{o1} = top{id};");
        n.push_back(s);
    }
    n.push_back(make("spectrum_bin", "Read Spectrum Bin", "Spectrum", {}, {out("Value", F)}, {cst("Bin", 1.0f, 1.0f, 64.0f, true)}, "{o0} = spec(({c0} - 0.5) / 64.0);"));
    n.push_back(make("spectrum_centroid", "Spectral Centroid", "Spectrum", {}, {out("Centroid", F)}, {},
                     "float w{id} = 0.0;\nfloat m{id} = 0.0;\nfor (int i = 0; i < 32; ++i) {\n    float x{id} = (float(i) + 0.5) / 32.0;\n    float s{id} = spec(x{id});\n    w{id} += s{id};\n    m{id} += s{id} * x{id};\n}\n{o0} = w{id} > 0.0001 ? m{id} / w{id} : 0.0;"));
    n.push_back(make("spectrum_flatness", "Spectral Flatness", "Spectrum", {}, {out("Flatness", F)}, {},
                     "float lg{id} = 0.0;\nfloat ar{id} = 0.0;\nfor (int i = 0; i < 32; ++i) {\n    float s{id} = max(spec((float(i) + 0.5) / 32.0), 0.00001);\n    lg{id} += log(s{id});\n    ar{id} += s{id};\n}\nar{id} /= 32.0;\n{o0} = ar{id} > 0.00001 ? clamp(exp(lg{id} / 32.0) / ar{id}, 0.0, 1.0) : 0.0;"));
    {
        NodeSpec s = make("spectrum_flux", "Spectral Flux", "Spectrum", {}, {out("Flux", F)}, {}, "{o0} = uFlux;");
        s.helpers = "nfxFluxDecl";
        n.push_back(s);
    }
    {
        NodeSpec s = make("path", "Path", "Shape",
                          {vin("UV", V2, kCentered), fin("Trim From", 0.0f, 0.0f, 1.0f), fin("Trim To", 1.0f, 0.0f, 1.0f), vin("Move 1", V2, "vec2(0.0)"), vin("Move 2", V2, "vec2(0.0)"), vin("Move 3", V2, "vec2(0.0)"), vin("Move 4", V2, "vec2(0.0)"), vin("Move 5", V2, "vec2(0.0)"), vin("Move 6", V2, "vec2(0.0)")},
                          {out("Distance", F), out("Inside", F), out("Along", F)},
                          {cst("Points", 4.0f, 2.0f, 6.0f, true), cst("Closed", 1.0f, 0.0f, 1.0f, true, "Open,Closed"), cst("X 1", -0.5f, -2.0f, 2.0f), cst("Y 1", -0.3f, -2.0f, 2.0f), cst("X 2", 0.5f, -2.0f, 2.0f), cst("Y 2", -0.3f, -2.0f, 2.0f), cst("X 3", 0.5f, -2.0f, 2.0f), cst("Y 3", 0.3f, -2.0f, 2.0f), cst("X 4", -0.5f, -2.0f, 2.0f), cst("Y 4", 0.3f, -2.0f, 2.0f), cst("X 5", 0.0f, -2.0f, 2.0f), cst("Y 5", 0.4f, -2.0f, 2.0f), cst("X 6", -0.3f, -2.0f, 2.0f), cst("Y 6", 0.2f, -2.0f, 2.0f)},
                          "vec2 pts{id}[6] = vec2[6](vec2({c2}, {c3}) + {i3}, vec2({c4}, {c5}) + {i4}, vec2({c6}, {c7}) + {i5}, vec2({c8}, {c9}) + {i6}, vec2({c10}, {c11}) + {i7}, vec2({c12}, {c13}) + {i8});\nvec3 r{id} = nfxPath({i0}, pts{id}, {c0i}, {c1i} == 1, {i1}, {i2});\n{o0} = r{id}.x;\n{o1} = r{id}.y;\n{o2} = r{id}.z;");
        s.helpers = "nfxPath";
        n.push_back(s);
    }
    n.push_back(make("stroke", "Stroke", "Shape", {fin("Distance", 0.0f, -4.0f, 4.0f), fin("Width", 0.01f, 0.0f, 1.0f), fin("Softness", 0.004f, 0.0f, 0.5f), fin("Offset", 0.0f, -1.0f, 1.0f)}, {out("Mask", F)}, {},
                     "{o0} = 1.0 - smoothstep({i1} - {i2}, {i1} + {i2} + 0.00001, abs({i0} - {i3}));"));
    n.push_back(make("person", "Person", "Vision", {vin("UV", V2, kUv)}, {out("Mask", F), out("Ready", F)}, {}, "{o0} = uPersonOn > 0.5 ? personMask({i0}) : 0.0;\n{o1} = uPersonOn;"));
    {
        NodeSpec s = make("depth", "Depth", "Vision", {vin("UV", V2, kUv)}, {out("Depth", F), out("Ready", F)}, {}, "{o0} = uDepthOn > 0.5 ? texture(uDepth, {i0}).r : 0.0;\n{o1} = uDepthOn;");
        s.helpers = "nfxDepthDecl";
        s.scope = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("image", "Image File", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Ready", F)}, {}, "{o0} = {on} > 0.5 ? texture({pic}, vec2({i0}.x, 1.0 - {i0}.y)) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("lut", "LUT", "Colour", {vin("Colour", V4, "p"), fin("Amount", 1.0f, 0.0f, 1.0f)}, {out("Colour", V4)}, {},
                          "vec3 g{id} = texture({lut}, clamp({i0}.rgb * {lut}Scale + {lut}Offset, 0.0, 1.0)).rgb;\n{o0} = vec4(mix({i0}.rgb, g{id}, clamp({i1}, 0.0, 1.0) * {lut}On), {i0}.a);");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("ndi_picture", "NDI Picture", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Live", F)}, {cst("Input", 1.0f, 1.0f, 4.0f, true)}, "{o0} = {on} > 0.5 ? texture({pic}, {i0}) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("spout_picture", "Spout Picture", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Live", F)}, {cst("Input", 1.0f, 1.0f, 4.0f, true)}, "{o0} = {on} > 0.5 ? texture({pic}, {i0}) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("camera_picture", "Camera Picture", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Live", F)}, {cst("Camera", 1.0f, 1.0f, 4.0f, true)}, "{o0} = {on} > 0.5 ? texture({pic}, {i0}) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("video_picture", "Video Clip", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Ready", F)}, {}, "{o0} = {on} > 0.5 ? texture({pic}, {i0}) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("text_picture", "Text", "Pictures", {vin("UV", V2, kUv)}, {out("Colour", V4), out("Ready", F)}, {cst("Size", 0.22f, 0.02f, 0.9f), cst("Align", 1.0f, 0.0f, 2.0f, true, "Left,Middle,Right"), cst("Red", 1.0f, 0.0f, 1.0f), cst("Green", 1.0f, 0.0f, 1.0f), cst("Blue", 1.0f, 0.0f, 1.0f)}, "{o0} = {on} > 0.5 ? texture({pic}, {i0}) : vec4(0.0);\n{o1} = {on};");
        s.reads = 1;
        n.push_back(s);
    }
    n.push_back(make("midi_cc", "MIDI Controller", "MIDI and OSC", {}, {out("Value", F)}, {cst("Controller", 1.0f, 0.0f, 127.0f, true), cst("Channel", 0.0f, 0.0f, 16.0f, true, kChannels)}, "{o0} = {s}.x;"));
    n.push_back(make("midi_note", "MIDI Note", "MIDI and OSC", {}, {out("Held", F), out("Velocity", F), out("Seconds", F), out("Presses", F)}, {cst("Note", 60.0f, 0.0f, 127.0f, true), cst("Channel", 0.0f, 0.0f, 16.0f, true, kChannels)},
                     "{o0} = {s}.x;\n{o1} = {s}.y;\n{o2} = {s}.z;\n{o3} = {s}.w;"));
    n.push_back(make("midi_last_note", "MIDI Keyboard", "MIDI and OSC", {}, {out("Note", F), out("Velocity", F), out("Held", F), out("Seconds", F)}, {cst("Channel", 0.0f, 0.0f, 16.0f, true, kChannels)},
                     "{o0} = {s}.x;\n{o1} = {s}.y;\n{o2} = {s}.z;\n{o3} = {s}.w;"));
    n.push_back(make("midi_bend", "MIDI Pitch Bend", "MIDI and OSC", {}, {out("Bend", F)}, {cst("Channel", 0.0f, 0.0f, 16.0f, true, kChannels)}, "{o0} = {s}.x;"));
    n.push_back(make("osc_value", "OSC Value", "MIDI and OSC", {}, {out("Value", F)}, {cst("Slot", 1.0f, 1.0f, 16.0f, true)}, "{o0} = {s}.x;"));
    n.push_back(make("osc_address", "OSC Address", "MIDI and OSC", {}, {out("Value", F), out("Raw", F), out("Live", F)}, {cst("Argument", 1.0f, 1.0f, 16.0f, true), cst("Lowest", 0.0f, -100000.0f, 100000.0f), cst("Highest", 1.0f, -100000.0f, 100000.0f)},
                     "float d{id} = {c2} - {c1};\n{o0} = clamp(({s}.x - {c1}) / (abs(d{id}) < 0.000001 ? 1.0 : d{id}), 0.0, 1.0) * {s}.y;\n{o1} = {s}.x;\n{o2} = {s}.y;"));
    n.push_back(make("program_value", "Program Value", "MIDI and OSC", {}, {out("Value", F)}, {}, "{o0} = {s}.x;"));
    n.push_back(make("clock", "Clock", "Input", {}, {out("Hours", F), out("Minutes", F), out("Seconds", F), out("Day", F)}, {}, "{o0} = {s}.x;\n{o1} = {s}.y;\n{o2} = {s}.z;\n{o3} = {s}.w / 86400.0;"));
    n.push_back(make("date", "Date", "Input", {}, {out("Year", F), out("Month", F), out("Day", F)}, {}, "{o0} = {s}.x;\n{o1} = {s}.y;\n{o2} = {s}.z;"));
    const auto remember = [&n](NodeSpec s, const char* step) {
        s.memory = true;
        s.step = step;
        s.scope = 3;
        n.push_back(std::move(s));
    };
    remember(make("smooth_value", "Smooth", "Memory", {fin("Value", 0.0f), fin("Rise", 0.05f, 0.0f, 10.0f), fin("Fall", 0.5f, 0.0f, 10.0f)}, {out("Value", F)}, {cst("Start", 0.0f, 0.0f, 1.0f, true, kStarts)}, "{o0} = {new}.x;"),
             "float x{id} = nvjSane({i0}, {old}.x);\nfloat v{id} = {old}.w > 0.5 ? {old}.x : x{id};\nv{id} += (x{id} - v{id}) * nvjFollow(x{id} > v{id} ? {i1} : {i2});\n{new} = vec4(v{id}, 0.0, 0.0, 1.0);");
    remember(make("envelope", "Envelope Follower", "Memory", {fin("Value", 0.0f), fin("Attack", 0.01f, 0.0f, 10.0f), fin("Release", 0.4f, 0.0f, 10.0f), fin("Hold", 0.0f, 0.0f, 10.0f)}, {out("Level", F)}, {cst("Start", 0.0f, 0.0f, 1.0f, true, kStarts)}, "{o0} = {new}.x;"),
             "float x{id} = abs(nvjSane({i0}, 0.0));\nfloat v{id} = {old}.x;\nfloat h{id} = {old}.y;\nif (x{id} >= v{id}) {\n    v{id} += (x{id} - v{id}) * nvjFollow({i1});\n    h{id} = {i3};\n} else if (h{id} > 0.0) {\n    h{id} -= uDelta;\n} else {\n    v{id} += (x{id} - v{id}) * nvjFollow({i2});\n}\n{new} = vec4(v{id}, h{id}, 0.0, 1.0);");
    remember(make("sample_hold", "Sample and Hold", "Memory", {fin("Value", 0.0f), fin("Take", 0.0f, 0.0f, 1.0f)}, {out("Value", F)}, {cst("Start", 0.0f, 0.0f, 1.0f, true, kStarts)}, "{o0} = {new}.x;"),
             "bool on{id} = {i1} >= 0.5;\nbool take{id} = {old}.w < 0.5 || (on{id} && {old}.y < 0.5);\n{new} = vec4(take{id} ? nvjSane({i0}, {old}.x) : {old}.x, on{id} ? 1.0 : 0.0, 0.0, 1.0);");
    remember(make("counter", "Counter", "Memory", {fin("Count", 0.0f, 0.0f, 1.0f), fin("Back to 0", 0.0f, 0.0f, 1.0f)}, {out("Count", F), out("Share", F)}, {cst("Steps", 8.0f, 0.0f, 256.0f, true), cst("Start", 0.0f, 0.0f, 1.0f, true, kStarts)},
                  "{o0} = {new}.x;\n{o1} = {c0} > 0.5 ? {new}.x / {c0} : 0.0;"),
             "bool on{id} = {i0} >= 0.5;\nfloat v{id} = {old}.x + ({old}.w > 0.5 && on{id} && {old}.y < 0.5 ? 1.0 : 0.0);\nif ({c0} > 0.5) {\n    v{id} = mod(v{id}, {c0});\n}\nif ({i1} >= 0.5) {\n    v{id} = 0.0;\n}\n{new} = vec4(v{id}, on{id} ? 1.0 : 0.0, 0.0, 1.0);");
    remember(make("trigger", "Trigger", "Memory", {fin("Value", 0.0f), fin("Level", 0.5f)}, {out("Pulse", F), out("Above", F), out("Seconds", F)}, {cst("Fires", 0.0f, 0.0f, 2.0f, true, "Going up,Going down,Both"), cst("Margin", 0.05f, 0.0f, 1.0f), cst("Pause", 0.0f, 0.0f, 4.0f), cst("Start", 0.0f, 0.0f, 1.0f, true, kStarts)},
                  "{o0} = {new}.z;\n{o1} = {new}.x;\n{o2} = {new}.y;"),
             "float x{id} = nvjSane({i0}, 0.0);\nbool held{id} = {old}.x > 0.5;\nbool up{id} = held{id} ? x{id} > {i1} - {c1} : x{id} > {i1};\nfloat since{id} = {old}.w > 0.5 ? min({old}.y + uDelta, 1000.0) : 1000.0;\nbool hit{id} = {old}.w > 0.5 && ((up{id} && !held{id} && {c0i} != 1) || (!up{id} && held{id} && {c0i} != 0)) && since{id} >= {c2};\n{new} = vec4(up{id} ? 1.0 : 0.0, hit{id} ? 0.0 : since{id}, hit{id} ? 1.0 : 0.0, 1.0);");
    n.push_back(make("quantize", "Quantize", "Maths", {gin("Value", 0.0f), fin("Steps", 8.0f, 1.0f, 256.0f)}, {gout("Result")}, {}, "{o0} = floor({i0} * max({i1}, 1.0) + 0.5) / max({i1}, 1.0);"));
    n.push_back(make("distance", "Distance", "Vector", {vin("A", V2, kCentered), vin("B", V2, "vec2(0.0)")}, {out("Distance", F)}, {}, "{o0} = length({i0} - {i1});"));
    n.push_back(make("normalize", "Normalize", "Vector", {vin("Vector", V2, kCentered)}, {out("Direction", V2)}, {}, "{o0} = length({i0}) > 0.000001 ? normalize({i0}) : vec2(0.0);"));
    n.push_back(make("dot2", "Dot Product", "Vector", {vin("A", V2, kCentered), vin("B", V2, "vec2(1.0, 0.0)")}, {out("Dot", F)}, {}, "{o0} = dot({i0}, {i1});"));
    n.push_back(make("factorial", "Factorial", "Maths", {fin("Value", 3.0f, 0.0f, 20.0f)}, {out("Result", F)}, {}, "{o0} = 1.0; for (int k_{id} = 2; k_{id} <= 20; ++k_{id}) { if (float(k_{id}) > floor(clamp({i0}, 0.0, 20.0) + 0.5)) { break; } {o0} *= float(k_{id}); }"));
    n.push_back(make("replace_nan", "Replace Broken Values", "Maths", {fin("Value", 0.0f), fin("With", 0.0f)}, {out("Result", F)}, {}, "{o0} = ({i0} != {i0} || abs({i0}) > 1.0e30) ? {i1} : {i0};"));
    n.push_back(make("gate", "Gate", "Logic", {gin("Value", 1.0f), fin("Open", 1.0f, 0.0f, 1.0f)}, {gout("Result")}, {}, "{o0} = {i1} >= 0.5 ? {i0} : {T}(0.0);"));
    n.push_back(make("beat_trigger", "Beat Trigger", "Logic", {fin("Length", 0.1f, 0.0f, 1.0f)}, {out("Trigger", F)}, {cst("Every beats", 1.0f, 1.0f, 64.0f, true)}, "{o0} = fract(uBeat / float({c0i})) < {i0} ? 1.0 : 0.0;"));
    n.push_back(make("beat_counter", "Beat Counter", "Logic", {}, {out("Count", F), out("Share", F)}, {cst("Every beats", 1.0f, 1.0f, 64.0f, true), cst("Count to", 4.0f, 2.0f, 64.0f, true)}, "{o0} = mod(floor(uBeat / float({c0i})), float({c1i}));\n{o1} = {o0} / max(float({c1i}) - 1.0, 1.0);"));
    n.push_back(make("beat_toggle", "Beat Toggle", "Logic", {}, {out("State", F)}, {cst("Every beats", 4.0f, 1.0f, 64.0f, true)}, "{o0} = mod(floor(uBeat / float({c0i})), 2.0);"));
    n.push_back(make("and", "And", "Logic", {fin("A", 0.0f, 0.0f, 1.0f), fin("B", 0.0f, 0.0f, 1.0f)}, {out("Result", F)}, {}, "{o0} = ({i0} >= 0.5 && {i1} >= 0.5) ? 1.0 : 0.0;"));
    n.push_back(make("or", "Or", "Logic", {fin("A", 0.0f, 0.0f, 1.0f), fin("B", 0.0f, 0.0f, 1.0f)}, {out("Result", F)}, {}, "{o0} = ({i0} >= 0.5 || {i1} >= 0.5) ? 1.0 : 0.0;"));
    n.push_back(make("not", "Not", "Logic", {fin("Value", 0.0f, 0.0f, 1.0f)}, {out("Result", F)}, {}, "{o0} = {i0} >= 0.5 ? 0.0 : 1.0;"));
    n.push_back(make("heart", "Heart", "Shape", {vin("Position", V2, kCentered), fin("Size", 0.3f, 0.0f, 2.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 hp{id} = {i0} / max({i1}, 0.0001) * vec2(1.0, -1.0) + vec2(0.0, 0.55);\nhp{id}.x = abs(hp{id}.x);\nfloat hd{id};\nif (hp{id}.y + hp{id}.x > 1.0) {\n    hd{id} = sqrt(dot(hp{id} - vec2(0.25, 0.75), hp{id} - vec2(0.25, 0.75))) - sqrt(2.0) / 4.0;\n} else {\n    vec2 a{id} = hp{id} - vec2(0.0, 1.0);\n    vec2 b{id} = hp{id} - 0.5 * max(hp{id}.x + hp{id}.y, 0.0);\n    hd{id} = sqrt(min(dot(a{id}, a{id}), dot(b{id}, b{id}))) * sign(hp{id}.x - hp{id}.y);\n}\n{o0} = 1.0 - smoothstep(-{i2}, {i2} + 0.00001, hd{id} * max({i1}, 0.0001));"));
    n.push_back(make("moon", "Moon", "Shape", {vin("Position", V2, kCentered), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Shift", 0.15f, -1.0f, 1.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "float outer{id} = length({i0}) - {i1};\nfloat inner{id} = length({i0} - vec2({i2}, 0.0)) - {i1} * 0.92;\nfloat md{id} = max(outer{id}, -inner{id});\n{o0} = 1.0 - smoothstep(-{i3}, {i3} + 0.00001, md{id});"));
    n.push_back(make("parallelogram", "Parallelogram", "Shape", {vin("Position", V2, kCentered), fin("Width", 0.35f, 0.0f, 2.0f), fin("Height", 0.2f, 0.0f, 2.0f), fin("Slant", 0.12f, -1.0f, 1.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "vec2 pp{id} = {i0};\nfloat ps{id} = {i3} / max({i2}, 0.0001);\nvec2 q{id} = vec2(pp{id}.x - pp{id}.y * ps{id}, pp{id}.y);\nvec2 d{id} = abs(q{id}) - vec2({i1}, {i2});\nfloat pd{id} = length(max(d{id}, 0.0)) + min(max(d{id}.x, d{id}.y), 0.0);\n{o0} = 1.0 - smoothstep(-{i4}, {i4} + 0.00001, pd{id});"));
    n.push_back(make("vesica", "Vesica", "Shape", {vin("Position", V2, kCentered), fin("Radius", 0.3f, 0.0f, 2.0f), fin("Overlap", 0.15f, 0.0f, 2.0f), fin("Softness", 0.02f, 0.0f, 1.0f)}, {out("Mask", F)}, {},
                     "float vd{id} = max(length({i0} - vec2({i2}, 0.0)) - {i1}, length({i0} + vec2({i2}, 0.0)) - {i1});\n{o0} = 1.0 - smoothstep(-{i3}, {i3} + 0.00001, vd{id});"));
    {
        NodeSpec s = make("harmony", "Colour Harmony", "Colour", {vin("Colour", V3, "vec3(1.0, 0.3, 0.1)")}, {out("Complement", V3), out("Left", V3), out("Right", V3)}, {cst("Spread", 0.083f, 0.0f, 0.5f)}, "{o0} = nfxHue({i0}, 0.5);\n{o1} = nfxHue({i0}, -{c0});\n{o2} = nfxHue({i0}, {c0});");
        s.helpers = "nfxHue";
        n.push_back(s);
    }
    {
        NodeSpec s = make("pass", "Pass", "Passes", {vin("Colour", V4, "vec4(0.0)")}, {out("Colour", V4)}, {cst("Buffer", 0.0f, 0.0f, 3.0f, true, "A,B,C,D"), cst("Size", 1.0f, 0.25f, 1.0f)}, "{o0} = nvjReadPass({c0i}, uv);");
        s.scope = 3;
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("pass_read", "Read Pass", "Passes", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {cst("Buffer", 0.0f, 0.0f, 3.0f, true, "A,B,C,D")}, "{o0} = nvjReadPass({c0i}, {i0});");
        s.scope = 3;
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("delay", "Delay Value", "Passes", {fin("Value", 0.0f)}, {out("Value", F)}, {cst("Buffer", 3.0f, 0.0f, 3.0f, true, "A,B,C,D"), cst("Frames", 10.0f, 1.0f, 120.0f, true)}, "{o0} = nvjReadDelay({c0i}, {c1i});");
        s.scope = 3;
        s.reads = 1;
        n.push_back(s);
    }
    n.push_back(make("copy_index", "Copy Number", "Collection", {}, {out("Index", F), out("Count", F), out("Share", F)}, {}, "{o0} = nvjIndex;\n{o1} = nvjCount;\n{o2} = nvjCount > 1.5 ? nvjIndex / (nvjCount - 1.0) : 0.0;"));
    {
        NodeSpec s = make("collection", "Collection", "Collection", {fin("Copies", 8.0f, 0.0f, 64.0f)}, {out("Colour", V4)}, {cst("Combine", 2.0f, 0.0f, 3.0f, true, "Add,Lightest,Over,Average")},
                          "int cn{id} = int(clamp(floor({i0} + 0.5), 0.0, 64.0));\nvec4 acc{id} = vec4(0.0);\nfor (int k = 0; k < 64; ++k) {\n    if (k >= cn{id}) {\n        break;\n    }\n    vec4 one{id} = nvjCollect{id}(uv, p, float(k), float(cn{id}));\n    if ({c0i} == 0) {\n        acc{id} += one{id};\n    } else if ({c0i} == 1) {\n        acc{id} = max(acc{id}, one{id});\n    } else if ({c0i} == 2) {\n        acc{id} += vec4(one{id}.rgb * one{id}.a, one{id}.a) * (1.0 - acc{id}.a);\n    } else {\n        acc{id} += one{id} / float(max(cn{id}, 1));\n    }\n}\n{o0} = acc{id};");
        n.push_back(s);
    }
    {
        NodeSpec s = make("mixer_layer", "Layer Picture", "Mixer", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {}, "{o0} = nvjMixLayer({i0});");
        s.scope = 5;
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("mixer_base", "Picture Below", "Mixer", {vin("UV", V2, kUv)}, {out("Colour", V4)}, {}, "{o0} = nvjMixBase({i0});");
        s.scope = 5;
        s.reads = 1;
        n.push_back(s);
    }
    {
        NodeSpec s = make("mixer_opacity", "Layer Opacity", "Mixer", {}, {out("Opacity", F)}, {}, "{o0} = nvjMixOpacity;");
        s.scope = 5;
        n.push_back(s);
    }
    {
        NodeSpec s = make("output", "Output", "Output", {vin("Colour", V4, "vec4(0.0, 0.0, 0.0, 1.0)")}, {}, {}, "return {i0};");
        s.isOutput = true;
        n.push_back(s);
    }
    for (NodeSpec& spec : n) {
        if (spec.scope != 0) {
            continue;
        }
        const std::string code = spec.code;
        if (code.find("uTex") != std::string::npos) {
            spec.scope = 1;
        }
    }
    return n;
}

struct Helper {
    const char* name;
    const char* source;
};

const Helper kHelpers[] = {
    {"nfxFluxDecl", "uniform float uFlux;\n"},
    {"nfxDepthDecl", "uniform sampler2D uDepth;\nuniform float uDepthOn;\n"},
    {"nfxMemoryDecl", "uniform sampler2D uNodeMemory;\n"},
    {"nfxMemoryStep", R"glsl(uniform float uNodeStart;
vec4 nvjOld(int slot, int start) {
    return start == 1 && uNodeStart > 0.5 ? vec4(0.0) : texelFetch(uNodeMemory, ivec2(slot, 0), 0);
}
float nvjSane(float value, float instead) {
    return isnan(value) || isinf(value) ? instead : value;
}
float nvjFollow(float seconds) {
    return seconds <= 0.0001 ? 1.0 : 1.0 - exp(-3.0 * uDelta / seconds);
}
)glsl"},
    {"nfxPath", R"glsl(vec3 nfxPath(vec2 q, vec2 pts[6], int count, bool closed, float from, float to) {
    int n = clamp(count, 2, 6);
    int segs = closed ? n : n - 1;
    float total = 0.0;
    for (int i = 0; i < 6; ++i) {
        if (i >= segs) {
            break;
        }
        total += length(pts[i + 1 >= n ? 0 : i + 1] - pts[i]);
    }
    float lo = min(from, to) * total;
    float hi = max(from, to) * total;
    float best = 100000.0;
    float along = 0.0;
    float run = 0.0;
    bool inside = false;
    for (int i = 0; i < 6; ++i) {
        if (i >= segs) {
            break;
        }
        vec2 a = pts[i];
        vec2 b = pts[i + 1 >= n ? 0 : i + 1];
        vec2 ab = b - a;
        float len = length(ab);
        float h = clamp(dot(q - a, ab) / max(dot(ab, ab), 0.00000001), 0.0, 1.0);
        float t0 = clamp((lo - run) / max(len, 0.000001), 0.0, 1.0);
        float t1 = clamp((hi - run) / max(len, 0.000001), 0.0, 1.0);
        if (t1 > t0) {
            float ht = clamp(h, t0, t1);
            float d = length(q - (a + ab * ht));
            if (d < best) {
                best = d;
                along = (run + ht * len) / max(total, 0.000001);
            }
        }
        if ((a.y > q.y) != (b.y > q.y) && q.x < (b.x - a.x) * (q.y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
        run += len;
    }
    return vec3(best, closed && inside ? 1.0 : 0.0, along);
}
)glsl"},
    {"nfxHue", R"glsl(vec3 nfxHue(vec3 c, float h) {
    const mat3 toYiq = mat3(0.299, 0.596, 0.211, 0.587, -0.274, -0.523, 0.114, -0.322, 0.312);
    const mat3 toRgb = mat3(1.0, 1.0, 1.0, 0.956, -0.272, -1.106, 0.621, -0.647, 1.703);
    vec3 yiq = toYiq * c;
    float a = h * 6.28318;
    float cs = cos(a);
    float sn = sin(a);
    yiq.yz = vec2(yiq.y * cs - yiq.z * sn, yiq.y * sn + yiq.z * cs);
    return clamp(toRgb * yiq, 0.0, 1.0);
}
)glsl"},
    {"nfxRotate", R"glsl(vec2 nfxRotate(vec2 q, float t) {
    vec2 c = (q - 0.5) * vec2(uAspect, 1.0);
    c = rot(t * 6.2831853) * c;
    return c / vec2(uAspect, 1.0) + 0.5;
}
)glsl"},
    {"nfxLfo", R"glsl(float nfxLfo(float t, int shape) {
    float f = fract(t);
    if (shape == 1) {
        return 1.0 - abs(f * 2.0 - 1.0);
    }
    if (shape == 2) {
        return f;
    }
    if (shape == 3) {
        return f < 0.5 ? 1.0 : 0.0;
    }
    return 0.5 - 0.5 * cos(f * 6.2831853);
}
)glsl"},
    {"nfxFbm", R"glsl(float nfxFbm(vec2 p, int octaves) {
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; ++i) {
        if (i >= octaves) {
            break;
        }
        s += a * vn(p);
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return s;
}
)glsl"},
    {"nfxCells", R"glsl(float nfxCells(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    float d = 8.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 g = vec2(float(x), float(y));
            vec2 o = vec2(hash21(i + g), hash21(i + g + 19.7));
            vec2 r = g + o - f;
            d = min(d, dot(r, r));
        }
    }
    return sqrt(d);
}
)glsl"},
};

}

const std::vector<NodeSpec>& nodeCatalogue() {
    static const std::vector<NodeSpec> catalogue = buildCatalogue();
    return catalogue;
}

const NodeSpec* findGroupSpec(const std::string& id);

const NodeSpec* findNodeSpec(const std::string& id) {
    for (const NodeSpec& spec : nodeCatalogue()) {
        if (id == spec.id) {
            return &spec;
        }
    }
    if (isGroupType(id)) {
        return findGroupSpec(id);
    }
    return nullptr;
}

const char* nodeHelperSource(const std::string& name) {
    for (const Helper& helper : kHelpers) {
        if (name == helper.name) {
            return helper.source;
        }
    }
    return nullptr;
}

const std::vector<std::string>& nodeHelperOrder() {
    static const std::vector<std::string> order = [] {
        std::vector<std::string> list;
        for (const Helper& helper : kHelpers) {
            list.push_back(helper.name);
        }
        return list;
    }();
    return order;
}

std::vector<std::string> nodeCategories() {
    std::vector<std::string> categories;
    for (const NodeSpec& spec : nodeCatalogue()) {
        if (spec.isOutput) {
            continue;
        }
        if (std::find(categories.begin(), categories.end(), spec.category) == categories.end()) {
            categories.push_back(spec.category);
        }
    }
    return categories;
}


const char* nodeDescription(const std::string& id) {
    static const std::vector<std::pair<std::string, const char*>> descriptions = {
        {"picture", "The picture of the layer, before this effect. Start here for an effect."},
        {"previous", "The picture this effect made in the last frame. For trails and echoes."},
        {"uv", "Where the pixel is, from 0 to 1 in both directions. Feed it into shapes and distortions."},
        {"centered", "Where the pixel is, measured from the middle, with the right aspect ratio."},
        {"time", "The running time in seconds. Makes things move."},
        {"beat", "Counts the beats of the tempo. Use it to move things in time with the music."},
        {"audio", "How loud the bass, mids and highs are right now, plus the level and the kick."},
        {"spectrum", "The loudness at one point of the audio spectrum, 0 is deep bass, 1 is the highest treble."},
        {"waveform", "The sound wave at one point, from -1 to 1."},
        {"control", "One of the effect controls that shows as a slider in the effect rack."},
        {"macro", "One of the 64 macro knobs of the program."},
        {"lfo", "A value that swings up and down in time with the beat."},
        {"number", "A fixed number you set yourself."},
        {"colour", "A fixed colour you pick yourself."},
        {"vector2", "Two fixed numbers, for example a position or a direction."},
        {"add", "A plus B."},
        {"subtract", "A minus B."},
        {"multiply", "A times B. Multiply by a number between 0 and 1 to make something darker or smaller."},
        {"divide", "A divided by B, safe when B is zero."},
        {"min", "The smaller of A and B."},
        {"max", "The larger of A and B."},
        {"mix", "Blends from A to B, Amount 0 gives A, 1 gives B."},
        {"clamp", "Keeps a value between a lowest and a highest value."},
        {"abs", "Makes a negative value positive."},
        {"negate", "Turns the sign around, 2 becomes -2."},
        {"fract", "Keeps only the part after the decimal point, so a value repeats from 0 to 1."},
        {"floor", "Rounds down to a whole number. Good for steps and blocks."},
        {"sine", "A smooth wave from -1 to 1. Feed it Time for a pulse."},
        {"cosine", "Like Sine, a quarter of a wave later."},
        {"power", "A to the power of B. Makes curves steeper or softer."},
        {"smoothstep", "Goes softly from 0 to 1 between two edges. For soft shapes and fades."},
        {"step", "0 below the edge, 1 above it. A hard cut."},
        {"length", "How far a vector is from zero. With Centered UV it gives the distance to the middle."},
        {"remap", "Takes a value from one range to another, for example 0..1 to -1..1."},
        {"makevec2", "Builds a vector out of an X and a Y."},
        {"makecolour", "Builds a colour out of red, green and blue."},
        {"makecoloura", "Adds transparency to a colour."},
        {"code", "Your own GLSL code. It gets uv, colour, a and b and returns a vec4. uTex is the picture, uTime the time in seconds. Double click the node to edit the code."},
        {"split", "Takes a colour apart into red, green, blue and alpha."},
        {"splitvec2", "Takes a vector apart into X and Y."},
        {"hue", "Turns the colours around the colour wheel."},
        {"saturation", "More or less colour, 0 is grey."},
        {"contrast", "Changes brightness and contrast."},
        {"invert", "Turns the colours into their opposites, like a negative."},
        {"luma", "How bright a colour is, as one number."},
        {"palette", "Turns a number into a rainbow colour."},
        {"blend", "Puts one picture over another with a blend mode, like the layers do."},
        {"rotate", "Turns the picture around the middle."},
        {"zoom", "Makes the picture bigger or smaller."},
        {"move", "Shifts the picture sideways or up and down."},
        {"mirror", "Mirrors one half of the picture onto the other."},
        {"kaleidoscope", "Repeats a slice of the picture around the middle, like a kaleidoscope."},
        {"swirl", "Twists the picture around the middle."},
        {"wave", "Makes the picture wavy."},
        {"pixelate", "Big pixels."},
        {"polar", "Wraps the picture around the middle, straight lines become circles."},
        {"tile", "Repeats the picture in a grid."},
        {"lens", "Bulges or pinches the picture like a lens."},
        {"sample", "Reads the picture at another position. Connect a changed UV to distort it."},
        {"noise", "Smooth random clouds."},
        {"fbm", "Noise in several layers, for clouds, smoke and terrain."},
        {"cells", "Cell pattern like stone, scales or bubbles."},
        {"circle", "A circle, white inside and black outside."},
        {"box", "A rectangle."},
        {"rings", "Rings around the middle."},
        {"gradient", "A soft change from black to white across the picture."},
        {"blur", "Makes the picture soft."},
        {"edges", "Finds the edges in the picture."},
        {"modulo", "The rest of a division. Makes values repeat."},
        {"sign", "-1 for negative values, 1 for positive ones, 0 for zero."},
        {"sqrt", "The square root."},
        {"round", "Rounds to the nearest whole number."},
        {"ceil", "Rounds up to a whole number."},
        {"tan", "The tangent, shoots off at the edges."},
        {"exp", "Grows faster and faster."},
        {"log", "Grows slower and slower."},
        {"pingpong", "Goes up from 0 to 1 and down again while the value rises by 2."},
        {"atan2", "The angle of a vector in turns, from -0.5 to 0.5. With Centered UV it goes around the middle."},
        {"compare", "1 if the comparison is true, otherwise 0."},
        {"switch", "Picks A or B depending on a condition."},
        {"random", "A random value that stays the same for each position."},
        {"polygon", "A shape with a number of straight sides."},
        {"star", "A star with a number of points."},
        {"ring", "A single ring."},
        {"line", "A straight line through the middle with an angle and a width."},
        {"checker", "A chessboard pattern."},
        {"stripes", "Stripes."},
        {"static", "TV snow that changes every frame."},
        {"ridged", "Noise with sharp ridges, like mountains or lightning."},
        {"posterize", "Fewer colour steps, a poster look."},
        {"threshold", "Black or white, nothing in between."},
        {"gamma", "Brightens or darkens the middle tones."},
        {"tint", "Colours the picture with one colour."},
        {"ramp", "Maps dark to bright onto a row of colours."},
        {"hsv", "Changes hue, saturation and brightness together."},
        {"shear", "Slants the picture."},
        {"ripple", "Rings of waves running outward, like a stone in water."},
        {"displace", "Pushes pixels by the brightness of another picture."},
        {"scroll", "Moves the picture continuously."},
        {"flip", "Flips the picture horizontally or vertically."},
        {"sharpen", "Makes details crisper."},
        {"chroma", "Splits red, green and blue apart, a glitch look."},
        {"glow", "Bright parts shine into their surroundings."},
        {"transition_from", "The picture you leave."},
        {"transition_to", "The picture you go to."},
        {"transition_progress", "How far the transition is, from 0 to 1."},
        {"sub_in_float", "A number that comes into this group from outside."},
        {"sub_in_vec2", "A vector that comes into this group from outside."},
        {"sub_in_vec3", "A colour that comes into this group from outside."},
        {"sub_in_vec4", "A colour with alpha that comes into this group from outside."},
        {"sub_out_float", "A number this group gives back."},
        {"sub_out_vec2", "A vector this group gives back."},
        {"sub_out_vec3", "A colour this group gives back."},
        {"sub_out_vec4", "A colour with alpha this group gives back."},
        {"spectrum_range", "The average and the highest level of the spectrum between From and To, 0 is the lowest and 1 the highest frequency."},
        {"spectrum_bin", "The level of one of 64 bands of the spectrum, 1 is the lowest."},
        {"spectrum_centroid", "Where the weight of the sound is, from 0 (dark, bass heavy) to 1 (bright)."},
        {"spectrum_flatness", "How noisy the sound is: near 1 for noise and claps, near 0 for clear tones."},
        {"spectrum_flux", "How fast the spectrum changes right now. Jumps up on hits and new sounds."},
        {"path", "A line through up to six points, open or closed. Gives the distance to the line, whether you are inside it and where along it. Trim cuts a piece out of the line. Move inputs shift single points."},
        {"stroke", "Draws a line from a distance, for example from Path. Width makes it thicker, Offset draws it beside the path."},
        {"person", "The person mask of the camera that is set in Settings, Video. 1 where a person is."},
        {"depth", "The depth estimate of the picture, 0 far and 1 near. Needs depth turned on in Settings."},
        {"image", "A picture file. Choose the file in the node's panel, or take a snapshot of the output there."},
        {"lut", "Grades the colour with a LUT file from the LUT folder. Choose the LUT in the node's panel."},
        {"ndi_picture", "The picture of NDI input 1 to 4. Choose the source in the Clip panel of an NDI input clip."},
        {"spout_picture", "The picture of Spout input 1 to 4. Choose the sender in the Clip panel of a Spout input clip."},
        {"camera_picture", "The picture of camera 1 to 4. Choose the camera in the Clip panel of a camera clip."},
        {"video_picture", "A video clip from the library, playing in a loop. Choose the clip in the node's panel."},
        {"text_picture", "Text as a picture with a clear background. Text, font, size, colour and alignment are in the node's panel."},
        {"midi_cc", "The last value of a MIDI controller (CC 0 to 127), from 0 to 1. Channel picks one MIDI channel or all of them."},
        {"midi_note", "One key or pad. Held is 1 while it is pressed, Velocity is how hard, Seconds counts from the last press and Presses counts them."},
        {"midi_last_note", "The last key that was pressed: its number from 0 to 127, how hard, whether a key is still held and the seconds since then."},
        {"midi_bend", "The pitch bend wheel, from -1 to 1 with 0 in the middle."},
        {"osc_value", "A number sent over OSC to /nyrex/node/1 to /nyrex/node/16, from 0 to 1."},
        {"osc_address", "A number sent over OSC to an address of your choice. Lowest and Highest are turned into 0 to 1, Raw gives the number itself, Live is 1 once something has arrived."},
        {"program_value", "A value the program knows already: an LFO, the timecode, the person tracking, the sound of a group and more. Choose it in the node's panel."},
        {"clock", "The time of day on this computer. Day goes from 0 at midnight to 1 at the next midnight."},
        {"date", "The date on this computer."},
        {"smooth_value", "Follows a value softly. Rise and Fall are the seconds it takes on the way up and on the way down."},
        {"envelope", "Follows how strong a signal is: fast up with Attack, slowly down with Release. Hold keeps the peak for a while."},
        {"sample_hold", "Takes the value when Take goes from 0 to 1 and keeps it until the next time."},
        {"counter", "Counts every time Count goes from 0 to 1. After the number of Steps it starts again at 0, with 0 steps it counts on."},
        {"trigger", "Gives 1 for one frame when a value crosses the level. Margin keeps it calm when the value trembles, Pause is the shortest time between two."},
        {"quantize", "Rounds the value to a number of steps, for stepped movement."},
        {"distance", "How far apart two positions are."},
        {"normalize", "The direction of a vector with the length 1."},
        {"dot2", "How much two directions point the same way."},
        {"factorial", "Multiplies all whole numbers from 1 up to the value: 4 gives 24. Values are rounded and capped at 20."},
        {"replace_nan", "Replaces broken numbers (not a number or endless) with a value of your choice."},
        {"gate", "Lets the value through while Open is on, otherwise gives 0."},
        {"beat_trigger", "1 for a short time at the start of every beat or every few beats."},
        {"beat_counter", "Counts the beats from 0 up and starts again, and gives the share from 0 to 1."},
        {"beat_toggle", "Switches between 0 and 1 every few beats."},
        {"and", "1 if both inputs are on."},
        {"or", "1 if one of the inputs is on."},
        {"not", "Turns on into off and off into on."},
        {"heart", "A heart shape."},
        {"moon", "A crescent moon shape."},
        {"parallelogram", "A slanted box."},
        {"vesica", "The almond shape where two circles overlap."},
        {"harmony", "Colours that go well with a colour: the opposite colour and two neighbours on the colour wheel."},
        {"pass", "Renders what arrives into a buffer of its own and gives it on. Read Pass can then read it at other places, for blurs and feedback in the middle of a graph."},
        {"pass_read", "Reads a buffer that a Pass node writes. Reading the pass you are in gives the picture of the last frame."},
        {"delay", "Gives the value of some frames ago. Uses one buffer."},
        {"copy_index", "Inside a collection: the number of this copy, how many copies there are and the share from 0 to 1."},
        {"collection", "Runs a group many times and puts the copies together. The number of copies can change every frame."},
        {"mixer_layer", "In a mixer: the picture of the layer that is mixed in."},
        {"mixer_base", "In a mixer: the picture of the layers below."},
        {"mixer_opacity", "In a mixer: the opacity of the layer."},
        {"output", "What arrives here is what you see. Every graph needs exactly one Output."},
    };
    for (const auto& [key, text] : descriptions) {
        if (key == id) {
            return text;
        }
    }
    return "";
}

}
