#include "core/resoport_evidence.hpp"

#include "core/resoport_automation.hpp"
#include "core/resoport_blend.hpp"
#include "core/resoport_effect_map.hpp"

#include <map>

namespace nvj::resoport {

namespace {

std::string lastTag(const std::string& path) {
    if (path.find('@') != std::string::npos) {
        return std::string();
    }
    const size_t slash = path.rfind('/');
    std::string token = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t bracket = token.find('[');
    if (bracket != std::string::npos) {
        token = token.substr(0, bracket);
    }
    return token == "-" ? std::string() : token;
}

std::string plainTag(const std::string& path) {
    const std::string tag = lastTag(path);
    if (tag.find(' ') != std::string::npos || tag.find('(') != std::string::npos || tag.find(',') != std::string::npos) {
        return std::string();
    }
    return tag;
}

bool has(const std::string& line, const std::string& text) {
    return line.find(text) != std::string::npos;
}

}

const std::vector<EvidenceFile>& evidenceFiles() {
    static const std::vector<EvidenceFile> files = {
        {"7.22.4", "arena-7.22.4-groups-transform-text.avc", "a real save by Resolume Arena 7.22.4",
         "test-data/111.avc in tijnisfijn/resolume-composition-converter, commit c5a29ef3f6bf79111c8d83663b0c36b61c00a55a, MIT, the user name in eight recorded media paths was replaced",
         "LICENSE-resolume-composition-converter.txt", "02fcb23b6a8f13ec579289bef8668243f7677945a98b5a3d65af61e3e9ff9dec"},
        {"7.29.0", "arena-7.29.0-four-groups-ffgl.avc", "a file written by a script that names Resolume Arena 7.29.0 in its header, not a save by Resolume",
         "composition/Kosmik Selftest.avc in Lucation321/kosmik-vj-pack, commit 8525ad0b551794f732adca27dd023214f558e069, MIT, not changed",
         "LICENSE-kosmik-vj-pack.txt", "4bb53e98fb17b887584186bf92c1c6465d5a3e6462d5739cc02d36e3f8172567"},
    };
    return files;
}

std::vector<EvidenceEntry> evidenceEntries() {
    std::vector<EvidenceEntry> out;
    for (const MappingRow& row : mappingRows()) {
        EvidenceEntry entry;
        entry.table = "transform, transport and mixer";
        entry.id = row.id;
        entry.name = row.xmlName;
        entry.tag = lastTag(row.xmlPath);
        entry.accuracy = row.accuracy;
        entry.target = row.target;
        entry.evidence = row.evidence;
        out.push_back(std::move(entry));
    }
    for (const BlendRow& row : blendRows()) {
        EvidenceEntry entry;
        entry.table = "blend mode";
        entry.id = row.id;
        entry.name = row.resolumeName;
        entry.typeId = row.uniqueTypeId;
        entry.accuracy = row.accuracy;
        entry.target = row.targetName;
        entry.evidence = row.evidence;
        out.push_back(std::move(entry));
    }
    for (const EffectRow& row : effectRows()) {
        EvidenceEntry entry;
        entry.table = "effect type";
        entry.id = row.id;
        entry.name = row.xmlType;
        entry.typeId = row.uniqueTypeId;
        entry.accuracy = row.accuracy;
        entry.target = row.target;
        entry.evidence = row.evidence;
        out.push_back(std::move(entry));
    }
    for (const MappingRow& row : effectSettingRows()) {
        EvidenceEntry entry;
        entry.table = "effect setting";
        entry.id = row.id;
        entry.name = row.xmlName;
        entry.tag = lastTag(row.xmlPath);
        entry.accuracy = row.accuracy;
        entry.target = row.target;
        entry.evidence = row.evidence;
        out.push_back(std::move(entry));
    }
    for (const AutomationRow& row : automationRows()) {
        EvidenceEntry entry;
        entry.table = "automation, generator and composition setting";
        entry.id = row.id;
        entry.name = row.xmlName;
        entry.tag = plainTag(row.xmlPath);
        entry.accuracy = row.accuracy;
        entry.target = row.target;
        entry.evidence = row.evidence;
        out.push_back(std::move(entry));
    }
    return out;
}

bool evidenceLineHolds(const std::string& line, const EvidenceEntry& entry) {
    if (!entry.name.empty()) {
        const bool holdsName = has(line, "name=\"" + entry.name + "\"") || has(line, "type=\"" + entry.name + "\"") || has(line, "<" + entry.name + " ") || has(line, "<" + entry.name + ">") || has(line, " " + entry.name + "=\"");
        if (!holdsName) {
            return false;
        }
    }
    if (!entry.typeId.empty() && !has(line, "uniqueTypeId=\"" + entry.typeId + "\"")) {
        return false;
    }
    if (!entry.tag.empty() && !has(line, "<" + entry.tag)) {
        return false;
    }
    return true;
}

std::vector<std::string> evidenceFileLines() {
    std::vector<std::string> lines;
    for (const EvidenceFile& file : evidenceFiles()) {
        lines.push_back("| `" + std::string(file.shortName) + "` | `" + file.fileName + "` | " + file.kind + " | " + file.origin + " | `" + file.licenseFile + "` | `" + file.sha256 + "` |");
    }
    return lines;
}

std::vector<std::string> evidenceEntryLines() {
    std::vector<std::string> lines;
    for (const EvidenceEntry& entry : evidenceEntries()) {
        const std::string name = entry.name.empty() ? std::string("(none in the files)") : "`" + entry.name + "`";
        const std::string typeId = entry.typeId.empty() ? std::string("-") : "`" + entry.typeId + "`";
        const std::string evidence = entry.evidence == "none" ? std::string("none") : entry.evidence;
        lines.push_back("| " + entry.table + " | `" + entry.id + "` | " + name + " | " + typeId + " | " + accuracyName(entry.accuracy) + " | " + evidence + " |");
    }
    return lines;
}

std::vector<std::string> evidenceCountLines() {
    std::map<std::string, int> perFile;
    int none = 0;
    int mapped = 0;
    int total = 0;
    for (const EvidenceEntry& entry : evidenceEntries()) {
        ++total;
        if (entry.evidence == "none") {
            ++none;
            mapped += entry.accuracy != MapAccuracy::NotSupported ? 1 : 0;
        } else {
            const size_t colon = entry.evidence.find(':');
            ++perFile[colon == std::string::npos ? entry.evidence : entry.evidence.substr(0, colon)];
        }
    }
    std::vector<std::string> lines;
    lines.push_back("| entries | " + std::to_string(total) + " |");
    for (const EvidenceFile& file : evidenceFiles()) {
        const auto found = perFile.find(file.shortName);
        lines.push_back("| cite a line of the file " + std::string(file.shortName) + " | " + std::to_string(found == perFile.end() ? 0 : found->second) + " |");
    }
    lines.push_back("| cite no line (nothing in any real file) | " + std::to_string(none) + " |");
    lines.push_back("| of those, taken over by their name only (the blend modes that no real file shows) | " + std::to_string(mapped) + " |");
    return lines;
}

}
