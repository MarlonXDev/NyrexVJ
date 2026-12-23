#pragma once

#include "core/graph_workspace.hpp"

#include <imgui.h>

#include <functional>
#include <string>
#include <vector>

namespace nvj {

constexpr float kCanvasZoomMin = 0.35f;
constexpr float kCanvasZoomMax = 2.5f;
constexpr float kCanvasNodeWidth = 190.0f;
constexpr float kCanvasTitleHeight = 24.0f;
constexpr float kCanvasSubtitleHeight = 18.0f;
constexpr float kCanvasRowHeight = 20.0f;
constexpr float kCanvasNodePadding = 6.0f;

float canvasNodeHeight(size_t inputs);

struct CanvasNodeView {
    std::string title;
    std::string subtitle;
    float x = 0.0f;
    float y = 0.0f;
    std::vector<std::string> inputs;
    bool output = true;
    ImU32 accent = IM_COL32(70, 90, 130, 255);
    int severity = 0;
    std::string note;
    bool bypass = false;
    bool canBypass = false;
};

struct CanvasEdgeView {
    int from = -1;
    int to = -1;
    int port = 0;
};

struct CanvasModel {
    std::vector<CanvasNodeView> nodes;
    std::vector<CanvasEdgeView> edges;
    std::vector<std::string> addChoices;
    bool canAdd = true;
    bool canComment = true;
    bool canPaste = false;
    bool canUndo = false;
    bool canRedo = false;
};

struct CanvasState {
    ImVec2 pan{40.0f, 40.0f};
    float zoom = 1.0f;
    std::vector<int> nodes;
    std::vector<int> comments;
    bool fitRequest = false;
    bool snap = true;
    bool overview = true;
    bool overviewDrag = false;
    bool openFind = false;
    int showNode = -1;
    int insertEdge = -1;
    char findText[64] = {};

    bool panning = false;
    ImVec2 panGrab{0.0f, 0.0f};
    bool dragging = false;
    bool dragStarted = false;
    ImVec2 dragMouse{0.0f, 0.0f};
    std::vector<std::pair<int, ImVec2>> dragNodes;
    std::vector<std::pair<int, ImVec2>> dragComments;
    bool resizing = false;
    bool resizeStarted = false;
    int resizeComment = 0;
    ImVec2 resizeMouse{0.0f, 0.0f};
    ImVec2 resizeOrigin{0.0f, 0.0f};
    bool linking = false;
    bool linkFromOutput = true;
    int linkNode = -1;
    int linkPort = 0;
    int pickedTo = -1;
    int pickedPort = 0;
    ImVec2 linkStart{0.0f, 0.0f};
    bool linkMoved = false;
    bool boxing = false;
    ImVec2 boxStart{0.0f, 0.0f};
    bool openAdd = false;
    bool openNodeMenu = false;
    bool openCommentMenu = false;
    bool openCommentEdit = false;
    ImVec2 menuAt{0.0f, 0.0f};
    int menuNode = -1;
    int menuComment = 0;
    int addFrom = -1;
    int addEdge = -1;
    char query[64] = {};
    char commentText[kMaxCommentBytes + 1] = {};
    int editComment = 0;
    ImVec2 origin{0.0f, 0.0f};
    ImVec2 size{0.0f, 0.0f};
};

struct CanvasMove {
    int node = -1;
    float x = 0.0f;
    float y = 0.0f;
};

struct CanvasOutput {
    std::vector<CanvasMove> moves;
    bool linkMade = false;
    int linkFrom = -1;
    int linkTo = -1;
    int linkPort = 0;
    bool edgeRemoved = false;
    int edgeTo = -1;
    int edgePort = 0;
    std::vector<int> removeNodes;
    int addChoice = -1;
    int addFrom = -1;
    ImVec2 addAt{0.0f, 0.0f};
    CanvasEdgeView addInto;
    int insertNode = -1;
    CanvasEdgeView insertInto;
    std::vector<int> bypassNodes;
    bool copy = false;
    bool cut = false;
    bool paste = false;
    bool duplicate = false;
    bool undo = false;
    bool redo = false;
    bool layout = false;
    ImVec2 pasteAt{0.0f, 0.0f};
    bool commentsChanged = false;
    bool selectionChanged = false;
    int focusNode = -1;
};

CanvasOutput drawGraphCanvas(const char* id, CanvasState& state, const CanvasModel& model, std::vector<GraphComment>& comments, const ImVec2& size, const std::function<void()>& beforeChange);

bool canvasSelected(const std::vector<int>& list, int value);
void drawCanvasComments(ImDrawList* list, const ImVec2& origin, const ImVec2& pan, float k, float zoom, const std::vector<GraphComment>& comments, const std::vector<int>& selected);
int canvasCommentHeaderAt(const ImVec2& origin, const ImVec2& pan, float k, const std::vector<GraphComment>& comments, const ImVec2& mouse);
int canvasCommentHandleAt(const ImVec2& origin, const ImVec2& pan, float k, const std::vector<GraphComment>& comments, const ImVec2& mouse);
void canvasFit(CanvasState& state, const CanvasModel& model, const std::vector<GraphComment>& comments);
ImU32 commentColour(int colour, float alpha);

}
