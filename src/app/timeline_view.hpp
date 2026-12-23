#pragma once

#include "core/show_timeline.hpp"
#include "core/timeline_grid.hpp"

#include <imgui.h>

#include <utility>
#include <vector>

namespace nvj {

enum class TimelineDrag { None, Scrub, Loop, Key, Cue, Pan, BlockMove, BlockLeft, BlockRight, FadeIn, FadeOut, Marquee };

enum class TimelineItemKind { Clip = 0, Audio = 1, Effect = 2, Column = 3 };

struct TimelineDragItem {
    int kind = 0;
    char name[256] = {};
};

struct TimelineClipboardBlock {
    int trackShift = 0;
    TrackKind kind = TrackKind::Clip;
    TimelineBlock block;
};

struct TimelineView {
    double viewStart = 0.0;
    float pixelsPerSecond = 40.0f;
    bool followPlayhead = true;
    int selectLane = -1;
    int selectKey = -1;
    int selectCue = -1;
    TimelineDrag drag = TimelineDrag::None;
    double dragAnchor = 0.0;
    float dragMouseStart = 0.0f;
    float dragMouseStartY = 0.0f;
    double dragViewStart = 0.0;
    float dragScrollStart = 0.0f;
    bool editing = false;
    TimelineDoc before;
    int menuLane = -1;
    int menuKey = -1;
    int menuCue = -1;
    double menuSeconds = 0.0;
    double rulerSeconds = 0.0;
    float menuValue = 0.5f;
    int pickMode = 0;
    double pickSeconds = 0.0;
    char filter[64] = {};
    bool showCounters = false;
    bool openPick = false;
    int selectTrack = -1;
    int selectBlock = -1;
    int menuTrack = -1;
    int menuBlock = -1;
    double blockGrab = 0.0;
    double blockStart = 0.0;
    double blockLength = 0.0;
    double blockOffset = 0.0;
    int pickTrack = -1;
    bool openBlockPick = false;
    bool openBlockRename = false;
    char blockFilter[64] = {};
    char blockName[68] = {};
    int trackSize = 1;
    bool snapping = true;
    bool showFades = true;
    bool showLengths = true;
    bool showStripes = false;
    bool showPreviews = true;
    bool settingsOpen = false;
    std::vector<BlockRef> picked;
    std::vector<GroupMove> groupFrom;
    int groupTrack = 0;
    std::vector<BlockRef> marqueeBase;
    ImVec2 marqueeFrom{0.0f, 0.0f};
    double snapLine = -1.0;
    float vscroll = 0.0f;
    int targetTrack = 0;
    int renameTrack = -1;
    char renameText[68] = {};
    bool renameFocus = false;
    float libraryWidth = 230.0f;
    float inspectorWidth = 280.0f;
    bool showLibrary = true;
    bool showInspector = true;
    char libraryFilter[64] = {};
    int libraryTab = 0;
    std::vector<TimelineClipboardBlock> clipboard;
    bool rightDown = false;
    bool rightMoved = false;
    ImVec2 rightFrom{0.0f, 0.0f};
    double cursor = 0.0;
    bool fitRequest = true;
    float geoX0 = 0.0f;
    float geoTracksTop = 0.0f;
    float geoTrackHeight = 0.0f;
    float geoStrip = 0.0f;
    float geoLanesTop = 0.0f;
    float geoLaneHeight = 0.0f;
    float geoPps = 40.0f;
    double geoStart = 0.0;
    std::vector<GridLine> gridLines;
    std::vector<double> snapMarks;
};

}
