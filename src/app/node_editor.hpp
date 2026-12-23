#pragma once

#include "core/graph_workspace.hpp"
#include "core/node_compile.hpp"
#include "core/node_graph.hpp"
#include "core/node_values.hpp"

#include <imgui.h>

#include <string>
#include <vector>

namespace nvj {

constexpr float kNodeZoomMin = 0.2f;
constexpr float kNodeZoomMax = 3.0f;

struct NodeEditorState {
    int monitorNode = -1;
    int monitorPort = -1;
    int codeNode = -1;
    std::string codeBuffer;
    bool monitorOpen = false;
    unsigned long long monitorHash = 0;
    int monitorEffect = -1;
    GraphDocument monitorFor;
    MonitorPlace monitorPlace;
    PortType monitorType = PortType::Vec4;
    double monitorBuilt = -1.0e9;
    bool monitorOk = false;
    std::string monitorNote;
    float monitorProgress = 0.5f;
    ImVec2 monitorProbe{0.5f, 0.5f};
    int sampleNode = -1;
    int samplePort = -1;
    NodeValue sample;
    bool showValues = true;
    NodeValues live;
    GraphDocument liveFor;
    std::string liveBody;
    bool liveReady = false;
    GraphNode copied;
    bool hasCopied = false;
    bool examplesOpen = false;
    std::vector<std::string> fonts;
    double fontsAt = -1.0e9;
    std::vector<std::string> cubes;
    double cubesAt = -1.0e9;
    bool hasGraph = false;
    std::string stem;
    GraphDocument graph;
    GraphDocument committed;
    GraphDocument saved;
    GraphDocument compiledFor;
    CompiledGraph compiled;
    bool compiledValid = false;
    std::vector<GraphDocument> undo;
    std::vector<GraphDocument> redo;
    double saveTimer = 0.0;
    std::string syncName;
    std::string status;
    double statusUntil = 0.0;

    ImVec2 pan{24.0f, 24.0f};
    float zoom = 1.0f;
    ImVec2 canvasSize{0.0f, 0.0f};
    ImVec2 canvasOrigin{0.0f, 0.0f};
    std::vector<int> order;
    int selected = -1;

    int dragNode = -1;
    ImVec2 dragGrab{0.0f, 0.0f};
    bool panning = false;
    ImVec2 panGrab{0.0f, 0.0f};

    bool linking = false;
    bool linkFromOutput = true;
    int linkNode = -1;
    int linkPort = -1;
    bool linkMoved = false;
    bool linkRestore = false;
    GraphLink linkOld;
    ImVec2 linkStart{0.0f, 0.0f};

    int valueNode = -1;
    int valueIndex = -1;
    float valueAccum = 0.0f;
    float valueMouse = 0.0f;
    float valueWidth = 100.0f;

    int editNode = -1;
    int editIndex = -1;
    char editText[64] = {};
    bool editBad = false;
    int choiceNode = -1;
    int choiceIndex = -1;
    int menuNode = -1;

    bool openAddMenu = false;
    bool openNodeMenu = false;
    bool openTypedValue = false;
    bool openChoiceMenu = false;
    bool openDeleteConfirm = false;
    ImVec2 menuCanvas{0.0f, 0.0f};
    int menuLinkNode = -1;
    int menuLinkPort = -1;
    bool menuLinkFromOutput = true;
    bool menuEverything = false;
    char search[64] = {};

    std::vector<int> picked;
    std::vector<int> pickedComments;
    bool boxing = false;
    ImVec2 boxStart{0.0f, 0.0f};
    std::vector<std::pair<int, ImVec2>> dragOrigins;
    std::vector<std::pair<int, ImVec2>> dragCommentOrigins;
    ImVec2 dragMouse{0.0f, 0.0f};
    bool dragMoved = false;
    bool resizing = false;
    bool resizeMoved = false;
    int resizeComment = 0;
    ImVec2 resizeMouse{0.0f, 0.0f};
    ImVec2 resizeOrigin{0.0f, 0.0f};
    bool openCommentMenu = false;
    int menuComment = 0;
    bool openCommentEdit = false;
    int editComment = 0;
    char commentText[kMaxCommentBytes + 1] = {};
    GraphDocument root;
    std::vector<std::string> stack;
    bool openGroupName = false;
    char groupName[kMaxGraphLabel + 1] = {};
    bool pasteReady = false;
    double pasteCheck = -1.0e9;
    bool syncTransitions = false;
    bool openNewMenu = false;

    std::vector<std::string> files;
    std::vector<char> fileKinds;
    double filesAt = -1.0e9;
    char nameBuffer[64] = {};
    char pathBuffer[512] = {};
    bool hadFocus = false;
    bool snap = true;
    bool minimap = true;
    bool helpOpen = false;
    int hoverNode = -1;
    int insertLink = -1;
    double hoverSince = 0.0;
    bool minimapDrag = false;
    bool flow = true;
    int menuInsertLink = -1;
    bool openRename = false;
    int renameNode = -1;
    char renameText[64] = {};
    bool openFind = false;
    char findText[64] = {};
    bool costsOpen = false;
};

GraphDocument nodeEditorRoot(const NodeEditorState& s);
bool saveNodeEditor(NodeEditorState& s);
void nodeEditorStatus(NodeEditorState& s, const std::string& text);
bool nodeHasPanel(const std::string& type);
bool openExampleGraph(NodeEditorState& s, const ExampleGraph& example);

}
