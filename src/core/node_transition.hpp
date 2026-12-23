#pragma once

#include "core/node_compile.hpp"
#include "core/node_graph.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

struct CompiledTransition {
    bool ok = false;
    std::string source;
    std::vector<GraphError> errors;
    std::vector<int> usedNodes;
    int controls = 0;
    unsigned long long hash = 0;

    std::string firstError() const;
};

std::string transitionMarkerLine(const std::string& stem);
bool isGeneratedTransition(const std::string& text, const std::string& stem);
CompiledTransition compileTransitionGraph(const GraphDocument& graph, const std::string& stem);
std::string transitionShaderFileName(const std::string& stem);
bool saveTransitionShader(const std::filesystem::path& folder, const std::string& stem, const std::string& source, std::string& error);
bool removeTransitionShader(const std::filesystem::path& folder, const std::string& stem);
std::string sourceMarkerLine(const std::string& stem);
bool isGeneratedSource(const std::string& text, const std::string& stem);
bool saveSourceShader(const std::filesystem::path& folder, const std::string& stem, const std::string& shaderFile, std::string& error);
bool removeSourceShader(const std::filesystem::path& folder, const std::string& stem);
bool saveGraphShader(const std::filesystem::path& folder, const std::string& stem, const GraphDocument& graph, std::string& error);

}
