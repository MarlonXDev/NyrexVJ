#pragma once

#include "core/dj_show.hpp"

#include <string>

namespace nvj {

enum class DjLearnFor { None, SongTrigger, CommandTrigger };

struct DjShowUi {
    bool active = false;
    int requestTab = -1;
    int selectedSet = -1;
    int selectedSong = -1;
    int selectedCueSet = -1;
    int selectedCommand = -1;
    DjLearnFor learnFor = DjLearnFor::None;
    int learnIndex = -1;
    int newCommand = 0;
    char setName[64] = {};
    char setNote[264] = {};
    char cueSetName[64] = {};
    char oscAddress[132] = {};
    char titlePart[132] = {};
    char titleFile[1028] = {};
    bool titleFileShown = false;
    char filter[64] = {};
    char path[512] = {};
    double timecodeFrom = 0.0;
    double timecodeTo = 10.0;
    double newCueBeat = 0.0;
    int pickCue = -1;
    bool pickRequest = false;
    bool confirmDelete = false;
    std::string message;
    bool messageGood = false;
    double drawMicros = 0.0;
};

}
