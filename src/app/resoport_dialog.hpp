#pragma once

#include "core/resoport.hpp"
#include "render/resoport_import.hpp"

#include <array>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

enum class ResoPortMode { Replace = 0, Merge = 1, NewPreset = 2 };

struct ResoPortAmbiguity {
    std::string recordedPath;
    std::string shownName;
    std::vector<resoport::MediaCandidate> candidates;
    int picked = -1;
};

struct ResoPortCheck {
    resoport::Document document;
    std::vector<resoport::ResolvedClip> resolved;
    std::string file;
    std::string folder;
    std::string error;
    std::string sha256;
    int linksSkipped = 0;
    bool indexCapped = false;
    bool cancelled = false;
    bool ok = false;
    std::array<int, kDeckCount> deckClips{};
    std::vector<ResoPortAmbiguity> ambiguities;
    std::vector<std::string> externalFolders;
};

struct ResoPortImport {
    resoport::StageResult staged;
};

struct ResoPortReportJob {
    bool ok = false;
    bool afterImport = false;
    std::string textFile;
    std::string error;
};

struct ResoPortDialog {
    bool open = false;
    bool focus = false;
    bool checked = false;
    char file[512] = {};
    char folder[512] = {};
    std::string checkedFile;
    std::string checkedFolder;
    bool backup = true;
    bool approximate = false;
    int mode = static_cast<int>(ResoPortMode::Replace);
    bool allowExternal = false;
    char presetName[64] = {};
    std::array<bool, kDeckCount> deckChosen{};
    int decksNoRoom = 0;
    int placeholderRoom = 0;
    bool previewDirty = false;
    std::string message;
    bool messageGood = false;
    ResoPortCheck check;
    resoport::Report preview;
    std::vector<std::string> automationLines;
    std::shared_ptr<resoport::Progress> progress = std::make_shared<resoport::Progress>();
    std::future<ResoPortCheck> checkJob;
    std::future<ResoPortImport> importJob;
    std::future<ResoPortReportJob> reportJob;
    std::shared_ptr<Composition> restorePoint;
    ResoPortImport imported;
    bool hasImported = false;
    std::vector<resoport::Failure> failures;
    std::string outcome;
    std::string appliedMode;
    std::string reportMessage;
    bool reportGood = false;
};

}
