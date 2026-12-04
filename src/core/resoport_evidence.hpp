#pragma once

#include "core/resoport_mapping.hpp"

#include <string>
#include <vector>

namespace nvj::resoport {

struct EvidenceFile {
    const char* shortName;
    const char* fileName;
    const char* kind;
    const char* origin;
    const char* licenseFile;
    const char* sha256;
};

struct EvidenceEntry {
    std::string table;
    std::string id;
    std::string name;
    std::string tag;
    std::string typeId;
    MapAccuracy accuracy = MapAccuracy::NotSupported;
    std::string target;
    std::string evidence;
};

const std::vector<EvidenceFile>& evidenceFiles();
std::vector<EvidenceEntry> evidenceEntries();
bool evidenceLineHolds(const std::string& line, const EvidenceEntry& entry);
std::vector<std::string> evidenceFileLines();
std::vector<std::string> evidenceEntryLines();
std::vector<std::string> evidenceCountLines();

}
