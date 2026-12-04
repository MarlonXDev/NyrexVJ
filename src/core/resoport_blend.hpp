#pragma once

#include "core/resoport_mapping.hpp"

#include <string>
#include <vector>

namespace nvj::resoport {

struct BlendRow {
    const char* id;
    const char* resolumeName;
    const char* uniqueTypeId;
    int target;
    const char* targetName;
    MapAccuracy accuracy;
    const char* evidence;
    const char* reason;
};

const std::vector<BlendRow>& blendRows();
const BlendRow& blendRow(const char* id);
const BlendRow* findBlendRow(const std::string& resolumeName);
std::string blendKey(const std::string& resolumeName);
bool blendSeenInRealFile(const BlendRow& row);
std::vector<std::string> blendTableLines();

}
