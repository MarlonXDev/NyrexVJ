#pragma once

#include "core/resoport_mapping.hpp"

#include <string>
#include <vector>

namespace nvj::resoport {

struct EffectParamRule {
    const char* xmlName;
    const char* xmlKind;
    int target;
    double fileMin;
    double fileMax;
    bool hasDefault;
    double fileDefault;
    const char* evidence;
};

struct EffectRow {
    const char* id;
    const char* xmlType;
    const char* uniqueTypeId;
    const char* target;
    MapAccuracy accuracy;
    bool plugin;
    const char* evidence;
    const char* reason;
    std::vector<EffectParamRule> params;
};

const std::vector<EffectRow>& effectRows();
const EffectRow& effectRow(const char* id);
const std::vector<MappingRow>& effectSettingRows();
const MappingRow& effectSettingRow(const char* id);
std::vector<std::string> effectTableLines(const std::vector<EffectRow>& rows);
std::vector<std::string> effectSettingLines();
const EffectRow* findEffectRow(const std::vector<EffectRow>& rows, const std::string& type, const std::string& uniqueTypeId);
std::vector<std::string> effectTableProblems(const std::vector<EffectRow>& rows);
bool effectTableMapsAnything(const std::vector<EffectRow>& rows);

}
