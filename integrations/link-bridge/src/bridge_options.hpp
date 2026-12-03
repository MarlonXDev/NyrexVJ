#pragma once

#include <string>
#include <vector>

namespace linkbridge {

struct BridgeOptions {
    int port = 20812;
    int quantum = 4;
    double tempo = 120.0;
    bool allowTempo = false;
    bool startStop = false;
    bool quiet = false;
    bool help = false;
    bool version = false;
    bool license = false;
};

bool parseOptions(const std::vector<std::string>& arguments, BridgeOptions& out, std::string& error);

std::string usageText();

}
