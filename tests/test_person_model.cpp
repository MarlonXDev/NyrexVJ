#include "check.hpp"

#include "core/onnx_lite.hpp"
#include "core/person_mask.hpp"
#include "core/person_model.hpp"
#include "core/sha256.hpp"
#include "media/person_model_setup.hpp"
#include "media/person_worker.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace nvj;
using Bytes = std::vector<std::uint8_t>;

void putVarint(Bytes& out, std::uint64_t value) {
    while (value >= 0x80) {
        out.push_back(static_cast<std::uint8_t>(value | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}

void putKey(Bytes& out, int field, int wire) {
    putVarint(out, (static_cast<std::uint64_t>(field) << 3) | static_cast<std::uint64_t>(wire));
}

void putBlock(Bytes& out, int field, const Bytes& block) {
    putKey(out, field, 2);
    putVarint(out, block.size());
    out.insert(out.end(), block.begin(), block.end());
}

void putText(Bytes& out, int field, const std::string& text) {
    putBlock(out, field, Bytes(text.begin(), text.end()));
}

void putInt(Bytes& out, int field, std::int64_t value) {
    putKey(out, field, 0);
    putVarint(out, static_cast<std::uint64_t>(value));
}

Bytes floatTensor(const std::string& name, const std::vector<std::int64_t>& dims, const std::vector<float>& values) {
    Bytes out;
    Bytes packed;
    for (std::int64_t dim : dims) {
        putVarint(packed, static_cast<std::uint64_t>(dim));
    }
    if (!dims.empty()) {
        putBlock(out, 1, packed);
    }
    putInt(out, 2, 1);
    putText(out, 8, name);
    Bytes raw(values.size() * 4u);
    if (!values.empty()) {
        std::memcpy(raw.data(), values.data(), raw.size());
    }
    putBlock(out, 9, raw);
    return out;
}

Bytes intTensor(const std::string& name, const std::vector<std::int64_t>& dims, const std::vector<std::int64_t>& values) {
    Bytes out;
    Bytes packed;
    for (std::int64_t dim : dims) {
        putVarint(packed, static_cast<std::uint64_t>(dim));
    }
    if (!dims.empty()) {
        putBlock(out, 1, packed);
    }
    putInt(out, 2, 7);
    putText(out, 8, name);
    Bytes raw(values.size() * 8u);
    if (!values.empty()) {
        std::memcpy(raw.data(), values.data(), raw.size());
    }
    putBlock(out, 9, raw);
    return out;
}

Bytes attrInt(const std::string& name, std::int64_t value) {
    Bytes out;
    putText(out, 1, name);
    putInt(out, 3, value);
    putInt(out, 20, 2);
    return out;
}

Bytes attrInts(const std::string& name, const std::vector<std::int64_t>& values) {
    Bytes out;
    putText(out, 1, name);
    for (std::int64_t value : values) {
        putInt(out, 8, value);
    }
    putInt(out, 20, 7);
    return out;
}

Bytes attrText(const std::string& name, const std::string& value) {
    Bytes out;
    putText(out, 1, name);
    putText(out, 4, value);
    putInt(out, 20, 3);
    return out;
}

Bytes attrFloat(const std::string& name, float value) {
    Bytes out;
    putText(out, 1, name);
    out.push_back(static_cast<std::uint8_t>((2 << 3) | 5));
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, 4);
    for (int k = 0; k < 4; ++k) {
        out.push_back(static_cast<std::uint8_t>((bits >> (8 * k)) & 0xFFu));
    }
    putInt(out, 20, 1);
    return out;
}

struct Builder {
    std::vector<Bytes> nodes;
    std::vector<Bytes> initializers;
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;

    void node(const std::string& op, const std::vector<std::string>& in, const std::vector<std::string>& out, const std::vector<Bytes>& attributes = {}) {
        Bytes bytes;
        for (const std::string& name : in) {
            putText(bytes, 1, name);
        }
        for (const std::string& name : out) {
            putText(bytes, 2, name);
        }
        putText(bytes, 4, op);
        for (const Bytes& attribute : attributes) {
            putBlock(bytes, 5, attribute);
        }
        nodes.push_back(bytes);
    }

    void constant(const std::string& name, const std::vector<std::int64_t>& dims, const std::vector<float>& values) {
        initializers.push_back(floatTensor(name, dims, values));
    }

    void constantInt(const std::string& name, const std::vector<std::int64_t>& dims, const std::vector<std::int64_t>& values) {
        initializers.push_back(intTensor(name, dims, values));
    }

    Bytes build(int opset = 13) const {
        Bytes graph;
        for (const Bytes& item : nodes) {
            putBlock(graph, 1, item);
        }
        putText(graph, 2, "test");
        for (const Bytes& item : initializers) {
            putBlock(graph, 5, item);
        }
        for (const std::string& name : inputs) {
            Bytes info;
            putText(info, 1, name);
            putBlock(graph, 11, info);
        }
        for (const std::string& name : outputs) {
            Bytes info;
            putText(info, 1, name);
            putBlock(graph, 12, info);
        }
        Bytes model;
        putInt(model, 1, 7);
        putText(model, 2, "nyrexvj-tests");
        putBlock(model, 7, graph);
        Bytes version;
        putInt(version, 2, opset);
        putBlock(model, 8, version);
        return model;
    }
};

struct Lcg {
    std::uint32_t state = 7u;

    float next() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f - 0.5f;
    }
};

std::vector<float> randomValues(Lcg& rng, std::size_t count, float scale = 1.0f) {
    std::vector<float> values(count);
    for (float& value : values) {
        value = rng.next() * scale;
    }
    return values;
}

std::unique_ptr<onnx::Model> loadModel(const Bytes& bytes, std::string& error, const onnx::Limits& limits = onnx::Limits()) {
    return onnx::Model::load(bytes.data(), bytes.size(), limits, error);
}

bool runModel(const onnx::Model& model, const onnx::Tensor& input, onnx::Tensor& output, std::string& error, onnx::Kernel kernel, int outputIndex = 0) {
    onnx::setKernel(kernel);
    onnx::RunStats stats;
    const bool ok = model.run(input, outputIndex, output, stats, error);
    onnx::setKernel(onnx::Kernel::Auto);
    return ok;
}

double maxDifference(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size()) {
        return 1.0e9;
    }
    double worst = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        worst = std::max(worst, static_cast<double>(std::fabs(a[i] - b[i])));
    }
    return worst;
}

struct ConvCase {
    int channels;
    int rows;
    int height;
    int width;
    int kernel;
    int pad;
    int stride;
    int dilation;
    bool bias;
};

std::vector<float> naiveConv(const std::vector<float>& x, const std::vector<float>& w, const std::vector<float>& bias, const ConvCase& c, int& outH, int& outW) {
    const int span = c.dilation * (c.kernel - 1) + 1;
    outH = (c.height + 2 * c.pad - span) / c.stride + 1;
    outW = (c.width + 2 * c.pad - span) / c.stride + 1;
    std::vector<float> out(static_cast<std::size_t>(c.rows * outH * outW));
    for (int m = 0; m < c.rows; ++m) {
        for (int oy = 0; oy < outH; ++oy) {
            for (int ox = 0; ox < outW; ++ox) {
                double sum = c.bias ? bias[static_cast<std::size_t>(m)] : 0.0;
                for (int ch = 0; ch < c.channels; ++ch) {
                    for (int ky = 0; ky < c.kernel; ++ky) {
                        for (int kx = 0; kx < c.kernel; ++kx) {
                            const int iy = oy * c.stride - c.pad + ky * c.dilation;
                            const int ix = ox * c.stride - c.pad + kx * c.dilation;
                            if (iy < 0 || iy >= c.height || ix < 0 || ix >= c.width) {
                                continue;
                            }
                            sum += static_cast<double>(x[static_cast<std::size_t>((ch * c.height + iy) * c.width + ix)]) * static_cast<double>(w[static_cast<std::size_t>(((m * c.channels + ch) * c.kernel + ky) * c.kernel + kx)]);
                        }
                    }
                }
                out[static_cast<std::size_t>((m * outH + oy) * outW + ox)] = static_cast<float>(sum);
            }
        }
    }
    return out;
}

Bytes convModel(const ConvCase& c, const std::vector<float>& w, const std::vector<float>& bias) {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"y"};
    b.constant("w", {c.rows, c.channels, c.kernel, c.kernel}, w);
    std::vector<std::string> in = {"x", "w"};
    if (c.bias) {
        b.constant("b", {c.rows}, bias);
        in.push_back("b");
    }
    b.node("Conv", in, {"y"}, {attrInts("pads", {c.pad, c.pad, c.pad, c.pad}), attrInts("strides", {c.stride, c.stride}), attrInts("dilations", {c.dilation, c.dilation}), attrInt("group", 1)});
    return b.build();
}

void testConvolution() {
    const ConvCase cases[] = {
        {3, 5, 7, 9, 3, 1, 1, 1, true},
        {2, 16, 33, 41, 3, 2, 1, 2, true},
        {4, 7, 20, 31, 3, 1, 2, 1, false},
        {1, 1, 1, 1, 1, 0, 1, 1, true},
        {8, 4, 40, 30, 3, 1, 1, 1, true},
        {3, 9, 17, 23, 5, 2, 1, 1, true},
        {16, 64, 24, 25, 3, 4, 1, 4, true},
        {2, 3, 11, 13, 3, 0, 3, 1, true},
    };
    Lcg rng;
    for (const ConvCase& c : cases) {
        const std::vector<float> x = randomValues(rng, static_cast<std::size_t>(c.channels * c.height * c.width), 2.0f);
        const std::vector<float> w = randomValues(rng, static_cast<std::size_t>(c.rows * c.channels * c.kernel * c.kernel), 0.5f);
        const std::vector<float> bias = randomValues(rng, static_cast<std::size_t>(c.rows), 1.0f);
        std::string error;
        auto model = loadModel(convModel(c, w, bias), error);
        CHECK(model != nullptr);
        if (!model) {
            std::fprintf(stderr, "conv model: %s\n", error.c_str());
            continue;
        }
        int outH = 0;
        int outW = 0;
        const std::vector<float> expected = naiveConv(x, w, bias, c, outH, outW);
        onnx::Tensor input;
        input.shape = {1, c.channels, c.height, c.width};
        input.data = x;
        for (onnx::Kernel kernel : {onnx::Kernel::Generic, onnx::Kernel::Auto}) {
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, kernel));
            CHECK(output.shape == (std::vector<std::int64_t>{1, c.rows, outH, outW}));
            const double difference = maxDifference(output.data, expected);
            CHECK(difference < 2.0e-4);
            if (difference >= 2.0e-4) {
                std::fprintf(stderr, "conv case %dx%d k%d: difference %g\n", c.height, c.width, c.kernel, difference);
            }
        }
    }
}

void testKernelDispatch() {
    onnx::setKernel(onnx::Kernel::Generic);
    CHECK(onnx::activeKernel() == onnx::Kernel::Generic);
    onnx::setKernel(onnx::Kernel::Avx2);
    CHECK(onnx::activeKernel() == (onnx::avx2Supported() ? onnx::Kernel::Avx2 : onnx::Kernel::Generic));
    onnx::setKernel(onnx::Kernel::Auto);
    CHECK(onnx::activeKernel() == (onnx::avx2Supported() ? onnx::Kernel::Avx2 : onnx::Kernel::Generic));
    CHECK(std::string(onnx::kernelName(onnx::Kernel::Generic)) == "generic");
    CHECK(std::string(onnx::kernelName(onnx::Kernel::Avx2)) == "avx2");
    std::printf("kernel in use: %s (AVX2 and FMA %s)\n", onnx::kernelName(onnx::activeKernel()), onnx::avx2Supported() ? "found" : "not found");
}

std::vector<float> naiveMaxPool(const std::vector<float>& x, int h, int w, int k, int stride, int pad, bool ceilMode, int& outH, int& outW) {
    auto size = [&](int in) {
        const int span = in + 2 * pad - k;
        int out = (ceilMode ? (span + stride - 1) / stride : span / stride) + 1;
        if (ceilMode && (out - 1) * stride >= in + pad) {
            --out;
        }
        return out;
    };
    outH = size(h);
    outW = size(w);
    std::vector<float> out(static_cast<std::size_t>(outH * outW));
    for (int oy = 0; oy < outH; ++oy) {
        for (int ox = 0; ox < outW; ++ox) {
            float best = -1.0e30f;
            for (int ky = 0; ky < k; ++ky) {
                for (int kx = 0; kx < k; ++kx) {
                    const int iy = oy * stride - pad + ky;
                    const int ix = ox * stride - pad + kx;
                    if (iy >= 0 && iy < h && ix >= 0 && ix < w) {
                        best = std::max(best, x[static_cast<std::size_t>(iy * w + ix)]);
                    }
                }
            }
            out[static_cast<std::size_t>(oy * outW + ox)] = best;
        }
    }
    return out;
}

void testMaxPool() {
    struct Case {
        int h;
        int w;
        int k;
        int stride;
        int pad;
        bool ceilMode;
    };
    const Case cases[] = {{8, 8, 2, 2, 0, false}, {9, 7, 2, 2, 0, true}, {9, 7, 2, 2, 0, false}, {5, 5, 3, 2, 1, true}, {2, 3, 2, 2, 0, true}, {13, 11, 3, 1, 1, false}, {7, 9, 3, 3, 0, true}};
    Lcg rng;
    for (const Case& c : cases) {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        b.node("MaxPool", {"x"}, {"y"}, {attrInts("kernel_shape", {c.k, c.k}), attrInts("strides", {c.stride, c.stride}), attrInts("pads", {c.pad, c.pad, c.pad, c.pad}), attrInt("ceil_mode", c.ceilMode ? 1 : 0)});
        std::string error;
        auto model = loadModel(b.build(), error);
        CHECK(model != nullptr);
        if (!model) {
            continue;
        }
        const std::vector<float> x = randomValues(rng, static_cast<std::size_t>(2 * c.h * c.w), 4.0f);
        onnx::Tensor input;
        input.shape = {1, 2, c.h, c.w};
        input.data = x;
        onnx::Tensor output;
        const bool ran = runModel(*model, input, output, error, onnx::Kernel::Auto);
        CHECK(ran);
        if (!ran) {
            std::fprintf(stderr, "max pool %dx%d k%d s%d p%d ceil %d: %s\n", c.h, c.w, c.k, c.stride, c.pad, c.ceilMode ? 1 : 0, error.c_str());
        }
        int outH = 0;
        int outW = 0;
        std::vector<float> expected;
        for (int plane = 0; plane < 2; ++plane) {
            const std::vector<float> slice(x.begin() + plane * c.h * c.w, x.begin() + (plane + 1) * c.h * c.w);
            const std::vector<float> part = naiveMaxPool(slice, c.h, c.w, c.k, c.stride, c.pad, c.ceilMode, outH, outW);
            expected.insert(expected.end(), part.begin(), part.end());
        }
        CHECK(output.shape == (std::vector<std::int64_t>{1, 2, outH, outW}));
        CHECK(maxDifference(output.data, expected) == 0.0);
    }
}

std::vector<float> naiveResize(const std::vector<float>& x, int h, int w, int outH, int outW, const std::string& mode) {
    auto source = [&](int o, int in, int out) {
        double at = 0.0;
        const double scale = static_cast<double>(out) / static_cast<double>(in);
        if (mode == "half_pixel") {
            at = (o + 0.5) / scale - 0.5;
        } else if (mode == "pytorch_half_pixel") {
            at = out > 1 ? (o + 0.5) / scale - 0.5 : 0.0;
        } else if (mode == "align_corners") {
            at = out > 1 ? o * static_cast<double>(in - 1) / static_cast<double>(out - 1) : 0.0;
        } else {
            at = o / scale;
        }
        return std::clamp(at, 0.0, static_cast<double>(in - 1));
    };
    std::vector<float> out(static_cast<std::size_t>(outH * outW));
    for (int oy = 0; oy < outH; ++oy) {
        for (int ox = 0; ox < outW; ++ox) {
            const double sy = source(oy, h, outH);
            const double sx = source(ox, w, outW);
            const int y0 = static_cast<int>(std::floor(sy));
            const int x0 = static_cast<int>(std::floor(sx));
            const int y1 = std::min(y0 + 1, h - 1);
            const int x1 = std::min(x0 + 1, w - 1);
            const double fy = sy - y0;
            const double fx = sx - x0;
            auto at = [&](int yy, int xx) { return static_cast<double>(x[static_cast<std::size_t>(yy * w + xx)]); };
            const double top = at(y0, x0) * (1.0 - fx) + at(y0, x1) * fx;
            const double bottom = at(y1, x0) * (1.0 - fx) + at(y1, x1) * fx;
            out[static_cast<std::size_t>(oy * outW + ox)] = static_cast<float>(top * (1.0 - fy) + bottom * fy);
        }
    }
    return out;
}

void testResize() {
    struct Case {
        int h;
        int w;
        int outH;
        int outW;
    };
    const Case cases[] = {{4, 5, 9, 11}, {7, 3, 14, 6}, {10, 10, 3, 4}, {1, 1, 5, 5}, {6, 6, 6, 6}, {3, 8, 1, 16}};
    Lcg rng;
    for (const std::string mode : {"half_pixel", "pytorch_half_pixel", "align_corners", "asymmetric"}) {
        for (const Case& c : cases) {
            Builder b;
            b.inputs = {"x"};
            b.outputs = {"y"};
            b.constant("roi", {0}, {});
            b.constant("scales", {0}, {});
            b.constantInt("sizes", {4}, {1, 2, c.outH, c.outW});
            b.node("Resize", {"x", "roi", "scales", "sizes"}, {"y"}, {attrText("mode", "linear"), attrText("coordinate_transformation_mode", mode)});
            std::string error;
            auto model = loadModel(b.build(), error);
            CHECK(model != nullptr);
            if (!model) {
                continue;
            }
            const std::vector<float> x = randomValues(rng, static_cast<std::size_t>(2 * c.h * c.w), 3.0f);
            onnx::Tensor input;
            input.shape = {1, 2, c.h, c.w};
            input.data = x;
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            std::vector<float> expected;
            for (int plane = 0; plane < 2; ++plane) {
                const std::vector<float> slice(x.begin() + plane * c.h * c.w, x.begin() + (plane + 1) * c.h * c.w);
                const std::vector<float> part = naiveResize(slice, c.h, c.w, c.outH, c.outW, mode);
                expected.insert(expected.end(), part.begin(), part.end());
            }
            CHECK(output.shape == (std::vector<std::int64_t>{1, 2, c.outH, c.outW}));
            const double difference = maxDifference(output.data, expected);
            CHECK(difference < 1.0e-5);
            if (difference >= 1.0e-5) {
                std::fprintf(stderr, "resize %s %dx%d -> %dx%d: %g\n", mode.c_str(), c.h, c.w, c.outH, c.outW, difference);
            }
        }
    }
}

void testShapeArithmeticAndSizes() {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"y"};
    b.constant("roi", {0}, {});
    b.constant("scales", {0}, {});
    b.constantInt("zero", {1}, {0});
    b.constantInt("two", {1}, {2});
    b.constantInt("four", {1}, {4});
    b.node("MaxPool", {"x"}, {"pooled"}, {attrInts("kernel_shape", {2, 2}), attrInts("strides", {2, 2}), attrInt("ceil_mode", 1)});
    b.node("Shape", {"pooled"}, {"pooledShape"});
    b.node("Slice", {"pooledShape", "zero", "two"}, {"lead"});
    b.node("Shape", {"x"}, {"fullShape"});
    b.node("Slice", {"fullShape", "two", "four"}, {"tail"});
    b.node("Cast", {"lead"}, {"leadFloat"}, {attrInt("to", 1)});
    b.node("Cast", {"leadFloat"}, {"leadInt"}, {attrInt("to", 7)});
    b.node("Concat", {"leadInt", "tail"}, {"sizes"}, {attrInt("axis", 0)});
    b.node("Resize", {"pooled", "roi", "scales", "sizes"}, {"y"}, {attrText("mode", "linear"), attrText("coordinate_transformation_mode", "pytorch_half_pixel")});
    std::string error;
    auto model = loadModel(b.build(), error);
    CHECK(model != nullptr);
    if (!model) {
        std::fprintf(stderr, "shape model: %s\n", error.c_str());
        return;
    }
    Lcg rng;
    for (const std::pair<int, int>& size : {std::pair<int, int>{9, 7}, {16, 16}, {5, 13}, {160, 90}}) {
        onnx::Tensor input;
        input.shape = {1, 3, size.first, size.second};
        input.data = randomValues(rng, static_cast<std::size_t>(3 * size.first * size.second), 2.0f);
        onnx::Tensor output;
        CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
        CHECK(output.shape == (std::vector<std::int64_t>{1, 3, size.first, size.second}));
        int poolH = 0;
        int poolW = 0;
        std::vector<float> expected;
        for (int plane = 0; plane < 3; ++plane) {
            const std::vector<float> slice(input.data.begin() + plane * size.first * size.second, input.data.begin() + (plane + 1) * size.first * size.second);
            const std::vector<float> pooled = naiveMaxPool(slice, size.first, size.second, 2, 2, 0, true, poolH, poolW);
            const std::vector<float> up = naiveResize(pooled, poolH, poolW, size.first, size.second, "pytorch_half_pixel");
            expected.insert(expected.end(), up.begin(), up.end());
        }
        CHECK(maxDifference(output.data, expected) < 1.0e-5);
    }
}

void testGatherUnsqueezeConcatAddActivations() {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"sum", "sigmoid", "gathered"};
    b.constantInt("index", {}, {2});
    b.constant("bias", {1, 2, 1, 1}, {0.5f, -0.25f});
    b.node("Relu", {"x"}, {"relu"});
    b.node("Add", {"relu", "bias"}, {"sum"});
    b.node("Sigmoid", {"sum"}, {"sigmoid"});
    b.node("Shape", {"x"}, {"shape"});
    b.node("Gather", {"shape", "index"}, {"height"});
    b.node("Unsqueeze", {"height"}, {"gathered"}, {attrInts("axes", {0})});
    std::string error;
    auto model = loadModel(b.build(), error);
    CHECK(model != nullptr);
    if (!model) {
        std::fprintf(stderr, "activation model: %s\n", error.c_str());
        return;
    }
    CHECK(model->outputCount() == 3);
    Lcg rng;
    onnx::Tensor input;
    input.shape = {1, 2, 3, 4};
    input.data = randomValues(rng, 24, 4.0f);
    onnx::Tensor sum;
    CHECK(runModel(*model, input, sum, error, onnx::Kernel::Auto, 0));
    onnx::Tensor sigmoid;
    CHECK(runModel(*model, input, sigmoid, error, onnx::Kernel::Auto, 1));
    std::vector<float> expectedSum(24);
    std::vector<float> expectedSigmoid(24);
    for (int c = 0; c < 2; ++c) {
        for (int i = 0; i < 12; ++i) {
            const float v = std::max(input.data[static_cast<std::size_t>(c * 12 + i)], 0.0f) + (c == 0 ? 0.5f : -0.25f);
            expectedSum[static_cast<std::size_t>(c * 12 + i)] = v;
            expectedSigmoid[static_cast<std::size_t>(c * 12 + i)] = 1.0f / (1.0f + std::exp(-v));
        }
    }
    CHECK(maxDifference(sum.data, expectedSum) < 1.0e-6);
    CHECK(maxDifference(sigmoid.data, expectedSigmoid) < 1.0e-6);
    onnx::RunStats stats;
    onnx::Tensor skipped;
    CHECK(model->run(input, 0, skipped, stats, error));
    CHECK(stats.nodesSkipped >= 4);
    CHECK(stats.nodesRun >= 2);
    CHECK(!model->run(input, 7, skipped, stats, error));
    CHECK(!error.empty());
    CHECK(!model->run(input, -1, skipped, stats, error));
}

void testRefusals() {
    std::string error;
    CHECK(loadModel(Bytes(), error) == nullptr);
    CHECK(!error.empty());
    Bytes junk(300);
    Lcg rng;
    for (std::uint8_t& byte : junk) {
        byte = static_cast<std::uint8_t>(static_cast<int>(rng.next() * 512.0f + 128.0f) & 0xff);
    }
    CHECK(loadModel(junk, error) == nullptr);
    CHECK(!error.empty());

    Builder softmax;
    softmax.inputs = {"x"};
    softmax.outputs = {"y"};
    softmax.node("Softmax", {"x"}, {"y"});
    CHECK(loadModel(softmax.build(), error) == nullptr);
    CHECK(error.find("Softmax") != std::string::npos);

    Builder plain;
    plain.inputs = {"x"};
    plain.outputs = {"y"};
    plain.node("Relu", {"x"}, {"y"});
    CHECK(loadModel(plain.build(8), error) == nullptr);
    CHECK(error.find("operator set") != std::string::npos);
    CHECK(loadModel(plain.build(99), error) == nullptr);
    CHECK(loadModel(plain.build(13), error) != nullptr);

    Bytes version;
    putInt(version, 2, 13);
    Bytes onlyVersion;
    putBlock(onlyVersion, 8, version);
    CHECK(loadModel(onlyVersion, error) == nullptr);

    Builder twoInputs;
    twoInputs.inputs = {"x", "z"};
    twoInputs.outputs = {"y"};
    twoInputs.node("Add", {"x", "z"}, {"y"});
    CHECK(loadModel(twoInputs.build(), error) == nullptr);

    Builder undefined;
    undefined.inputs = {"x"};
    undefined.outputs = {"y"};
    undefined.node("Add", {"x", "ghost"}, {"y"});
    CHECK(loadModel(undefined.build(), error) == nullptr);

    Builder missingOutput;
    missingOutput.inputs = {"x"};
    missingOutput.outputs = {"nothing"};
    missingOutput.node("Relu", {"x"}, {"y"});
    CHECK(loadModel(missingOutput.build(), error) == nullptr);

    Builder grouped;
    grouped.inputs = {"x"};
    grouped.outputs = {"y"};
    grouped.constant("w", {4, 1, 1, 1}, {1.0f, 1.0f, 1.0f, 1.0f});
    grouped.node("Conv", {"x", "w"}, {"y"}, {attrInt("group", 2)});
    CHECK(loadModel(grouped.build(), error) == nullptr);

    Builder external;
    external.inputs = {"x"};
    external.outputs = {"y"};
    Bytes tensor;
    putInt(tensor, 2, 1);
    putText(tensor, 8, "w");
    putInt(tensor, 14, 1);
    external.initializers.push_back(tensor);
    external.node("Relu", {"x"}, {"y"});
    CHECK(loadModel(external.build(), error) == nullptr);
    CHECK(error.find("outside the file") != std::string::npos);

    Builder huge;
    huge.inputs = {"x"};
    huge.outputs = {"y"};
    Bytes hugeTensor;
    Bytes dims;
    putVarint(dims, 1ull << 31);
    putVarint(dims, 1ull << 31);
    putBlock(hugeTensor, 1, dims);
    putInt(hugeTensor, 2, 1);
    putText(hugeTensor, 8, "w");
    huge.initializers.push_back(hugeTensor);
    huge.node("Relu", {"x"}, {"y"});
    CHECK(loadModel(huge.build(), error) == nullptr);
    CHECK(error.find("larger than allowed") != std::string::npos);

    Builder wrongSize;
    wrongSize.inputs = {"x"};
    wrongSize.outputs = {"y"};
    Bytes shortTensor = floatTensor("w", {4}, {1.0f, 2.0f});
    wrongSize.initializers.push_back(shortTensor);
    wrongSize.node("Relu", {"x"}, {"y"});
    CHECK(loadModel(wrongSize.build(), error) == nullptr);

    onnx::Limits tight;
    tight.maxNodes = 2;
    Builder many;
    many.inputs = {"x"};
    many.outputs = {"d"};
    many.node("Relu", {"x"}, {"a"});
    many.node("Relu", {"a"}, {"b"});
    many.node("Relu", {"b"}, {"c"});
    many.node("Relu", {"c"}, {"d"});
    CHECK(loadModel(many.build(), error, tight) == nullptr);

    onnx::Limits small;
    small.maxFileBytes = 16;
    CHECK(loadModel(plain.build(), error, small) == nullptr);
}

void testRunRefusals() {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"y"};
    Lcg rng;
    b.constant("w", {4, 3, 3, 3}, randomValues(rng, 4 * 3 * 3 * 3));
    b.node("Conv", {"x", "w"}, {"y"}, {attrInts("pads", {1, 1, 1, 1})});
    std::string error;
    auto model = loadModel(b.build(), error);
    CHECK(model != nullptr);
    if (!model) {
        return;
    }
    onnx::Tensor out;
    onnx::RunStats stats;
    onnx::Tensor input;
    input.shape = {1, 2, 8, 8};
    input.data.assign(128, 0.5f);
    CHECK(!model->run(input, 0, out, stats, error));
    CHECK(!error.empty());
    input.shape = {1, 3, 8, 8};
    input.data.assign(10, 0.5f);
    CHECK(!model->run(input, 0, out, stats, error));
    input.shape = {2, 3, 8, 8};
    input.data.assign(384, 0.5f);
    CHECK(!model->run(input, 0, out, stats, error));
    input.shape = {1, 3, -8, 8};
    input.data.clear();
    CHECK(!model->run(input, 0, out, stats, error));
    input.shape = {1, 3, 0, 8};
    input.data.clear();
    onnx::Tensor emptyOut;
    model->run(input, 0, emptyOut, stats, error);
    input.shape = {1, 3, 8, 8};
    input.data.assign(192, 0.5f);
    CHECK(model->run(input, 0, out, stats, error));

    Builder pool;
    pool.inputs = {"x"};
    pool.outputs = {"y"};
    pool.node("MaxPool", {"x"}, {"y"}, {attrInts("kernel_shape", {2, 2}), attrInts("strides", {2, 2}), attrInt("ceil_mode", 1)});
    std::string poolError;
    auto poolModel = loadModel(pool.build(), poolError);
    CHECK(poolModel != nullptr);
    if (poolModel) {
        onnx::Tensor tiny;
        tiny.shape = {1, 1, 1, 1};
        tiny.data = {1.0f};
        CHECK(!poolModel->run(tiny, 0, out, stats, poolError));
        CHECK(poolError.find("larger than its picture") != std::string::npos);
    }

    onnx::Limits limits;
    limits.maxLiveBytes = 256 * 1024;
    std::string limitError;
    auto limited = loadModel(b.build(), limitError, limits);
    CHECK(limited != nullptr);
    if (limited) {
        input.shape = {1, 3, 200, 200};
        input.data.assign(3 * 200 * 200, 0.25f);
        CHECK(!limited->run(input, 0, out, stats, limitError));
        CHECK(limitError.find("memory") != std::string::npos);
    }
    limits.maxLiveBytes = 192u * 1024u * 1024u;
    limits.maxTensorElements = 1000;
    auto tiny = loadModel(b.build(), limitError, limits);
    CHECK(tiny != nullptr);
    if (tiny) {
        input.shape = {1, 3, 64, 64};
        input.data.assign(3 * 64 * 64, 0.25f);
        CHECK(!tiny->run(input, 0, out, stats, limitError));
    }
}

void testDamagedFilesNeverCrash() {
    Lcg rng;
    ConvCase c{3, 6, 8, 8, 3, 1, 1, 1, true};
    const Bytes full = convModel(c, randomValues(rng, 6 * 3 * 9), randomValues(rng, 6));
    onnx::Tensor input;
    input.shape = {1, 3, 8, 8};
    input.data.assign(192, 0.3f);
    int loaded = 0;
    int refused = 0;
    for (std::size_t length = 0; length < full.size(); ++length) {
        Bytes part(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(length));
        std::string error;
        auto model = loadModel(part, error);
        if (model) {
            ++loaded;
            onnx::Tensor out;
            std::string runError;
            runModel(*model, input, out, runError, onnx::Kernel::Auto);
        } else {
            ++refused;
            CHECK(!error.empty());
        }
    }
    CHECK(refused > 0);
    int flipped = 0;
    for (std::size_t at = 0; at < full.size(); ++at) {
        for (std::uint8_t mask : {static_cast<std::uint8_t>(0xff), static_cast<std::uint8_t>(0x80), static_cast<std::uint8_t>(0x01)}) {
            Bytes copy = full;
            copy[at] = static_cast<std::uint8_t>(copy[at] ^ mask);
            std::string error;
            auto model = loadModel(copy, error);
            if (model) {
                onnx::Tensor out;
                std::string runError;
                runModel(*model, input, out, runError, onnx::Kernel::Auto);
            }
            ++flipped;
        }
    }
    CHECK(flipped > 0);
    std::printf("damaged files: %d prefixes loaded, %d refused, %d changed bytes tried\n", loaded, refused, flipped);
}

constexpr int kWidth = 160;
constexpr int kHeight = 90;

struct Rect {
    int x0 = 50;
    int y0 = 20;
    int x1 = 110;
    int y1 = 80;
};

Bytes brightnessModel() {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"y"};
    b.constant("w", {1, 3, 1, 1}, {1.0f, 1.0f, 1.0f});
    b.constant("b", {1}, {0.0f});
    b.node("Conv", {"x", "w", "b"}, {"c"}, {attrInts("kernel_shape", {1, 1})});
    b.node("Sigmoid", {"c"}, {"y"});
    return b.build();
}

Bytes badOutputModel() {
    Builder b;
    b.inputs = {"x"};
    b.outputs = {"y"};
    b.node("MaxPool", {"x"}, {"y"}, {attrInts("kernel_shape", {2, 2}), attrInts("strides", {2, 2})});
    return b.build();
}

person::Picture makePicture(const Rect& rect, std::uint8_t background = 40, std::uint8_t foreground = 230, int width = kWidth, int height = kHeight) {
    person::Picture picture;
    picture.width = width;
    picture.height = height;
    picture.rgb.assign(static_cast<std::size_t>(width * height * 3), background);
    for (int y = rect.y0; y < rect.y1; ++y) {
        for (int x = rect.x0; x < rect.x1; ++x) {
            for (int c = 0; c < 3; ++c) {
                picture.rgb[static_cast<std::size_t>((y * width + x) * 3 + c)] = foreground;
            }
        }
    }
    return picture;
}

double overlap(const std::vector<std::uint8_t>& score, const Rect& rect, int width = kWidth, int height = kHeight, double* falsePercent = nullptr) {
    long long both = 0;
    long long either = 0;
    long long outside = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool inside = x >= rect.x0 && x < rect.x1 && y >= rect.y0 && y < rect.y1;
            const bool found = score[static_cast<std::size_t>(y * width + x)] >= 128;
            both += inside && found ? 1 : 0;
            either += inside || found ? 1 : 0;
            outside += !inside && found ? 1 : 0;
        }
    }
    if (falsePercent) {
        *falsePercent = 100.0 * static_cast<double>(outside) / static_cast<double>(width * height);
    }
    return either > 0 ? static_cast<double>(both) / static_cast<double>(either) : 1.0;
}

fs::path tempFolder(const std::string& name) {
    const fs::path folder = fs::temp_directory_path() / ("nvj_person_model_" + name + "_" + std::to_string(static_cast<long long>(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000007LL)));
    fs::create_directories(folder);
    return folder;
}

void writeFile(const fs::path& file, const Bytes& bytes) {
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void testModelBackendWithSyntheticNetwork() {
    const fs::path folder = tempFolder("backend");
    const fs::path file = folder / "bright.onnx";
    writeFile(file, brightnessModel());
    person::resetModelCounters();
    const unsigned long long heldBefore = person::modelCounters().heldBytes;
    {
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), file, false);
        CHECK(backend->method() == "model");
        CHECK(backend->provenance().id == "u2netp");
        CHECK(backend->provenance().licence == "Apache-2.0");
        CHECK(backend->provenance().needsModel);
        CHECK(!backend->provenance().usesNetwork);
        CHECK(!backend->learning());
        CHECK(!backend->sceneChanged());
        CHECK(person::modelCounters().loads == 0);
        CHECK(person::modelCounters().heldBytes == heldBefore);

        const Rect rect;
        const person::Picture picture = makePicture(rect);
        person::Params params;
        std::vector<std::uint8_t> score;
        std::string problem;
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(score.size() == static_cast<std::size_t>(kWidth * kHeight));
        double falsePercent = 0.0;
        const double iou = overlap(score, rect, kWidth, kHeight, &falsePercent);
        CHECK(iou > 0.99);
        CHECK(falsePercent < 0.1);
        CHECK(backend->method() == "model");
        CHECK(backend->notice().empty());
        const person::ModelCounters counters = person::modelCounters();
        CHECK(counters.loads == 1);
        CHECK(counters.runs == 1);
        CHECK(counters.heldBytes > heldBefore);

        long long lowCoverage = 0;
        long long highCoverage = 0;
        person::Picture dim = makePicture(Rect{50, 20, 110, 80}, 20, 115);
        for (int c = 0; c < 3; ++c) {
            dim.rgb[static_cast<std::size_t>(c)] = 255;
        }
        for (float sensitivity : {0.0f, 1.0f}) {
            params.sensitivity = sensitivity;
            CHECK(backend->segment(dim, params, score, problem));
            long long covered = 0;
            for (std::uint8_t v : score) {
                covered += v >= 128 ? 1 : 0;
            }
            (sensitivity == 0.0f ? lowCoverage : highCoverage) = covered;
        }
        CHECK(highCoverage > lowCoverage + 1000);
        CHECK(lowCoverage < 100);

        const person::Picture wide = makePicture(Rect{100, 40, 200, 140}, 40, 230, 256, 180);
        params.sensitivity = 0.5f;
        CHECK(backend->segment(wide, params, score, problem));
        CHECK(score.size() == static_cast<std::size_t>(256 * 180));
        CHECK(overlap(score, Rect{100, 40, 200, 140}, 256, 180) > 0.99);

        person::Picture broken = picture;
        broken.rgb.pop_back();
        CHECK(!backend->segment(broken, params, score, problem));
        CHECK(!problem.empty());
        person::Picture huge;
        huge.width = 400;
        huge.height = 400;
        huge.rgb.assign(400u * 400u * 3u, 10);
        CHECK(!backend->segment(huge, params, score, problem));
        CHECK(backend->method() == "model");

        CHECK(backend->demote("test reason"));
        CHECK(backend->method() == "difference-fallback");
        CHECK(backend->notice() == "test reason");
        CHECK(!backend->demote("again"));
        CHECK(backend->learning());
        CHECK(person::modelCounters().heldBytes == heldBefore);
    }
    CHECK(person::modelCounters().heldBytes == heldBefore);
    fs::remove_all(folder);
}

void testModelBackendFallbacks() {
    const fs::path folder = tempFolder("fallback");
    const Rect rect;
    const person::Picture picture = makePicture(rect);
    person::Params params;
    std::vector<std::uint8_t> score;
    std::string problem;
    {
        person::resetModelCounters();
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), folder / "missing.onnx", true);
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "difference-fallback");
        CHECK(backend->notice() == "the model file is missing, using the background difference");
        CHECK(backend->learning());
        CHECK(person::modelCounters().loads == 0);
        CHECK(person::modelCounters().runs == 0);
        CHECK(person::modelCounters().fileChecks == 1);
        int frames = 0;
        while (backend->learning() && frames < 80) {
            CHECK(backend->segment(picture, params, score, problem));
            ++frames;
        }
        CHECK(!backend->learning());
        CHECK(person::modelCounters().fileChecks == 1);
        CHECK(person::modelCounters().loads == 0);
    }
    {
        const fs::path file = folder / "bright.onnx";
        writeFile(file, brightnessModel());
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), file, true);
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "difference-fallback");
        CHECK(backend->notice() == "the model file is damaged or not the expected one, using the background difference");
    }
    {
        const fs::path file = folder / "junk.onnx";
        Bytes junk(500, 0x5a);
        writeFile(file, junk);
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), file, false);
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "difference-fallback");
        CHECK(backend->notice() == "the model could not be started, using the background difference");
    }
    {
        const fs::path file = folder / "empty.onnx";
        writeFile(file, Bytes());
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), file, false);
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "difference-fallback");
    }
    {
        const fs::path file = folder / "badoutput.onnx";
        writeFile(file, badOutputModel());
        auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), file, false);
        CHECK(!backend->segment(picture, params, score, problem));
        CHECK(!problem.empty());
        CHECK(backend->method() == "model");
        CHECK(!backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "model");
        CHECK(backend->segment(picture, params, score, problem));
        CHECK(backend->method() == "difference-fallback");
        CHECK(backend->notice() == "the model failed several times in a row, using the background difference");
    }
    {
        auto backend = person::makeModelBackend(nullptr, folder / "missing.onnx", true);
        CHECK(!backend->segment(picture, params, score, problem));
        CHECK(!problem.empty());
    }
    fs::remove_all(folder);
}

void testNothingRunsWhileOff() {
    person::resetModelCounters();
    const unsigned long long held = person::modelCounters().heldBytes;
    for (person::Mode mode : {person::Mode::Off, person::Mode::Difference}) {
        PersonWorker worker;
        person::Settings settings;
        settings.mode = mode;
        worker.configure(settings);
        for (int i = 0; i < 20; ++i) {
            person::Picture picture = makePicture(Rect{50 + i, 20, 110 + i, 80});
            picture.id = static_cast<unsigned long long>(i + 1);
            picture.time = i / 15.0;
            worker.submit(std::move(picture));
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        for (int wait = 0; wait < 200 && !worker.idle(); ++wait) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    const person::ModelCounters counters = person::modelCounters();
    CHECK(counters.fileChecks == 0);
    CHECK(counters.loads == 0);
    CHECK(counters.runs == 0);
    CHECK(counters.heldBytes == held);
    PersonWorker idle;
    CHECK(idle.latest() == nullptr);
    CHECK(person::modelCounters().fileChecks == 0);
}

struct OverrideGuard {
    OverrideGuard(const fs::path& file, bool verify) { person::setModelFileForTesting(file, verify); }
    ~OverrideGuard() { person::clearModelFileForTesting(); }
};

void feed(PersonWorker& worker, const Rect& rect, int count, int interval) {
    for (int i = 0; i < count; ++i) {
        person::Picture picture = makePicture(rect);
        picture.id = static_cast<unsigned long long>(i + 1);
        picture.time = static_cast<double>(i) * 0.2;
        worker.submit(std::move(picture));
        std::this_thread::sleep_for(std::chrono::milliseconds(interval));
    }
}

void testWorkerWithModel() {
    const fs::path folder = tempFolder("worker");
    const fs::path file = folder / "bright.onnx";
    writeFile(file, brightnessModel());
    OverrideGuard guard(file, false);
    person::resetModelCounters();
    {
        PersonWorker worker;
        person::Settings settings;
        settings.mode = person::Mode::Model;
        settings.tier = person::Tier::Fast;
        settings.rate = 15;
        settings.softness = 0;
        settings.stability = 0;
        worker.configure(settings);
        const Rect rect;
        unsigned long long generation = 0;
        for (int i = 0; i < 10; ++i) {
            person::Picture picture = makePicture(rect);
            picture.id = static_cast<unsigned long long>(i + 1);
            picture.time = static_cast<double>(i) * 0.2;
            CHECK(worker.submit(std::move(picture)));
            CHECK(worker.waitForGeneration(++generation, 10000));
        }
        std::shared_ptr<const person::Result> result = worker.latest();
        CHECK(result != nullptr);
        if (result) {
            CHECK(result->method == "model");
            CHECK(result->state == person::State::Running);
            CHECK(result->tracks.size() == 1);
            CHECK(result->signals.present);
            CHECK(result->signals.count == 1);
            CHECK(result->signals.x > 0.45f && result->signals.x < 0.55f);
            CHECK(result->signals.y > 0.35f && result->signals.y < 0.65f);
            CHECK(result->foregroundPercent >= 20 && result->foregroundPercent <= 30);
            CHECK(result->note.empty());
        }
        const PersonStats stats = worker.stats();
        CHECK(stats.method == "model");
        CHECK(stats.provenance == "u2netp");
        CHECK(stats.completed == generation);
        CHECK(stats.failed == 0);
        CHECK(!stats.disabled);
        CHECK(stats.requestedTier == person::Tier::Fast);
        CHECK(worker.tier() == person::Tier::Balanced);
        CHECK(worker.rate() == person::kModelMaxRate);
        CHECK(std::fabs(stats.budgetMs - 1000.0 * person::kModelCpuShare / person::kModelMaxRate) < 1.0e-6);
        std::printf("worker with synthetic model: %llu analyses, last %.2f ms, rate %d, tier %d\n", stats.completed, stats.lastMs, worker.rate(), static_cast<int>(worker.tier()));
    }
    CHECK(person::modelCounters().loads == 1);
    CHECK(person::modelCounters().heldBytes == 0);
    fs::remove_all(folder);
}

void testWorkerSwitchesToDifferenceWhenTooSlow() {
    const fs::path folder = tempFolder("slow");
    const fs::path file = folder / "bright.onnx";
    writeFile(file, brightnessModel());
    OverrideGuard guard(file, false);
    person::setModelDelayForTesting(420.0);
    PersonWorker worker;
    person::Settings settings;
    settings.mode = person::Mode::Model;
    settings.rate = 15;
    worker.configure(settings);
    const Rect rect;
    const auto start = std::chrono::steady_clock::now();
    bool switched = false;
    unsigned long long counter = 0;
    while (std::chrono::steady_clock::now() - start < std::chrono::seconds(40)) {
        person::Picture picture = makePicture(rect);
        picture.id = ++counter;
        picture.time = static_cast<double>(counter) * 0.2;
        worker.submit(std::move(picture));
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        if (worker.stats().method == "difference-fallback") {
            switched = true;
            break;
        }
    }
    person::setModelDelayForTesting(0.0);
    CHECK(switched);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    PersonStats stats = worker.stats();
    CHECK(!stats.disabled);
    CHECK(stats.lowered > 0);
    CHECK(stats.failed == 0);
    std::shared_ptr<const person::Result> result = worker.latest();
    CHECK(result != nullptr);
    if (result) {
        CHECK(result->note == "the model is too slow for this computer, using the background difference");
    }
    bool running = false;
    for (int i = 0; i < 120 && !running; ++i) {
        person::Picture picture = makePicture(rect);
        picture.id = ++counter;
        picture.time = static_cast<double>(counter) * 0.2;
        worker.submit(std::move(picture));
        for (int wait = 0; wait < 400 && !worker.idle(); ++wait) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        result = worker.latest();
        running = result && result->state == person::State::Running;
    }
    CHECK(running);
    if (result) {
        CHECK(result->method == "difference-fallback");
        CHECK(result->note == "the model is too slow for this computer, using the background difference");
    }
    stats = worker.stats();
    CHECK(stats.method == "difference-fallback");
    CHECK(!stats.disabled);
    CHECK(worker.rate() > person::kModelMaxRate);
    std::printf("slow model: switched to the background difference after %.1f s, rate then %d\n", seconds, worker.rate());
    fs::remove_all(folder);
}

void testWorkerWithoutModelFile() {
    const fs::path folder = tempFolder("nofile");
    OverrideGuard guard(folder / "nothing.onnx", true);
    person::resetModelCounters();
    PersonWorker worker;
    person::Settings settings;
    settings.mode = person::Mode::Model;
    worker.configure(settings);
    const Rect rect;
    feed(worker, rect, 30, 10);
    for (int wait = 0; wait < 600 && !worker.idle(); ++wait) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::shared_ptr<const person::Result> result = worker.latest();
    CHECK(result != nullptr);
    if (result) {
        CHECK(result->method == "difference-fallback");
        CHECK(result->note == "the model file is missing, using the background difference");
    }
    CHECK(worker.stats().method == "difference-fallback");
    CHECK(person::modelCounters().runs == 0);
    CHECK(person::modelCounters().loads == 0);
    fs::remove_all(folder);
}

void testGovernorWithModelLimits() {
    person::Governor governor(person::Tier::Fine, 15);
    governor.setLimits(person::Tier::Balanced, person::kModelMaxRate, person::kModelCpuShare);
    CHECK(governor.tier() == person::Tier::Fine);
    CHECK(governor.rate() == person::kModelMaxRate);
    CHECK(std::fabs(governor.budgetMs() - 0.6 * 1000.0 / 5.0) < 1.0e-9);
    for (int i = 0; i < 6; ++i) {
        governor.record(500.0);
    }
    CHECK(governor.tier() == person::Tier::Balanced);
    for (int i = 0; i < 6; ++i) {
        governor.record(500.0);
    }
    CHECK(governor.tier() == person::Tier::Balanced);
    CHECK(governor.rate() == 2);
    for (int i = 0; i < 6; ++i) {
        governor.record(500.0);
    }
    CHECK(governor.rate() == 2);
    CHECK(governor.tier() == person::Tier::Balanced);
    CHECK(governor.disabled());

    person::Governor plain(person::Tier::Fast, 15);
    CHECK(plain.rate() == 15);
    CHECK(std::fabs(plain.budgetMs() - person::kCpuShare * 1000.0 / 15.0) < 1.0e-9);
    plain.setLimits(person::Tier::Balanced, person::kModelMaxRate, person::kModelCpuShare);
    CHECK(plain.tier() == person::Tier::Balanced);
    plain.setLimits(person::Tier::Fast, person::kMaxRate, person::kCpuShare);
    CHECK(plain.tier() == person::Tier::Fast);
    CHECK(plain.rate() == 15);

    person::Governor calm(person::Tier::Balanced, 15);
    calm.setLimits(person::Tier::Balanced, person::kModelMaxRate, person::kModelCpuShare);
    CHECK(calm.rate() == person::kModelMaxRate);
    for (int i = 0; i < 6; ++i) {
        calm.record(500.0);
    }
    CHECK(calm.rate() == 2);
    CHECK(!calm.disabled());
    int steps = 0;
    while (calm.rate() < person::kModelMaxRate && steps < 2000) {
        calm.record(10.0);
        ++steps;
    }
    CHECK(calm.rate() == person::kModelMaxRate);
    CHECK(calm.tier() == person::Tier::Balanced);
    CHECK(steps < 400);
}

void setEnvironment(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    if (value.empty()) {
        unsetenv(name);
    } else {
        setenv(name, value.c_str(), 1);
    }
#endif
}

void testModelInfo() {
    CHECK(person::modelInfo().id == "u2netp");
    CHECK(person::modelInfo().licence == "Apache-2.0");
    CHECK(person::modelInfo().sha256.size() == 64);
    CHECK(person::modelInfo().downloadUrl.rfind("https://", 0) == 0);
    CHECK(person::modelInfo().sizeBytes == 4574861ull);
    CHECK(person::modelFile().filename() == "u2netp.onnx");
    CHECK(person::modelFile().parent_path() == person::modelFolder());
    CHECK(person::modeFromName("model", person::Mode::Off) == person::Mode::Model);
    CHECK(std::string(person::modeName(person::Mode::Model)) == "model");
}

struct FakeFetch {
    int calls = 0;
    bool succeed = true;
    bool cancelled = false;
    Bytes content;
    std::string error;
    unsigned long long reportedMax = 0;
    std::string lastUrl;
    bool honourCancel = false;
    int delayMs = 0;

    ModelFetcher make() {
        return [this](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
            ++calls;
            reportedMax = maxBytes;
            lastUrl = url;
            if (!succeed) {
                result.error = error;
                result.cancelled = cancelled;
                return false;
            }
            const std::size_t half = content.size() / 2;
            std::ofstream out(destination, std::ios::binary);
            out.write(reinterpret_cast<const char*>(content.data()), static_cast<std::streamsize>(half));
            if (delayMs > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            }
            if (progress && !progress(half, content.size())) {
                out.close();
                std::error_code ec;
                fs::remove(destination, ec);
                result.cancelled = true;
                result.error = "Cancelled";
                return false;
            }
            out.write(reinterpret_cast<const char*>(content.data() + half), static_cast<std::streamsize>(content.size() - half));
            if (progress) {
                progress(content.size(), content.size());
            }
            result.bytes = content.size();
            result.status = 200;
            return true;
        };
    }
};

void testModelSetup() {
    const fs::path folder = tempFolder("setup");
    const fs::path target = folder / "models" / "person" / "u2netp.onnx";
    {
        FakeFetch fetch;
        PersonModelSetup setup(fetch.make(), target);
        CHECK(fetch.calls == 0);
        CHECK(!setup.running());
        CHECK(setup.state().stage == ModelSetupStage::Idle);
        CHECK(!fs::exists(target.parent_path()));
    }
    {
        FakeFetch fetch;
        fetch.content.assign(1000, 7);
        PersonModelSetup setup(fetch.make(), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(5000));
        CHECK(fetch.calls == 1);
        CHECK(fetch.lastUrl == person::modelInfo().downloadUrl);
        CHECK(fetch.reportedMax >= person::modelInfo().sizeBytes);
        CHECK(fetch.reportedMax <= person::modelInfo().sizeBytes + 2u * 1024u * 1024u);
        const ModelSetupState state = setup.state();
        CHECK(state.stage == ModelSetupStage::Failed);
        CHECK(state.message == "The downloaded file is not the expected one");
        CHECK(!fs::exists(target));
        CHECK(!fs::exists(fs::path(target.string() + ".part")));
    }
    {
        FakeFetch fetch;
        fetch.succeed = false;
        fetch.error = "Download failed: Could not resolve host";
        PersonModelSetup setup(fetch.make(), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(5000));
        const ModelSetupState state = setup.state();
        CHECK(state.stage == ModelSetupStage::Failed);
        CHECK(state.message == "The download failed");
        CHECK(state.detail == "Download failed: Could not resolve host");
        CHECK(!fs::exists(target));
    }
    {
        FakeFetch fetch;
        fetch.content.assign(100000, 3);
        fetch.delayMs = 300;
        PersonModelSetup setup(fetch.make(), target);
        CHECK(setup.start());
        CHECK(!setup.start());
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        setup.cancel();
        CHECK(setup.waitUntilFinished(5000));
        CHECK(setup.state().stage == ModelSetupStage::Cancelled);
        CHECK(!fs::exists(target));
        CHECK(!fs::exists(fs::path(target.string() + ".part")));
    }
    {
        FakeFetch fetch;
        fetch.succeed = false;
        fetch.cancelled = true;
        fetch.error = "Cancelled";
        PersonModelSetup setup(fetch.make(), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(5000));
        CHECK(setup.state().stage == ModelSetupStage::Cancelled);
    }
    {
        FakeFetch fetch;
        fetch.content.assign(1000, 9);
        {
            PersonModelSetup setup(fetch.make(), target);
            setup.start();
        }
        CHECK(!fs::exists(fs::path(target.string() + ".part")));
    }
    fs::remove_all(folder);
}

fs::path realModelPath() {
    const char* value = std::getenv("NYREXVJ_TEST_PERSON_MODEL");
    return value && *value ? fs::path(value) : fs::path();
}

Bytes readBytes(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void testSetupWithRealModelBytes(const fs::path& real) {
    const fs::path folder = tempFolder("setupreal");
    const fs::path target = folder / "models" / "person" / "u2netp.onnx";
    FakeFetch fetch;
    fetch.content = readBytes(real);
    PersonModelSetup setup(fetch.make(), target);
    CHECK(setup.start());
    CHECK(setup.waitUntilFinished(20000));
    const ModelSetupState state = setup.state();
    CHECK(state.stage == ModelSetupStage::Done);
    CHECK(state.received == fetch.content.size());
    CHECK(fs::exists(target));
    CHECK(!fs::exists(fs::path(target.string() + ".part")));
    std::string problem;
    CHECK(person::checkModelFile(target, problem) == person::ModelStatus::Ready);
    Bytes damaged = fetch.content;
    damaged[damaged.size() / 2] ^= 0x01;
    const fs::path other = folder / "damaged.onnx";
    writeFile(other, damaged);
    CHECK(person::checkModelFile(other, problem) == person::ModelStatus::Damaged);
    CHECK(!problem.empty());
    Bytes shorter(fetch.content.begin(), fetch.content.end() - 10);
    writeFile(other, shorter);
    CHECK(person::checkModelFile(other, problem) == person::ModelStatus::Damaged);
    CHECK(person::checkModelFile(folder / "nothing.onnx", problem) == person::ModelStatus::Missing);
    fs::remove_all(folder);
}

std::uint8_t sceneByte(int x, int y, int c, bool& inside) {
    const bool head = (x - 80) * (x - 80) * 81 + (y - 25) * (y - 25) * 121 < 121 * 81;
    const bool torso = std::abs(x - 80) * 5 < 100 + (y - 34) && y >= 34 && y < 76;
    inside = head || torso;
    if (head) {
        const int skin[3] = {217, 166, 140};
        return static_cast<std::uint8_t>(skin[c]);
    }
    if (torso) {
        const int shirt[3] = {38, 64, 153};
        return static_cast<std::uint8_t>(shirt[c]);
    }
    return static_cast<std::uint8_t>(70 + ((x * 7 + y * 13 + c * 29) % 48));
}

person::Picture realScene(std::vector<char>* inside = nullptr) {
    person::Picture picture;
    picture.width = kWidth;
    picture.height = kHeight;
    picture.rgb.resize(static_cast<std::size_t>(kWidth * kHeight * 3));
    if (inside) {
        inside->assign(static_cast<std::size_t>(kWidth * kHeight), 0);
    }
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            bool in = false;
            for (int c = 0; c < 3; ++c) {
                picture.rgb[static_cast<std::size_t>((y * kWidth + x) * 3 + c)] = sceneByte(x, y, c, in);
            }
            if (inside) {
                (*inside)[static_cast<std::size_t>(y * kWidth + x)] = in ? 1 : 0;
            }
        }
    }
    return picture;
}

onnx::Tensor preprocess(const person::Picture& picture) {
    onnx::Tensor tensor;
    const std::size_t count = static_cast<std::size_t>(picture.width * picture.height);
    tensor.shape = {1, 3, picture.height, picture.width};
    tensor.data.resize(count * 3u);
    std::uint8_t peak = 1;
    for (std::uint8_t v : picture.rgb) {
        peak = std::max(peak, v);
    }
    const float mean[3] = {0.485f, 0.456f, 0.406f};
    const float deviation[3] = {0.229f, 0.224f, 0.225f};
    for (int c = 0; c < 3; ++c) {
        for (std::size_t i = 0; i < count; ++i) {
            tensor.data[static_cast<std::size_t>(c) * count + i] = (static_cast<float>(picture.rgb[i * 3u + static_cast<std::size_t>(c)]) / static_cast<float>(peak) - mean[c]) / deviation[c];
        }
    }
    return tensor;
}

std::vector<double> percentiles(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    auto at = [&](double q) { return values[std::min(values.size() - 1, static_cast<std::size_t>(q * static_cast<double>(values.size())))]; };
    return {at(0.5), at(0.95), at(0.99), values.back()};
}

void testRealModel(const fs::path& real) {
    std::string problem;
    CHECK(person::checkModelFile(real, problem) == person::ModelStatus::Ready);
    const Bytes bytes = readBytes(real);
    CHECK(bytes.size() == person::modelInfo().sizeBytes);
    CHECK(sha256Hex(bytes) == person::modelInfo().sha256);
    std::string error;
    onnx::Limits limits;
    limits.maxLiveBytes = person::kModelMemoryLimit;
    auto model = onnx::Model::load(bytes.data(), bytes.size(), limits, error);
    CHECK(model != nullptr);
    if (!model) {
        std::fprintf(stderr, "real model: %s\n", error.c_str());
        return;
    }
    CHECK(model->outputCount() == 7);
    CHECK(model->parameterBytes() > 4000000u && model->parameterBytes() < 5000000u);

    std::vector<char> inside;
    const person::Picture scene = realScene(&inside);
    const onnx::Tensor input = preprocess(scene);
    onnx::Tensor output;
    CHECK(runModel(*model, input, output, error, onnx::Kernel::Generic));
    onnx::Tensor fast;
    CHECK(runModel(*model, input, fast, error, onnx::Kernel::Auto));
    CHECK(maxDifference(output.data, fast.data) < 1.0e-3);
    CHECK(output.shape == (std::vector<std::int64_t>{1, 1, kHeight, kWidth}));

    const struct {
        int x;
        int y;
        float expected;
    } samples[] = {
        {80, 25, 0.9805684f}, {80, 50, 0.9329049f}, {60, 50, 0.8883951f}, {100, 50, 0.7683114f},
        {10, 10, 0.0000459f}, {150, 80, 0.0000284f}, {80, 70, 0.8917755f}, {80, 5, 0.0000235f},
        {55, 45, 0.0012063f}, {105, 45, 0.0016319f}, {80, 40, 0.8641293f}, {40, 80, 0.0000521f},
    };
    double worst = 0.0;
    for (const auto& sample : samples) {
        const float value = fast.data[static_cast<std::size_t>(sample.y * kWidth + sample.x)];
        worst = std::max(worst, static_cast<double>(std::fabs(value - sample.expected)));
    }
    CHECK(worst < 2.0e-3);
    double sum = 0.0;
    int above = 0;
    for (float v : fast.data) {
        sum += v;
        above += v > 0.5f ? 1 : 0;
    }
    CHECK(std::fabs(sum / static_cast<double>(fast.data.size()) - 0.1358027) < 2.0e-4);
    CHECK(std::abs(above - 2219) <= 3);
    std::printf("real model against the reference runtime: largest difference at the sample points %.2e, mean %.5f (reference %.5f), %d pixels above 0.5 (reference %d)\n", worst, sum / static_cast<double>(fast.data.size()), 0.1358027, above, 2219);

    auto backend = person::makeModelBackend(person::makeBackend(person::Mode::Difference), real, true);
    person::Params params;
    std::vector<std::uint8_t> score;
    CHECK(backend->segment(scene, params, score, problem));
    long long both = 0;
    long long either = 0;
    long long outside = 0;
    for (std::size_t i = 0; i < score.size(); ++i) {
        const bool found = score[i] >= 128;
        const bool truth = inside[i] != 0;
        both += found && truth ? 1 : 0;
        either += found || truth ? 1 : 0;
        outside += found && !truth ? 1 : 0;
    }
    const double iou = static_cast<double>(both) / static_cast<double>(either);
    const double falsePercent = 100.0 * static_cast<double>(outside) / static_cast<double>(score.size());
    CHECK(iou > 0.75);
    CHECK(falsePercent < 3.0);
    std::printf("mask quality on the computer made scene: overlap with the true silhouette %.3f, false foreground %.2f percent of the picture\n", iou, falsePercent);

    person::Picture empty = scene;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            for (int c = 0; c < 3; ++c) {
                empty.rgb[static_cast<std::size_t>((y * kWidth + x) * 3 + c)] = static_cast<std::uint8_t>(70 + ((x * 7 + y * 13 + c * 29) % 48));
            }
        }
    }
    CHECK(backend->segment(empty, params, score, problem));
    long long wrong = 0;
    for (std::uint8_t v : score) {
        wrong += v >= 128 ? 1 : 0;
    }
    CHECK(wrong * 1000 < static_cast<long long>(score.size()));
    std::printf("empty scene: %lld pixels found of %zu\n", wrong, score.size());

    for (const std::pair<int, int>& size : {std::pair<int, int>{160, 90}, {256, 144}, {160, 284}}) {
        person::Picture picture;
        picture.width = size.first;
        picture.height = size.second;
        picture.rgb.resize(static_cast<std::size_t>(size.first * size.second * 3));
        for (int y = 0; y < size.second; ++y) {
            for (int x = 0; x < size.first; ++x) {
                for (int c = 0; c < 3; ++c) {
                    bool in = false;
                    picture.rgb[static_cast<std::size_t>((y * size.first + x) * 3 + c)] = sceneByte(x * kWidth / size.first, y * kHeight / size.second, c, in);
                }
            }
        }
        const onnx::Tensor tensor = preprocess(picture);
        std::vector<double> times;
        std::size_t peak = 0;
        for (int run = 0; run < 25; ++run) {
            onnx::RunStats stats;
            onnx::Tensor out;
            onnx::setKernel(onnx::Kernel::Auto);
            CHECK(model->run(tensor, 0, out, stats, error));
            times.push_back(stats.milliseconds);
            peak = std::max(peak, stats.peakBytes);
        }
        const std::vector<double> p = percentiles(std::vector<double>(times.begin() + 3, times.end()));
        CHECK(peak < person::kModelMemoryLimit);
        std::printf("inference %dx%d (%s): median %.1f ms, p95 %.1f ms, p99 %.1f ms, max %.1f ms, working memory %.1f MB\n", size.first, size.second, onnx::kernelName(onnx::activeKernel()), p[0], p[1], p[2], p[3], static_cast<double>(peak) / 1048576.0);
    }
}

void testRealModelWorker(const fs::path& real) {
    const fs::path folder = tempFolder("realworker");
    fs::create_directories(folder / "models" / "person");
    fs::copy_file(real, folder / "models" / "person" / "u2netp.onnx");
    setEnvironment("NYREXVJ_DATA_DIR", folder.string());
    person::resetModelCounters();
    {
        PersonWorker worker;
        person::Settings settings;
        settings.mode = person::Mode::Model;
        settings.tier = person::Tier::Balanced;
        settings.rate = 15;
        settings.softness = 0;
        settings.stability = 0;
        worker.configure(settings);
        const person::Picture scene = realScene();
        std::vector<double> latency;
        for (int i = 0; i < 8; ++i) {
            person::Picture picture = scene;
            picture.id = static_cast<unsigned long long>(i + 1);
            picture.time = static_cast<double>(i) * 0.25;
            const auto begin = std::chrono::steady_clock::now();
            worker.submit(std::move(picture));
            worker.waitForGeneration(static_cast<unsigned long long>(i + 1), 20000);
            latency.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
        }
        std::shared_ptr<const person::Result> result = worker.latest();
        CHECK(result != nullptr);
        if (result) {
            CHECK(result->method == "model");
            CHECK(result->state == person::State::Running);
            CHECK(result->tracks.size() == 1);
            CHECK(result->signals.present);
            CHECK(result->signals.x > 0.4f && result->signals.x < 0.6f);
            const std::vector<double> p = percentiles(std::vector<double>(latency.begin() + 1, latency.end()));
            std::printf("worker with the real model: picture to result median %.1f ms, p95 %.1f ms, max %.1f ms, person at x %.2f y %.2f, tier %d, rate %d\n", p[0], p[1], p[3], result->signals.x, result->signals.y, static_cast<int>(worker.tier()), worker.rate());
        }
        CHECK(worker.stats().method == "model");
        CHECK(person::modelCounters().heldBytes > 0);
        std::printf("held by the model: %.1f MB\n", static_cast<double>(person::modelCounters().heldBytes) / 1048576.0);
    }
    CHECK(person::modelCounters().heldBytes == 0);
    setEnvironment("NYREXVJ_DATA_DIR", "");
    fs::remove_all(folder);
}

}

void testDepthOperators() {
    Lcg rng;
    std::string error;
    {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        const std::vector<float> w = randomValues(rng, 3 * 9);
        const std::vector<float> bias = randomValues(rng, 3);
        b.constant("w", {3, 1, 3, 3}, w);
        b.constant("b", {3}, bias);
        b.node("Conv", {"x", "w", "b"}, {"y"}, {attrInt("group", 3), attrInts("pads", {1, 1, 1, 1}), attrInts("strides", {2, 2})});
        auto model = loadModel(b.build(), error);
        CHECK(model != nullptr);
        if (model) {
            const std::vector<float> x = randomValues(rng, 3 * 5 * 6, 2.0f);
            onnx::Tensor input;
            input.shape = {1, 3, 5, 6};
            input.data = x;
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            CHECK(output.shape == (std::vector<std::int64_t>{1, 3, 3, 3}));
            std::vector<float> expected;
            for (int c = 0; c < 3; ++c) {
                for (int oy = 0; oy < 3; ++oy) {
                    for (int ox = 0; ox < 3; ++ox) {
                        float sum = bias[static_cast<std::size_t>(c)];
                        for (int ky = 0; ky < 3; ++ky) {
                            for (int kx = 0; kx < 3; ++kx) {
                                const int y = oy * 2 - 1 + ky;
                                const int xx = ox * 2 - 1 + kx;
                                if (y >= 0 && y < 5 && xx >= 0 && xx < 6) {
                                    sum += x[static_cast<std::size_t>((c * 5 + y) * 6 + xx)] * w[static_cast<std::size_t>(c * 9 + ky * 3 + kx)];
                                }
                            }
                        }
                        expected.push_back(sum);
                    }
                }
            }
            CHECK(maxDifference(output.data, expected) < 1e-5);
        }
    }
    {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        b.constant("scale", {2}, {2.0f, 0.5f});
        b.constant("shift", {2}, {1.0f, -1.0f});
        b.constant("mean", {2}, {0.5f, 2.0f});
        b.constant("var", {2}, {4.0f, 1.0f});
        b.node("BatchNormalization", {"x", "scale", "shift", "mean", "var"}, {"bn"}, {attrFloat("epsilon", 0.0f)});
        b.node("Clip", {"bn"}, {"y"}, {attrFloat("min", 0.0f), attrFloat("max", 2.0f)});
        auto model = loadModel(b.build(10), error);
        CHECK(model != nullptr);
        if (model) {
            onnx::Tensor input;
            input.shape = {1, 2, 1, 3};
            input.data = {0.5f, 2.5f, -10.0f, 2.0f, 4.0f, 10.0f};
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            const std::vector<float> expected = {1.0f, 2.0f, 0.0f, 0.0f, 0.0f, 2.0f};
            CHECK(maxDifference(output.data, expected) < 1e-6);
        }
    }
    {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        b.node("Pad", {"x"}, {"y"}, {attrText("mode", "constant"), attrInts("pads", {0, 0, 1, 0, 0, 0, 0, 2}), attrFloat("value", 9.0f)});
        auto model = loadModel(b.build(10), error);
        CHECK(model != nullptr);
        if (model) {
            onnx::Tensor input;
            input.shape = {1, 1, 2, 2};
            input.data = {1.0f, 2.0f, 3.0f, 4.0f};
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            CHECK(output.shape == (std::vector<std::int64_t>{1, 1, 3, 4}));
            const std::vector<float> expected = {9, 9, 9, 9, 1, 2, 9, 9, 3, 4, 9, 9};
            CHECK(maxDifference(output.data, expected) == 0.0);
        }
        Builder reflect;
        reflect.inputs = {"x"};
        reflect.outputs = {"y"};
        reflect.node("Pad", {"x"}, {"y"}, {attrText("mode", "reflect"), attrInts("pads", {0, 0, 1, 1, 0, 0, 1, 1})});
        CHECK(loadModel(reflect.build(10), error) == nullptr);
        Builder channels;
        channels.inputs = {"x"};
        channels.outputs = {"y"};
        channels.node("Pad", {"x"}, {"y"}, {attrInts("pads", {0, 1, 0, 0, 0, 0, 0, 0})});
        CHECK(loadModel(channels.build(10), error) == nullptr);
    }
    {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        b.constant("mean", {1, 2, 1, 1}, {1.0f, 2.0f});
        b.constant("std", {1, 2, 1, 1}, {2.0f, 4.0f});
        b.node("Sub", {"x", "mean"}, {"centered"});
        b.node("Div", {"centered", "std"}, {"scaled"});
        b.node("Squeeze", {"scaled"}, {"y"}, {attrInts("axes", {0})});
        auto model = loadModel(b.build(10), error);
        CHECK(model != nullptr);
        if (model) {
            onnx::Tensor input;
            input.shape = {1, 2, 1, 2};
            input.data = {3.0f, 5.0f, 6.0f, 10.0f};
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            CHECK(output.shape == (std::vector<std::int64_t>{2, 1, 2}));
            const std::vector<float> expected = {1.0f, 2.0f, 1.0f, 2.0f};
            CHECK(maxDifference(output.data, expected) < 1e-6);
        }
    }
    {
        Builder b;
        b.inputs = {"x"};
        b.outputs = {"y"};
        b.constant("scales", {4}, {1.0f, 1.0f, 2.0f, 2.0f});
        b.node("Resize", {"x", "scales"}, {"y"}, {attrText("mode", "linear")});
        auto model = loadModel(b.build(10), error);
        CHECK(model != nullptr);
        if (model) {
            onnx::Tensor input;
            input.shape = {1, 1, 2, 2};
            input.data = {0.0f, 4.0f, 8.0f, 12.0f};
            onnx::Tensor output;
            CHECK(runModel(*model, input, output, error, onnx::Kernel::Auto));
            CHECK(output.shape == (std::vector<std::int64_t>{1, 1, 4, 4}));
            const std::vector<float> expected = {0, 2, 4, 4, 4, 6, 8, 8, 8, 10, 12, 12, 8, 10, 12, 12};
            CHECK(maxDifference(output.data, expected) < 1e-5);
        }
    }
}

int main() {
    testKernelDispatch();
    testConvolution();
    testMaxPool();
    testResize();
    testShapeArithmeticAndSizes();
    testGatherUnsqueezeConcatAddActivations();
    testRefusals();
    testDepthOperators();
    testRunRefusals();
    testDamagedFilesNeverCrash();
    testNothingRunsWhileOff();
    testModelBackendWithSyntheticNetwork();
    testModelBackendFallbacks();
    testWorkerWithModel();
    testWorkerWithoutModelFile();
    testGovernorWithModelLimits();
    testModelInfo();
    testModelSetup();
    testWorkerSwitchesToDifferenceWhenTooSlow();
    const fs::path real = realModelPath();
    if (!real.empty() && fs::exists(real)) {
        testSetupWithRealModelBytes(real);
        testRealModel(real);
        testRealModelWorker(real);
    } else {
        std::printf("tests with the real model skipped: set NYREXVJ_TEST_PERSON_MODEL to the downloaded u2netp.onnx\n");
    }
    return testing::finish();
}
