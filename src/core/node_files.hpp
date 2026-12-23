#pragma once

#include "core/node_graph.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

struct GraphFileInfo {
    std::string stem;
    std::filesystem::path path;
    unsigned long long bytes = 0;
    long long stamp = 0;
    bool transition = false;
    GraphMode mode = GraphMode::Effect;
};

std::filesystem::path graphsFolder();
std::string sanitizeGraphName(const std::string& name);
std::vector<GraphFileInfo> scanGraphFiles(const std::filesystem::path& folder, bool includeTransitions = false);
std::filesystem::path graphPath(const std::filesystem::path& folder, const std::string& name, GraphMode mode = GraphMode::Effect);
std::filesystem::path findGraphPath(const std::filesystem::path& folder, const std::string& name);
bool graphExists(const std::filesystem::path& folder, const std::string& name);
std::string uniqueGraphName(const std::filesystem::path& folder, const std::string& wanted);
bool readGraphFile(const std::filesystem::path& file, GraphDocument& graph, std::string& error);
bool saveGraph(const std::filesystem::path& folder, const std::string& name, const GraphDocument& graph, std::string& error);
bool deleteGraph(const std::filesystem::path& folder, const std::string& name, std::string& error);
std::string graphFilesFolder(const std::string& name);
std::filesystem::path pictureBeside(const std::filesystem::path& folder, const std::string& picture);
int keepGraphFiles(GraphDocument& graph, const std::filesystem::path& folder, const std::string& name, const std::filesystem::path& luts);
bool exportGraph(const std::filesystem::path& folder, const std::string& name, const std::filesystem::path& destination, std::string& error, const std::filesystem::path& luts = {});
bool importGraph(const std::filesystem::path& folder, const std::filesystem::path& source, std::string& importedName, std::string& error, const std::filesystem::path& luts = {});
int writeExampleGraphs(const std::filesystem::path& folder, const std::filesystem::path& shaders = {});

}
