#pragma once

#include "core/resoport.hpp"

#include <future>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

struct ResoPortCheck {
    resoport::Document document;
    std::vector<resoport::ResolvedClip> resolved;
    std::string file;
    std::string error;
    std::string sha256;
    int linksSkipped = 0;
    bool ok = false;
};

struct ResoPortImport {
    std::unordered_map<std::string, std::string> libraryNames;
    int copied = 0;
    int failed = 0;
    int duplicatesMerged = 0;
    unsigned long long duplicateBytes = 0;
    bool backupFailed = false;
    std::string backupName;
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
    bool backup = true;
    std::string message;
    bool messageGood = false;
    ResoPortCheck check;
    resoport::Report preview;
    std::future<ResoPortCheck> checkJob;
    std::future<ResoPortImport> importJob;
    std::future<ResoPortReportJob> reportJob;
    ResoPortImport imported;
    bool hasImported = false;
    std::string reportMessage;
    bool reportGood = false;
};

}
