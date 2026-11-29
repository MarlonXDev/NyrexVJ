#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj::collab {

using Json = nlohmann::json;
using Path = std::string;

constexpr size_t kMaxPathDepth = 10;
constexpr size_t kMaxSegmentBytes = 48;
constexpr size_t kMaxPathBytes = 240;
constexpr size_t kMaxValueBytes = 32 * 1024;
constexpr size_t kMaxValueNodes = 4096;
constexpr size_t kMaxDocumentNodes = 60000;
constexpr size_t kMaxValueDepth = 12;
constexpr size_t kMaxStringBytes = 512;
constexpr size_t kMaxOpsPerBatch = 128;
constexpr size_t kMaxDocumentBytes = 1024 * 1024;
constexpr size_t kMaxCueEntries = 512;

enum class OpKind { Set, Erase };

struct Op {
    OpKind kind = OpKind::Set;
    Path path;
    Json value;
    Json was;
    bool wasMissing = true;
};

enum class Policy { Hold, Force };

enum class Outcome { Applied, Same, Overwrote, Conflict, Stale, Invalid };

struct ApplyInfo {
    Json replaced;
    bool hadReplaced = false;
    std::string reason;
};

const char* outcomeName(Outcome outcome);
bool outcomeFromName(const std::string& name, Outcome& outcome);
bool outcomeApplied(Outcome outcome);

std::string jsonText(const Json& value, int indent = -1);
std::string cleanText(const std::string& text, size_t maxBytes, bool trim);

std::vector<std::string> splitPath(const Path& path);
Path joinPath(const std::vector<std::string>& parts, size_t count);
Path childPath(const Path& parent, const std::string& segment);
Path parentPath(const Path& path);
bool validSegment(const std::string& segment);
bool validPath(const Path& path);
bool pathCovers(const Path& outer, const Path& inner);
bool rootAllowed(const std::string& root);

const Json* findPath(const Json& root, const Path& path);
bool setPath(Json& root, const Path& path, const Json& value, bool createObjects);
bool erasePath(Json& root, const Path& path);

bool validValue(const Json& value, std::string& reason);
bool validOp(const Op& op, std::string& reason);
Json opToJson(const Op& op);
bool opFromJson(const Json& node, Op& op, std::string& reason);

class Document {
public:
    Document();
    explicit Document(Json root);

    const Json& root() const { return root_; }
    const Json* find(const Path& path) const { return findPath(root_, path); }
    size_t bytes() const { return bytes_; }
    size_t cueCount() const { return cues_; }

    Outcome apply(const Op& op, Policy policy, ApplyInfo& info);
    bool replaceRoot(Json root, std::string& reason);

    static Json emptyRoot();
    static bool validRoot(const Json& root, std::string& reason);

private:
    void recount();

    Json root_;
    size_t bytes_ = 0;
    size_t cues_ = 0;
};

std::vector<Op> diffDocuments(const Json& from, const Json& to);

struct Difference {
    enum class Kind { Mine, Theirs, Conflict, Same };
    Kind kind = Kind::Mine;
    Path path;
    Json base;
    Json mine;
    Json theirs;
    bool baseMissing = true;
    bool mineMissing = true;
    bool theirsMissing = true;
};

std::vector<Difference> compareThreeWay(const Json& base, const Json& mine, const Json& theirs);

}
