#pragma once

#include "core/show_timeline.hpp"

namespace nvj {

enum class TimelineDrag { None, Scrub, Loop, Key, Cue, Pan, BlockMove, BlockLeft, BlockRight };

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
    double dragViewStart = 0.0;
    bool editing = false;
    TimelineDoc before;
    int menuLane = -1;
    int menuKey = -1;
    int menuCue = -1;
    double menuSeconds = 0.0;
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
    int pickTrack = -1;
    bool openBlockPick = false;
    bool openBlockRename = false;
    char blockFilter[64] = {};
    char blockName[68] = {};
    int trackSize = 1;
    bool snapping = true;
    bool showFades = true;
    bool showLengths = false;
    bool showStripes = true;
    bool settingsOpen = false;
};

}
