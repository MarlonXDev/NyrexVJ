#include "core/node_values.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <unordered_map>

namespace nvj {

namespace {

enum Op {
    OpUnknown = 0,
    OpTime, OpBeat, OpAudio, OpSpectrum, OpWaveform, OpControl, OpSignalX, OpSignal, OpOscAddress, OpClock, OpLfo, OpNumber, OpColour, OpVector2,
    OpAdd, OpSubtract, OpMultiply, OpDivide, OpMin, OpMax, OpMix, OpClamp, OpAbs, OpNegate, OpFract, OpFloor, OpSine, OpCosine, OpPower, OpSmoothstep, OpStep, OpLength, OpRemap,
    OpMakeVec2, OpMakeColour, OpMakeColourA, OpSplit, OpSplitVec2, OpSaturation, OpContrast, OpInvert, OpLuma, OpPalette, OpModulo, OpSign, OpSqrt, OpRound, OpCeil, OpTan, OpExp, OpLog, OpPingPong,
    OpAtan2, OpCompare, OpSwitch, OpGamma, OpTint, OpHsv, OpQuantize, OpDistance, OpNormalize, OpDot, OpFactorial, OpReplaceNan, OpGate, OpBeatTrigger, OpBeatCounter, OpBeatToggle, OpAnd, OpOr, OpNot,
    OpSpectrumRange, OpSpectrumBin, OpCentroid, OpFlatness, OpFlux, OpProgress, OpOpacity, OpCopyIndex, OpSmooth, OpEnvelope, OpSampleHold, OpCounter, OpTrigger
};

int opOf(const std::string& type) {
    static const std::unordered_map<std::string, int> ops = {
        {"time", OpTime}, {"beat", OpBeat}, {"audio", OpAudio}, {"spectrum", OpSpectrum}, {"waveform", OpWaveform}, {"control", OpControl}, {"macro", OpSignalX}, {"midi_cc", OpSignalX}, {"midi_bend", OpSignalX},
        {"osc_value", OpSignalX}, {"program_value", OpSignalX}, {"midi_note", OpSignal}, {"midi_last_note", OpSignal}, {"date", OpSignal}, {"osc_address", OpOscAddress}, {"clock", OpClock}, {"lfo", OpLfo}, {"number", OpNumber},
        {"colour", OpColour}, {"vector2", OpVector2}, {"add", OpAdd}, {"subtract", OpSubtract}, {"multiply", OpMultiply}, {"divide", OpDivide}, {"min", OpMin}, {"max", OpMax}, {"mix", OpMix}, {"clamp", OpClamp}, {"abs", OpAbs},
        {"negate", OpNegate}, {"fract", OpFract}, {"floor", OpFloor}, {"sine", OpSine}, {"cosine", OpCosine}, {"power", OpPower}, {"smoothstep", OpSmoothstep}, {"step", OpStep}, {"length", OpLength}, {"remap", OpRemap},
        {"makevec2", OpMakeVec2}, {"makecolour", OpMakeColour}, {"makecoloura", OpMakeColourA}, {"split", OpSplit}, {"splitvec2", OpSplitVec2}, {"saturation", OpSaturation}, {"contrast", OpContrast}, {"invert", OpInvert},
        {"luma", OpLuma}, {"palette", OpPalette}, {"modulo", OpModulo}, {"sign", OpSign}, {"sqrt", OpSqrt}, {"round", OpRound}, {"ceil", OpCeil}, {"tan", OpTan}, {"exp", OpExp}, {"log", OpLog}, {"pingpong", OpPingPong},
        {"atan2", OpAtan2}, {"compare", OpCompare}, {"switch", OpSwitch}, {"gamma", OpGamma}, {"tint", OpTint}, {"hsv", OpHsv}, {"quantize", OpQuantize}, {"distance", OpDistance}, {"normalize", OpNormalize}, {"dot2", OpDot},
        {"factorial", OpFactorial}, {"replace_nan", OpReplaceNan}, {"gate", OpGate}, {"beat_trigger", OpBeatTrigger}, {"beat_counter", OpBeatCounter}, {"beat_toggle", OpBeatToggle}, {"and", OpAnd}, {"or", OpOr}, {"not", OpNot},
        {"spectrum_range", OpSpectrumRange}, {"spectrum_bin", OpSpectrumBin}, {"spectrum_centroid", OpCentroid}, {"spectrum_flatness", OpFlatness}, {"spectrum_flux", OpFlux}, {"transition_progress", OpProgress},
        {"mixer_opacity", OpOpacity}, {"copy_index", OpCopyIndex}, {"smooth_value", OpSmooth}, {"envelope", OpEnvelope}, {"sample_hold", OpSampleHold}, {"counter", OpCounter}, {"trigger", OpTrigger}};
    const auto found = ops.find(type);
    return found == ops.end() ? static_cast<int>(OpUnknown) : found->second;
}

float fractOf(float x) {
    return x - std::floor(x);
}

float modOf(float x, float y) {
    return x - y * std::floor(x / y);
}

float texel(const std::array<float, kSpectrumBins>& row, float x) {
    const float at = std::clamp(x, 0.0f, 1.0f) * static_cast<float>(kSpectrumBins) - 0.5f;
    const int left = static_cast<int>(std::floor(at));
    const float share = at - static_cast<float>(left);
    const auto pick = [&row](int i) { return row[static_cast<size_t>(std::clamp(i, 0, kSpectrumBins - 1))]; };
    return pick(left) * (1.0f - share) + pick(left + 1) * share;
}

float lfoOf(float t, int shape) {
    const float f = fractOf(t);
    switch (shape) {
    case 1:
        return 1.0f - std::fabs(f * 2.0f - 1.0f);
    case 2:
        return f;
    case 3:
        return f < 0.5f ? 1.0f : 0.0f;
    default:
        return 0.5f - 0.5f * std::cos(f * 6.2831853f);
    }
}

float lumaOf(const NodeValue& c) {
    return c.v[0] * 0.299f + c.v[1] * 0.587f + c.v[2] * 0.114f;
}

NodeValue scalar(float value) {
    NodeValue made;
    made.components = 1;
    made.v = {value, value, value, value};
    return made;
}

NodeValue sized(const NodeValue& value, int components) {
    if (!value.known()) {
        return value;
    }
    NodeValue made = value;
    made.components = components;
    if (value.components == 1) {
        made.v = {value.v[0], value.v[0], value.v[0], value.v[0]};
    } else if (value.components == 3 && components == 4) {
        made.v[3] = 1.0f;
    }
    return made;
}

template <typename F>
NodeValue each(int components, F&& f) {
    NodeValue made;
    made.components = components;
    for (int c = 0; c < components; ++c) {
        made.v[static_cast<size_t>(c)] = f(static_cast<size_t>(c));
    }
    if (components == 1) {
        made.v = {made.v[0], made.v[0], made.v[0], made.v[0]};
    }
    return made;
}

float follow(float seconds, float delta) {
    return seconds <= 0.0001f ? 1.0f : 1.0f - std::exp(-3.0f * delta / seconds);
}

float sane(float value, float instead) {
    return std::isfinite(value) ? value : instead;
}

}

void NodeValues::forget() {
    items_.clear();
    index_.clear();
    memory_.clear();
    shown_.clear();
}

void NodeValues::prepare(const GraphDocument& root, const std::string& body) {
    items_.clear();
    index_.clear();
    shown_.clear();
    const FlatGraph flat = flattenGraph(root);
    if (!flat.error.empty()) {
        return;
    }
    const GraphDocument& doc = flat.graph;
    std::map<std::pair<int, int>, std::pair<int, int>> sources;
    for (const GraphLink& link : doc.links) {
        sources[{link.toNode, link.toPort}] = {link.fromNode, link.fromPort};
    }
    std::map<int, const GraphNode*> nodes;
    for (const GraphNode& node : doc.nodes) {
        nodes[node.id] = &node;
    }
    std::map<int, int> state;
    std::vector<int> order;
    for (const GraphNode& start : doc.nodes) {
        std::vector<std::pair<int, size_t>> stack;
        if (state[start.id] == 0) {
            state[start.id] = 1;
            stack.push_back({start.id, 0});
        }
        while (!stack.empty()) {
            const int id = stack.back().first;
            const NodeSpec* spec = findNodeSpec(nodes[id]->type);
            const size_t inputs = spec != nullptr ? spec->inputs.size() : 0;
            if (stack.back().second < inputs) {
                const auto source = sources.find({id, static_cast<int>(stack.back().second++)});
                if (source != sources.end() && nodes.count(source->second.first) != 0 && state[source->second.first] == 0) {
                    state[source->second.first] = 1;
                    stack.push_back({source->second.first, 0});
                }
            } else {
                order.push_back(id);
                stack.pop_back();
            }
        }
    }
    for (const int id : order) {
        const GraphNode& node = *nodes[id];
        const NodeSpec* spec = findNodeSpec(node.type);
        if (spec == nullptr) {
            continue;
        }
        Item item;
        item.id = id;
        item.op = opOf(node.type);
        item.values = node.values;
        fillNodeValues(*spec, item.values);
        item.inputCount = spec->inputs.size();
        item.outputCount = spec->outputs.size();
        item.bypass = node.bypass && !spec->inputs.empty();
        nodeSignalOf(node, *spec, item.signal);
        for (size_t k = 0; k < spec->inputs.size(); ++k) {
            const auto source = sources.find({id, static_cast<int>(k)});
            item.sources.push_back(source == sources.end() ? std::pair<int, int>{-1, 0} : source->second);
            item.expression.push_back(spec->inputs[k].expression != nullptr ? 1 : 0);
        }
        for (size_t o = 0; o < spec->outputs.size(); ++o) {
            if (spec->outputs[o].generic) {
                item.generic = outputPortType(doc, id, static_cast<int>(o));
            }
        }
        item.results.assign(spec->outputs.size(), NodeValue{});
        index_[id] = items_.size();
        items_.push_back(std::move(item));
    }
    for (auto it = memory_.begin(); it != memory_.end();) {
        it = nodes.count(it->first) == 0 ? memory_.erase(it) : std::next(it);
    }
    const auto resolve = [&flat](std::pair<int, int> at) {
        for (int guard = 0; guard < 64; ++guard) {
            const auto next = flat.outputOf.find(at);
            if (next == flat.outputOf.end()) {
                break;
            }
            at = next->second;
        }
        return at;
    };
    const GraphDocument* level = body.empty() ? &root : root.findSubgraph(body);
    if (level == nullptr) {
        return;
    }
    std::set<int> taken;
    for (const auto& entry : flat.place) {
        const std::vector<int>& path = entry.second;
        const auto from = flat.bodyOf.find(entry.first);
        const bool here = body.empty() ? path.size() == 1 : (from != flat.bodyOf.end() && from->second == body);
        if (!here || path.empty() || !taken.insert(path.back()).second) {
            continue;
        }
        const GraphNode* node = level->find(path.back());
        const NodeSpec* spec = node != nullptr ? findNodeSpec(node->type) : nullptr;
        if (spec == nullptr) {
            continue;
        }
        for (size_t o = 0; o < std::max<size_t>(spec->outputs.size(), 1); ++o) {
            shown_[{node->id, static_cast<int>(o)}] = resolve({entry.first, static_cast<int>(o)});
        }
    }
}

const NodeValue* NodeValues::output(int node, int port) const {
    const auto shown = shown_.find({node, port});
    if (shown == shown_.end()) {
        return nullptr;
    }
    const auto found = index_.find(shown->second.first);
    if (found == index_.end()) {
        return nullptr;
    }
    const std::vector<NodeValue>& results = items_[found->second].results;
    const size_t at = static_cast<size_t>(std::max(shown->second.second, 0));
    return at < results.size() && results[at].known() ? &results[at] : nullptr;
}

NodeValue NodeValues::read(const Item& item, size_t port, int components) const {
    if (port >= item.sources.size()) {
        return NodeValue{};
    }
    const std::pair<int, int>& source = item.sources[port];
    if (source.first < 0) {
        if (item.expression[port] != 0) {
            return NodeValue{};
        }
        return sized(scalar(port < item.values.size() ? item.values[port] : 0.0f), components);
    }
    const auto found = index_.find(source.first);
    if (found == index_.end()) {
        return NodeValue{};
    }
    const std::vector<NodeValue>& results = items_[found->second].results;
    const size_t at = static_cast<size_t>(std::max(source.second, 0));
    return at < results.size() ? sized(results[at], components) : NodeValue{};
}

void NodeValues::step(const NodeValueInput& input) {
    for (Item& item : items_) {
        run(item, input);
    }
}

void NodeValues::run(Item& item, const NodeValueInput& in) {
    std::fill(item.results.begin(), item.results.end(), NodeValue{});
    if (item.outputCount == 0) {
        return;
    }
    const int g = portComponents(item.generic);
    const auto constant = [&item](size_t index) { return item.inputCount + index < item.values.size() ? item.values[item.inputCount + index] : 0.0f; };
    const auto whole = [&constant](size_t index) { return static_cast<int>(std::lround(constant(index))); };
    const auto put = [&item](size_t port, const NodeValue& value) {
        if (port < item.results.size()) {
            item.results[port] = value;
        }
    };
    if (item.bypass) {
        const NodeValue first = read(item, 0, 4);
        if (first.known()) {
            const auto source = item.sources[0].first >= 0 ? index_.find(item.sources[0].first) : index_.end();
            const int given = source != index_.end() ? items_[source->second].results[static_cast<size_t>(item.sources[0].second)].components : 1;
            for (size_t o = 0; o < item.results.size(); ++o) {
                put(o, sized(read(item, 0, given), std::max(given, 1)));
            }
        }
        return;
    }
    const auto unary = [&](auto&& f) {
        const NodeValue a = read(item, 0, g);
        if (a.known()) {
            put(0, each(g, [&](size_t c) { return f(a.v[c]); }));
        }
    };
    const auto binary = [&](int second, auto&& f) {
        const NodeValue a = read(item, 0, g);
        const NodeValue b = read(item, 1, second);
        if (a.known() && b.known()) {
            put(0, each(g, [&](size_t c) { return f(a.v[c], b.v[c]); }));
        }
    };
    const auto number = [&](size_t port, float& value) {
        const NodeValue read1 = read(item, port, 1);
        value = read1.v[0];
        return read1.known();
    };
    const auto remember = [&]() -> std::array<float, 4>& { return memory_[item.id]; };
    float a = 0.0f;
    float b = 0.0f;
    switch (item.op) {
    case OpTime:
        put(0, scalar(static_cast<float>(in.time)));
        break;
    case OpBeat:
        put(0, scalar(static_cast<float>(in.beat)));
        break;
    case OpAudio:
        if (in.audio != nullptr) {
            const std::array<float, 5> bands{in.audio->bass, in.audio->mid, in.audio->high, in.audio->level, in.audio->kick};
            for (size_t o = 0; o < bands.size(); ++o) {
                put(o, scalar(bands[o]));
            }
        }
        break;
    case OpSpectrum:
        if (in.audio != nullptr && number(0, a)) {
            put(0, scalar(texel(in.audio->spectrum, a)));
        }
        break;
    case OpWaveform:
        if (in.audio != nullptr && number(0, a)) {
            put(0, scalar(texel(in.audio->wave, a) * 2.0f - 1.0f));
        }
        break;
    case OpControl:
        put(0, scalar(in.controls[static_cast<size_t>(std::clamp(whole(0) - 1, 0, kGraphControls - 1))]));
        break;
    case OpSignalX:
    case OpSignal:
    case OpOscAddress:
    case OpClock:
        if (in.signals != nullptr) {
            const NodeSignalValue value = in.signals->nodeSignal(item.signal);
            if (item.op == OpOscAddress) {
                const float span = constant(2) - constant(1);
                put(0, scalar(std::clamp((value[0] - constant(1)) / (std::fabs(span) < 0.000001f ? 1.0f : span), 0.0f, 1.0f) * value[1]));
                put(1, scalar(value[0]));
                put(2, scalar(value[1]));
            } else {
                for (size_t o = 0; o < item.results.size() && o < value.size(); ++o) {
                    put(o, scalar(item.op == OpClock && o == 3 ? value[o] / 86400.0f : value[o]));
                }
            }
        }
        break;
    case OpLfo:
        put(0, scalar(lfoOf(static_cast<float>(in.beat) / std::max(constant(1), 0.0001f), whole(0))));
        break;
    case OpNumber:
        put(0, scalar(constant(0)));
        break;
    case OpColour:
        put(0, each(3, [&](size_t c) { return constant(c); }));
        break;
    case OpVector2:
        put(0, each(2, [&](size_t c) { return constant(c); }));
        break;
    case OpAdd:
        binary(g, [](float x, float y) { return x + y; });
        break;
    case OpSubtract:
        binary(g, [](float x, float y) { return x - y; });
        break;
    case OpMultiply:
        binary(g, [](float x, float y) { return x * y; });
        break;
    case OpDivide:
        binary(g, [](float x, float y) { return x / (y + (std::fabs(y) >= 0.00001f ? 0.0f : 0.00001f)); });
        break;
    case OpMin:
        binary(g, [](float x, float y) { return std::min(x, y); });
        break;
    case OpMax:
        binary(g, [](float x, float y) { return std::max(x, y); });
        break;
    case OpMix: {
        const NodeValue x = read(item, 0, g);
        const NodeValue y = read(item, 1, g);
        if (x.known() && y.known() && number(2, a)) {
            put(0, each(g, [&](size_t c) { return x.v[c] * (1.0f - a) + y.v[c] * a; }));
        }
        break;
    }
    case OpClamp: {
        const NodeValue x = read(item, 0, g);
        if (x.known() && number(1, a) && number(2, b)) {
            put(0, each(g, [&](size_t c) { return std::clamp(x.v[c], std::min(a, b), std::max(a, b)); }));
        }
        break;
    }
    case OpAbs:
        unary([](float x) { return std::fabs(x); });
        break;
    case OpNegate:
        unary([](float x) { return -x; });
        break;
    case OpFract:
        unary(fractOf);
        break;
    case OpFloor:
        unary([](float x) { return std::floor(x); });
        break;
    case OpSine:
        unary([](float x) { return std::sin(x); });
        break;
    case OpCosine:
        unary([](float x) { return std::cos(x); });
        break;
    case OpPower:
        binary(g, [](float x, float y) { return std::pow(std::max(x, 0.00001f), y); });
        break;
    case OpSmoothstep: {
        const NodeValue x = read(item, 2, g);
        if (x.known() && number(0, a) && number(1, b)) {
            const float high = std::max(b, a + 0.00001f);
            put(0, each(g, [&](size_t c) {
                    const float t = std::clamp((x.v[c] - a) / (high - a), 0.0f, 1.0f);
                    return t * t * (3.0f - 2.0f * t);
                }));
        }
        break;
    }
    case OpStep: {
        const NodeValue x = read(item, 1, g);
        if (x.known() && number(0, a)) {
            put(0, each(g, [&](size_t c) { return x.v[c] < a ? 0.0f : 1.0f; }));
        }
        break;
    }
    case OpLength: {
        const auto source = item.sources[0].first >= 0 ? index_.find(item.sources[0].first) : index_.end();
        const int parts = source != index_.end() ? items_[source->second].results[static_cast<size_t>(item.sources[0].second)].components : 1;
        const NodeValue x = read(item, 0, std::max(parts, 1));
        if (x.known()) {
            float sum = 0.0f;
            for (int c = 0; c < x.components; ++c) {
                sum += x.v[static_cast<size_t>(c)] * x.v[static_cast<size_t>(c)];
            }
            put(0, scalar(std::sqrt(sum)));
        }
        break;
    }
    case OpRemap: {
        const NodeValue x = read(item, 0, g);
        float low = 0.0f;
        float high = 0.0f;
        if (x.known() && number(1, a) && number(2, b) && number(3, low) && number(4, high)) {
            const float span = std::fabs(b - a) < 0.00001f ? 0.00001f : b - a;
            put(0, each(g, [&](size_t c) { return low + std::clamp((x.v[c] - a) / span, 0.0f, 1.0f) * (high - low); }));
        }
        break;
    }
    case OpMakeVec2:
        if (number(0, a) && number(1, b)) {
            put(0, each(2, [&](size_t c) { return c == 0 ? a : b; }));
        }
        break;
    case OpMakeColour: {
        float blue = 0.0f;
        if (number(0, a) && number(1, b) && number(2, blue)) {
            put(0, each(3, [&](size_t c) { return c == 0 ? a : (c == 1 ? b : blue); }));
        }
        break;
    }
    case OpMakeColourA: {
        const NodeValue x = read(item, 0, 3);
        if (x.known() && number(1, a)) {
            put(0, each(4, [&](size_t c) { return c < 3 ? x.v[c] : a; }));
        }
        break;
    }
    case OpSplit: {
        const NodeValue x = read(item, 0, 4);
        for (size_t o = 0; x.known() && o < 4; ++o) {
            put(o, scalar(x.v[o]));
        }
        break;
    }
    case OpSplitVec2: {
        const NodeValue x = read(item, 0, 2);
        for (size_t o = 0; x.known() && o < 2; ++o) {
            put(o, scalar(x.v[o]));
        }
        break;
    }
    case OpSaturation:
    case OpInvert:
    case OpGamma: {
        const NodeValue x = read(item, 0, 3);
        if (x.known() && number(1, a)) {
            const float grey = lumaOf(x);
            put(0, each(3, [&](size_t c) {
                    if (item.op == OpSaturation) {
                        return grey * (1.0f - a) + x.v[c] * a;
                    }
                    if (item.op == OpInvert) {
                        return x.v[c] * (1.0f - a) + (1.0f - x.v[c]) * a;
                    }
                    return std::pow(std::max(x.v[c], 0.0f), 1.0f / std::max(a, 0.01f));
                }));
        }
        break;
    }
    case OpContrast: {
        const NodeValue x = read(item, 0, 3);
        if (x.known() && number(1, a) && number(2, b)) {
            put(0, each(3, [&](size_t c) { return std::max((x.v[c] - 0.5f) * b + 0.5f + a, 0.0f); }));
        }
        break;
    }
    case OpLuma: {
        const NodeValue x = read(item, 0, 3);
        if (x.known()) {
            put(0, scalar(lumaOf(x)));
        }
        break;
    }
    case OpPalette:
        if (number(0, a)) {
            put(0, each(3, [&](size_t c) { return 0.5f + 0.5f * std::cos(6.28318f * (a + (c == 0 ? 0.0f : (c == 1 ? 0.33f : 0.67f)))); }));
        }
        break;
    case OpTint: {
        const NodeValue x = read(item, 0, 3);
        const NodeValue t = read(item, 1, 3);
        if (x.known() && t.known() && number(2, a)) {
            const float grey = lumaOf(x);
            put(0, each(3, [&](size_t c) { return x.v[c] * (1.0f - a) + grey * t.v[c] * a; }));
        }
        break;
    }
    case OpHsv: {
        float value = 0.0f;
        if (number(0, a) && number(1, b) && number(2, value)) {
            put(0, each(3, [&](size_t c) {
                    const float shift = c == 0 ? 0.0f : (c == 1 ? 4.0f : 2.0f);
                    const float k = std::clamp(std::fabs(modOf(a * 6.0f + shift, 6.0f) - 3.0f) - 1.0f, 0.0f, 1.0f);
                    const float s = std::clamp(b, 0.0f, 1.0f);
                    return value * (1.0f - s + k * s);
                }));
        }
        break;
    }
    case OpModulo:
        binary(1, [](float x, float y) { return modOf(x, std::max(std::fabs(y), 0.00001f)); });
        break;
    case OpSign:
        unary([](float x) { return x > 0.0f ? 1.0f : (x < 0.0f ? -1.0f : 0.0f); });
        break;
    case OpSqrt:
        unary([](float x) { return std::sqrt(std::max(x, 0.0f)); });
        break;
    case OpRound:
        unary([](float x) { return std::floor(x + 0.5f); });
        break;
    case OpCeil:
        unary([](float x) { return std::ceil(x); });
        break;
    case OpTan:
        unary([](float x) { return std::clamp(std::tan(x), -1000.0f, 1000.0f); });
        break;
    case OpExp:
        unary([](float x) { return std::exp(std::clamp(x, -16.0f, 16.0f)); });
        break;
    case OpLog:
        unary([](float x) { return std::log(std::max(x, 0.00001f)); });
        break;
    case OpPingPong:
        unary([](float x) { return 1.0f - std::fabs(1.0f - 2.0f * fractOf(x * 0.5f)); });
        break;
    case OpAtan2:
        if (number(0, a) && number(1, b)) {
            put(0, scalar(std::atan2(a, std::fabs(b) < 0.000001f ? 0.000001f : b) / 6.2831853f));
        }
        break;
    case OpCompare:
        if (number(0, a) && number(1, b)) {
            const int test = whole(0);
            put(0, scalar((test == 1 ? a < b : (test == 2 ? std::fabs(a - b) < 0.01f : a > b)) ? 1.0f : 0.0f));
        }
        break;
    case OpSwitch:
        if (number(2, a)) {
            put(0, read(item, a >= 0.5f ? 1 : 0, g));
        }
        break;
    case OpQuantize:
        binary(1, [](float x, float y) { return std::floor(x * std::max(y, 1.0f) + 0.5f) / std::max(y, 1.0f); });
        break;
    case OpDistance:
    case OpDot: {
        const NodeValue x = read(item, 0, 2);
        const NodeValue y = read(item, 1, 2);
        if (x.known() && y.known()) {
            put(0, scalar(item.op == OpDot ? x.v[0] * y.v[0] + x.v[1] * y.v[1] : std::hypot(x.v[0] - y.v[0], x.v[1] - y.v[1])));
        }
        break;
    }
    case OpNormalize: {
        const NodeValue x = read(item, 0, 2);
        if (x.known()) {
            const float size = std::hypot(x.v[0], x.v[1]);
            put(0, each(2, [&](size_t c) { return size > 0.000001f ? x.v[c] / size : 0.0f; }));
        }
        break;
    }
    case OpFactorial:
        if (number(0, a)) {
            float product = 1.0f;
            for (int k = 2; k <= 20 && static_cast<float>(k) <= std::floor(std::clamp(a, 0.0f, 20.0f) + 0.5f); ++k) {
                product *= static_cast<float>(k);
            }
            put(0, scalar(product));
        }
        break;
    case OpReplaceNan:
        if (number(0, a) && number(1, b)) {
            put(0, scalar(!std::isfinite(a) || std::fabs(a) > 1.0e30f ? b : a));
        }
        break;
    case OpGate: {
        const NodeValue x = read(item, 0, g);
        if (x.known() && number(1, a)) {
            put(0, each(g, [&](size_t c) { return a >= 0.5f ? x.v[c] : 0.0f; }));
        }
        break;
    }
    case OpBeatTrigger:
        if (number(0, a)) {
            put(0, scalar(fractOf(static_cast<float>(in.beat) / static_cast<float>(std::max(whole(0), 1))) < a ? 1.0f : 0.0f));
        }
        break;
    case OpBeatCounter: {
        const float count = modOf(std::floor(static_cast<float>(in.beat) / static_cast<float>(std::max(whole(0), 1))), static_cast<float>(std::max(whole(1), 1)));
        put(0, scalar(count));
        put(1, scalar(count / std::max(static_cast<float>(whole(1)) - 1.0f, 1.0f)));
        break;
    }
    case OpBeatToggle:
        put(0, scalar(modOf(std::floor(static_cast<float>(in.beat) / static_cast<float>(std::max(whole(0), 1))), 2.0f)));
        break;
    case OpAnd:
        if (number(0, a) && number(1, b)) {
            put(0, scalar(a >= 0.5f && b >= 0.5f ? 1.0f : 0.0f));
        }
        break;
    case OpOr:
        if (number(0, a) && number(1, b)) {
            put(0, scalar(a >= 0.5f || b >= 0.5f ? 1.0f : 0.0f));
        }
        break;
    case OpNot:
        if (number(0, a)) {
            put(0, scalar(a >= 0.5f ? 0.0f : 1.0f));
        }
        break;
    case OpSpectrumRange:
        if (in.audio != nullptr && number(0, a) && number(1, b)) {
            float sum = 0.0f;
            float top = 0.0f;
            for (int i = 0; i < 16; ++i) {
                const float share = (static_cast<float>(i) + 0.5f) / 16.0f;
                const float level = texel(in.audio->spectrum, a * (1.0f - share) + b * share);
                sum += level;
                top = std::max(top, level);
            }
            put(0, scalar(sum / 16.0f));
            put(1, scalar(top));
        }
        break;
    case OpSpectrumBin:
        if (in.audio != nullptr) {
            put(0, scalar(texel(in.audio->spectrum, (constant(0) - 0.5f) / 64.0f)));
        }
        break;
    case OpCentroid:
    case OpFlatness:
        if (in.audio != nullptr) {
            float weight = 0.0f;
            float moment = 0.0f;
            float logs = 0.0f;
            float mean = 0.0f;
            for (int i = 0; i < 32; ++i) {
                const float x = (static_cast<float>(i) + 0.5f) / 32.0f;
                const float level = texel(in.audio->spectrum, x);
                weight += level;
                moment += level * x;
                logs += std::log(std::max(level, 0.00001f));
                mean += std::max(level, 0.00001f);
            }
            mean /= 32.0f;
            if (item.op == OpCentroid) {
                put(0, scalar(weight > 0.0001f ? moment / weight : 0.0f));
            } else {
                put(0, scalar(mean > 0.00001f ? std::clamp(std::exp(logs / 32.0f) / mean, 0.0f, 1.0f) : 0.0f));
            }
        }
        break;
    case OpFlux:
        put(0, scalar(in.flux));
        break;
    case OpProgress:
        put(0, scalar(in.progress));
        break;
    case OpOpacity:
        put(0, scalar(in.opacity));
        break;
    case OpCopyIndex:
        put(0, scalar(0.0f));
        put(1, scalar(1.0f));
        put(2, scalar(0.0f));
        break;
    case OpSmooth: {
        float fall = 0.0f;
        if (number(0, a) && number(1, b) && number(2, fall)) {
            std::array<float, 4>& m = remember();
            const float x = sane(a, m[0]);
            float v = m[3] > 0.5f ? m[0] : x;
            v += (x - v) * follow(x > v ? b : fall, in.delta);
            m = {v, 0.0f, 0.0f, 1.0f};
            put(0, scalar(v));
        }
        break;
    }
    case OpEnvelope: {
        float release = 0.0f;
        float hold = 0.0f;
        if (number(0, a) && number(1, b) && number(2, release) && number(3, hold)) {
            std::array<float, 4>& m = remember();
            const float x = std::fabs(sane(a, 0.0f));
            if (x >= m[0]) {
                m[0] += (x - m[0]) * follow(b, in.delta);
                m[1] = hold;
            } else if (m[1] > 0.0f) {
                m[1] -= in.delta;
            } else {
                m[0] += (x - m[0]) * follow(release, in.delta);
            }
            m[3] = 1.0f;
            put(0, scalar(m[0]));
        }
        break;
    }
    case OpSampleHold:
        if (number(0, a) && number(1, b)) {
            std::array<float, 4>& m = remember();
            const bool on = b >= 0.5f;
            if (m[3] < 0.5f || (on && m[1] < 0.5f)) {
                m[0] = sane(a, m[0]);
            }
            m[1] = on ? 1.0f : 0.0f;
            m[3] = 1.0f;
            put(0, scalar(m[0]));
        }
        break;
    case OpCounter:
        if (number(0, a) && number(1, b)) {
            std::array<float, 4>& m = remember();
            const bool on = a >= 0.5f;
            const float steps = constant(0);
            m[0] += m[3] > 0.5f && on && m[1] < 0.5f ? 1.0f : 0.0f;
            if (steps > 0.5f) {
                m[0] = modOf(m[0], steps);
            }
            if (b >= 0.5f) {
                m[0] = 0.0f;
            }
            m[1] = on ? 1.0f : 0.0f;
            m[3] = 1.0f;
            put(0, scalar(m[0]));
            put(1, scalar(steps > 0.5f ? m[0] / steps : 0.0f));
        }
        break;
    case OpTrigger:
        if (number(0, a) && number(1, b)) {
            std::array<float, 4>& m = remember();
            const bool was = m[0] > 0.5f;
            const bool now = was ? sane(a, 0.0f) > b - constant(1) : sane(a, 0.0f) > b;
            const float since = m[3] > 0.5f ? std::min(m[1] + in.delta, 1000.0f) : 1000.0f;
            const int fires = whole(0);
            const bool hit = m[3] > 0.5f && ((now && !was && fires != 1) || (!now && was && fires != 0)) && since >= constant(2);
            m = {now ? 1.0f : 0.0f, hit ? 0.0f : since, hit ? 1.0f : 0.0f, 1.0f};
            put(0, scalar(m[2]));
            put(1, scalar(m[0]));
            put(2, scalar(m[1]));
        }
        break;
    default:
        break;
    }
}

std::string formatNodeValue(const NodeValue& value) {
    std::string text;
    for (int c = 0; c < value.components; ++c) {
        const float part = value.v[static_cast<size_t>(c)];
        char buffer[32];
        if (!std::isfinite(part)) {
            std::snprintf(buffer, sizeof(buffer), "?");
        } else if (std::fabs(part) >= 1000.0f) {
            std::snprintf(buffer, sizeof(buffer), "%.0f", static_cast<double>(part));
        } else if (value.components > 1 || std::fabs(part) >= 100.0f) {
            std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(part));
        } else {
            std::snprintf(buffer, sizeof(buffer), "%.2f", static_cast<double>(part));
        }
        text += text.empty() ? "" : " ";
        text += buffer;
    }
    return text;
}

}
