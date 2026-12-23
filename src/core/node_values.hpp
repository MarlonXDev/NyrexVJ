#pragma once

#include "audio/audio_features.hpp"
#include "core/node_graph.hpp"
#include "core/node_inputs.hpp"

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

struct NodeValue {
    int components = 0;
    std::array<float, 4> v{};

    bool known() const { return components > 0; }
};

struct NodeValueInput {
    double time = 0.0;
    double beat = 0.0;
    float delta = 1.0f / 60.0f;
    const AudioFeatures* audio = nullptr;
    float flux = 0.0f;
    float progress = 0.5f;
    float opacity = 1.0f;
    std::array<float, kGraphControls> controls{};
    NodeSignalSource* signals = nullptr;
};

class NodeValues {
public:
    void prepare(const GraphDocument& root, const std::string& body);
    void step(const NodeValueInput& input);
    void forget();
    const NodeValue* output(int node, int port) const;

private:
    struct Item {
        int id = 0;
        int op = 0;
        PortType generic = PortType::Float;
        std::vector<std::pair<int, int>> sources;
        std::vector<float> values;
        size_t inputCount = 0;
        size_t outputCount = 0;
        bool fixed = false;
        bool bypass = false;
        NodeSignal signal;
        std::vector<char> expression;
        std::vector<NodeValue> results;
    };

    void run(Item& item, const NodeValueInput& input);
    NodeValue read(const Item& item, size_t port, int components) const;

    std::vector<Item> items_;
    std::map<int, size_t> index_;
    std::map<int, std::array<float, 4>> memory_;
    std::map<std::pair<int, int>, std::pair<int, int>> shown_;
};

std::string formatNodeValue(const NodeValue& value);

}
