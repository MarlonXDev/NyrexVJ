#include "app/resoport_cli.hpp"

#include "core/resoport_check.hpp"

#include <cstdio>

namespace nvj {

int runResoPortCheck(const std::string& file, const std::vector<std::string>& mediaFolders, const std::string& reportFolder) {
    resoport::CheckRequest request;
    request.file = file;
    request.mediaFolders = mediaFolders;
    request.reportFolder = reportFolder;
    const resoport::CheckResult result = resoport::runCheck(request);
    if (!result.ok) {
        std::printf("The Resolume composition could not be checked: %s\n", result.error.c_str());
        return result.exitCode;
    }
    for (const std::string& line : result.lines) {
        std::printf("%s\n", line.c_str());
    }
    return result.exitCode;
}

}
