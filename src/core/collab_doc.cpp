#include "core/collab_doc.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace nvj::collab {

namespace {

const char* const kRoots[] = {"meta", "modulators", "deckSettings", "decks", "cues"};

bool parseIndex(const std::string& segment, size_t& index) {
    if (segment.empty() || segment.size() > 6) {
        return false;
    }
    if (segment.size() > 1 && segment[0] == '0') {
        return false;
    }
    size_t value = 0;
    for (const char c : segment) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + static_cast<size_t>(c - '0');
    }
    index = value;
    return true;
}

bool scanValue(const Json& value, size_t depth, size_t& nodes, size_t limit, std::string& reason) {
    if (depth > kMaxValueDepth) {
        reason = "The value is nested too deeply";
        return false;
    }
    if (++nodes > limit) {
        reason = "The value has too many parts";
        return false;
    }
    if (value.is_string()) {
        if (value.get_ref<const std::string&>().size() > kMaxStringBytes) {
            reason = "A text in the value is too long";
            return false;
        }
        return true;
    }
    if (value.is_number_float()) {
        if (!std::isfinite(value.get<double>())) {
            reason = "The value is not a finite number";
            return false;
        }
        return true;
    }
    if (value.is_object()) {
        for (const auto& item : value.items()) {
            if (!validSegment(item.key())) {
                reason = "A name in the value is not allowed";
                return false;
            }
            if (!scanValue(item.value(), depth + 1, nodes, limit, reason)) {
                return false;
            }
        }
        return true;
    }
    if (value.is_array()) {
        for (const Json& item : value) {
            if (!scanValue(item, depth + 1, nodes, limit, reason)) {
                return false;
            }
        }
        return true;
    }
    if (value.is_binary() || value.is_discarded()) {
        reason = "The value has an unsupported type";
        return false;
    }
    return true;
}

size_t dumpSize(const Json& value) {
    return jsonText(value).size();
}

bool numberIn(const Json& value, double low, double high) {
    if (!value.is_number()) {
        return false;
    }
    const double number = value.get<double>();
    return std::isfinite(number) && number >= low && number <= high;
}

bool validCueField(const std::string& field, const Json& value) {
    if (field == "seconds") {
        return numberIn(value, 0.0, 1.0e6);
    }
    if (field == "target") {
        return value.is_string() && value.get_ref<const std::string&>().size() <= 128;
    }
    if (field == "value") {
        return numberIn(value, -1.0e6, 1.0e6);
    }
    return false;
}

bool validCueEntry(const Json& value) {
    if (!value.is_object() || value.size() != 3) {
        return false;
    }
    for (const auto& item : value.items()) {
        if (!validCueField(item.key(), item.value())) {
            return false;
        }
    }
    return true;
}

bool validCuePath(const std::vector<std::string>& parts, const Op& op) {
    if (parts[0] != "cues") {
        return true;
    }
    if (parts.size() == 1) {
        return false;
    }
    if (parts.size() == 2) {
        return op.kind == OpKind::Erase || validCueEntry(op.value);
    }
    if (parts.size() == 3) {
        return op.kind == OpKind::Set && validCueField(parts[2], op.value);
    }
    return false;
}

void emitNew(const Path& path, const Json& value, std::vector<Op>& out) {
    if (value.is_object() && !value.empty() && dumpSize(value) > kMaxValueBytes) {
        Op head;
        head.path = path;
        head.value = Json::object();
        head.wasMissing = true;
        out.push_back(head);
        for (const auto& item : value.items()) {
            if (validSegment(item.key())) {
                emitNew(childPath(path, item.key()), item.value(), out);
            }
        }
        return;
    }
    Op op;
    op.path = path;
    op.value = value;
    op.wasMissing = true;
    out.push_back(op);
}

void diffNode(const Path& path, const Json* from, const Json* to, std::vector<Op>& out) {
    if (from == nullptr && to == nullptr) {
        return;
    }
    if (to == nullptr) {
        Op op;
        op.kind = OpKind::Erase;
        op.path = path;
        op.was = *from;
        op.wasMissing = false;
        out.push_back(op);
        return;
    }
    if (from == nullptr) {
        emitNew(path, *to, out);
        return;
    }
    if (*from == *to) {
        return;
    }
    if (from->is_object() && to->is_object()) {
        std::set<std::string> keys;
        for (const auto& item : from->items()) {
            keys.insert(item.key());
        }
        for (const auto& item : to->items()) {
            keys.insert(item.key());
        }
        for (const std::string& key : keys) {
            if (!validSegment(key)) {
                continue;
            }
            const auto a = from->find(key);
            const auto b = to->find(key);
            diffNode(childPath(path, key), a == from->end() ? nullptr : &*a, b == to->end() ? nullptr : &*b, out);
        }
        return;
    }
    if (from->is_array() && to->is_array() && from->size() == to->size()) {
        for (size_t i = 0; i < from->size(); ++i) {
            diffNode(childPath(path, std::to_string(i)), &(*from)[i], &(*to)[i], out);
        }
        return;
    }
    Op op;
    op.path = path;
    op.value = *to;
    op.was = *from;
    op.wasMissing = false;
    out.push_back(op);
}

struct Flat {
    std::map<Path, const Op*> ops;
    bool hasDescendant(const Path& path) const {
        const std::string prefix = path + "/";
        const auto it = ops.lower_bound(prefix);
        return it != ops.end() && it->first.compare(0, prefix.size(), prefix) == 0;
    }
};

}

namespace {

size_t utf8Sequence(const std::string& text, size_t i) {
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    auto cont = [&](size_t offset, unsigned char low, unsigned char high) {
        if (i + offset >= text.size()) {
            return false;
        }
        const unsigned char c = static_cast<unsigned char>(text[i + offset]);
        return c >= low && c <= high;
    };
    if (lead < 0x80) {
        return 1;
    }
    if (lead >= 0xC2 && lead <= 0xDF) {
        return cont(1, 0x80, 0xBF) ? 2 : 0;
    }
    if (lead == 0xE0) {
        return cont(1, 0xA0, 0xBF) && cont(2, 0x80, 0xBF) ? 3 : 0;
    }
    if ((lead >= 0xE1 && lead <= 0xEC) || lead == 0xEE || lead == 0xEF) {
        return cont(1, 0x80, 0xBF) && cont(2, 0x80, 0xBF) ? 3 : 0;
    }
    if (lead == 0xED) {
        return cont(1, 0x80, 0x9F) && cont(2, 0x80, 0xBF) ? 3 : 0;
    }
    if (lead == 0xF0) {
        return cont(1, 0x90, 0xBF) && cont(2, 0x80, 0xBF) && cont(3, 0x80, 0xBF) ? 4 : 0;
    }
    if (lead >= 0xF1 && lead <= 0xF3) {
        return cont(1, 0x80, 0xBF) && cont(2, 0x80, 0xBF) && cont(3, 0x80, 0xBF) ? 4 : 0;
    }
    if (lead == 0xF4) {
        return cont(1, 0x80, 0x8F) && cont(2, 0x80, 0xBF) && cont(3, 0x80, 0xBF) ? 4 : 0;
    }
    return 0;
}

}

std::string jsonText(const Json& value, int indent) {
    return value.dump(indent, ' ', false, Json::error_handler_t::replace);
}

std::string cleanText(const std::string& text, size_t maxBytes, bool trim) {
    std::string result;
    size_t i = 0;
    while (i < text.size()) {
        const size_t length = utf8Sequence(text, i);
        if (length == 0) {
            ++i;
            continue;
        }
        const unsigned char first = static_cast<unsigned char>(text[i]);
        if (length == 1 && (first < 0x20 || first == 0x7f)) {
            ++i;
            continue;
        }
        if (result.size() + length > maxBytes) {
            break;
        }
        result.append(text, i, length);
        i += length;
    }
    if (trim) {
        const size_t first = result.find_first_not_of(' ');
        if (first == std::string::npos) {
            return std::string();
        }
        const size_t last = result.find_last_not_of(' ');
        result = result.substr(first, last - first + 1);
    }
    return result;
}

const char* outcomeName(Outcome outcome) {
    switch (outcome) {
    case Outcome::Applied:
        return "applied";
    case Outcome::Same:
        return "same";
    case Outcome::Overwrote:
        return "overwrote";
    case Outcome::Conflict:
        return "conflict";
    case Outcome::Stale:
        return "stale";
    case Outcome::Invalid:
        return "invalid";
    }
    return "invalid";
}

bool outcomeFromName(const std::string& name, Outcome& outcome) {
    static const Outcome all[] = {Outcome::Applied, Outcome::Same, Outcome::Overwrote, Outcome::Conflict, Outcome::Stale, Outcome::Invalid};
    for (const Outcome candidate : all) {
        if (name == outcomeName(candidate)) {
            outcome = candidate;
            return true;
        }
    }
    return false;
}

bool outcomeApplied(Outcome outcome) {
    return outcome == Outcome::Applied || outcome == Outcome::Overwrote;
}

std::vector<std::string> splitPath(const Path& path) {
    std::vector<std::string> parts;
    if (path.empty()) {
        return parts;
    }
    size_t start = 0;
    while (true) {
        const size_t slash = path.find('/', start);
        if (slash == std::string::npos) {
            parts.push_back(path.substr(start));
            break;
        }
        parts.push_back(path.substr(start, slash - start));
        start = slash + 1;
    }
    return parts;
}

Path joinPath(const std::vector<std::string>& parts, size_t count) {
    Path result;
    for (size_t i = 0; i < count && i < parts.size(); ++i) {
        if (i > 0) {
            result.push_back('/');
        }
        result += parts[i];
    }
    return result;
}

Path childPath(const Path& parent, const std::string& segment) {
    return parent.empty() ? segment : parent + "/" + segment;
}

Path parentPath(const Path& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? Path() : path.substr(0, slash);
}

bool validSegment(const std::string& segment) {
    if (segment.empty() || segment.size() > kMaxSegmentBytes) {
        return false;
    }
    for (const char c : segment) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool validPath(const Path& path) {
    if (path.empty() || path.size() > kMaxPathBytes) {
        return false;
    }
    const std::vector<std::string> parts = splitPath(path);
    if (parts.empty() || parts.size() > kMaxPathDepth) {
        return false;
    }
    for (const std::string& part : parts) {
        if (!validSegment(part)) {
            return false;
        }
    }
    return true;
}

bool pathCovers(const Path& outer, const Path& inner) {
    if (outer.empty()) {
        return true;
    }
    if (inner.size() < outer.size() || inner.compare(0, outer.size(), outer) != 0) {
        return false;
    }
    return inner.size() == outer.size() || inner[outer.size()] == '/';
}

bool rootAllowed(const std::string& root) {
    for (const char* allowed : kRoots) {
        if (root == allowed) {
            return true;
        }
    }
    return false;
}

const Json* findPath(const Json& root, const Path& path) {
    if (path.empty()) {
        return &root;
    }
    const Json* node = &root;
    for (const std::string& part : splitPath(path)) {
        if (node->is_object()) {
            const auto it = node->find(part);
            if (it == node->end()) {
                return nullptr;
            }
            node = &*it;
        } else if (node->is_array()) {
            size_t index = 0;
            if (!parseIndex(part, index) || index >= node->size()) {
                return nullptr;
            }
            node = &(*node)[index];
        } else {
            return nullptr;
        }
    }
    return node;
}

bool setPath(Json& root, const Path& path, const Json& value, bool createObjects) {
    if (path.empty()) {
        return false;
    }
    const std::vector<std::string> parts = splitPath(path);
    Json* node = &root;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        if (node->is_object()) {
            auto it = node->find(parts[i]);
            if (it == node->end()) {
                if (!createObjects) {
                    return false;
                }
                (*node)[parts[i]] = Json::object();
                it = node->find(parts[i]);
            }
            node = &*it;
        } else if (node->is_array()) {
            size_t index = 0;
            if (!parseIndex(parts[i], index) || index >= node->size()) {
                return false;
            }
            node = &(*node)[index];
        } else {
            return false;
        }
    }
    if (node->is_object()) {
        (*node)[parts.back()] = value;
        return true;
    }
    if (node->is_array()) {
        size_t index = 0;
        if (!parseIndex(parts.back(), index) || index >= node->size()) {
            return false;
        }
        (*node)[index] = value;
        return true;
    }
    return false;
}

bool erasePath(Json& root, const Path& path) {
    if (path.empty()) {
        return false;
    }
    const Path parent = parentPath(path);
    Json* node = parent.empty() ? &root : const_cast<Json*>(findPath(root, parent));
    if (node == nullptr || !node->is_object()) {
        return false;
    }
    const std::vector<std::string> parts = splitPath(path);
    return node->erase(parts.back()) > 0;
}

bool validValue(const Json& value, std::string& reason) {
    size_t nodes = 0;
    if (!scanValue(value, 0, nodes, kMaxValueNodes, reason)) {
        return false;
    }
    if (dumpSize(value) > kMaxValueBytes) {
        reason = "The value is too large";
        return false;
    }
    return true;
}

bool validOp(const Op& op, std::string& reason) {
    if (!validPath(op.path)) {
        reason = "The path is not valid";
        return false;
    }
    const std::vector<std::string> parts = splitPath(op.path);
    if (!rootAllowed(parts[0])) {
        reason = "This part of the project cannot be shared";
        return false;
    }
    if (op.kind == OpKind::Erase && parts.size() < 2) {
        reason = "A whole section cannot be removed";
        return false;
    }
    if (op.kind == OpKind::Set && !validValue(op.value, reason)) {
        return false;
    }
    if (!op.wasMissing && !validValue(op.was, reason)) {
        return false;
    }
    if (!validCuePath(parts, op)) {
        reason = "This is not a valid cue";
        return false;
    }
    return true;
}

Json opToJson(const Op& op) {
    Json node;
    node["p"] = op.path;
    node["k"] = op.kind == OpKind::Set ? "s" : "e";
    if (op.kind == OpKind::Set) {
        node["v"] = op.value;
    }
    if (!op.wasMissing) {
        node["w"] = op.was;
    }
    return node;
}

bool opFromJson(const Json& node, Op& op, std::string& reason) {
    if (!node.is_object()) {
        reason = "An edit is not an object";
        return false;
    }
    const auto path = node.find("p");
    const auto kind = node.find("k");
    if (path == node.end() || !path->is_string() || kind == node.end() || !kind->is_string()) {
        reason = "An edit has no path or kind";
        return false;
    }
    Op result;
    result.path = path->get<std::string>();
    const std::string kindText = kind->get<std::string>();
    if (kindText == "s") {
        result.kind = OpKind::Set;
        const auto value = node.find("v");
        if (value == node.end()) {
            reason = "A change has no value";
            return false;
        }
        result.value = *value;
    } else if (kindText == "e") {
        result.kind = OpKind::Erase;
    } else {
        reason = "An edit has an unknown kind";
        return false;
    }
    const auto was = node.find("w");
    if (was != node.end()) {
        result.was = *was;
        result.wasMissing = false;
    }
    if (!validOp(result, reason)) {
        return false;
    }
    op = std::move(result);
    return true;
}

Json Document::emptyRoot() {
    Json root = Json::object();
    for (const char* name : kRoots) {
        root[name] = Json::object();
    }
    return root;
}

bool Document::validRoot(const Json& root, std::string& reason) {
    if (!root.is_object()) {
        reason = "The project is not an object";
        return false;
    }
    for (const auto& item : root.items()) {
        if (!rootAllowed(item.key())) {
            reason = "The project has an unknown section";
            return false;
        }
        if (!item.value().is_object()) {
            reason = "A section of the project is not an object";
            return false;
        }
    }
    size_t nodes = 0;
    for (const auto& item : root.items()) {
        if (!scanValue(item.value(), 1, nodes, kMaxDocumentNodes, reason)) {
            return false;
        }
    }
    const auto cues = root.find("cues");
    if (cues != root.end()) {
        if (cues->size() > kMaxCueEntries) {
            reason = "The project has too many cues";
            return false;
        }
        for (const auto& item : cues->items()) {
            if (!validCueEntry(item.value())) {
                reason = "The project has a cue that is not valid";
                return false;
            }
        }
    }
    if (jsonText(root).size() > kMaxDocumentBytes) {
        reason = "The project is too large";
        return false;
    }
    return true;
}

Document::Document() : root_(emptyRoot()) {
    recount();
}

Document::Document(Json root) : root_(std::move(root)) {
    std::string reason;
    if (!validRoot(root_, reason)) {
        root_ = emptyRoot();
    }
    for (const char* name : kRoots) {
        if (!root_.contains(name)) {
            root_[name] = Json::object();
        }
    }
    recount();
}

void Document::recount() {
    bytes_ = jsonText(root_).size();
    const auto cues = root_.find("cues");
    cues_ = cues != root_.end() && cues->is_object() ? cues->size() : 0;
}

bool Document::replaceRoot(Json root, std::string& reason) {
    if (!validRoot(root, reason)) {
        return false;
    }
    for (const char* name : kRoots) {
        if (!root.contains(name)) {
            root[name] = Json::object();
        }
    }
    root_ = std::move(root);
    recount();
    return true;
}

Outcome Document::apply(const Op& op, Policy policy, ApplyInfo& info) {
    info = ApplyInfo{};
    if (!validOp(op, info.reason)) {
        return Outcome::Invalid;
    }
    const Json* current = findPath(root_, op.path);
    if (current != nullptr) {
        info.replaced = *current;
        info.hadReplaced = true;
    }
    if (op.kind == OpKind::Set ? (current != nullptr && *current == op.value) : current == nullptr) {
        return Outcome::Same;
    }
    const bool agrees = op.wasMissing ? current == nullptr : (current != nullptr && *current == op.was);
    if (!agrees && policy == Policy::Hold) {
        info.reason = "The value was changed by someone else";
        return Outcome::Conflict;
    }
    const std::vector<std::string> parts = splitPath(op.path);
    const bool addsKey = current == nullptr;
    if (op.kind == OpKind::Set && parts[0] == "cues" && parts.size() == 2 && addsKey && cues_ >= kMaxCueEntries) {
        info.reason = "The project has too many cues";
        return Outcome::Invalid;
    }
    const size_t before = current != nullptr ? dumpSize(*current) : 0;
    const size_t after = op.kind == OpKind::Set ? dumpSize(op.value) + (addsKey ? parts.back().size() + 4 : 0) : 0;
    if (bytes_ + after > kMaxDocumentBytes + before) {
        info.reason = "The project is too large";
        return Outcome::Invalid;
    }
    if (op.kind == OpKind::Set) {
        if (!setPath(root_, op.path, op.value, false)) {
            info.reason = "The place for this value no longer exists";
            return Outcome::Stale;
        }
    } else {
        erasePath(root_, op.path);
    }
    bytes_ = bytes_ + after - std::min(bytes_, before + (op.kind == OpKind::Erase ? parts.back().size() + 4 : 0));
    if (parts[0] == "cues" && parts.size() == 2) {
        if (op.kind == OpKind::Set && addsKey) {
            ++cues_;
        } else if (op.kind == OpKind::Erase && cues_ > 0) {
            --cues_;
        }
    }
    return agrees ? Outcome::Applied : Outcome::Overwrote;
}

std::vector<Op> diffDocuments(const Json& from, const Json& to) {
    std::vector<Op> out;
    if (!from.is_object() || !to.is_object()) {
        return out;
    }
    diffNode(Path(), &from, &to, out);
    return out;
}

std::vector<Difference> compareThreeWay(const Json& base, const Json& mine, const Json& theirs) {
    const std::vector<Op> mineOps = diffDocuments(base, mine);
    const std::vector<Op> theirOps = diffDocuments(base, theirs);
    Flat a;
    Flat b;
    for (const Op& op : mineOps) {
        a.ops[op.path] = &op;
    }
    for (const Op& op : theirOps) {
        b.ops[op.path] = &op;
    }
    std::vector<Path> order;
    for (const auto& item : a.ops) {
        order.push_back(item.first);
    }
    for (const auto& item : b.ops) {
        order.push_back(item.first);
    }
    std::sort(order.begin(), order.end(), [](const Path& x, const Path& y) {
        const size_t dx = static_cast<size_t>(std::count(x.begin(), x.end(), '/'));
        const size_t dy = static_cast<size_t>(std::count(y.begin(), y.end(), '/'));
        return dx != dy ? dx < dy : x < y;
    });
    order.erase(std::unique(order.begin(), order.end()), order.end());

    std::vector<Difference> result;
    std::vector<Path> chosen;
    for (const Path& path : order) {
        bool covered = false;
        for (const Path& done : chosen) {
            if (pathCovers(done, path)) {
                covered = true;
                break;
            }
        }
        if (covered) {
            continue;
        }
        const bool inMine = a.ops.count(path) > 0;
        const bool inTheirs = b.ops.count(path) > 0;
        const bool overlap = (inMine && (inTheirs || b.hasDescendant(path))) || (inTheirs && (inMine || a.hasDescendant(path)));
        Difference entry;
        entry.path = path;
        const Json* baseValue = findPath(base, path);
        const Json* mineValue = findPath(mine, path);
        const Json* theirValue = findPath(theirs, path);
        entry.baseMissing = baseValue == nullptr;
        entry.mineMissing = mineValue == nullptr;
        entry.theirsMissing = theirValue == nullptr;
        if (baseValue != nullptr) {
            entry.base = *baseValue;
        }
        if (mineValue != nullptr) {
            entry.mine = *mineValue;
        }
        if (theirValue != nullptr) {
            entry.theirs = *theirValue;
        }
        if (!overlap) {
            entry.kind = inMine ? Difference::Kind::Mine : Difference::Kind::Theirs;
        } else {
            const bool equal = (mineValue == nullptr && theirValue == nullptr) || (mineValue != nullptr && theirValue != nullptr && *mineValue == *theirValue);
            entry.kind = equal ? Difference::Kind::Same : Difference::Kind::Conflict;
        }
        result.push_back(std::move(entry));
        chosen.push_back(path);
    }
    return result;
}

}
