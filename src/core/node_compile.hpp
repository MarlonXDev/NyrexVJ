#pragma once

#include "core/node_graph.hpp"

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

    std::string errorFor(int node) const;
    std::string firstError() const;
};

struct CompileOptions {
    size_t limit = kMaxGraphNodes;
    bool passes = false;
    const GraphDocument* table = nullptr;
    int depth = 0;
};

CompiledGraph compileGraph(const GraphDocument& graph);
CompiledGraph compileGraphWith(const GraphDocument& graph, const CompileOptions& options);
CompiledGraph compileGraphFile(const GraphDocument& graph);
bool graphUsesPasses(const GraphDocument& graph);
const char* nodeFilePrelude();
unsigned long long hashText(const std::string& text);
std::string formatShaderFloat(float value);

}
