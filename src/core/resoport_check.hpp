#pragma once

#include <string>
#include <vector>

namespace nvj::resoport {

struct CheckRequest {
    std::string file;
    std::vector<std::string> mediaFolders;
    std::string reportFolder;
};

struct CheckResult {
    bool ok = false;
    int exitCode = 1;
    std::string error;
    std::string jsonFile;
    std::string textFile;
    std::vector<std::string> lines;
};

CheckResult runCheck(const CheckRequest& request);

}
