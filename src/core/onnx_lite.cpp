#include "core/onnx_lite.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <unordered_map>

namespace nvj::onnx {

namespace {

constexpr int kFloat = 1;
constexpr int kInt32 = 6;
constexpr int kInt64 = 7;
constexpr int kMinOpset = 10;
constexpr int kMaxOpset = 21;
constexpr int kColumnTile = 512;
constexpr std::int64_t kMaxDepth = 1 << 20;

struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

[[noreturn]] void fail(const std::string& text) {
    throw Failure(text);
}

struct Reader {
    const std::uint8_t* position = nullptr;
    const std::uint8_t* end = nullptr;

    bool done() const { return position >= end; }
    std::size_t remaining() const { return static_cast<std::size_t>(end - position); }

    std::uint64_t varint() {
        std::uint64_t value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (position >= end) {
                fail("the file ends inside a number");
            }
            const std::uint8_t byte = *position++;
            value |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
            if ((byte & 0x80) == 0) {
                return value;
            }
        }
        fail("a number in the file is too long");
    }

    std::uint32_t fixed32() {
        if (remaining() < 4) {
            fail("the file ends inside a number");
        }
        std::uint32_t value = 0;
        std::memcpy(&value, position, 4);
        position += 4;
        return value;
    }

    std::uint64_t fixed64() {
        if (remaining() < 8) {
            fail("the file ends inside a number");
        }
        std::uint64_t value = 0;
        std::memcpy(&value, position, 8);
        position += 8;
        return value;
    }

    Reader bytes() {
        const std::uint64_t length = varint();
        if (length > remaining()) {
            fail("a block in the file is longer than the file");
        }
        Reader inner;
        inner.position = position;
        inner.end = position + length;
        position += length;
        return inner;
    }
};

struct Field {
    std::uint32_t number = 0;
    int wire = 0;
    std::uint64_t value = 0;
    Reader data;
};

bool nextField(Reader& reader, Field& field) {
    if (reader.done()) {
        return false;
    }
    const std::uint64_t key = reader.varint();
    field.number = static_cast<std::uint32_t>(key >> 3);
    field.wire = static_cast<int>(key & 7u);
    switch (field.wire) {
    case 0:
        field.value = reader.varint();
        break;
    case 1:
        field.value = reader.fixed64();
        break;
    case 2:
        field.data = reader.bytes();
        break;
    case 5:
        field.value = reader.fixed32();
        break;
    default:
        fail("the file uses a data kind that ONNX does not use");
    }
    return true;
}

std::string textOf(const Field& field) {
    if (field.wire != 2) {
        fail("a text field has the wrong kind");
    }
    return std::string(reinterpret_cast<const char*>(field.data.position), field.data.remaining());
}

void appendInts(Field& field, std::vector<std::int64_t>& out) {
    if (field.wire == 2) {
        while (!field.data.done()) {
            out.push_back(static_cast<std::int64_t>(field.data.varint()));
        }
    } else if (field.wire == 0) {
        out.push_back(static_cast<std::int64_t>(field.value));
    } else {
        fail("a list of numbers has the wrong kind");
    }
}

void appendFloats(Field& field, std::vector<float>& out) {
    if (field.wire == 2) {
        if (field.data.remaining() % 4 != 0) {
            fail("a list of decimal numbers has the wrong length");
        }
        while (!field.data.done()) {
            const std::uint32_t bits = field.data.fixed32();
            float value = 0.0f;
            std::memcpy(&value, &bits, 4);
            out.push_back(value);
        }
    } else if (field.wire == 5) {
        const std::uint32_t bits = static_cast<std::uint32_t>(field.value);
        float value = 0.0f;
        std::memcpy(&value, &bits, 4);
        out.push_back(value);
    } else {
        fail("a list of decimal numbers has the wrong kind");
    }
}

std::size_t elementCount(const std::vector<std::int64_t>& shape, std::size_t limit) {
    std::size_t total = 1;
    bool empty = false;
    for (const std::int64_t dim : shape) {
        if (dim < 0) {
            fail("a tensor has a negative size");
        }
        if (dim == 0) {
            empty = true;
            continue;
        }
        const std::size_t value = static_cast<std::size_t>(dim);
        if (total > limit / value) {
            fail("a tensor is larger than allowed");
        }
        total *= value;
    }
    return empty ? 0u : total;
}

struct Value {
    int type = kFloat;
    std::vector<std::int64_t> shape;
    std::vector<float> f;
    std::vector<std::int64_t> i;

    std::size_t count() const { return type == kFloat ? f.size() : i.size(); }
    std::size_t bytes() const { return f.size() * sizeof(float) + i.size() * sizeof(std::int64_t); }
};

std::unique_ptr<Value> makeValue(int type, std::vector<std::int64_t> shape, const Limits& limits) {
    auto value = std::make_unique<Value>();
    value->type = type;
    const std::size_t count = elementCount(shape, limits.maxTensorElements);
    value->shape = std::move(shape);
    if (type == kFloat) {
        value->f.assign(count, 0.0f);
    } else {
        value->i.assign(count, 0);
    }
    return value;
}

Value parseTensor(Reader reader, const Limits& limits) {
    std::vector<std::int64_t> dims;
    int dataType = 0;
    std::vector<float> floats;
    std::vector<std::int64_t> ints;
    Reader raw;
    bool hasRaw = false;
    Field field;
    while (nextField(reader, field)) {
        switch (field.number) {
        case 1:
            appendInts(field, dims);
            break;
        case 2:
            dataType = static_cast<int>(field.value);
            break;
        case 4:
            appendFloats(field, floats);
            break;
        case 5:
        case 7:
            appendInts(field, ints);
            break;
        case 9:
            if (field.wire != 2) {
                fail("raw data has the wrong kind");
            }
            raw = field.data;
            hasRaw = true;
            break;
        case 13:
            fail("tensor data stored outside the file is not supported");
        case 14:
            if (field.value != 0) {
                fail("tensor data stored outside the file is not supported");
            }
            break;
        default:
            break;
        }
    }
    const std::size_t count = elementCount(dims, limits.maxTensorElements);
    Value value;
    value.shape = dims;
    if (dataType == kFloat) {
        value.type = kFloat;
        if (hasRaw) {
            if (raw.remaining() != count * 4u) {
                fail("a tensor has the wrong amount of data");
            }
            value.f.resize(count);
            if (count > 0) {
                std::memcpy(value.f.data(), raw.position, count * 4u);
            }
        } else {
            if (floats.size() != count) {
                fail("a tensor has the wrong amount of data");
            }
            value.f = std::move(floats);
        }
        return value;
    }
    if (dataType == kInt64 || dataType == kInt32) {
        value.type = kInt64;
        const std::size_t width = dataType == kInt64 ? 8u : 4u;
        if (hasRaw) {
            if (raw.remaining() != count * width) {
                fail("a tensor has the wrong amount of data");
            }
            value.i.resize(count);
            for (std::size_t n = 0; n < count; ++n) {
                if (width == 8u) {
                    std::int64_t item = 0;
                    std::memcpy(&item, raw.position + n * 8u, 8);
                    value.i[n] = item;
                } else {
                    std::int32_t item = 0;
                    std::memcpy(&item, raw.position + n * 4u, 4);
                    value.i[n] = item;
                }
            }
        } else {
            if (ints.size() != count) {
                fail("a tensor has the wrong amount of data");
            }
            value.i = std::move(ints);
        }
        return value;
    }
    fail("a tensor of type " + std::to_string(dataType) + " is not supported");
}

struct RawAttribute {
    std::string name;
    std::int64_t i = 0;
    float f = 0.0f;
    std::string s;
    std::vector<std::int64_t> ints;
    std::vector<float> floats;
    Value tensor;
    bool hasInt = false;
    bool hasFloat = false;
    bool hasTensor = false;
    bool hasInts = false;
};

RawAttribute parseAttribute(Reader reader, const Limits& limits) {
    RawAttribute attribute;
    Field field;
    while (nextField(reader, field)) {
        switch (field.number) {
        case 1:
            attribute.name = textOf(field);
            break;
        case 2: {
            const std::uint32_t bits = static_cast<std::uint32_t>(field.value);
            std::memcpy(&attribute.f, &bits, 4);
            attribute.hasFloat = true;
            break;
        }
        case 3:
            attribute.i = static_cast<std::int64_t>(field.value);
            attribute.hasInt = true;
            break;
        case 4:
            attribute.s = textOf(field);
            break;
        case 5:
            attribute.tensor = parseTensor(field.data, limits);
            attribute.hasTensor = true;
            break;
        case 7:
            appendFloats(field, attribute.floats);
            break;
        case 8:
            appendInts(field, attribute.ints);
            attribute.hasInts = true;
            break;
        default:
            break;
        }
    }
    return attribute;
}

struct RawNode {
    std::string op;
    std::string domain;
    std::vector<std::string> in;
    std::vector<std::string> out;
    std::vector<RawAttribute> attributes;

    const RawAttribute* find(const char* name) const {
        for (const RawAttribute& attribute : attributes) {
            if (attribute.name == name) {
                return &attribute;
            }
        }
        return nullptr;
    }

    std::int64_t integer(const char* name, std::int64_t fallback) const {
        const RawAttribute* attribute = find(name);
        return attribute != nullptr && attribute->hasInt ? attribute->i : fallback;
    }

    std::vector<std::int64_t> list(const char* name) const {
        const RawAttribute* attribute = find(name);
        return attribute != nullptr ? attribute->ints : std::vector<std::int64_t>();
    }

    std::string text(const char* name, const std::string& fallback) const {
        const RawAttribute* attribute = find(name);
        return attribute != nullptr && !attribute->s.empty() ? attribute->s : fallback;
    }
};

RawNode parseNode(Reader reader, const Limits& limits) {
    RawNode node;
    Field field;
    while (nextField(reader, field)) {
        switch (field.number) {
        case 1:
            node.in.push_back(textOf(field));
            break;
        case 2:
            node.out.push_back(textOf(field));
            break;
        case 4:
            node.op = textOf(field);
            break;
        case 5:
            node.attributes.push_back(parseAttribute(field.data, limits));
            break;
        case 7:
            node.domain = textOf(field);
            break;
        default:
            break;
        }
    }
    return node;
}

enum class Op { Shape, Gather, Unsqueeze, Slice, Cast, Concat, Conv, Relu, Sigmoid, Add, MaxPool, Resize, BatchNorm, Clip, Pad, Sub, Div, Squeeze };

enum class Coordinate { HalfPixel, PytorchHalfPixel, AlignCorners, Asymmetric };

struct Step {
    Op op = Op::Relu;
    std::vector<int> in;
    std::vector<int> out;
    std::int64_t axis = 0;
    std::vector<std::int64_t> axes;
    int castTo = kFloat;
    std::vector<std::int64_t> kernel;
    std::vector<std::int64_t> strides;
    std::vector<std::int64_t> pads;
    std::vector<std::int64_t> dilations;
    bool ceilMode = false;
    Coordinate coordinate = Coordinate::HalfPixel;
    std::int64_t outChannels = 0;
    std::int64_t inChannels = 0;
    std::vector<float> packed;
    bool depthwise = false;
    float low = -std::numeric_limits<float>::infinity();
    float high = std::numeric_limits<float>::infinity();
    float padValue = 0.0f;
    int scalesIndex = 2;
};

Op opFromName(const std::string& name) {
    static const std::unordered_map<std::string, Op> table = {
        {"Shape", Op::Shape}, {"Gather", Op::Gather}, {"Unsqueeze", Op::Unsqueeze}, {"Slice", Op::Slice},
        {"Cast", Op::Cast}, {"Concat", Op::Concat}, {"Conv", Op::Conv}, {"Relu", Op::Relu},
        {"Sigmoid", Op::Sigmoid}, {"Add", Op::Add}, {"MaxPool", Op::MaxPool}, {"Resize", Op::Resize},
        {"BatchNormalization", Op::BatchNorm}, {"Clip", Op::Clip}, {"Pad", Op::Pad}, {"Sub", Op::Sub}, {"Div", Op::Div}, {"Squeeze", Op::Squeeze}};
    const auto found = table.find(name);
    if (found == table.end()) {
        fail("the operator " + name + " is not supported");
    }
    return found->second;
}

void requireSmall(const std::vector<std::int64_t>& values) {
    for (const std::int64_t value : values) {
        if (value < -65536 || value > 65536) {
            fail("a setting of an operator is out of range");
        }
    }
}

int clampInt(std::int64_t value) {
    return static_cast<int>(std::clamp<std::int64_t>(value, std::numeric_limits<int>::min() / 2, std::numeric_limits<int>::max() / 2));
}

void packWeights(const Value& weights, Step& step) {
    if (weights.type != kFloat || weights.shape.size() != 4) {
        fail("convolution weights must be a four dimensional list of decimal numbers");
    }
    const std::int64_t rows = weights.shape[0];
    const std::int64_t depth = weights.shape[1] * weights.shape[2] * weights.shape[3];
    if (rows <= 0 || depth <= 0 || depth > kMaxDepth) {
        fail("convolution weights have a size that is not supported");
    }
    const std::int64_t blocks = (rows + kRowBlock - 1) / kRowBlock;
    step.packed.assign(static_cast<std::size_t>(blocks * depth * kRowBlock), 0.0f);
    for (std::int64_t row = 0; row < rows; ++row) {
        const std::int64_t block = row / kRowBlock;
        const std::int64_t lane = row % kRowBlock;
        for (std::int64_t k = 0; k < depth; ++k) {
            step.packed[static_cast<std::size_t>((block * depth + k) * kRowBlock + lane)] = weights.f[static_cast<std::size_t>(row * depth + k)];
        }
    }
    step.outChannels = rows;
    step.inChannels = weights.shape[1];
    step.kernel = {weights.shape[2], weights.shape[3]};
}

}

struct Model::Impl {
    Limits limits;
    std::vector<Value> constants;
    std::vector<int> slotConstant;
    int slotCount = 0;
    int inputSlot = -1;
    std::vector<int> outputSlots;
    std::vector<Step> steps;
    std::size_t parameterBytes = 0;

    void build(const std::uint8_t* data, std::size_t size);
    void execute(const Tensor& input, int outputIndex, Tensor& output, RunStats& stats) const;
};

namespace {

struct Context {
    std::vector<std::unique_ptr<Value>> owned;
    std::vector<const Value*> view;
    std::vector<int> lastUse;
    std::vector<char> pinned;
    std::size_t live = 0;
    std::size_t peak = 0;
    std::vector<float> scratch;
    Kernel kernel = Kernel::Generic;
};

}

}

namespace nvj::onnx {

void Model::Impl::build(const std::uint8_t* data, std::size_t size) {
    Reader model;
    model.position = data;
    model.end = data + size;
    Reader graph;
    bool hasGraph = false;
    int opset = 0;
    Field field;
    while (nextField(model, field)) {
        if (field.number == 7 && field.wire == 2) {
            graph = field.data;
            hasGraph = true;
        } else if (field.number == 8 && field.wire == 2) {
            Reader entry = field.data;
            std::string domain;
            std::int64_t version = 0;
            Field inner;
            while (nextField(entry, inner)) {
                if (inner.number == 1) {
                    domain = textOf(inner);
                } else if (inner.number == 2) {
                    version = static_cast<std::int64_t>(inner.value);
                }
            }
            if (domain.empty() || domain == "ai.onnx") {
                opset = clampInt(version);
            }
        }
    }
    if (!hasGraph) {
        fail("the file has no graph, it is not an ONNX model");
    }
    if (opset < kMinOpset || opset > kMaxOpset) {
        fail("the model uses operator set " + std::to_string(opset) + ", supported are " + std::to_string(kMinOpset) + " to " + std::to_string(kMaxOpset));
    }

    std::vector<RawNode> nodes;
    std::vector<std::pair<std::string, Value>> initializers;
    std::vector<std::string> inputNames;
    std::vector<std::string> outputNames;
    while (nextField(graph, field)) {
        if (field.wire != 2) {
            continue;
        }
        if (field.number == 1) {
            if (static_cast<int>(nodes.size()) >= limits.maxNodes) {
                fail("the model has more nodes than allowed");
            }
            nodes.push_back(parseNode(field.data, limits));
        } else if (field.number == 5) {
            Reader tensor = field.data;
            std::string name;
            Reader scan = tensor;
            Field inner;
            while (nextField(scan, inner)) {
                if (inner.number == 8) {
                    name = textOf(inner);
                }
            }
            initializers.emplace_back(name, parseTensor(tensor, limits));
        } else if (field.number == 11 || field.number == 12) {
            Reader info = field.data;
            std::string name;
            Field inner;
            while (nextField(info, inner)) {
                if (inner.number == 1) {
                    name = textOf(inner);
                }
            }
            (field.number == 11 ? inputNames : outputNames).push_back(name);
        }
    }

    std::unordered_map<std::string, int> slots;
    auto slotOf = [&](const std::string& name) {
        if (name.empty()) {
            return -1;
        }
        const auto found = slots.find(name);
        if (found != slots.end()) {
            return found->second;
        }
        const int slot = slotCount++;
        slots.emplace(name, slot);
        slotConstant.push_back(-1);
        return slot;
    };
    auto addConstant = [&](int slot, Value&& value) {
        parameterBytes += value.bytes();
        slotConstant[static_cast<std::size_t>(slot)] = static_cast<int>(constants.size());
        constants.push_back(std::move(value));
    };

    for (auto& entry : initializers) {
        if (entry.first.empty()) {
            fail("a stored tensor has no name");
        }
        addConstant(slotOf(entry.first), std::move(entry.second));
    }
    for (const std::string& name : inputNames) {
        const int slot = slotOf(name);
        if (slot < 0) {
            fail("a model input has no name");
        }
        if (slotConstant[static_cast<std::size_t>(slot)] < 0) {
            if (inputSlot >= 0) {
                fail("the model needs more than one input");
            }
            inputSlot = slot;
        }
    }
    if (inputSlot < 0) {
        fail("the model has no input");
    }

    std::vector<char> defined(static_cast<std::size_t>(slotCount), 0);
    auto markDefined = [&](int slot) {
        if (slot >= static_cast<int>(defined.size())) {
            defined.resize(static_cast<std::size_t>(slotCount), 0);
        }
        defined[static_cast<std::size_t>(slot)] = 1;
    };
    for (int slot = 0; slot < slotCount; ++slot) {
        if (slotConstant[static_cast<std::size_t>(slot)] >= 0 || slot == inputSlot) {
            defined[static_cast<std::size_t>(slot)] = 1;
        }
    }

    for (const RawNode& node : nodes) {
        if (!node.domain.empty() && node.domain != "ai.onnx") {
            fail("the operator domain " + node.domain + " is not supported");
        }
        if (node.out.empty()) {
            fail("a node has no output");
        }
        if (node.op == "Constant") {
            const RawAttribute* value = node.find("value");
            if (value == nullptr || !value->hasTensor) {
                fail("a constant without a tensor value is not supported");
            }
            const int slot = slotOf(node.out[0]);
            if (slot < 0) {
                fail("a constant has no name");
            }
            addConstant(slot, Value(value->tensor));
            markDefined(slot);
            continue;
        }
        Step step;
        step.op = opFromName(node.op);
        for (const std::string& name : node.in) {
            const int slot = slotOf(name);
            if (slot >= static_cast<int>(defined.size())) {
                defined.resize(static_cast<std::size_t>(slotCount), 0);
            }
            if (slot >= 0 && !defined[static_cast<std::size_t>(slot)]) {
                fail("the graph uses a value that is not made before it is used");
            }
            step.in.push_back(slot);
        }
        for (const std::string& name : node.out) {
            step.out.push_back(slotOf(name));
        }
        if (step.out[0] < 0) {
            fail("a node output has no name");
        }
        if (node.out.size() > 1 && step.op != Op::MaxPool) {
            if (!node.out[1].empty()) {
                fail("a node with more than one output is not supported");
            }
        }
        if (step.op == Op::MaxPool && node.out.size() > 1 && !node.out[1].empty()) {
            fail("the index output of MaxPool is not supported");
        }
        step.out.resize(1);
        step.axis = node.integer("axis", 0);
        step.axes = node.list("axes");
        step.castTo = clampInt(node.integer("to", kFloat));
        step.ceilMode = node.integer("ceil_mode", 0) != 0;
        if (node.text("auto_pad", "NOTSET") != "NOTSET") {
            fail("automatic padding is not supported");
        }
        const auto constantAt = [&](std::size_t index) -> const Value* {
            if (index >= step.in.size() || step.in[index] < 0 || slotConstant[static_cast<std::size_t>(step.in[index])] < 0) {
                return nullptr;
            }
            return &constants[static_cast<std::size_t>(slotConstant[static_cast<std::size_t>(step.in[index])])];
        };
        if (step.op == Op::Conv && node.integer("group", 1) != 1) {
            const std::int64_t group = node.integer("group", 1);
            const Value* weights = constantAt(1);
            if (weights == nullptr || weights->type != kFloat || weights->shape.size() != 4) {
                fail("convolution weights must be stored in the model");
            }
            if (weights->shape[1] != 1 || weights->shape[0] != group || group < 1) {
                fail("only depthwise grouped convolutions are supported");
            }
            step.depthwise = true;
            step.outChannels = weights->shape[0];
            step.inChannels = group;
            step.kernel = {weights->shape[2], weights->shape[3]};
            step.packed = weights->f;
        } else if (step.op == Op::Conv) {
            if (step.in.size() < 2 || step.in[1] < 0 || slotConstant[static_cast<std::size_t>(step.in[1])] < 0) {
                fail("convolution weights must be stored in the model");
            }
            packWeights(constants[static_cast<std::size_t>(slotConstant[static_cast<std::size_t>(step.in[1])])], step);
            const std::vector<std::int64_t> declared = node.list("kernel_shape");
            if (!declared.empty() && declared != step.kernel) {
                fail("the kernel shape of a convolution does not match its weights");
            }
        } else {
            step.kernel = node.list("kernel_shape");
        }
        if (step.op == Op::BatchNorm) {
            const Value* scale = constantAt(1);
            const Value* shift = constantAt(2);
            const Value* mean = constantAt(3);
            const Value* variance = constantAt(4);
            if (scale == nullptr || shift == nullptr || mean == nullptr || variance == nullptr || scale->type != kFloat || shift->type != kFloat || mean->type != kFloat || variance->type != kFloat) {
                fail("batch normalization needs its values stored in the model");
            }
            const std::size_t channels = scale->f.size();
            if (shift->f.size() != channels || mean->f.size() != channels || variance->f.size() != channels || channels == 0) {
                fail("batch normalization values have different sizes");
            }
            const RawAttribute* epsilonAttribute = node.find("epsilon");
            const float epsilon = epsilonAttribute != nullptr && epsilonAttribute->hasFloat ? epsilonAttribute->f : 1e-5f;
            step.packed.resize(channels * 2);
            for (std::size_t c = 0; c < channels; ++c) {
                const float factor = scale->f[c] / std::sqrt(std::max(variance->f[c] + epsilon, 1e-12f));
                step.packed[c] = factor;
                step.packed[channels + c] = shift->f[c] - mean->f[c] * factor;
            }
            step.in.resize(1);
        }
        if (step.op == Op::Clip) {
            if (opset < 11) {
                const RawAttribute* lowAttribute = node.find("min");
                const RawAttribute* highAttribute = node.find("max");
                if (lowAttribute != nullptr && lowAttribute->hasFloat) {
                    step.low = lowAttribute->f;
                }
                if (highAttribute != nullptr && highAttribute->hasFloat) {
                    step.high = highAttribute->f;
                }
            } else {
                const Value* lowValue = constantAt(1);
                const Value* highValue = constantAt(2);
                if ((step.in.size() > 1 && step.in[1] >= 0 && lowValue == nullptr) || (step.in.size() > 2 && step.in[2] >= 0 && highValue == nullptr)) {
                    fail("the limits of Clip must be stored in the model");
                }
                if (lowValue != nullptr && lowValue->type == kFloat && !lowValue->f.empty()) {
                    step.low = lowValue->f[0];
                }
                if (highValue != nullptr && highValue->type == kFloat && !highValue->f.empty()) {
                    step.high = highValue->f[0];
                }
            }
            step.in.resize(1);
        }
        if (step.op == Op::Pad) {
            if (node.text("mode", "constant") != "constant") {
                fail("only constant padding is supported");
            }
            std::vector<std::int64_t> pads;
            if (opset < 11) {
                pads = node.list("pads");
                const RawAttribute* valueAttribute = node.find("value");
                step.padValue = valueAttribute != nullptr && valueAttribute->hasFloat ? valueAttribute->f : 0.0f;
            } else {
                const Value* padList = constantAt(1);
                if (padList == nullptr) {
                    fail("the sizes of Pad must be stored in the model");
                }
                pads = padList->type == kFloat ? std::vector<std::int64_t>(padList->f.begin(), padList->f.end()) : padList->i;
                const Value* fill = constantAt(2);
                if (fill != nullptr && fill->type == kFloat && !fill->f.empty()) {
                    step.padValue = fill->f[0];
                }
            }
            if (pads.size() != 8 || pads[0] != 0 || pads[1] != 0 || pads[4] != 0 || pads[5] != 0) {
                fail("Pad may only add rows and columns to a picture");
            }
            for (const std::int64_t value : pads) {
                if (value < 0 || value > 4096) {
                    fail("Pad has a size that is not supported");
                }
            }
            step.in.resize(1);
            step.pads = {pads[2], pads[3], pads[6], pads[7]};
        }
        if (step.op == Op::Squeeze) {
            if (opset >= 13) {
                const Value* axesValue = constantAt(1);
                if (axesValue != nullptr) {
                    step.axes = axesValue->type == kFloat ? std::vector<std::int64_t>(axesValue->f.begin(), axesValue->f.end()) : axesValue->i;
                }
            }
            step.in.resize(1);
        }
        if (step.op != Op::Pad) {
            step.pads = node.list("pads");
        }
        step.strides = node.list("strides");
        step.dilations = node.list("dilations");
        requireSmall(step.strides);
        requireSmall(step.pads);
        requireSmall(step.dilations);
        requireSmall(step.kernel);
        if (step.op == Op::Resize && opset < 11) {
            step.scalesIndex = 1;
        }
        if (step.op == Op::Resize) {
            const std::string mode = node.text("mode", "nearest");
            if (mode != "linear") {
                fail("only linear resizing is supported");
            }
            const std::string coordinate = node.text("coordinate_transformation_mode", opset < 11 ? "asymmetric" : "half_pixel");
            if (coordinate == "half_pixel") {
                step.coordinate = Coordinate::HalfPixel;
            } else if (coordinate == "pytorch_half_pixel") {
                step.coordinate = Coordinate::PytorchHalfPixel;
            } else if (coordinate == "align_corners") {
                step.coordinate = Coordinate::AlignCorners;
            } else if (coordinate == "asymmetric") {
                step.coordinate = Coordinate::Asymmetric;
            } else {
                fail("the coordinate mode " + coordinate + " is not supported");
            }
        }
        markDefined(step.out[0]);
        steps.push_back(std::move(step));
    }

    for (const std::string& name : outputNames) {
        const int slot = slotOf(name);
        if (slot < 0 || slot >= static_cast<int>(defined.size()) || !defined[static_cast<std::size_t>(slot)]) {
            fail("the model has an output that is never made");
        }
        outputSlots.push_back(slot);
    }
    if (outputSlots.empty()) {
        fail("the model has no output");
    }
}

}

namespace nvj::onnx {

namespace {

std::vector<std::int64_t> intsOf(const Value& value) {
    if (value.type == kFloat) {
        std::vector<std::int64_t> out(value.f.size());
        for (std::size_t n = 0; n < out.size(); ++n) {
            out[n] = static_cast<std::int64_t>(value.f[n]);
        }
        return out;
    }
    return value.i;
}

std::int64_t normaliseAxis(std::int64_t axis, std::size_t rank) {
    const std::int64_t r = static_cast<std::int64_t>(rank);
    if (axis < -r || axis >= r) {
        fail("an axis is outside the shape");
    }
    return axis < 0 ? axis + r : axis;
}

std::size_t product(const std::vector<std::int64_t>& shape, std::size_t from, std::size_t to) {
    std::size_t total = 1;
    for (std::size_t n = from; n < to; ++n) {
        total *= static_cast<std::size_t>(shape[n]);
    }
    return total;
}

const Value& need(const std::vector<const Value*>& in, std::size_t index, const char* what) {
    if (index >= in.size() || in[index] == nullptr) {
        fail(std::string("the operator ") + what + " is missing an input");
    }
    return *in[index];
}

std::unique_ptr<Value> opShape(const Value& x, const Limits& limits) {
    auto out = makeValue(kInt64, {static_cast<std::int64_t>(x.shape.size())}, limits);
    out->i = x.shape;
    return out;
}

std::unique_ptr<Value> opGather(const Step& step, const Value& data, const Value& indices, const Limits& limits) {
    if (indices.type != kInt64) {
        fail("Gather needs whole number indices");
    }
    if (data.shape.empty()) {
        fail("Gather cannot pick from a single number");
    }
    const std::int64_t axis = normaliseAxis(step.axis, data.shape.size());
    const std::size_t axisIndex = static_cast<std::size_t>(axis);
    const std::int64_t axisSize = data.shape[axisIndex];
    std::vector<std::int64_t> shape(data.shape.begin(), data.shape.begin() + axis);
    shape.insert(shape.end(), indices.shape.begin(), indices.shape.end());
    shape.insert(shape.end(), data.shape.begin() + axis + 1, data.shape.end());
    auto out = makeValue(data.type, shape, limits);
    const std::size_t outer = product(data.shape, 0, axisIndex);
    const std::size_t inner = product(data.shape, axisIndex + 1, data.shape.size());
    const std::size_t picks = indices.i.size();
    for (std::size_t o = 0; o < outer; ++o) {
        for (std::size_t p = 0; p < picks; ++p) {
            std::int64_t index = indices.i[p];
            if (index < -axisSize || index >= axisSize) {
                fail("Gather picks outside the data");
            }
            if (index < 0) {
                index += axisSize;
            }
            const std::size_t from = (o * static_cast<std::size_t>(axisSize) + static_cast<std::size_t>(index)) * inner;
            const std::size_t to = (o * picks + p) * inner;
            if (data.type == kFloat) {
                std::copy_n(data.f.begin() + static_cast<std::ptrdiff_t>(from), inner, out->f.begin() + static_cast<std::ptrdiff_t>(to));
            } else {
                std::copy_n(data.i.begin() + static_cast<std::ptrdiff_t>(from), inner, out->i.begin() + static_cast<std::ptrdiff_t>(to));
            }
        }
    }
    return out;
}

std::unique_ptr<Value> opUnsqueeze(const Step& step, const std::vector<const Value*>& in, const Limits& limits) {
    const Value& x = need(in, 0, "Unsqueeze");
    std::vector<std::int64_t> axes = step.axes;
    if (in.size() > 1 && in[1] != nullptr) {
        axes = intsOf(*in[1]);
    }
    const std::size_t rank = x.shape.size() + axes.size();
    std::vector<char> inserted(rank, 0);
    for (std::int64_t axis : axes) {
        const std::int64_t at = normaliseAxis(axis, rank);
        if (inserted[static_cast<std::size_t>(at)]) {
            fail("Unsqueeze repeats an axis");
        }
        inserted[static_cast<std::size_t>(at)] = 1;
    }
    std::vector<std::int64_t> shape;
    std::size_t source = 0;
    for (std::size_t n = 0; n < rank; ++n) {
        shape.push_back(inserted[n] ? 1 : x.shape[source++]);
    }
    auto out = makeValue(x.type, shape, limits);
    out->f = x.f;
    out->i = x.i;
    return out;
}

std::unique_ptr<Value> opSlice(const std::vector<const Value*>& in, const Limits& limits) {
    const Value& x = need(in, 0, "Slice");
    const std::vector<std::int64_t> starts = intsOf(need(in, 1, "Slice"));
    const std::vector<std::int64_t> ends = intsOf(need(in, 2, "Slice"));
    const std::size_t rank = x.shape.size();
    std::vector<std::int64_t> axes;
    if (in.size() > 3 && in[3] != nullptr) {
        axes = intsOf(*in[3]);
    } else {
        for (std::size_t n = 0; n < starts.size(); ++n) {
            axes.push_back(static_cast<std::int64_t>(n));
        }
    }
    std::vector<std::int64_t> steps(starts.size(), 1);
    if (in.size() > 4 && in[4] != nullptr) {
        steps = intsOf(*in[4]);
    }
    if (starts.size() != ends.size() || starts.size() != axes.size() || starts.size() != steps.size()) {
        fail("Slice lists have different lengths");
    }
    std::vector<std::int64_t> begin(rank, 0);
    std::vector<std::int64_t> stride(rank, 1);
    std::vector<std::int64_t> shape = x.shape;
    for (std::size_t n = 0; n < axes.size(); ++n) {
        const std::size_t axis = static_cast<std::size_t>(normaliseAxis(axes[n], rank));
        const std::int64_t dim = x.shape[axis];
        std::int64_t start = starts[n];
        std::int64_t end = ends[n];
        if (steps[n] <= 0) {
            fail("Slice with a step of zero or less is not supported");
        }
        if (start < 0) {
            start += dim;
        }
        if (end < 0) {
            end += dim;
        }
        start = std::clamp<std::int64_t>(start, 0, dim);
        end = std::clamp<std::int64_t>(end, 0, dim);
        const std::int64_t length = end > start ? (end - start - 1) / steps[n] + 1 : 0;
        begin[axis] = start;
        stride[axis] = steps[n];
        shape[axis] = length;
    }
    auto out = makeValue(x.type, shape, limits);
    const std::size_t total = out->count();
    if (total == 0) {
        return out;
    }
    std::vector<std::int64_t> sourceStrides(rank, 1);
    for (std::size_t n = rank; n-- > 1;) {
        sourceStrides[n - 1] = sourceStrides[n] * x.shape[n];
    }
    std::vector<std::int64_t> counter(rank, 0);
    for (std::size_t o = 0; o < total; ++o) {
        std::int64_t offset = 0;
        for (std::size_t n = 0; n < rank; ++n) {
            offset += (begin[n] + counter[n] * stride[n]) * sourceStrides[n];
        }
        if (x.type == kFloat) {
            out->f[o] = x.f[static_cast<std::size_t>(offset)];
        } else {
            out->i[o] = x.i[static_cast<std::size_t>(offset)];
        }
        for (std::size_t n = rank; n-- > 0;) {
            if (++counter[n] < shape[n]) {
                break;
            }
            counter[n] = 0;
        }
    }
    return out;
}

std::unique_ptr<Value> opCast(const Step& step, const Value& x, const Limits& limits) {
    if (step.castTo != kFloat && step.castTo != kInt64 && step.castTo != kInt32) {
        fail("Cast to type " + std::to_string(step.castTo) + " is not supported");
    }
    const int target = step.castTo == kFloat ? kFloat : kInt64;
    auto out = makeValue(target, x.shape, limits);
    const std::size_t count = x.count();
    for (std::size_t n = 0; n < count; ++n) {
        if (target == kFloat) {
            out->f[n] = x.type == kFloat ? x.f[n] : static_cast<float>(x.i[n]);
        } else if (x.type == kFloat) {
            const float v = x.f[n];
            out->i[n] = std::isfinite(v) && std::fabs(v) < 9.0e18f ? static_cast<std::int64_t>(v) : 0;
        } else {
            out->i[n] = x.i[n];
        }
    }
    return out;
}

std::unique_ptr<Value> opConcat(const Step& step, const std::vector<const Value*>& in, const Limits& limits) {
    const Value& first = need(in, 0, "Concat");
    const std::size_t rank = first.shape.size();
    if (rank == 0) {
        fail("Concat cannot join single numbers");
    }
    const std::size_t axis = static_cast<std::size_t>(normaliseAxis(step.axis, rank));
    std::vector<std::int64_t> shape = first.shape;
    std::int64_t joined = 0;
    for (std::size_t n = 0; n < in.size(); ++n) {
        const Value& item = need(in, n, "Concat");
        if (item.type != first.type || item.shape.size() != rank) {
            fail("Concat joins values of different kinds");
        }
        for (std::size_t d = 0; d < rank; ++d) {
            if (d != axis && item.shape[d] != first.shape[d]) {
                fail("Concat joins values of different sizes");
            }
        }
        joined += item.shape[axis];
    }
    shape[axis] = joined;
    auto out = makeValue(first.type, shape, limits);
    const std::size_t outer = product(first.shape, 0, axis);
    const std::size_t inner = product(first.shape, axis + 1, rank);
    std::size_t written = 0;
    const std::size_t rowOut = static_cast<std::size_t>(joined) * inner;
    for (std::size_t n = 0; n < in.size(); ++n) {
        const Value& item = *in[n];
        const std::size_t chunk = static_cast<std::size_t>(item.shape[axis]) * inner;
        for (std::size_t o = 0; o < outer; ++o) {
            if (first.type == kFloat) {
                std::copy_n(item.f.begin() + static_cast<std::ptrdiff_t>(o * chunk), chunk, out->f.begin() + static_cast<std::ptrdiff_t>(o * rowOut + written));
            } else {
                std::copy_n(item.i.begin() + static_cast<std::ptrdiff_t>(o * chunk), chunk, out->i.begin() + static_cast<std::ptrdiff_t>(o * rowOut + written));
            }
        }
        written += chunk;
    }
    return out;
}

std::int64_t pairValue(const std::vector<std::int64_t>& list, std::size_t index, std::int64_t fallback) {
    return index < list.size() ? list[index] : fallback;
}

void fillColumns(const float* x, std::int64_t channels, std::int64_t height, std::int64_t width, std::int64_t kernelH, std::int64_t kernelW,
    std::int64_t padTop, std::int64_t padLeft, std::int64_t strideY, std::int64_t strideX, std::int64_t dilateY, std::int64_t dilateX,
    std::int64_t outW, std::int64_t first, std::int64_t last, std::int64_t stride, float* columns) {
    const std::int64_t cols = last - first;
    const std::int64_t firstRow = first / outW;
    const std::int64_t lastRow = (last - 1) / outW;
    for (std::int64_t c = 0; c < channels; ++c) {
        for (std::int64_t ky = 0; ky < kernelH; ++ky) {
            for (std::int64_t kx = 0; kx < kernelW; ++kx) {
                float* dst = columns + ((c * kernelH + ky) * kernelW + kx) * stride;
                const std::int64_t shiftX = kx * dilateX - padLeft;
                for (std::int64_t oy = firstRow; oy <= lastRow; ++oy) {
                    const std::int64_t segStart = std::max<std::int64_t>(first - oy * outW, 0);
                    const std::int64_t segEnd = std::min<std::int64_t>(last - oy * outW, outW);
                    float* d = dst + (oy * outW + segStart - first);
                    const std::int64_t iy = oy * strideY - padTop + ky * dilateY;
                    const std::int64_t length = segEnd - segStart;
                    if (iy < 0 || iy >= height) {
                        std::fill_n(d, length, 0.0f);
                        continue;
                    }
                    const float* src = x + (c * height + iy) * width;
                    if (strideX == 1) {
                        const std::int64_t lo = std::clamp<std::int64_t>(-shiftX, segStart, segEnd);
                        const std::int64_t hi = std::clamp<std::int64_t>(width - shiftX, lo, segEnd);
                        std::fill_n(d, lo - segStart, 0.0f);
                        if (hi > lo) {
                            std::memcpy(d + (lo - segStart), src + (lo + shiftX), static_cast<std::size_t>(hi - lo) * sizeof(float));
                        }
                        std::fill_n(d + (hi - segStart), segEnd - hi, 0.0f);
                    } else {
                        for (std::int64_t ox = segStart; ox < segEnd; ++ox) {
                            const std::int64_t ix = ox * strideX + shiftX;
                            d[ox - segStart] = ix >= 0 && ix < width ? src[ix] : 0.0f;
                        }
                    }
                }
                std::fill_n(dst + cols, stride - cols, 0.0f);
            }
        }
    }
}

std::unique_ptr<Value> opConv(const Step& step, const Value& x, const Value* bias, Context& context, const Limits& limits) {
    if (x.type != kFloat || x.shape.size() != 4) {
        fail("a convolution needs a four dimensional picture input");
    }
    const std::int64_t batch = x.shape[0];
    const std::int64_t channels = x.shape[1];
    const std::int64_t height = x.shape[2];
    const std::int64_t width = x.shape[3];
    if (batch != 1) {
        fail("only one picture at a time is supported");
    }
    if (channels != step.inChannels) {
        fail("a convolution gets a different number of channels than its weights expect");
    }
    const std::int64_t kernelH = step.kernel[0];
    const std::int64_t kernelW = step.kernel[1];
    const std::int64_t strideY = pairValue(step.strides, 0, 1);
    const std::int64_t strideX = pairValue(step.strides, 1, 1);
    const std::int64_t dilateY = pairValue(step.dilations, 0, 1);
    const std::int64_t dilateX = pairValue(step.dilations, 1, 1);
    const std::int64_t padTop = pairValue(step.pads, 0, 0);
    const std::int64_t padLeft = pairValue(step.pads, 1, 0);
    const std::int64_t padBottom = pairValue(step.pads, 2, 0);
    const std::int64_t padRight = pairValue(step.pads, 3, 0);
    if (strideY < 1 || strideX < 1 || dilateY < 1 || dilateX < 1 || padTop < 0 || padLeft < 0 || padBottom < 0 || padRight < 0 || kernelH < 1 || kernelW < 1) {
        fail("a convolution has settings that are not supported");
    }
    const std::int64_t spanH = height + padTop + padBottom - dilateY * (kernelH - 1) - 1;
    const std::int64_t spanW = width + padLeft + padRight - dilateX * (kernelW - 1) - 1;
    if (spanH < 0 || spanW < 0) {
        fail("a convolution kernel is larger than its picture");
    }
    const std::int64_t outH = spanH / strideY + 1;
    const std::int64_t outW = spanW / strideX + 1;
    const std::int64_t rows = step.outChannels;
    if (bias != nullptr && (bias->type != kFloat || static_cast<std::int64_t>(bias->f.size()) != rows)) {
        fail("a convolution bias has the wrong size");
    }
    auto out = makeValue(kFloat, {1, rows, outH, outW}, limits);
    const std::int64_t total = outH * outW;
    const std::int64_t depth = channels * kernelH * kernelW;
    const bool fast = context.kernel == Kernel::Avx2;
    const float* biasData = bias != nullptr ? bias->f.data() : nullptr;
    for (std::int64_t first = 0; first < total; first += kColumnTile) {
        const std::int64_t last = std::min(first + kColumnTile, total);
        const std::int64_t cols = last - first;
        const std::int64_t stride = (cols + kColumnBlock - 1) / kColumnBlock * kColumnBlock;
        const std::size_t required = static_cast<std::size_t>(depth * stride);
        if (required * sizeof(float) > limits.maxLiveBytes / 2u) {
            fail("a convolution needs more working memory than allowed");
        }
        if (context.scratch.size() < required) {
            context.scratch.resize(required);
        }
        fillColumns(x.f.data(), channels, height, width, kernelH, kernelW, padTop, padLeft, strideY, strideX, dilateY, dilateX, outW, first, last, stride, context.scratch.data());
        if (fast) {
            gemmAvx2(step.packed.data(), static_cast<int>(rows), static_cast<int>(depth), context.scratch.data(), static_cast<int>(stride), static_cast<int>(cols), biasData, out->f.data() + first, static_cast<std::size_t>(total));
        } else {
            gemmGeneric(step.packed.data(), static_cast<int>(rows), static_cast<int>(depth), context.scratch.data(), static_cast<int>(stride), static_cast<int>(cols), biasData, out->f.data() + first, static_cast<std::size_t>(total));
        }
    }
    return out;
}

std::unique_ptr<Value> opMaxPool(const Step& step, const Value& x, const Limits& limits) {
    if (x.type != kFloat || x.shape.size() != 4 || step.kernel.size() != 2) {
        fail("MaxPool needs a four dimensional picture input and a two dimensional kernel");
    }
    const std::int64_t batch = x.shape[0];
    const std::int64_t channels = x.shape[1];
    const std::int64_t height = x.shape[2];
    const std::int64_t width = x.shape[3];
    const std::int64_t kernelH = step.kernel[0];
    const std::int64_t kernelW = step.kernel[1];
    const std::int64_t strideY = pairValue(step.strides, 0, 1);
    const std::int64_t strideX = pairValue(step.strides, 1, 1);
    const std::int64_t padTop = pairValue(step.pads, 0, 0);
    const std::int64_t padLeft = pairValue(step.pads, 1, 0);
    const std::int64_t padBottom = pairValue(step.pads, 2, 0);
    const std::int64_t padRight = pairValue(step.pads, 3, 0);
    if (pairValue(step.dilations, 0, 1) != 1 || pairValue(step.dilations, 1, 1) != 1) {
        fail("MaxPool with dilation is not supported");
    }
    if (kernelH < 1 || kernelW < 1 || strideY < 1 || strideX < 1 || padTop < 0 || padLeft < 0 || padBottom < 0 || padRight < 0 || padTop >= kernelH || padBottom >= kernelH || padLeft >= kernelW || padRight >= kernelW) {
        fail("MaxPool has settings that are not supported");
    }
    auto outSize = [&](std::int64_t in, std::int64_t kernel, std::int64_t stride, std::int64_t padBegin, std::int64_t padEnd) {
        const std::int64_t span = in + padBegin + padEnd - kernel;
        if (span < 0) {
            fail("a pooling window is larger than its picture");
        }
        std::int64_t size = (step.ceilMode ? (span + stride - 1) / stride : span / stride) + 1;
        if (step.ceilMode && (size - 1) * stride >= in + padBegin) {
            --size;
        }
        return size;
    };
    const std::int64_t outH = outSize(height, kernelH, strideY, padTop, padBottom);
    const std::int64_t outW = outSize(width, kernelW, strideX, padLeft, padRight);
    auto out = makeValue(kFloat, {batch, channels, outH, outW}, limits);
    for (std::int64_t plane = 0; plane < batch * channels; ++plane) {
        const float* src = x.f.data() + plane * height * width;
        float* dst = out->f.data() + plane * outH * outW;
        for (std::int64_t oy = 0; oy < outH; ++oy) {
            const std::int64_t y0 = std::max<std::int64_t>(oy * strideY - padTop, 0);
            const std::int64_t y1 = std::min<std::int64_t>(oy * strideY - padTop + kernelH, height);
            for (std::int64_t ox = 0; ox < outW; ++ox) {
                const std::int64_t x0 = std::max<std::int64_t>(ox * strideX - padLeft, 0);
                const std::int64_t x1 = std::min<std::int64_t>(ox * strideX - padLeft + kernelW, width);
                float best = std::numeric_limits<float>::lowest();
                for (std::int64_t y = y0; y < y1; ++y) {
                    for (std::int64_t xx = x0; xx < x1; ++xx) {
                        best = std::max(best, src[y * width + xx]);
                    }
                }
                dst[oy * outW + ox] = best;
            }
        }
    }
    return out;
}

struct Axis {
    std::vector<std::int64_t> low;
    std::vector<std::int64_t> high;
    std::vector<float> weight;
};

Axis axisTable(std::int64_t in, std::int64_t out, double scale, Coordinate mode) {
    Axis axis;
    axis.low.resize(static_cast<std::size_t>(out));
    axis.high.resize(static_cast<std::size_t>(out));
    axis.weight.resize(static_cast<std::size_t>(out));
    for (std::int64_t o = 0; o < out; ++o) {
        double at = 0.0;
        switch (mode) {
        case Coordinate::HalfPixel:
            at = (static_cast<double>(o) + 0.5) / scale - 0.5;
            break;
        case Coordinate::PytorchHalfPixel:
            at = out > 1 ? (static_cast<double>(o) + 0.5) / scale - 0.5 : 0.0;
            break;
        case Coordinate::AlignCorners:
            at = out > 1 ? static_cast<double>(o) * static_cast<double>(in - 1) / static_cast<double>(out - 1) : 0.0;
            break;
        case Coordinate::Asymmetric:
            at = static_cast<double>(o) / scale;
            break;
        }
        at = std::clamp(at, 0.0, static_cast<double>(in - 1));
        const std::int64_t low = std::min<std::int64_t>(static_cast<std::int64_t>(std::floor(at)), in - 1);
        axis.low[static_cast<std::size_t>(o)] = low;
        axis.high[static_cast<std::size_t>(o)] = std::min<std::int64_t>(low + 1, in - 1);
        axis.weight[static_cast<std::size_t>(o)] = static_cast<float>(at - static_cast<double>(low));
    }
    return axis;
}

std::unique_ptr<Value> opResize(const Step& step, const std::vector<const Value*>& in, const Limits& limits) {
    const Value& x = need(in, 0, "Resize");
    if (x.type != kFloat || x.shape.size() != 4) {
        fail("Resize needs a four dimensional picture input");
    }
    const Value* scales = in.size() > static_cast<std::size_t>(step.scalesIndex) ? in[static_cast<std::size_t>(step.scalesIndex)] : nullptr;
    const Value* sizes = step.scalesIndex == 2 && in.size() > 3 ? in[3] : nullptr;
    std::vector<std::int64_t> target(4, 0);
    double scaleH = 1.0;
    double scaleW = 1.0;
    if (sizes != nullptr && sizes->count() == 4) {
        target = intsOf(*sizes);
        scaleH = static_cast<double>(target[2]) / static_cast<double>(x.shape[2]);
        scaleW = static_cast<double>(target[3]) / static_cast<double>(x.shape[3]);
    } else if (scales != nullptr && scales->type == kFloat && scales->f.size() == 4) {
        for (std::size_t n = 0; n < 4; ++n) {
            target[n] = static_cast<std::int64_t>(std::floor(static_cast<double>(x.shape[n]) * static_cast<double>(scales->f[n])));
        }
        scaleH = scales->f[2];
        scaleW = scales->f[3];
    } else {
        fail("Resize has neither a target size nor scales");
    }
    if (target[0] != x.shape[0] || target[1] != x.shape[1]) {
        fail("Resize may only change the height and the width");
    }
    if (target[2] < 1 || target[3] < 1 || x.shape[2] < 1 || x.shape[3] < 1 || !(scaleH > 0.0) || !(scaleW > 0.0)) {
        fail("Resize has a size that is not supported");
    }
    const std::int64_t height = x.shape[2];
    const std::int64_t width = x.shape[3];
    const std::int64_t outH = target[2];
    const std::int64_t outW = target[3];
    auto out = makeValue(kFloat, {target[0], target[1], outH, outW}, limits);
    const Axis rows = axisTable(height, outH, scaleH, step.coordinate);
    const Axis cols = axisTable(width, outW, scaleW, step.coordinate);
    const std::int64_t planes = target[0] * target[1];
    for (std::int64_t plane = 0; plane < planes; ++plane) {
        const float* src = x.f.data() + plane * height * width;
        float* dst = out->f.data() + plane * outH * outW;
        for (std::int64_t oy = 0; oy < outH; ++oy) {
            const float* r0 = src + rows.low[static_cast<std::size_t>(oy)] * width;
            const float* r1 = src + rows.high[static_cast<std::size_t>(oy)] * width;
            const float wy = rows.weight[static_cast<std::size_t>(oy)];
            for (std::int64_t ox = 0; ox < outW; ++ox) {
                const std::int64_t xl = cols.low[static_cast<std::size_t>(ox)];
                const std::int64_t xh = cols.high[static_cast<std::size_t>(ox)];
                const float wx = cols.weight[static_cast<std::size_t>(ox)];
                const float top = r0[xl] + (r0[xh] - r0[xl]) * wx;
                const float bottom = r1[xl] + (r1[xh] - r1[xl]) * wx;
                dst[oy * outW + ox] = top + (bottom - top) * wy;
            }
        }
    }
    return out;
}

std::vector<std::int64_t> broadcastShape(const std::vector<std::int64_t>& a, const std::vector<std::int64_t>& b) {
    const std::size_t rank = std::max(a.size(), b.size());
    std::vector<std::int64_t> shape(rank, 1);
    for (std::size_t n = 0; n < rank; ++n) {
        const std::int64_t da = n < rank - a.size() ? 1 : a[n - (rank - a.size())];
        const std::int64_t db = n < rank - b.size() ? 1 : b[n - (rank - b.size())];
        if (da != db && da != 1 && db != 1) {
            fail("Add joins values of shapes that do not fit");
        }
        shape[n] = da == 1 ? db : da;
    }
    return shape;
}

std::vector<std::int64_t> broadcastStrides(const std::vector<std::int64_t>& shape, const std::vector<std::int64_t>& target) {
    std::vector<std::int64_t> strides(target.size(), 0);
    std::int64_t running = 1;
    for (std::size_t n = shape.size(); n-- > 0;) {
        const std::size_t at = n + (target.size() - shape.size());
        strides[at] = shape[n] == 1 ? 0 : running;
        running *= shape[n];
    }
    return strides;
}

std::unique_ptr<Value> opDepthwise(const Step& step, const Value& x, const Value* bias, const Limits& limits) {
    if (x.type != kFloat || x.shape.size() != 4 || x.shape[0] != 1) {
        fail("a convolution needs one four dimensional picture input");
    }
    const std::int64_t channels = x.shape[1];
    const std::int64_t height = x.shape[2];
    const std::int64_t width = x.shape[3];
    if (channels != step.inChannels) {
        fail("a convolution gets a different number of channels than its weights expect");
    }
    const std::int64_t kernelH = step.kernel[0];
    const std::int64_t kernelW = step.kernel[1];
    const std::int64_t strideY = pairValue(step.strides, 0, 1);
    const std::int64_t strideX = pairValue(step.strides, 1, 1);
    const std::int64_t dilateY = pairValue(step.dilations, 0, 1);
    const std::int64_t dilateX = pairValue(step.dilations, 1, 1);
    const std::int64_t padTop = pairValue(step.pads, 0, 0);
    const std::int64_t padLeft = pairValue(step.pads, 1, 0);
    const std::int64_t padBottom = pairValue(step.pads, 2, 0);
    const std::int64_t padRight = pairValue(step.pads, 3, 0);
    if (strideY < 1 || strideX < 1 || dilateY < 1 || dilateX < 1 || padTop < 0 || padLeft < 0 || padBottom < 0 || padRight < 0 || kernelH < 1 || kernelW < 1) {
        fail("a convolution has settings that are not supported");
    }
    const std::int64_t spanH = height + padTop + padBottom - dilateY * (kernelH - 1) - 1;
    const std::int64_t spanW = width + padLeft + padRight - dilateX * (kernelW - 1) - 1;
    if (spanH < 0 || spanW < 0) {
        fail("a convolution kernel is larger than its picture");
    }
    const std::int64_t outH = spanH / strideY + 1;
    const std::int64_t outW = spanW / strideX + 1;
    if (bias != nullptr && (bias->type != kFloat || static_cast<std::int64_t>(bias->f.size()) != channels)) {
        fail("a convolution bias has the wrong size");
    }
    auto out = makeValue(kFloat, {1, channels, outH, outW}, limits);
    for (std::int64_t c = 0; c < channels; ++c) {
        const float* src = x.f.data() + c * height * width;
        const float* w = step.packed.data() + c * kernelH * kernelW;
        float* dst = out->f.data() + c * outH * outW;
        const float b = bias != nullptr ? bias->f[static_cast<std::size_t>(c)] : 0.0f;
        for (std::int64_t oy = 0; oy < outH; ++oy) {
            const std::int64_t baseY = oy * strideY - padTop;
            for (std::int64_t ox = 0; ox < outW; ++ox) {
                const std::int64_t baseX = ox * strideX - padLeft;
                float sum = b;
                for (std::int64_t ky = 0; ky < kernelH; ++ky) {
                    const std::int64_t y = baseY + ky * dilateY;
                    if (y < 0 || y >= height) {
                        continue;
                    }
                    const float* row = src + y * width;
                    const float* wr = w + ky * kernelW;
                    for (std::int64_t kx = 0; kx < kernelW; ++kx) {
                        const std::int64_t xx = baseX + kx * dilateX;
                        if (xx >= 0 && xx < width) {
                            sum += row[xx] * wr[kx];
                        }
                    }
                }
                dst[oy * outW + ox] = sum;
            }
        }
    }
    return out;
}

std::unique_ptr<Value> opBatchNorm(const Step& step, const Value& x, const Limits& limits) {
    if (x.type != kFloat || x.shape.size() < 2) {
        fail("batch normalization needs decimal numbers with channels");
    }
    const std::size_t channels = step.packed.size() / 2;
    if (static_cast<std::size_t>(x.shape[1]) != channels) {
        fail("batch normalization gets a different number of channels than its values expect");
    }
    auto out = makeValue(kFloat, x.shape, limits);
    const std::size_t plane = channels > 0 ? x.f.size() / (static_cast<std::size_t>(x.shape[0]) * channels) : 0;
    for (std::size_t n = 0; n < static_cast<std::size_t>(x.shape[0]); ++n) {
        for (std::size_t c = 0; c < channels; ++c) {
            const float factor = step.packed[c];
            const float shift = step.packed[channels + c];
            const std::size_t base = (n * channels + c) * plane;
            for (std::size_t k = 0; k < plane; ++k) {
                out->f[base + k] = x.f[base + k] * factor + shift;
            }
        }
    }
    return out;
}

std::unique_ptr<Value> opPad(const Step& step, const Value& x, const Limits& limits) {
    if (x.type != kFloat || x.shape.size() != 4) {
        fail("Pad needs a four dimensional picture input");
    }
    const std::int64_t top = step.pads[0];
    const std::int64_t left = step.pads[1];
    const std::int64_t bottom = step.pads[2];
    const std::int64_t right = step.pads[3];
    const std::int64_t height = x.shape[2];
    const std::int64_t width = x.shape[3];
    const std::int64_t outH = height + top + bottom;
    const std::int64_t outW = width + left + right;
    auto out = makeValue(kFloat, {x.shape[0], x.shape[1], outH, outW}, limits);
    std::fill(out->f.begin(), out->f.end(), step.padValue);
    const std::int64_t planes = x.shape[0] * x.shape[1];
    for (std::int64_t plane = 0; plane < planes; ++plane) {
        const float* src = x.f.data() + plane * height * width;
        float* dst = out->f.data() + plane * outH * outW;
        for (std::int64_t y = 0; y < height; ++y) {
            std::copy(src + y * width, src + (y + 1) * width, dst + (y + top) * outW + left);
        }
    }
    return out;
}

std::unique_ptr<Value> opSqueeze(const Step& step, const Value& x, const Limits& limits) {
    std::vector<std::int64_t> shape;
    const std::int64_t rank = static_cast<std::int64_t>(x.shape.size());
    for (std::int64_t n = 0; n < rank; ++n) {
        bool drop = false;
        if (step.axes.empty()) {
            drop = x.shape[static_cast<std::size_t>(n)] == 1;
        } else {
            for (std::int64_t axis : step.axes) {
                const std::int64_t at = axis < 0 ? axis + rank : axis;
                if (at == n) {
                    if (x.shape[static_cast<std::size_t>(n)] != 1) {
                        fail("Squeeze may only remove sizes of one");
                    }
                    drop = true;
                }
            }
        }
        if (!drop) {
            shape.push_back(x.shape[static_cast<std::size_t>(n)]);
        }
    }
    auto out = makeValue(x.type, shape, limits);
    out->f = x.f;
    out->i = x.i;
    return out;
}

std::unique_ptr<Value> opArith(const Value& a, const Value& b, bool divide, const Limits& limits) {
    if (a.type != kFloat || b.type != kFloat) {
        fail("Sub and Div need decimal numbers");
    }
    const std::vector<std::int64_t> shape = a.shape == b.shape ? a.shape : broadcastShape(a.shape, b.shape);
    auto out = makeValue(kFloat, shape, limits);
    const std::size_t total = out->count();
    if (a.shape == b.shape) {
        for (std::size_t n = 0; n < total; ++n) {
            out->f[n] = divide ? a.f[n] / b.f[n] : a.f[n] - b.f[n];
        }
        return out;
    }
    const std::vector<std::int64_t> sa = broadcastStrides(a.shape, shape);
    const std::vector<std::int64_t> sb = broadcastStrides(b.shape, shape);
    std::vector<std::int64_t> counter(shape.size(), 0);
    for (std::size_t o = 0; o < total; ++o) {
        std::int64_t oa = 0;
        std::int64_t ob = 0;
        for (std::size_t n = 0; n < shape.size(); ++n) {
            oa += counter[n] * sa[n];
            ob += counter[n] * sb[n];
        }
        const float left = a.f[static_cast<std::size_t>(oa)];
        const float right = b.f[static_cast<std::size_t>(ob)];
        out->f[o] = divide ? left / right : left - right;
        for (std::size_t n = shape.size(); n-- > 0;) {
            if (++counter[n] < shape[n]) {
                break;
            }
            counter[n] = 0;
        }
    }
    return out;
}

std::unique_ptr<Value> opAdd(const Value& a, const Value& b, std::unique_ptr<Value> inPlace, const Limits& limits) {
    if (a.type != b.type) {
        fail("Add joins values of different kinds");
    }
    if (a.shape == b.shape) {
        const std::size_t count = a.count();
        if (inPlace) {
            if (a.type == kFloat) {
                for (std::size_t n = 0; n < count; ++n) {
                    inPlace->f[n] += b.f[n];
                }
            } else {
                for (std::size_t n = 0; n < count; ++n) {
                    inPlace->i[n] += b.i[n];
                }
            }
            return inPlace;
        }
        auto out = makeValue(a.type, a.shape, limits);
        if (a.type == kFloat) {
            for (std::size_t n = 0; n < count; ++n) {
                out->f[n] = a.f[n] + b.f[n];
            }
        } else {
            for (std::size_t n = 0; n < count; ++n) {
                out->i[n] = a.i[n] + b.i[n];
            }
        }
        return out;
    }
    const std::vector<std::int64_t> shape = broadcastShape(a.shape, b.shape);
    auto out = makeValue(a.type, shape, limits);
    const std::vector<std::int64_t> sa = broadcastStrides(a.shape, shape);
    const std::vector<std::int64_t> sb = broadcastStrides(b.shape, shape);
    const std::size_t total = out->count();
    std::vector<std::int64_t> counter(shape.size(), 0);
    for (std::size_t o = 0; o < total; ++o) {
        std::int64_t oa = 0;
        std::int64_t ob = 0;
        for (std::size_t n = 0; n < shape.size(); ++n) {
            oa += counter[n] * sa[n];
            ob += counter[n] * sb[n];
        }
        if (a.type == kFloat) {
            out->f[o] = a.f[static_cast<std::size_t>(oa)] + b.f[static_cast<std::size_t>(ob)];
        } else {
            out->i[o] = a.i[static_cast<std::size_t>(oa)] + b.i[static_cast<std::size_t>(ob)];
        }
        for (std::size_t n = shape.size(); n-- > 0;) {
            if (++counter[n] < shape[n]) {
                break;
            }
            counter[n] = 0;
        }
    }
    return out;
}

}

void Model::Impl::execute(const Tensor& input, int outputIndex, Tensor& output, RunStats& stats) const {
    const auto begin = std::chrono::steady_clock::now();
    if (outputIndex < 0 || outputIndex >= static_cast<int>(outputSlots.size())) {
        fail("the model has no output with this number");
    }
    Context context;
    context.kernel = activeKernel();
    context.owned.resize(static_cast<std::size_t>(slotCount));
    context.view.assign(static_cast<std::size_t>(slotCount), nullptr);
    context.lastUse.assign(static_cast<std::size_t>(slotCount), -1);
    context.pinned.assign(static_cast<std::size_t>(slotCount), 0);
    for (int slot = 0; slot < slotCount; ++slot) {
        const int constant = slotConstant[static_cast<std::size_t>(slot)];
        if (constant >= 0) {
            context.view[static_cast<std::size_t>(slot)] = &constants[static_cast<std::size_t>(constant)];
        }
    }
    const int wanted = outputSlots[static_cast<std::size_t>(outputIndex)];
    context.pinned[static_cast<std::size_t>(wanted)] = 1;

    std::vector<char> needed(steps.size(), 0);
    std::vector<char> required(static_cast<std::size_t>(slotCount), 0);
    required[static_cast<std::size_t>(wanted)] = 1;
    for (std::size_t n = steps.size(); n-- > 0;) {
        if (required[static_cast<std::size_t>(steps[n].out[0])]) {
            needed[n] = 1;
            for (int slot : steps[n].in) {
                if (slot >= 0) {
                    required[static_cast<std::size_t>(slot)] = 1;
                }
            }
        }
    }
    for (std::size_t n = 0; n < steps.size(); ++n) {
        if (needed[n]) {
            for (int slot : steps[n].in) {
                if (slot >= 0) {
                    context.lastUse[static_cast<std::size_t>(slot)] = static_cast<int>(n);
                }
            }
        }
    }

    const std::size_t inputCount = elementCount(input.shape, limits.maxTensorElements);
    if (input.data.size() != inputCount) {
        fail("the input has the wrong amount of data");
    }
    auto inputValue = std::make_unique<Value>();
    inputValue->type = kFloat;
    inputValue->shape = input.shape;
    inputValue->f = input.data;
    context.live = inputValue->bytes();
    context.peak = context.live;
    context.view[static_cast<std::size_t>(inputSlot)] = inputValue.get();
    context.owned[static_cast<std::size_t>(inputSlot)] = std::move(inputValue);

    int ran = 0;
    for (std::size_t n = 0; n < steps.size(); ++n) {
        if (!needed[n]) {
            continue;
        }
        const Step& step = steps[n];
        std::vector<const Value*> in;
        in.reserve(step.in.size());
        for (int slot : step.in) {
            in.push_back(slot >= 0 ? context.view[static_cast<std::size_t>(slot)] : nullptr);
        }
        std::unique_ptr<Value> result;
        switch (step.op) {
        case Op::Shape:
            result = opShape(need(in, 0, "Shape"), limits);
            break;
        case Op::Gather:
            result = opGather(step, need(in, 0, "Gather"), need(in, 1, "Gather"), limits);
            break;
        case Op::Unsqueeze:
            result = opUnsqueeze(step, in, limits);
            break;
        case Op::Slice:
            result = opSlice(in, limits);
            break;
        case Op::Cast:
            result = opCast(step, need(in, 0, "Cast"), limits);
            break;
        case Op::Concat:
            result = opConcat(step, in, limits);
            break;
        case Op::Conv:
            if (step.depthwise) {
                result = opDepthwise(step, need(in, 0, "Conv"), in.size() > 2 ? in[2] : nullptr, limits);
            } else {
                result = opConv(step, need(in, 0, "Conv"), in.size() > 2 ? in[2] : nullptr, context, limits);
            }
            break;
        case Op::BatchNorm:
            result = opBatchNorm(step, need(in, 0, "BatchNormalization"), limits);
            break;
        case Op::Pad:
            result = opPad(step, need(in, 0, "Pad"), limits);
            break;
        case Op::Squeeze:
            result = opSqueeze(step, need(in, 0, "Squeeze"), limits);
            break;
        case Op::Sub:
        case Op::Div:
            result = opArith(need(in, 0, "Sub"), need(in, 1, "Sub"), step.op == Op::Div, limits);
            break;
        case Op::Clip: {
            const Value& x = need(in, 0, "Clip");
            if (x.type != kFloat) {
                fail("Clip needs decimal numbers");
            }
            auto clipped = std::make_unique<Value>(x);
            for (float& v : clipped->f) {
                v = std::min(std::max(v, step.low), step.high);
            }
            result = std::move(clipped);
            break;
        }
        case Op::MaxPool:
            result = opMaxPool(step, need(in, 0, "MaxPool"), limits);
            break;
        case Op::Resize:
            result = opResize(step, in, limits);
            break;
        case Op::Relu:
        case Op::Sigmoid: {
            const Value& x = need(in, 0, "activation");
            if (x.type != kFloat) {
                fail("an activation needs decimal numbers");
            }
            const int slot = step.in[0];
            std::unique_ptr<Value> reuse;
            if (context.owned[static_cast<std::size_t>(slot)] && context.lastUse[static_cast<std::size_t>(slot)] == static_cast<int>(n) && !context.pinned[static_cast<std::size_t>(slot)]) {
                reuse = std::move(context.owned[static_cast<std::size_t>(slot)]);
                context.view[static_cast<std::size_t>(slot)] = nullptr;
                context.live -= reuse->bytes();
            } else {
                reuse = std::make_unique<Value>(x);
            }
            std::vector<float>& values = reuse->f;
            if (step.op == Op::Relu) {
                for (float& v : values) {
                    v = v > 0.0f ? v : 0.0f;
                }
            } else {
                for (float& v : values) {
                    v = 1.0f / (1.0f + std::exp(-v));
                }
            }
            result = std::move(reuse);
            break;
        }
        case Op::Add: {
            const Value& a = need(in, 0, "Add");
            const Value& b = need(in, 1, "Add");
            const int slot = step.in[0];
            std::unique_ptr<Value> reuse;
            if (step.in[1] != slot && a.shape == b.shape && context.owned[static_cast<std::size_t>(slot)] && context.lastUse[static_cast<std::size_t>(slot)] == static_cast<int>(n) && !context.pinned[static_cast<std::size_t>(slot)]) {
                reuse = std::move(context.owned[static_cast<std::size_t>(slot)]);
                context.view[static_cast<std::size_t>(slot)] = nullptr;
                context.live -= reuse->bytes();
                const Value* left = reuse.get();
                result = opAdd(*left, b, std::move(reuse), limits);
            } else {
                result = opAdd(a, b, nullptr, limits);
            }
            break;
        }
        }
        context.live += result->bytes();
        context.peak = std::max(context.peak, context.live);
        if (context.peak > limits.maxLiveBytes) {
            fail("the network needs more memory than allowed");
        }
        const int outSlot = step.out[0];
        context.view[static_cast<std::size_t>(outSlot)] = result.get();
        context.owned[static_cast<std::size_t>(outSlot)] = std::move(result);
        for (int slot : step.in) {
            if (slot >= 0 && slot != outSlot && context.lastUse[static_cast<std::size_t>(slot)] == static_cast<int>(n) && context.owned[static_cast<std::size_t>(slot)] && !context.pinned[static_cast<std::size_t>(slot)]) {
                context.live -= context.owned[static_cast<std::size_t>(slot)]->bytes();
                context.owned[static_cast<std::size_t>(slot)].reset();
                context.view[static_cast<std::size_t>(slot)] = nullptr;
            }
        }
        ++ran;
    }

    const Value* result = context.view[static_cast<std::size_t>(wanted)];
    if (result == nullptr || result->type != kFloat) {
        fail("the model output is not a list of decimal numbers");
    }
    output.shape = result->shape;
    output.data = result->f;
    stats.nodesRun = ran;
    stats.nodesSkipped = static_cast<int>(steps.size()) - ran;
    stats.peakBytes = context.peak;
    stats.kernel = context.kernel;
    stats.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
}

Model::Model(std::unique_ptr<Impl> impl)
    : impl_(std::move(impl)) {
}

Model::~Model() = default;

std::unique_ptr<Model> Model::load(const std::uint8_t* data, std::size_t size, const Limits& limits, std::string& error) {
    error.clear();
    if (data == nullptr || size == 0) {
        error = "the file is empty";
        return nullptr;
    }
    if (size > limits.maxFileBytes) {
        error = "the file is larger than allowed";
        return nullptr;
    }
    try {
        auto impl = std::make_unique<Impl>();
        impl->limits = limits;
        impl->build(data, size);
        return std::unique_ptr<Model>(new Model(std::move(impl)));
    } catch (const Failure& problem) {
        error = problem.what();
    } catch (const std::bad_alloc&) {
        error = "there is not enough memory to read the model";
    }
    return nullptr;
}

int Model::outputCount() const {
    return static_cast<int>(impl_->outputSlots.size());
}

std::size_t Model::nodeCount() const {
    return impl_->steps.size();
}

std::size_t Model::parameterBytes() const {
    return impl_->parameterBytes;
}

bool Model::run(const Tensor& input, int outputIndex, Tensor& output, RunStats& stats, std::string& error) const {
    error.clear();
    try {
        impl_->execute(input, outputIndex, output, stats);
        return true;
    } catch (const Failure& problem) {
        error = problem.what();
    } catch (const std::bad_alloc&) {
        error = "there is not enough memory to run the model";
    }
    return false;
}

}
