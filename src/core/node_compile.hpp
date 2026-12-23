#pragma once

#include "core/node_graph.hpp"
#include "core/node_inputs.hpp"

#include <string>
#include <vector>

namespace nvj {

struct GraphError {
    int node = -1;
    std::string message;
};

struct CompiledGraph {
    bool ok = false;
    std::string glsl;
    std::vector<GraphError> errors;
    std::vector<int> usedNodes;
    bool usesPrevious = false;
    bool usesMacros = false;
    int textureReads = 0;
    unsigned long long hash = 0;
    std::vector<std::string> helperNames;
    std::string functions;
    std::string effectBody;
    std::string shaderFile;
    int passCount = 0;
    NodeInputs inputs;
    PortType shown = PortType::Vec4;

    std::string errorFor(int node) const;
    std::string firstError() const;
};

constexpr size_t kMaxCollectionNodes = 4096;

struct CompileOptions {
    size_t limit = kMaxGraphNodes;
    bool passes = false;
    const GraphDocument* table = nullptr;
    int depth = 0;
    NodeInputs* inputs = nullptr;
    std::vector<int>* memory = nullptr;
    bool step = false;
    size_t* copies = nullptr;
};

struct MonitorPlace {
    std::vector<int> path;
    std::string body;
    int node = -1;
    int port = -1;

    bool operator==(const MonitorPlace&) const = default;
};

CompiledGraph compileGraph(const GraphDocument& graph);
CompiledGraph compileGraphWith(const GraphDocument& graph, const CompileOptions& options);
CompiledGraph compileGraphFile(const GraphDocument& graph);
CompiledGraph compileMonitorFile(const GraphDocument& graph, const MonitorPlace& place);
bool graphUsesPasses(const GraphDocument& graph);
bool isPassNode(const std::string& type);
const char* nodeFilePrelude();
const char* nodePersonHelper();
unsigned long long hashText(const std::string& text);
std::string formatShaderFloat(float value);

}
