#pragma once

#include <string>
#include <vector>

namespace nvj::resoport {

enum class MapAccuracy { Exact, Approximate, NotSupported };

constexpr unsigned kScopeComposition = 1u;
constexpr unsigned kScopeGroup = 2u;
constexpr unsigned kScopeLayer = 4u;
constexpr unsigned kScopeClip = 8u;
constexpr unsigned kScopeAll = kScopeComposition | kScopeGroup | kScopeLayer | kScopeClip;

struct MappingRow {
    const char* id;
    unsigned scopes;
    const char* xmlName;
    const char* xmlPath;
    const char* unit;
    const char* target;
    MapAccuracy accuracy;
    const char* evidence;
    const char* reason;
};

const std::vector<MappingRow>& mappingRows();
const MappingRow& mappingRow(const char* id);
const char* accuracyName(MapAccuracy accuracy);
std::string scopeNames(unsigned scopes);
std::vector<std::string> mappingTableLines();

struct EvidenceSpot {
    std::string file;
    int line = 0;
    bool valid = false;
};

EvidenceSpot parseEvidence(const std::string& evidence);
const char* evidenceFileName(const std::string& shortName);

}
