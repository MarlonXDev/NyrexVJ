#pragma once

#include "core/onnx_lite_kernels.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj::onnx {

struct Limits {
    std::size_t maxFileBytes = 64u * 1024u * 1024u;
    std::size_t maxLiveBytes = 192u * 1024u * 1024u;
    std::size_t maxTensorElements = 32u * 1024u * 1024u;
    int maxNodes = 8192;
};

struct Tensor {
    std::vector<std::int64_t> shape;
    std::vector<float> data;
};

struct RunStats {
    double milliseconds = 0.0;
    std::size_t peakBytes = 0;
    int nodesRun = 0;
    int nodesSkipped = 0;
    Kernel kernel = Kernel::Generic;
};

class Model {
public:
    ~Model();
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    static std::unique_ptr<Model> load(const std::uint8_t* data, std::size_t size, const Limits& limits, std::string& error);

    int outputCount() const;
    std::size_t nodeCount() const;
    std::size_t parameterBytes() const;
    bool run(const Tensor& input, int outputIndex, Tensor& output, RunStats& stats, std::string& error) const;

private:
    struct Impl;
    explicit Model(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}
