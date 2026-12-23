#pragma once

#include "core/graph_workspace.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

enum class PortType : int {
    Float = 1,
    Vec2 = 2,
    Vec3 = 3,
    Vec4 = 4
};

constexpr size_t kMaxGraphNodes = 96;
constexpr size_t kMaxGraphLinks = 256;
constexpr int kGraphControls = 16;
constexpr size_t kMaxNodeCode = 8192;
constexpr int kMaxTextureReads = 64;
constexpr unsigned long long kMaxGraphFileBytes = 256ull * 1024ull;
constexpr size_t kMaxNodeEffects = 64;
constexpr size_t kMaxGraphLabel = 24;
constexpr int kGraphVersion = 2;
constexpr int kMaxGroupDepth = 4;
constexpr size_t kMaxSubgraphs = 16;
constexpr size_t kMaxFlatNodes = 384;
constexpr size_t kMaxFlatLinks = 1024;
constexpr size_t kMaxGroupPorts = 8;
constexpr float kNodeWidth = 176.0f;
constexpr float kNodeTitleHeight = 24.0f;
constexpr float kNodeRowHeight = 20.0f;
constexpr float kNodePadding = 6.0f;
constexpr float kNodeGap = 56.0f;

const char* portTypeName(PortType type);
const char* portTypeGlsl(PortType type);
int portComponents(PortType type);
bool portTypesConnect(PortType from, PortType to);

struct PortSpec {
    const char* name = "";
    PortType type = PortType::Float;
    bool generic = false;
    const char* expression = nullptr;
    float value = 0.0f;
    float minimum = -16.0f;
    float maximum = 16.0f;
};

struct ConstSpec {
    const char* name = "";
    float value = 0.0f;
    float minimum = 0.0f;
    float maximum = 1.0f;
    bool integer = false;
    const char* choices = nullptr;
};

struct NodeSpec {
    const char* id = "";
    const char* title = "";
    const char* category = "";
    std::vector<PortSpec> inputs;
    std::vector<PortSpec> outputs;
    std::vector<ConstSpec> consts;
    const char* code = "";
    const char* helpers = "";
    int reads = 0;
    int readsConst = -1;
    bool usesPrevious = false;
    bool usesMacros = false;
    bool isOutput = false;
    int scope = 0;
    bool memory = false;
    const char* step = "";

    size_t valueCount() const { return inputs.size() + consts.size(); }
};

const std::vector<NodeSpec>& nodeCatalogue();
const NodeSpec* findNodeSpec(const std::string& id);
const char* nodeHelperSource(const std::string& name);
const std::vector<std::string>& nodeHelperOrder();
std::vector<std::string> nodeCategories();
const char* nodeDescription(const std::string& id);

struct GraphNode {
    int id = 0;
    std::string type;
    float x = 0.0f;
    float y = 0.0f;
    std::vector<float> values;
    std::string label;
    std::string ref;
    std::uint8_t color = 0;
    std::string code;
    std::string font;
    bool bypass = false;
    bool operator==(const GraphNode&) const = default;
};

struct GraphLink {
    int fromNode = 0;
    int fromPort = 0;
    int toNode = 0;
    int toPort = 0;
    bool operator==(const GraphLink&) const = default;
};

enum class GraphControlKind { Slider = 0, Switch = 1, Trigger = 2 };
constexpr int kControlUnitCount = 5;

struct GraphControl {
    std::string label;
    float value = 0.5f;
    GraphControlKind kind = GraphControlKind::Slider;
    int unit = 0;
    float low = 0.0f;
    float high = 1.0f;
    std::string group{};
    bool operator==(const GraphControl&) const = default;
};

const char* controlUnitSuffix(int unit);
std::string formatControlValue(const GraphControl& control, float normalized);

enum class GraphMode { Effect = 0, Transition = 1, Source = 2, Mixer = 3 };

struct GraphDocument {
    std::string name;
    std::array<GraphControl, kGraphControls> controls;
    std::vector<GraphNode> nodes;
    std::vector<GraphLink> links;
    int nextId = 1;
    GraphMode mode = GraphMode::Effect;
    size_t linkLimit = kMaxGraphLinks;
    std::vector<GraphComment> comments;
    std::vector<GraphDocument> subgraphs;
    std::string author;
    std::string credits;
    std::string license;
    bool locked = false;

    bool operator==(const GraphDocument&) const = default;

    const GraphNode* find(int id) const;
    GraphNode* find(int id);
    int addNode(const std::string& type, float x, float y);
    bool removeNode(int id);
    std::string connect(int fromNode, int fromPort, int toNode, int toPort);
    bool disconnect(int toNode, int toPort);
    const GraphLink* linkInto(int toNode, int toPort) const;
    const GraphDocument* findSubgraph(const std::string& name) const;
    GraphDocument* findSubgraph(const std::string& name);
    bool reaches(int fromNode, int toNode) const;
    float value(int nodeId, size_t index) const;
    void setValue(int nodeId, size_t index, float value);
};

struct CodeInput {
    std::string name;
    std::string label;
    float minimum = 0.0f;
    float maximum = 1.0f;
    float value = 0.5f;
};

constexpr size_t kMaxCodeInputs = 4;

std::vector<CodeInput> codeHeaderInputs(const std::string& code, std::string& error);
std::string stripCodeHeader(const std::string& code);
bool codeUsesIsfNames(const std::string& code);
std::string isfCodeText(const std::string& code);
bool nodeScopeAllowed(const NodeSpec& spec, GraphMode mode);
const char* graphModeName(GraphMode mode);

float clampNodeValue(const NodeSpec& spec, size_t index, float value);
void fillNodeValues(const NodeSpec& spec, std::vector<float>& values);

GraphDocument newGraph(const std::string& name);
int nodeCost(const NodeSpec& spec, const GraphNode& node);
PortType outputPortType(const GraphDocument& graph, int nodeId, int port);
int pictureOutputPort(const NodeSpec& spec);
GraphDocument newTransitionGraph(const std::string& name);
GraphDocument newSourceGraph(const std::string& name);
GraphDocument newMixerGraph(const std::string& name);
int nodeRowCount(const NodeSpec& spec);
float nodeHeight(const NodeSpec& spec);
void arrangeGraph(GraphDocument& graph);

bool isBoundaryInType(const std::string& type);
bool isBoundaryOutType(const std::string& type);
bool isGroupType(const std::string& type);
PortType boundaryPortType(const std::string& type);

struct GroupPort {
    int node = 0;
    std::string name;
    PortType type = PortType::Float;
    float value = 0.0f;
};

struct GroupInterface {
    std::vector<GroupPort> inputs;
    std::vector<GroupPort> outputs;
};

GroupInterface groupInterface(const GraphDocument& body);
std::vector<float> groupInputValues(const GraphDocument& body);
std::string groupTypeFor(const GraphDocument& body);
bool groupSpecsFull();
int refreshGroupNodes(GraphDocument& graph);
int refreshAllGroupNodes(GraphDocument& graph);
int pruneSubgraphs(GraphDocument& graph);
bool hasGroupNodes(const GraphDocument& graph);

std::string addSubgraph(GraphDocument& graph, const GraphDocument& body, std::string& storedName);
std::string makeGroupNode(GraphDocument& target, const GraphDocument& body, float x, float y, int& nodeId);
std::string addGroupNode(GraphDocument& graph, const std::string& subgraph, float x, float y, int& nodeId);
std::string groupSelection(GraphDocument& graph, const std::vector<int>& nodes, const std::string& name, int& groupNode);
std::string uniqueSubgraphName(const GraphDocument& graph, const std::string& wanted);

struct FlatGraph {
    GraphDocument graph;
    std::map<int, int> origin;
    std::map<int, std::vector<int>> place;
    std::map<int, std::string> bodyOf;
    std::map<std::pair<int, int>, std::pair<int, int>> outputOf;
    std::string error;
    int errorNode = -1;
};

FlatGraph flattenGraph(const GraphDocument& graph);
int graphFileVersion(const GraphDocument& graph);

std::string graphToJson(const GraphDocument& graph);
bool graphFromJson(const std::string& text, GraphDocument& graph, std::string& error);

std::string graphFileName(const std::string& stem);
std::string transitionGraphFileName(const std::string& stem);
bool isGraphFileName(const std::string& name);
bool isTransitionGraphFileName(const std::string& name);
std::string graphFileNameFor(const std::string& stem, GraphMode mode);
bool graphFileModeOf(const std::string& name, GraphMode& mode);
const char* graphFileExtension(GraphMode mode);
std::string graphEffectName(const std::string& stem);
bool graphStemFromEffectName(const std::string& name, std::string& stem);
std::string graphDirectory();

struct ExampleGraph {
    const char* name;
    GraphDocument (*build)();
    GraphMode mode = GraphMode::Effect;
    const char* about = "";
};

const std::vector<ExampleGraph>& exampleGraphs();
std::vector<GraphDocument> catalogueGraphs(const NodeSpec& spec);

}
