#include "core/resoport.hpp"
#include "core/float_chars.hpp"

#include "core/resoport_blend.hpp"
#include "core/sha256.hpp"
#include "media/media_image.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <ctime>
#include <fstream>
#include <system_error>
#include <tuple>
#include <unordered_map>

namespace nvj::resoport {

namespace fs = std::filesystem;

const std::string* XmlNode::attribute(const std::string& name) const {
    for (const auto& item : attributes) {
        if (item.first == name) {
            return &item.second;
        }
    }
    return nullptr;
}

namespace {

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool isNameChar(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) != 0 || c == '_' || c == '-' || c == ':' || c == '.' || u >= 0x80;
}

void appendUtf8(std::string& out, unsigned long code) {
    if (code == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
        out.push_back('?');
    } else if (code < 0x80) {
        out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

std::string decodeEntities(const char* data, size_t length) {
    std::string out;
    out.reserve(length);
    size_t i = 0;
    while (i < length) {
        if (data[i] != '&') {
            out.push_back(data[i]);
            ++i;
            continue;
        }
        size_t end = i + 1;
        while (end < length && end - i <= 12 && data[end] != ';') {
            ++end;
        }
        if (end >= length || data[end] != ';') {
            out.push_back('&');
            ++i;
            continue;
        }
        const std::string entity(data + i + 1, end - i - 1);
        if (entity == "lt") {
            out.push_back('<');
        } else if (entity == "gt") {
            out.push_back('>');
        } else if (entity == "amp") {
            out.push_back('&');
        } else if (entity == "quot") {
            out.push_back('"');
        } else if (entity == "apos") {
            out.push_back('\'');
        } else if (entity.size() >= 2 && entity[0] == '#') {
            unsigned long code = 0;
            const bool hex = entity[1] == 'x' || entity[1] == 'X';
            const char* first = entity.data() + (hex ? 2 : 1);
            const char* last = entity.data() + entity.size();
            const auto parsed = std::from_chars(first, last, code, hex ? 16 : 10);
            if (parsed.ec == std::errc() && parsed.ptr == last && first != last) {
                appendUtf8(out, code);
            } else {
                out.append(data + i, end - i + 1);
            }
        } else {
            out.append(data + i, end - i + 1);
        }
        i = end + 1;
    }
    return out;
}

class Reader {
public:
    Reader(const std::string& text, XmlDocument& out) : text_(text), out_(out) {}

    bool run(std::string& error) {
        out_.nodes.clear();
        pos_ = 0;
        const size_t size = text_.size();
        if (size >= 3 && static_cast<unsigned char>(text_[0]) == 0xEF && static_cast<unsigned char>(text_[1]) == 0xBB && static_cast<unsigned char>(text_[2]) == 0xBF) {
            pos_ = 3;
        } else if (size >= 2 && ((static_cast<unsigned char>(text_[0]) == 0xFF && static_cast<unsigned char>(text_[1]) == 0xFE) || (static_cast<unsigned char>(text_[0]) == 0xFE && static_cast<unsigned char>(text_[1]) == 0xFF))) {
            error = "The file is encoded as UTF-16, only UTF-8 is supported";
            return false;
        }
        bool rootClosed = false;
        while (pos_ < size) {
            if (text_[pos_] != '<') {
                const size_t next = text_.find('<', pos_);
                pos_ = next == std::string::npos ? size : next;
                continue;
            }
            if (startsWith("<?")) {
                if (!skipPast("?>", 2, error)) {
                    return false;
                }
            } else if (startsWith("<!--")) {
                if (!skipPast("-->", 4, error)) {
                    return false;
                }
            } else if (startsWith("<![CDATA[")) {
                if (!skipPast("]]>", 9, error)) {
                    return false;
                }
            } else if (startsWith("<!DOCTYPE")) {
                const size_t close = text_.find('>', pos_);
                if (close == std::string::npos) {
                    error = "Unterminated document type declaration";
                    return false;
                }
                if (text_.substr(pos_, close - pos_).find('[') != std::string::npos) {
                    error = "Document type declarations with definitions are not supported";
                    return false;
                }
                pos_ = close + 1;
            } else if (startsWith("<!")) {
                error = "Unsupported markup declaration";
                return false;
            } else if (startsWith("</")) {
                if (!endTag(error)) {
                    return false;
                }
                if (stack_.empty()) {
                    rootClosed = true;
                }
            } else {
                if (rootClosed) {
                    error = "More than one root element";
                    return false;
                }
                bool closedRoot = false;
                if (!startTag(error, closedRoot)) {
                    return false;
                }
                if (closedRoot) {
                    rootClosed = true;
                }
            }
        }
        if (!stack_.empty()) {
            error = "The file ends inside an element";
            return false;
        }
        if (out_.nodes.empty()) {
            error = "The file contains no element";
            return false;
        }
        return true;
    }

private:
    bool startsWith(const char* prefix) const {
        return text_.compare(pos_, std::char_traits<char>::length(prefix), prefix) == 0;
    }

    bool skipPast(const char* terminator, size_t from, std::string& error) {
        const size_t found = text_.find(terminator, pos_ + from);
        if (found == std::string::npos) {
            error = "Unterminated markup";
            return false;
        }
        pos_ = found + std::char_traits<char>::length(terminator);
        return true;
    }

    void skipSpace() {
        while (pos_ < text_.size() && isSpace(text_[pos_])) {
            ++pos_;
        }
    }

    bool readName(std::string& name) {
        const size_t begin = pos_;
        if (pos_ < text_.size() && (std::isdigit(static_cast<unsigned char>(text_[pos_])) != 0 || text_[pos_] == '-' || text_[pos_] == '.')) {
            return false;
        }
        while (pos_ < text_.size() && isNameChar(text_[pos_]) && pos_ - begin <= 256) {
            ++pos_;
        }
        if (pos_ == begin || pos_ - begin > 256) {
            return false;
        }
        name.assign(text_, begin, pos_ - begin);
        return true;
    }

    bool endTag(std::string& error) {
        pos_ += 2;
        std::string name;
        if (!readName(name)) {
            error = "Malformed closing tag";
            return false;
        }
        skipSpace();
        if (pos_ >= text_.size() || text_[pos_] != '>') {
            error = "Malformed closing tag";
            return false;
        }
        ++pos_;
        if (stack_.empty() || out_.nodes[static_cast<size_t>(stack_.back())].tag != name) {
            error = "Closing tag does not match its opening tag";
            return false;
        }
        stack_.pop_back();
        return true;
    }

    bool startTag(std::string& error, bool& closedRoot) {
        ++pos_;
        if (out_.nodes.size() >= kMaxNodes) {
            error = "The file has too many elements";
            return false;
        }
        if (stack_.size() >= static_cast<size_t>(kMaxDepth)) {
            error = "The elements are nested too deeply";
            return false;
        }
        XmlNode node;
        if (!readName(node.tag)) {
            error = "Malformed opening tag";
            return false;
        }
        node.parent = stack_.empty() ? -1 : stack_.back();
        while (true) {
            skipSpace();
            if (pos_ >= text_.size()) {
                error = "The file ends inside a tag";
                return false;
            }
            if (text_[pos_] == '>') {
                ++pos_;
                const int index = static_cast<int>(out_.nodes.size());
                attach(node);
                out_.nodes.push_back(std::move(node));
                stack_.push_back(index);
                return true;
            }
            if (text_[pos_] == '/') {
                if (pos_ + 1 >= text_.size() || text_[pos_ + 1] != '>') {
                    error = "Malformed tag";
                    return false;
                }
                pos_ += 2;
                closedRoot = stack_.empty();
                attach(node);
                out_.nodes.push_back(std::move(node));
                return true;
            }
            std::string key;
            if (!readName(key)) {
                error = "Malformed attribute";
                return false;
            }
            skipSpace();
            if (pos_ >= text_.size() || text_[pos_] != '=') {
                error = "Attribute without a value";
                return false;
            }
            ++pos_;
            skipSpace();
            if (pos_ >= text_.size() || (text_[pos_] != '"' && text_[pos_] != '\'')) {
                error = "Attribute value without quotes";
                return false;
            }
            const char quote = text_[pos_];
            const size_t close = text_.find(quote, pos_ + 1);
            if (close == std::string::npos) {
                error = "Unterminated attribute value";
                return false;
            }
            if (node.attributes.size() >= kMaxAttributes) {
                error = "An element has too many attributes";
                return false;
            }
            const size_t length = close - pos_ - 1;
            std::string value;
            if (length <= kMaxValueLength) {
                value = decodeEntities(text_.data() + pos_ + 1, length);
            }
            bool duplicate = false;
            for (const auto& item : node.attributes) {
                if (item.first == key) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                node.attributes.emplace_back(std::move(key), std::move(value));
            }
            pos_ = close + 1;
        }
    }

    void attach(const XmlNode& node) {
        if (node.parent >= 0) {
            out_.nodes[static_cast<size_t>(node.parent)].children.push_back(static_cast<int>(out_.nodes.size()));
        }
    }

    const std::string& text_;
    XmlDocument& out_;
    size_t pos_ = 0;
    std::vector<int> stack_;
};

const std::string kEmpty;

const std::string& attr(const XmlDocument& xml, int node, const char* name) {
    if (node < 0) {
        return kEmpty;
    }
    const std::string* value = xml.nodes[static_cast<size_t>(node)].attribute(name);
    return value ? *value : kEmpty;
}

int childWithTag(const XmlDocument& xml, int node, const char* tag) {
    if (node < 0) {
        return -1;
    }
    for (int child : xml.nodes[static_cast<size_t>(node)].children) {
        if (xml.nodes[static_cast<size_t>(child)].tag == tag) {
            return child;
        }
    }
    return -1;
}

int firstDescendant(const XmlDocument& xml, int node, const char* tag) {
    if (node < 0) {
        return -1;
    }
    std::vector<int> pending{node};
    while (!pending.empty()) {
        const int current = pending.back();
        pending.pop_back();
        const XmlNode& item = xml.nodes[static_cast<size_t>(current)];
        if (current != node && item.tag == tag) {
            return current;
        }
        for (auto it = item.children.rbegin(); it != item.children.rend(); ++it) {
            pending.push_back(*it);
        }
    }
    return -1;
}

int namedParameter(const XmlDocument& xml, int node, const char* name) {
    if (node < 0) {
        return -1;
    }
    std::vector<int> pending{node};
    while (!pending.empty()) {
        const int current = pending.back();
        pending.pop_back();
        const XmlNode& item = xml.nodes[static_cast<size_t>(current)];
        if ((item.tag == "Param" || item.tag == "ParamRange") && attr(xml, current, "name") == name) {
            return current;
        }
        for (auto it = item.children.rbegin(); it != item.children.rend(); ++it) {
            pending.push_back(*it);
        }
    }
    return -1;
}

bool toInt(const std::string& text, int& value) {
    if (text.empty()) {
        return false;
    }
    int parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        return false;
    }
    value = parsed;
    return true;
}

bool toFloat(const std::string& text, float& value) {
    if (text.empty()) {
        return false;
    }
    double parsed = 0.0;
    const auto result = floatFromChars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || !std::isfinite(parsed)) {
        return false;
    }
    value = static_cast<float>(parsed);
    return true;
}

std::string lowerCase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string fileNameOf(const std::string& path) {
    const size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

std::string onDiskPath(const fs::path& file) {
    const fs::path normal = file.lexically_normal();
    const fs::path parent = normal.parent_path();
    const std::string want = lowerCase(pathToUtf8(normal.filename()));
    std::error_code ec;
    fs::path alike;
    for (fs::directory_iterator it(parent, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path name = it->path().filename();
        if (name == normal.filename()) {
            return pathToUtf8(normal);
        }
        if (alike.empty() && lowerCase(pathToUtf8(name)) == want) {
            alike = name;
        }
    }
    return pathToUtf8(alike.empty() ? normal : parent / alike);
}

enum class FileKind { None, Regular, Link };

FileKind kindOf(const fs::path& file) {
    std::error_code ec;
    const fs::file_status status = fs::symlink_status(file, ec);
    if (ec) {
        return FileKind::None;
    }
    if (fs::is_symlink(status)) {
        return FileKind::Link;
    }
    return fs::is_regular_file(status) ? FileKind::Regular : FileKind::None;
}

bool mediaName(const std::string& name) {
    return isImageFileName(name) || isVideoFileName(name);
}

bool hasParentSteps(const std::string& path) {
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find_first_of("/\\", start);
        if (end == std::string::npos) {
            end = path.size();
        }
        if (path.compare(start, end - start, "..") == 0) {
            return true;
        }
        start = end + 1;
    }
    return false;
}

std::string deckName(const XmlDocument& xml, int deck) {
    const int params = childWithTag(xml, deck, "Params");
    const int name = namedParameter(xml, params, "Name");
    return attr(xml, name, "value");
}

std::string tidyName(const std::string& text, size_t limit = 64) {
    std::string out;
    for (unsigned char c : text) {
        if (c >= 0x20 && c != 0x7F) {
            out.push_back(static_cast<char>(c));
        }
        if (out.size() >= limit) {
            break;
        }
    }
    if (out.size() >= limit && text.size() > out.size()) {
        size_t back = out.size();
        while (back > 0 && (static_cast<unsigned char>(out[back - 1]) & 0xC0u) == 0x80u) {
            --back;
        }
        if (back > 0 && static_cast<unsigned char>(out[back - 1]) >= 0xC0u) {
            --back;
        }
        out.resize(back);
    }
    while (!out.empty() && isSpace(out.back())) {
        out.pop_back();
    }
    return out;
}


std::string shortValue(const std::string& text, size_t limit) {
    std::string out;
    for (unsigned char c : text) {
        if (c >= 0x20 && c != 0x7F) {
            out.push_back(static_cast<char>(c));
        }
        if (out.size() >= limit) {
            out += "...";
            break;
        }
    }
    return out;
}

std::string sampleOf(const XmlNode& node) {
    std::string out;
    size_t shown = 0;
    for (const auto& item : node.attributes) {
        if (shown >= 4 || out.size() >= kMaxSampleLength) {
            break;
        }
        if (!out.empty()) {
            out += ' ';
        }
        out += shortValue(item.first, 24) + "=\"" + shortValue(item.second, 40) + "\"";
        ++shown;
    }
    if (out.size() > kMaxSampleLength) {
        out.resize(kMaxSampleLength);
    }
    return out;
}

struct PathStat {
    int count = 0;
    std::vector<std::string> attributes;
    std::vector<std::string> samples;
};

void markNode(const XmlDocument& xml, std::vector<char>& used, int node) {
    while (node >= 0 && !used[static_cast<size_t>(node)]) {
        used[static_cast<size_t>(node)] = 1;
        node = xml.nodes[static_cast<size_t>(node)].parent;
    }
}

void collectParameters(const XmlDocument& xml, int node, EffectEntry& entry) {
    std::vector<int> pending{node};
    while (!pending.empty() && entry.parameters.size() < kMaxEffectParameters) {
        const int current = pending.back();
        pending.pop_back();
        const XmlNode& item = xml.nodes[static_cast<size_t>(current)];
        if (current != node && (item.tag == "Param" || item.tag == "ParamRange")) {
            entry.parameters.emplace_back(shortValue(attr(xml, current, "name"), 40), shortValue(attr(xml, current, "value"), 40));
        }
        for (auto it = item.children.rbegin(); it != item.children.rend(); ++it) {
            pending.push_back(*it);
        }
    }
}

void buildInventory(const XmlDocument& xml, const std::vector<char>& used, const std::vector<int>& deckOf, Inventory& out) {
    out = Inventory{};
    out.nodes = xml.nodes.size();
    std::vector<int> groupOf(xml.nodes.size(), -1);
    {
        int seen = 0;
        for (int child : xml.nodes[0].children) {
            if (xml.nodes[static_cast<size_t>(child)].tag == "Group") {
                groupOf[static_cast<size_t>(child)] = seen++;
            }
        }
    }
    std::vector<std::string> pathNames;
    pathNames.push_back("(other paths)");
    std::unordered_map<std::string, int> pathIds;
    std::vector<int> pathOf(xml.nodes.size(), 0);
    std::vector<PathStat> stats(1);
    for (size_t i = 0; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        int parentPath = node.parent < 0 ? -1 : pathOf[static_cast<size_t>(node.parent)];
        int id = 0;
        if (parentPath != 0) {
            const std::string key = std::to_string(parentPath) + '\x1f' + node.tag;
            const auto found = pathIds.find(key);
            if (found != pathIds.end()) {
                id = found->second;
            } else if (pathNames.size() < kMaxTrackedPaths) {
                id = static_cast<int>(pathNames.size());
                pathNames.push_back((parentPath < 0 ? std::string() : pathNames[static_cast<size_t>(parentPath)] + "/") + shortValue(node.tag, 48));
                stats.emplace_back();
                pathIds.emplace(key, id);
            } else {
                out.pathsCapped = true;
            }
        }
        pathOf[i] = id;
        if (used[i]) {
            ++out.readNodes;
            continue;
        }
        ++out.unreadNodes;
        PathStat& stat = stats[static_cast<size_t>(id)];
        ++stat.count;
        for (const auto& item : node.attributes) {
            if (stat.attributes.size() < kMaxPathAttributes && std::find(stat.attributes.begin(), stat.attributes.end(), item.first) == stat.attributes.end()) {
                stat.attributes.push_back(shortValue(item.first, 40));
            }
        }
        if (stat.samples.size() < kMaxPathSamples && !node.attributes.empty()) {
            stat.samples.push_back(sampleOf(node));
        }
    }

    std::vector<int> order;
    for (size_t i = 0; i < stats.size(); ++i) {
        if (stats[i].count > 0) {
            order.push_back(static_cast<int>(i));
        }
    }
    out.unreadPaths = order.size();
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        if (stats[static_cast<size_t>(a)].count != stats[static_cast<size_t>(b)].count) {
            return stats[static_cast<size_t>(a)].count > stats[static_cast<size_t>(b)].count;
        }
        return pathNames[static_cast<size_t>(a)] < pathNames[static_cast<size_t>(b)];
    });
    for (size_t k = 0; k < order.size() && k < kMaxInventoryPaths; ++k) {
        PathSummary summary;
        summary.path = pathNames[static_cast<size_t>(order[k])];
        summary.count = stats[static_cast<size_t>(order[k])].count;
        summary.attributes = std::move(stats[static_cast<size_t>(order[k])].attributes);
        summary.samples = std::move(stats[static_cast<size_t>(order[k])].samples);
        out.unread.push_back(std::move(summary));
    }

    std::map<std::string, int> sources;
    for (size_t i = 0; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        if (node.tag == "VideoSource") {
            const std::string& type = attr(xml, static_cast<int>(i), "type");
            if (sources.size() < 64 || sources.count(shortValue(type, 48)) > 0) {
                ++sources[shortValue(type, 48)];
            }
            continue;
        }
        if (node.tag != "RenderPass" || attr(xml, static_cast<int>(i), "baseType") != "Effect") {
            continue;
        }
        const bool transform = attr(xml, static_cast<int>(i), "type") == "TransformEffect";
        if (transform) {
            ++out.transformsTotal;
        } else {
            ++out.effectsTotal;
        }
        if (out.effects.size() >= kMaxEffectEntries) {
            continue;
        }
        EffectEntry entry;
        entry.name = shortValue(attr(xml, static_cast<int>(i), "name"), 48);
        entry.type = shortValue(attr(xml, static_cast<int>(i), "type"), 48);
        int owner = node.parent;
        while (owner >= 0) {
            const std::string& tag = xml.nodes[static_cast<size_t>(owner)].tag;
            if (tag == "Clip" || tag == "Layer" || tag == "Group") {
                break;
            }
            owner = xml.nodes[static_cast<size_t>(owner)].parent;
        }
        if (owner >= 0 && xml.nodes[static_cast<size_t>(owner)].tag == "Group") {
            entry.group = groupOf[static_cast<size_t>(owner)];
        } else if (owner >= 0) {
            toInt(attr(xml, owner, "layerIndex"), entry.layer);
            if (xml.nodes[static_cast<size_t>(owner)].tag == "Clip") {
                toInt(attr(xml, owner, "columnIndex"), entry.column);
                entry.deck = deckOf[static_cast<size_t>(owner)];
            }
        }
        collectParameters(xml, static_cast<int>(i), entry);
        out.effects.push_back(std::move(entry));
    }
    for (const auto& item : sources) {
        out.sourceTypes.emplace_back(item.first, item.second);
    }
}

}

bool parseXml(const std::string& text, XmlDocument& out, std::string& error) {
    Reader reader(text, out);
    if (!reader.run(error)) {
        out.nodes.clear();
        return false;
    }
    return true;
}

bool parseDocument(const std::string& text, Document& out, std::string& error) {
    XmlDocument xml;
    if (!parseXml(text, xml, error)) {
        return false;
    }
    if (xml.nodes[0].tag != "Composition") {
        error = "This is not a Resolume composition";
        return false;
    }
    out = Document{};
    std::vector<char> used(xml.nodes.size(), 0);
    markNode(xml, used, 0);
    out.name = attr(xml, 0, "name");
    toInt(attr(xml, 0, "numDecks"), out.declaredDecks);
    toInt(attr(xml, 0, "numLayers"), out.declaredLayers);
    toInt(attr(xml, 0, "numColumns"), out.declaredColumns);

    const int version = childWithTag(xml, 0, "versionInfo");
    out.application = attr(xml, version, "name");
    toInt(attr(xml, version, "majorVersion"), out.versionMajor);
    toInt(attr(xml, version, "minorVersion"), out.versionMinor);
    toInt(attr(xml, version, "microVersion"), out.versionMicro);
    markNode(xml, used, version);
    out.adapter = adapterFor(out.application, out.versionMajor, out.versionMinor, out.versionMicro);

    const int info = childWithTag(xml, 0, "CompositionInfo");
    toInt(attr(xml, info, "width"), out.width);
    toInt(attr(xml, info, "height"), out.height);
    markNode(xml, used, info);

    int layerCount = 0;
    int deckCount = 0;
    const auto readBlend = [&](int track, std::string& blend, float& opacity) {
        if (track < 0) {
            return;
        }
        markNode(xml, used, track);
        for (int item : xml.nodes[static_cast<size_t>(track)].children) {
            if (xml.nodes[static_cast<size_t>(item)].tag == "ChoosableMixer" && attr(xml, item, "name") == "Blend") {
                markNode(xml, used, item);
                const int pass = childWithTag(xml, item, "RenderPass");
                blend = attr(xml, pass, "type");
                markNode(xml, used, pass);
                float value = 1.0f;
                const int param = namedParameter(xml, pass, "Opacity");
                if (param >= 0 && toFloat(attr(xml, param, "value"), value)) {
                    opacity = std::clamp(value, 0.0f, 1.0f);
                    markNode(xml, used, param);
                }
                break;
            }
        }
    };
    for (int child : xml.nodes[0].children) {
        const std::string& tag = xml.nodes[static_cast<size_t>(child)].tag;
        if (tag == "Layer") {
            LayerInfo layer;
            layer.index = layerCount;
            toInt(attr(xml, child, "layerIndex"), layer.index);
            ++layerCount;
            markNode(xml, used, child);
            toInt(attr(xml, child, "layerGroup"), layer.group);
            layer.xmlNode = child;
            readBlend(childWithTag(xml, child, "VideoTrack"), layer.blend, layer.opacity);
            out.layers.push_back(std::move(layer));
        } else if (tag == "Group") {
            GroupInfo group;
            group.xmlNode = child;
            markNode(xml, used, child);
            readBlend(childWithTag(xml, child, "VideoTrack"), group.blend, group.opacity);
            out.groups.push_back(std::move(group));
        } else if (tag == "Deck") {
            DeckInfo deck;
            deck.name = tidyName(deckName(xml, child));
            markNode(xml, used, child);
            if (!deck.name.empty()) {
                markNode(xml, used, namedParameter(xml, childWithTag(xml, child, "Params"), "Name"));
            }
            const int index = deckCount;
            ++deckCount;
            out.decks.push_back(std::move(deck));
            for (int item : xml.nodes[static_cast<size_t>(child)].children) {
                if (xml.nodes[static_cast<size_t>(item)].tag != "Clip") {
                    continue;
                }
                ClipInfo clip;
                clip.deck = index;
                if (!toInt(attr(xml, item, "layerIndex"), clip.layer) || !toInt(attr(xml, item, "columnIndex"), clip.column)) {
                    continue;
                }
                clip.xmlNode = item;
                clip.id = "d" + std::to_string(index + 1) + "-l" + std::to_string(clip.layer + 1) + "-c" + std::to_string(clip.column + 1);
                const int source = firstDescendant(xml, item, "VideoSource");
                if (source < 0) {
                    continue;
                }
                const std::string& type = attr(xml, source, "type");
                if (type == "VideoFormatReaderSource") {
                    clip.source = SourceKind::Media;
                    clip.path = attr(xml, source, "fileName");
                    if (clip.path.empty()) {
                        clip.path = attr(xml, firstDescendant(xml, item, "VideoFile"), "value");
                    }
                } else if (type == "GeneratorVideoSource") {
                    clip.source = SourceKind::Generator;
                    for (int pass : xml.nodes[static_cast<size_t>(source)].children) {
                        if (xml.nodes[static_cast<size_t>(pass)].tag == "RenderPass" && attr(xml, pass, "baseType") == "Generator") {
                            clip.generatorType = attr(xml, pass, "type");
                            if (isTextGenerator(clip.generatorType)) {
                                const int passParams = childWithTag(xml, pass, "Params");
                                if (passParams >= 0) {
                                    for (int param : xml.nodes[static_cast<size_t>(passParams)].children) {
                                        const std::string& paramName = attr(xml, param, "name");
                                        if (xml.nodes[static_cast<size_t>(param)].tag == "ParamText" && paramName == "Text" && !clip.textFound) {
                                            const std::string* value = xml.nodes[static_cast<size_t>(param)].attribute("value");
                                            if (value != nullptr) {
                                                clip.text = value->size() > kMaxImportedText ? value->substr(0, kMaxImportedText) : *value;
                                                clip.textFound = true;
                                            }
                                        } else if (!paramName.empty() && clip.generatorParams.size() < 32) {
                                            clip.generatorParams.push_back(paramName);
                                        }
                                    }
                                }
                            }
                            break;
                        }
                    }
                } else if (type == "CompositionRouterVideoSource") {
                    clip.source = SourceKind::Router;
                }
                const int params = childWithTag(xml, item, "Params");
                const int nameParam = namedParameter(xml, params, "Name");
                clip.name = tidyName(attr(xml, nameParam, "value"));
                markNode(xml, used, item);
                markNode(xml, used, source);
                if (!clip.name.empty()) {
                    markNode(xml, used, nameParam);
                }
                if (clip.source == SourceKind::Media && attr(xml, source, "fileName").empty()) {
                    markNode(xml, used, firstDescendant(xml, item, "VideoFile"));
                }
                out.clips.push_back(std::move(clip));
            }
        }
    }

    for (size_t i = 0; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        if (node.tag == "RenderPass" && attr(xml, static_cast<int>(i), "baseType") == "Effect" && attr(xml, static_cast<int>(i), "type") != "TransformEffect") {
            ++out.effectPasses;
        }
    }

    const int tempo = childWithTag(xml, 0, "TempoController");
    if (tempo >= 0) {
        out.tempoControllerEmpty = xml.nodes[static_cast<size_t>(tempo)].children.empty();
        for (const char* name : {"Tempo", "BPM"}) {
            const int param = namedParameter(xml, tempo, name);
            float value = 0.0f;
            if (param >= 0 && toFloat(attr(xml, param, "value"), value)) {
                if (value >= 40.0f && value <= 240.0f) {
                    out.bpm = value;
                    markNode(xml, used, param);
                    break;
                }
                if (!out.tempoOutOfRange) {
                    out.tempoOutOfRange = true;
                    out.tempoRejected = value;
                }
            }
        }
    }
    std::vector<int> deckOf(xml.nodes.size(), -1);
    int deckSeen = 0;
    for (size_t i = 1; i < xml.nodes.size(); ++i) {
        const int parent = xml.nodes[i].parent;
        if (parent == 0 && xml.nodes[i].tag == "Deck") {
            deckOf[i] = deckSeen++;
        } else if (parent > 0) {
            deckOf[i] = deckOf[static_cast<size_t>(parent)];
        }
    }
    buildInventory(xml, used, deckOf, out.inventory);
    readFields(xml, out);
    readEffects(xml, out);
    readAutomation(xml, out);
    return true;
}

bool loadDocument(const std::string& fileUtf8, Document& out, std::string& error) {
    const fs::path path = pathFromUtf8(fileUtf8);
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) {
        error = "The file does not exist";
        return false;
    }
    const auto size = fs::file_size(path, ec);
    if (ec) {
        error = "The file cannot be read";
        return false;
    }
    if (size > kMaxFileBytes) {
        error = "The file is larger than 192 MiB";
        return false;
    }
    std::vector<uint8_t> bytes;
    std::string readError;
    if (!readFileBytes(path, static_cast<size_t>(kMaxFileBytes), bytes, readError)) {
        error = readError.empty() ? "The file cannot be read" : readError;
        return false;
    }
    const std::string text(bytes.begin(), bytes.end());
    return parseDocument(text, out, error);
}

int blendModeFor(const std::string& resolumeName, bool& known) {
    known = true;
    if (blendKey(resolumeName).empty()) {
        return BlendNormal;
    }
    const BlendRow* row = findBlendRow(resolumeName);
    if (row != nullptr) {
        return row->target;
    }
    known = false;
    return BlendNormal;
}

namespace {

int hexValue(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

std::string percentDecoded(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() && hexValue(text[i + 1]) >= 0 && hexValue(text[i + 2]) >= 0) {
            out.push_back(static_cast<char>(hexValue(text[i + 1]) * 16 + hexValue(text[i + 2])));
            i += 2;
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

bool nextCodePoint(const std::string& text, size_t& index, unsigned long& code) {
    const unsigned char first = static_cast<unsigned char>(text[index]);
    size_t length = 1;
    unsigned long value = first;
    if (first >= 0xF0 && first <= 0xF4) {
        length = 4;
        value = first & 0x07u;
    } else if (first >= 0xE0) {
        length = 3;
        value = first & 0x0Fu;
    } else if (first >= 0xC2) {
        length = 2;
        value = first & 0x1Fu;
    } else if (first >= 0x80) {
        code = 0xFFFD;
        ++index;
        return false;
    }
    if (length > 1) {
        if (index + length > text.size()) {
            code = 0xFFFD;
            ++index;
            return false;
        }
        for (size_t k = 1; k < length; ++k) {
            const unsigned char next = static_cast<unsigned char>(text[index + k]);
            if ((next & 0xC0u) != 0x80u) {
                code = 0xFFFD;
                ++index;
                return false;
            }
            value = (value << 6) | (next & 0x3Fu);
        }
    }
    code = value;
    index += length;
    return true;
}

unsigned long lowerCode(unsigned long code) {
    if (code >= 'A' && code <= 'Z') {
        return code + 32;
    }
    if (code >= 0xC0 && code <= 0xDE && code != 0xD7) {
        return code + 32;
    }
    if (code >= 0x391 && code <= 0x3A9 && code != 0x3A2) {
        return code + 32;
    }
    if (code >= 0x410 && code <= 0x42F) {
        return code + 32;
    }
    if (code >= 0x400 && code <= 0x40F) {
        return code + 80;
    }
    if (code >= 0x100 && code <= 0x17F && code != 0x130 && code != 0x131 && code != 0x138 && code != 0x149 && code != 0x178 && code != 0x17F) {
        const bool pairedOdd = (code >= 0x139 && code <= 0x148) || (code >= 0x179 && code <= 0x17E);
        if (pairedOdd) {
            return (code % 2 == 1) ? code + 1 : code;
        }
        return (code % 2 == 0) ? code + 1 : code;
    }
    return code;
}

unsigned long composedCode(unsigned long base, unsigned long mark) {
    struct Entry {
        unsigned long base;
        unsigned long mark;
        unsigned long result;
    };
    static const Entry table[] = {
        {'a', 0x300, 0xE0}, {'e', 0x300, 0xE8}, {'i', 0x300, 0xEC}, {'o', 0x300, 0xF2}, {'u', 0x300, 0xF9},
        {'a', 0x301, 0xE1}, {'e', 0x301, 0xE9}, {'i', 0x301, 0xED}, {'o', 0x301, 0xF3}, {'u', 0x301, 0xFA}, {'y', 0x301, 0xFD},
        {'a', 0x302, 0xE2}, {'e', 0x302, 0xEA}, {'i', 0x302, 0xEE}, {'o', 0x302, 0xF4}, {'u', 0x302, 0xFB},
        {'a', 0x303, 0xE3}, {'n', 0x303, 0xF1}, {'o', 0x303, 0xF5},
        {'a', 0x308, 0xE4}, {'e', 0x308, 0xEB}, {'i', 0x308, 0xEF}, {'o', 0x308, 0xF6}, {'u', 0x308, 0xFC}, {'y', 0x308, 0xFF},
        {'a', 0x30A, 0xE5}, {'c', 0x327, 0xE7}};
    for (const Entry& entry : table) {
        if (entry.base == base && entry.mark == mark) {
            return entry.result;
        }
    }
    return 0;
}

}

std::string foldName(const std::string& utf8) {
    std::vector<unsigned long> codes;
    codes.reserve(utf8.size());
    size_t index = 0;
    while (index < utf8.size()) {
        unsigned long code = 0;
        nextCodePoint(utf8, index, code);
        code = lowerCode(code);
        if (!codes.empty() && code >= 0x300 && code <= 0x36F) {
            const unsigned long composed = composedCode(codes.back(), code);
            if (composed != 0) {
                codes.back() = composed;
                continue;
            }
        }
        codes.push_back(code);
    }
    std::string out;
    out.reserve(utf8.size());
    for (unsigned long code : codes) {
        appendUtf8(out, code);
    }
    return out;
}

RecordedPath parseRecordedPath(const std::string& recorded) {
    RecordedPath out;
    out.original = recorded.size() > kMaxRecordedPath ? recorded.substr(0, kMaxRecordedPath) : recorded;
    std::string text = out.original;
    while (!text.empty() && (isSpace(text.front()) || text.front() == '"')) {
        text.erase(text.begin());
    }
    while (!text.empty() && (isSpace(text.back()) || text.back() == '"')) {
        text.pop_back();
    }
    if (text.size() >= 7 && lowerCase(text.substr(0, 7)) == "file://") {
        out.uri = true;
        text.erase(0, 7);
        if (text.size() >= 10 && lowerCase(text.substr(0, 10)) == "localhost/") {
            text.erase(0, 9);
        }
        text = percentDecoded(text);
        if (text.size() >= 3 && text[0] == '/' && std::isalpha(static_cast<unsigned char>(text[1])) && text[2] == ':') {
            text.erase(0, 1);
        }
    }
    for (char& c : text) {
        if (c == '\\') {
            c = '/';
        }
    }
    out.native = text;
    size_t skip = 0;
    if (text.size() >= 2 && std::isalpha(static_cast<unsigned char>(text[0])) && text[1] == ':') {
        out.windowsStyle = true;
        out.absolute = text.size() == 2 || text[2] == '/';
        skip = 2;
    } else if (text.size() >= 2 && text[0] == '/' && text[1] == '/') {
        out.windowsStyle = true;
        out.absolute = true;
    } else if (!text.empty() && text[0] == '/') {
        out.absolute = true;
    }
    size_t start = skip;
    while (start <= text.size()) {
        size_t end = text.find('/', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string part = text.substr(start, end - start);
        if (part == "..") {
            out.parentSteps = true;
        } else if (!part.empty() && part != ".") {
            out.components.push_back(part);
        }
        start = end + 1;
    }
    if (!out.components.empty()) {
        out.name = out.components.back();
    }
    return out;
}

AdapterInfo adapterFor(const std::string& application, int major, int minor, int micro) {
    AdapterInfo out;
    const std::string app = lowerCase(application);
    const bool resolume = app.find("resolume") != std::string::npos || app.find("arena") != std::string::npos || app.find("avenue") != std::string::npos;
    out.versions = "7.22.4 (saved by Arena), 7.29.0 (made by a script)";
    if (resolume && major == 7) {
        out.id = "resolume-7";
        out.verified = (minor == 22 && micro == 4) || (minor == 29 && micro == 0);
        out.note = out.verified ? "this version was read from a real or scripted file when the adapter was written" : "version 7." + std::to_string(minor) + "." + std::to_string(micro) + " was not checked against a real file, it is read with the layout of 7.22.4 and 7.29.0";
    } else if (resolume) {
        out.id = "resolume-unknown";
        out.note = "major version " + std::to_string(major) + " was never seen, it is read with the layout of version 7 and anything unexpected ends up in the list of unread elements";
    } else {
        out.id = "unknown";
        out.note = "the application name is not Resolume Arena or Avenue, the file is read with the layout of version 7";
    }
    return out;
}

MediaFinder::MediaFinder(const std::string& compositionFileUtf8, const std::vector<std::string>& extraFoldersUtf8) {
    std::error_code ec;
    const fs::path parent = pathFromUtf8(compositionFileUtf8).parent_path();
    if (!parent.empty() && fs::is_directory(parent, ec)) {
        roots_.push_back(pathToUtf8(parent));
    }
    for (const std::string& folder : extraFoldersUtf8) {
        if (!folder.empty() && fs::is_directory(pathFromUtf8(folder), ec) && std::find(roots_.begin(), roots_.end(), folder) == roots_.end()) {
            roots_.push_back(folder);
        }
    }
}

bool MediaFinder::insideRoots(const std::string& fileUtf8) const {
    std::error_code ec;
    const fs::path file = pathFromUtf8(fileUtf8).lexically_normal();
    for (const std::string& root : roots_) {
        const fs::path relative = file.lexically_relative(pathFromUtf8(root).lexically_normal());
        if (!relative.empty() && *relative.begin() != "..") {
            return true;
        }
    }
    return false;
}

void MediaFinder::buildIndex() {
    indexed_ = true;
    size_t visited = 0;
    for (const std::string& root : roots_) {
        std::error_code ec;
        const fs::path rootPath = pathFromUtf8(root);
        fs::recursive_directory_iterator it(rootPath, fs::directory_options::skip_permission_denied, ec);
        const fs::recursive_directory_iterator end;
        while (!ec && it != end) {
            if (cancelled()) {
                return;
            }
            if (visited >= kMaxSearchEntries) {
                capped_ = true;
                break;
            }
            ++visited;
            if (it.depth() >= kMaxSearchDepth) {
                it.disable_recursion_pending();
            }
            const std::string name = pathToUtf8(it->path().filename());
            if (mediaName(name)) {
                const FileKind kind = kindOf(it->path());
                if (kind == FileKind::Regular) {
                    std::vector<MediaCandidate>& list = byName_[foldName(name)];
                    const std::string file = pathToUtf8(it->path());
                    const bool known = std::any_of(list.begin(), list.end(), [&](const MediaCandidate& item) { return item.file == file; });
                    if (!known && list.size() < kMaxCandidates) {
                        MediaCandidate candidate;
                        candidate.file = file;
                        candidate.relative = pathToUtf8(it->path().lexically_relative(rootPath));
                        std::error_code sizeEc;
                        const auto size = fs::file_size(it->path(), sizeEc);
                        candidate.size = sizeEc ? 0 : static_cast<unsigned long long>(size);
                        list.push_back(std::move(candidate));
                    } else if (!known) {
                        capped_ = true;
                    }
                } else if (kind == FileKind::Link) {
                    ++linksSkipped_;
                }
            }
            it.increment(ec);
        }
    }
}

namespace {

std::vector<std::string> directoryParts(const std::string& relative) {
    RecordedPath parsed = parseRecordedPath(relative);
    if (!parsed.components.empty()) {
        parsed.components.pop_back();
    }
    return parsed.components;
}

int trailingMatches(const std::vector<std::string>& wanted, const std::vector<std::string>& have) {
    int score = 0;
    size_t a = wanted.size();
    size_t b = have.size();
    while (a > 0 && b > 0 && foldName(wanted[a - 1]) == foldName(have[b - 1])) {
        ++score;
        --a;
        --b;
    }
    return score;
}

}

MediaMatch MediaFinder::lookup(const std::string& recordedPath) {
    MediaMatch match;
    const RecordedPath recorded = parseRecordedPath(recordedPath);
    if (recorded.name.empty() || !mediaName(recorded.name)) {
        return match;
    }
    const std::string& native = recorded.native;
    if (recorded.absolute && !recorded.parentSteps) {
        const fs::path direct = pathFromUtf8(native);
        if (direct.is_absolute()) {
            const FileKind kind = kindOf(direct);
            if (kind == FileKind::Regular) {
                match.state = MatchState::Found;
                match.file = onDiskPath(direct);
                match.external = !insideRoots(match.file);
                match.how = "recorded path";
                return match;
            }
            linksSkipped_ += kind == FileKind::Link ? 1 : 0;
        }
    } else if (!recorded.absolute && !recorded.parentSteps) {
        for (const std::string& root : roots_) {
            const fs::path candidate = pathFromUtf8(root) / pathFromUtf8(native);
            const FileKind kind = kindOf(candidate);
            if (kind == FileKind::Regular) {
                match.state = MatchState::Found;
                match.file = onDiskPath(candidate);
                match.how = "relative to the composition";
                return match;
            }
            linksSkipped_ += kind == FileKind::Link ? 1 : 0;
        }
    }

    std::vector<MediaCandidate> candidates;
    const auto addCandidate = [&candidates](MediaCandidate candidate) {
        const bool known = std::any_of(candidates.begin(), candidates.end(), [&](const MediaCandidate& item) { return item.file == candidate.file; });
        if (!known && candidates.size() < kMaxCandidates) {
            candidates.push_back(std::move(candidate));
        }
    };
    for (const std::string& root : roots_) {
        const fs::path flat = pathFromUtf8(root) / pathFromUtf8(recorded.name);
        const FileKind kind = kindOf(flat);
        if (kind == FileKind::Regular) {
            MediaCandidate candidate;
            candidate.file = onDiskPath(flat);
            candidate.relative = recorded.name;
            std::error_code ec;
            const auto size = fs::file_size(pathFromUtf8(candidate.file), ec);
            candidate.size = ec ? 0 : static_cast<unsigned long long>(size);
            addCandidate(std::move(candidate));
        } else if (kind == FileKind::Link) {
            ++linksSkipped_;
        }
    }
    if (!indexed_) {
        buildIndex();
    }
    const auto listed = byName_.find(foldName(recorded.name));
    if (listed != byName_.end()) {
        for (const MediaCandidate& item : listed->second) {
            addCandidate(item);
        }
    }
    if (candidates.empty()) {
        return match;
    }
    std::vector<std::string> wanted = recorded.components;
    wanted.pop_back();
    for (MediaCandidate& candidate : candidates) {
        candidate.score = trailingMatches(wanted, directoryParts(candidate.relative));
    }
    std::sort(candidates.begin(), candidates.end(), [](const MediaCandidate& a, const MediaCandidate& b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }
        return a.relative < b.relative;
    });
    match.candidates = candidates;
    if (candidates.size() == 1) {
        match.state = MatchState::Found;
        match.file = candidates[0].file;
        match.how = candidates[0].relative == recorded.name ? "next to the composition" : "name search";
        return match;
    }
    size_t tied = 1;
    while (tied < candidates.size() && candidates[tied].score == candidates[0].score) {
        ++tied;
    }
    if (tied == 1) {
        match.state = MatchState::Found;
        match.file = candidates[0].file;
        match.how = "folder names match";
        return match;
    }
    bool sameSize = true;
    for (size_t i = 1; i < tied; ++i) {
        sameSize = sameSize && candidates[i].size == candidates[0].size && candidates[0].size > 0;
    }
    if (sameSize) {
        std::string first;
        bool identical = sha256FileHex(pathFromUtf8(candidates[0].file), first);
        for (size_t i = 1; identical && i < tied; ++i) {
            std::string other;
            identical = sha256FileHex(pathFromUtf8(candidates[i].file), other) && other == first;
        }
        if (identical) {
            match.state = MatchState::Found;
            match.file = candidates[0].file;
            match.how = "identical copies";
            return match;
        }
    }
    match.state = MatchState::Ambiguous;
    match.candidates.assign(candidates.begin(), candidates.end());
    match.how = "several files with this name";
    return match;
}

std::string MediaFinder::find(const std::string& recordedPath) {
    const MediaMatch match = lookup(recordedPath);
    return match.state == MatchState::Found ? match.file : std::string();
}

std::vector<ResolvedClip> resolveClips(const Document& doc, MediaFinder& finder) {
    std::vector<ResolvedClip> out(doc.clips.size());
    std::unordered_map<std::string, ResolvedClip> memo;
    for (size_t i = 0; i < doc.clips.size(); ++i) {
        if (finder.cancelled()) {
            break;
        }
        const ClipInfo& clip = doc.clips[i];
        if (clip.source != SourceKind::Media) {
            continue;
        }
        const auto cached = memo.find(clip.path);
        if (cached != memo.end()) {
            out[i] = cached->second;
            continue;
        }
        ResolvedClip resolved;
        const RecordedPath recorded = parseRecordedPath(clip.path);
        if (recorded.name.empty() || !mediaName(recorded.name)) {
            resolved.unsupported = true;
        } else {
            const MediaMatch match = finder.lookup(clip.path);
            resolved.how = match.how;
            resolved.external = match.external;
            if (match.state == MatchState::Found) {
                resolved.file = match.file;
                if (match.candidates.size() > 1) {
                    resolved.candidates = match.candidates;
                }
            } else if (match.state == MatchState::Ambiguous) {
                resolved.ambiguous = true;
                resolved.candidates = match.candidates;
            } else {
                resolved.missing = true;
            }
        }
        memo.emplace(clip.path, resolved);
        out[i] = resolved;
    }
    return out;
}

bool chooseCandidate(std::vector<ResolvedClip>& resolved, const Document& doc, const std::string& recordedPath, const std::string& file) {
    bool changed = false;
    for (size_t i = 0; i < doc.clips.size() && i < resolved.size(); ++i) {
        if (doc.clips[i].path != recordedPath || !resolved[i].ambiguous) {
            continue;
        }
        const bool listed = std::any_of(resolved[i].candidates.begin(), resolved[i].candidates.end(), [&](const MediaCandidate& item) { return item.file == file; });
        if (!listed) {
            return false;
        }
        resolved[i].file = file;
        resolved[i].ambiguous = false;
        resolved[i].missing = false;
        resolved[i].how = "chosen by the user";
        changed = true;
    }
    return changed;
}

std::vector<std::string> externalFolders(const Document& doc, const std::vector<ResolvedClip>& resolved) {
    std::vector<std::string> out;
    for (size_t i = 0; i < doc.clips.size() && i < resolved.size(); ++i) {
        if (!resolved[i].external || resolved[i].file.empty()) {
            continue;
        }
        const std::string folder = pathToUtf8(pathFromUtf8(resolved[i].file).parent_path());
        if (out.size() < kMaxExternalFolders && std::find(out.begin(), out.end(), folder) == out.end()) {
            out.push_back(folder);
        }
    }
    return out;
}

nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report) {
    return buildComposition(doc, resolved, clipIndexFor, report, BuildOptions{});
}

nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report, const BuildOptions& options) {
    report = Report{};
    nvj::Composition comp;
    comp.name = tidyName(doc.name);
    if (comp.name.empty()) {
        comp.name = "Resolume composition";
    }
    if (doc.bpm >= 40.0f && doc.bpm <= 240.0f) {
        comp.bpm = doc.bpm;
        report.tempoTaken = true;
    }
    if (doc.width > 0 && doc.height > 0) {
        comp.resolution = resolutionIndexFor(doc.width, doc.height);
        const Resolution& chosen = kResolutions[static_cast<size_t>(comp.resolution)];
        report.resolutionMatched = chosen.width == doc.width && chosen.height == doc.height;
    }

    std::array<int, kLayerCount> blends{};
    std::array<float, kLayerCount> opacities{};
    opacities.fill(1.0f);
    std::set<std::string> unknown;
    const auto noteUnknown = [&](const std::string& name) {
        if (unknown.insert(name).second && report.unknownBlends.size() < kMaxReportNames) {
            report.unknownBlends.push_back(name);
        }
    };
    std::set<std::string> nameOnly;
    const auto noteNameOnly = [&](const std::string& name, bool isLayer) {
        const BlendRow* row = findBlendRow(name);
        if (row == nullptr || blendSeenInRealFile(*row)) {
            return;
        }
        if (isLayer) {
            ++report.layerBlendsNameOnly;
        }
        if (nameOnly.insert(name).second && report.blendsNameOnly.size() < kMaxReportNames) {
            report.blendsNameOnly.push_back(name);
        }
    };
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index < 0 || layer.index >= kLayerCount) {
            continue;
        }
        bool known = true;
        const int mode = blendModeFor(layer.blend, known);
        blends[static_cast<size_t>(layer.index)] = mode;
        opacities[static_cast<size_t>(layer.index)] = layer.opacity;
        if (known) {
            ++report.layerBlendsMapped;
            noteNameOnly(layer.blend, true);
        } else {
            noteUnknown(layer.blend);
        }
    }
    const int layerTotal = std::max(static_cast<int>(doc.layers.size()), doc.declaredLayers);
    int highestColumn = -1;
    report.layersSkipped = std::max(0, layerTotal - kLayerCount);
    report.columnsSkipped = std::max(0, doc.declaredColumns - kColumnCount);
    const int deckTotal = std::max(static_cast<int>(doc.decks.size()), doc.declaredDecks);
    report.decksSkipped = std::max(0, deckTotal - kDeckCount);
    const int deckLimit = std::min(deckTotal, kDeckCount);
    report.effectPasses = doc.effectPasses;
    report.transformPasses = static_cast<int>(std::min<size_t>(doc.inventory.transformsTotal, 2000000000u));

    std::array<int, kLayerCount> groupOfLayer{};
    for (const LayerInfo& layer : doc.layers) {
        if (layer.index < 0 || layer.index >= kLayerCount || layer.group < 0) {
            continue;
        }
        if (layer.group < kGroupCount && layer.group < static_cast<int>(doc.groups.size())) {
            groupOfLayer[static_cast<size_t>(layer.index)] = layer.group + 1;
            ++report.layersGrouped;
        } else {
            ++report.layersGroupLost;
        }
    }
    std::array<LayerGroup, kGroupCount> groupData;
    std::array<bool, kGroupCount> groupUsed{};
    for (int g = 0; g < kGroupCount; ++g) {
        for (int l = 0; l < kLayerCount; ++l) {
            if (groupOfLayer[static_cast<size_t>(l)] == g + 1) {
                groupUsed[static_cast<size_t>(g)] = true;
            }
        }
        if (!groupUsed[static_cast<size_t>(g)]) {
            continue;
        }
        const GroupInfo& source = doc.groups[static_cast<size_t>(g)];
        bool known = true;
        groupData[static_cast<size_t>(g)].blend = blendModeFor(source.blend, known);
        groupData[static_cast<size_t>(g)].opacity = source.opacity;
        ++report.groupsTaken;
        if (!known) {
            noteUnknown(source.blend);
        } else {
            noteNameOnly(source.blend, false);
        }
    }
    report.groupsSkipped = std::max(0, static_cast<int>(doc.groups.size()) - report.groupsTaken);

    const auto deckChosen = [&options](int deck) {
        return options.deckSelected.empty() || deck >= static_cast<int>(options.deckSelected.size()) || options.deckSelected[static_cast<size_t>(deck)];
    };
    std::vector<DeckData> decks(static_cast<size_t>(kDeckCount));
    FieldBuild fieldBuild;
    fieldBuild.applyApproximate = options.applyApproximate;
    fieldBuild.clipPlaced.assign(doc.clips.size(), 0);
    fieldBuild.groupTaken = groupUsed;
    std::array<bool, kDeckCount> used{};
    std::array<int, kDeckCount> deckCells{};
    for (int d = 0; d < deckLimit; ++d) {
        if (deckChosen(d)) {
            used[static_cast<size_t>(d)] = true;
        } else {
            ++report.decksDeselected;
        }
    }
    for (DeckData& deck : decks) {
        for (int l = 0; l < kLayerCount; ++l) {
            deck.layers[static_cast<size_t>(l)].blend = blends[static_cast<size_t>(l)];
            deck.layers[static_cast<size_t>(l)].opacity = opacities[static_cast<size_t>(l)];
            deck.layers[static_cast<size_t>(l)].group = groupOfLayer[static_cast<size_t>(l)];
        }
        deck.groups = groupData;
    }

    std::set<std::string> missingNames;
    std::set<std::string> unsupportedNames;
    std::set<std::string> ambiguousNames;
    std::set<std::string> externalNames;
    std::set<std::string> neededFiles;
    std::set<std::tuple<int, int, int>> taken;
    const auto addCell = [&report](const ClipInfo& clip, CellState state, const std::string& file, const ResolvedClip* item, bool placeholder) {
        ++report.cellsTotal;
        if (report.cells.size() < kMaxCellEntries) {
            CellResult cell;
            cell.id = clip.id;
            cell.deck = clip.deck;
            cell.layer = clip.layer;
            cell.column = clip.column;
            cell.state = state;
            cell.name = clip.name;
            cell.recordedPath = clip.path.size() > 260 ? clip.path.substr(0, 260) : clip.path;
            cell.file = file;
            cell.placeholder = placeholder;
            if (state == CellState::TextClip) {
                cell.text = clip.text.size() > 200 ? clip.text.substr(0, 200) : clip.text;
                cell.notTakenOver = clip.generatorParams;
            }
            if (item != nullptr) {
                cell.how = item->how;
                if (state == CellState::Ambiguous) {
                    for (const MediaCandidate& candidate : item->candidates) {
                        cell.candidates.push_back(candidate.file);
                    }
                }
            }
            report.cells.push_back(std::move(cell));
        }
    };
    const auto noteName = [](std::set<std::string>& seen, std::vector<std::string>& list, const std::string& name) {
        if (seen.insert(name).second && list.size() < kMaxReportNames) {
            list.push_back(name);
        }
    };
    const auto label = [&](Layer& layer, size_t column, const ClipInfo& clip, int index) {
        if (clip.name.empty() || !options.clipNameAt) {
            return;
        }
        std::string text = clip.name;
        clampCellLabel(text);
        if (text.empty()) {
            return;
        }
        layer.labels.set(column, std::move(text), options.clipNameAt(index));
        ++report.labelsKept;
    };
    const auto placeholder = [&](Layer& layer, size_t column, const ClipInfo& clip) {
        if (!options.placeholderFor) {
            return false;
        }
        const int index = options.placeholderFor(fileNameOf(clip.path));
        if (index < 0) {
            ++report.placeholdersLost;
            return false;
        }
        layer.setCell(column, index);
        label(layer, column, clip, index);
        ++report.placeholders;
        fieldBuild.clipPlaced[static_cast<size_t>(&clip - doc.clips.data())] = 1;
        return true;
    };

    for (size_t i = 0; i < doc.clips.size(); ++i) {
        const ClipInfo& clip = doc.clips[i];
        if (clip.deck < 0 || clip.deck >= kDeckCount || clip.deck >= deckLimit) {
            addCell(clip, CellState::Outside, std::string(), nullptr, false);
            continue;
        }
        if (clip.layer >= 0 && clip.layer < kLayerCount && clip.column >= 0 && clip.column < kColumnCount) {
            highestColumn = std::max(highestColumn, clip.column);
        }
        if (!deckChosen(clip.deck)) {
            ++report.clipsDeselected;
            addCell(clip, CellState::Deselected, std::string(), nullptr, false);
            continue;
        }
        if (clip.source == SourceKind::Generator) {
            const bool textClip = isTextGenerator(clip.generatorType) && clip.textFound && !clip.text.empty();
            const bool inGrid = clip.layer >= 0 && clip.layer < kLayerCount && clip.column >= 0 && clip.column < kColumnCount;
            const std::tuple<int, int, int> position(clip.deck, clip.layer, clip.column);
            if (textClip && !options.applyApproximate) {
                ++report.textClipsHeldBack;
                addCell(clip, CellState::Generator, std::string(), nullptr, false);
                continue;
            }
            if (textClip && inGrid && taken.count(position) == 0) {
                if (!options.textClipFor) {
                    ++report.clipsText;
                    addCell(clip, CellState::TextClip, std::string(), nullptr, false);
                    continue;
                }
                const int index = options.textClipFor(clip);
                if (index >= 0) {
                    Layer& layer = decks[static_cast<size_t>(clip.deck)].layers[static_cast<size_t>(clip.layer)];
                    taken.insert(position);
                    layer.setCell(static_cast<size_t>(clip.column), index);
                    label(layer, static_cast<size_t>(clip.column), clip, index);
                    ++deckCells[static_cast<size_t>(clip.deck)];
                    ++report.clipsText;
                    addCell(clip, CellState::TextClip, std::string(), nullptr, false);
                    fieldBuild.clipPlaced[i] = 1;
                    continue;
                }
            }
            ++report.clipsGenerator;
            addCell(clip, CellState::Generator, std::string(), nullptr, false);
            continue;
        }
        if (clip.source == SourceKind::Router) {
            ++report.clipsRouter;
            addCell(clip, CellState::Router, std::string(), nullptr, false);
            continue;
        }
        if (clip.source != SourceKind::Media) {
            ++report.clipsOther;
            addCell(clip, CellState::Other, std::string(), nullptr, false);
            continue;
        }
        const ResolvedClip item = i < resolved.size() ? resolved[i] : ResolvedClip{};
        const std::string shown = fileNameOf(clip.path);
        if (clip.layer < 0 || clip.layer >= kLayerCount || clip.column < 0 || clip.column >= kColumnCount) {
            addCell(clip, CellState::Outside, item.file, &item, false);
            ++report.clipsSkippedPosition;
            continue;
        }
        const std::tuple<int, int, int> position(clip.deck, clip.layer, clip.column);
        if (taken.count(position) > 0) {
            ++report.cellsCollided;
            addCell(clip, CellState::Collided, item.file, &item, false);
            continue;
        }
        Layer& layer = decks[static_cast<size_t>(clip.deck)].layers[static_cast<size_t>(clip.layer)];
        const size_t column = static_cast<size_t>(clip.column);
        if (item.unsupported) {
            addCell(clip, CellState::Unsupported, std::string(), &item, false);
            ++report.clipsUnsupported;
            noteName(unsupportedNames, report.unsupported, shown);
            continue;
        }
        if (item.ambiguous) {
            taken.insert(position);
            ++report.clipsAmbiguous;
            noteName(ambiguousNames, report.ambiguous, shown);
            const bool kept = placeholder(layer, column, clip);
            if (kept) {
                ++deckCells[static_cast<size_t>(clip.deck)];
            }
            addCell(clip, CellState::Ambiguous, std::string(), &item, kept);
            continue;
        }
        if (item.missing || item.file.empty()) {
            taken.insert(position);
            ++report.clipsMissing;
            noteName(missingNames, report.missing, shown);
            const bool kept = placeholder(layer, column, clip);
            if (kept) {
                ++deckCells[static_cast<size_t>(clip.deck)];
            }
            addCell(clip, CellState::Missing, std::string(), &item, kept);
            continue;
        }
        if (item.external && !options.allowExternal) {
            taken.insert(position);
            ++report.clipsExternal;
            noteName(externalNames, report.external, shown);
            const bool kept = placeholder(layer, column, clip);
            if (kept) {
                ++deckCells[static_cast<size_t>(clip.deck)];
            }
            addCell(clip, CellState::External, item.file, &item, kept);
            continue;
        }
        const int index = clipIndexFor(item.file);
        if (index < 0) {
            taken.insert(position);
            ++report.clipsMissing;
            noteName(missingNames, report.missing, shown);
            const bool kept = placeholder(layer, column, clip);
            if (kept) {
                ++deckCells[static_cast<size_t>(clip.deck)];
            }
            addCell(clip, CellState::Missing, item.file, &item, kept);
            continue;
        }
        taken.insert(position);
        layer.setCell(column, index);
        label(layer, column, clip, index);
        ++deckCells[static_cast<size_t>(clip.deck)];
        if (neededFiles.insert(item.file).second) {
            report.neededFiles.push_back(item.file);
        }
        addCell(clip, CellState::Imported, item.file, &item, false);
        ++report.clipsImported;
        fieldBuild.clipPlaced[i] = 1;
    }
    applyFields(doc, fieldBuild, decks, report);
    applyEffects(doc, fieldBuild, options.effectRows != nullptr ? *options.effectRows : effectRows(), decks, report);

    bool anyDeck = false;
    for (int d = 0; d < kDeckCount; ++d) {
        const size_t di = static_cast<size_t>(d);
        comp.deckUsed[di] = used[di];
        if (!used[di]) {
            continue;
        }
        anyDeck = true;
        comp.decks[di] = decks[di];
        if (d < static_cast<int>(doc.decks.size())) {
            comp.deckNames[di] = tidyName(doc.decks[di].name, 40);
            if (comp.deckNames[di] != doc.decks[di].name) {
                ++report.deckNamesCut;
            }
        }
        if (deckCells[di] == 0) {
            ++report.decksEmpty;
        }
        ++report.decksImported;
    }
    if (!anyDeck) {
        comp.deckUsed[0] = true;
        comp.decks[0] = decks[0];
    }
    comp.layerCount = std::clamp(layerTotal, kDefaultLayerCount, kLayerCount);
    comp.columnCount = std::clamp(std::max(doc.declaredColumns, highestColumn + 1), kDefaultColumnCount, kColumnCount);
    restoreDeck(comp, comp.decks[0]);
    comp.activeDeck = 0;
    normalizeDecks(comp);
    return comp;
}

std::vector<int> usedDecks(const nvj::Composition& imported) {
    std::vector<int> out;
    for (int d = 0; d < kDeckCount; ++d) {
        if (imported.deckUsed[static_cast<size_t>(d)]) {
            out.push_back(d);
        }
    }
    return out;
}

MergeResult mergeDecks(nvj::Composition& target, const nvj::Composition& imported, const std::vector<int>& importedDecks) {
    MergeResult out;
    target.decks[static_cast<size_t>(target.activeDeck)] = captureDeck(target);
    target.deckUsed[static_cast<size_t>(target.activeDeck)] = true;
    for (int d : importedDecks) {
        if (d < 0 || d >= kDeckCount || !imported.deckUsed[static_cast<size_t>(d)]) {
            continue;
        }
        int slot = -1;
        for (int s = 0; s < kDeckCount; ++s) {
            if (!target.deckUsed[static_cast<size_t>(s)]) {
                slot = s;
                break;
            }
        }
        if (slot < 0) {
            ++out.decksNoRoom;
            continue;
        }
        target.decks[static_cast<size_t>(slot)] = imported.decks[static_cast<size_t>(d)];
        target.deckNames[static_cast<size_t>(slot)] = imported.deckNames[static_cast<size_t>(d)];
        target.deckUsed[static_cast<size_t>(slot)] = true;
        out.slots.push_back(slot);
        ++out.decksPlaced;
    }
    if (out.decksPlaced > 0) {
        target.layerCount = std::clamp(std::max(target.layerCount, imported.layerCount), 1, kLayerCount);
        target.columnCount = std::clamp(std::max(target.columnCount, imported.columnCount), 1, kColumnCount);
    }
    return out;
}


const char* fidelityName(Fidelity fidelity) {
    switch (fidelity) {
    case Fidelity::Exact:
        return "exact";
    case Fidelity::Approximate:
        return "approximate";
    case Fidelity::NotSupported:
        break;
    }
    return "not supported";
}

bool isTextGenerator(const std::string& type) {
    return type == "BlockTextGenerator" || type == "TextGenerator";
}

const char* cellStateName(CellState state) {
    switch (state) {
    case CellState::Imported:
        return "imported";
    case CellState::Missing:
        return "media not found";
    case CellState::Unsupported:
        return "file type cannot be played";
    case CellState::Generator:
        return "generator, not imported";
    case CellState::Router:
        return "router, not imported";
    case CellState::Other:
        return "other source, not imported";
    case CellState::Outside:
        return "outside the decks, layers and columns of NyrexVJ";
    case CellState::Ambiguous:
        return "several files with this name, none chosen";
    case CellState::External:
        return "file outside the allowed folders";
    case CellState::Deselected:
        return "deck not chosen for the import";
    case CellState::Collided:
        return "same cell as an earlier clip, not placed";
    case CellState::TextClip:
        return "text generator, taken over as a text clip with its text only";
    }
    return "unknown";
}

std::vector<Classification> classify(const Document& doc, const Report& report) {
    std::vector<Classification> out;
    const auto add = [&out](const char* object, Fidelity fidelity, int count, const char* reason) {
        if (count > 0) {
            out.push_back(Classification{object, fidelity, count, reason});
        }
    };
    add("composition name", Fidelity::Exact, doc.name.empty() ? 0 : 1, "");
    add("tempo", report.merged ? Fidelity::NotSupported : Fidelity::Exact, report.tempoTaken ? 1 : 0, report.merged ? "merging keeps the tempo of the open composition" : "");
    add("tempo", Fidelity::NotSupported, !report.tempoTaken && doc.bpm <= 0.0f && !doc.tempoOutOfRange ? 1 : 0, doc.tempoControllerEmpty ? "the file stores no tempo, its tempo controller is empty, so the tempo of the open composition stays" : "no tempo between 40 and 240 BPM was found, the tempo of the open composition stays");
    char tempoText[160];
    std::snprintf(tempoText, sizeof(tempoText), "the file holds a tempo of %.2f BPM, which is outside 40 to 240 BPM, so the tempo of the open composition stays", static_cast<double>(doc.tempoRejected));
    add("tempo", Fidelity::NotSupported, !report.tempoTaken && doc.tempoOutOfRange ? 1 : 0, tempoText);
    if (doc.width > 0 && doc.height > 0) {
        add("picture size", report.merged ? Fidelity::NotSupported : (report.resolutionMatched ? Fidelity::Exact : Fidelity::Approximate), 1, report.merged ? "merging keeps the picture size of the open composition" : (report.resolutionMatched ? "" : "the size is not offered, 1920 x 1080 is used"));
    }
    add("decks", Fidelity::Exact, report.decksImported, "");
    add("empty decks kept with their name", Fidelity::Exact, report.decksEmpty, "");
    add("decks", Fidelity::NotSupported, report.decksSkipped, "NyrexVJ has 16 decks");
    add("decks", Fidelity::NotSupported, report.decksDeselected, "left out by the choice made before the import");
    add("columns", Fidelity::NotSupported, report.columnsSkipped, "NyrexVJ has 32 columns, the clips beyond them are listed as outside");
    const int layersTaken = std::min(static_cast<int>(doc.layers.size()), kLayerCount);
    add("layers (blend and opacity)", Fidelity::Exact, layersTaken, "");
    add("layers", Fidelity::NotSupported, report.layersSkipped, "NyrexVJ has 16 layers");
    add("layer blend mode", Fidelity::Exact, report.layerBlendsMapped - report.layerBlendsNameOnly, "");
    add("layer blend mode (name only)", Fidelity::Approximate, report.layerBlendsNameOnly, "the blend mode is taken over by its name, but no real Resolume file holds a blend mixer of this name, so the spelling and the look were not seen (RESOPORT_EVIDENCE.md)");
    add("layer groups (membership, blend mode, opacity)", Fidelity::Exact, report.groupsTaken, "");
    add("layer groups", Fidelity::NotSupported, report.groupsSkipped, "NyrexVJ has 8 groups, or no layer of the group is one of the 16 layers NyrexVJ has");
    add("layers in a group", Fidelity::NotSupported, report.layersGroupLost, "the group is beyond the 8 groups NyrexVJ has, the layer stays outside a group");
    add("layer blend mode", Fidelity::Approximate, static_cast<int>(report.unknownBlends.size()), "the blend mode has no known counterpart, Normal is used");
    add("media clips", Fidelity::Exact, report.clipsImported, "");
    add("clip names", Fidelity::Exact, report.labelsKept, "the name from Resolume is shown on the cell, the media file keeps its own name");
    add("media clips", Fidelity::NotSupported, report.clipsMissing, "the file was not found, the cell holds a missing clip with the recorded file name that can be linked again in the media manager");
    add("media clips", Fidelity::NotSupported, report.clipsAmbiguous, "several different files have this name and none was chosen, the cell holds a missing clip that can be linked again in the media manager");
    add("media clips", Fidelity::NotSupported, report.clipsExternal, "the file lies outside the folders that were named, it was not copied; allow its folder in the import dialog");
    add("media clips", Fidelity::NotSupported, report.clipsDeselected, "the clip belongs to a deck that was not chosen");
    add("cells with two clips", Fidelity::NotSupported, report.cellsCollided, "two clips use the same deck, layer and column, the first one is kept");
    add("missing clips kept as placeholders", Fidelity::Approximate, report.placeholders, "the cell exists, the picture is missing until the file is linked");
    add("missing clips that could not be kept", Fidelity::NotSupported, report.placeholdersLost, "no missing clip could be kept: NyrexVJ keeps a limited number of them, or the library already holds a different file under this name, the cell stays empty");
    if (!doc.adapter.verified) {
        out.push_back(Classification{"file version", Fidelity::Approximate, 1, doc.adapter.note});
    }
    add("media clips", Fidelity::NotSupported, report.clipsUnsupported, "the file type cannot be played by NyrexVJ");
    add("media clips", Fidelity::NotSupported, report.clipsSkippedPosition, "the cell lies outside the 16 layers and 32 columns");
    add("generator clips", Fidelity::NotSupported, report.clipsGenerator, "no verified counterpart, the parameters of a Resolume generator are not known");
    add("text generator clips", Fidelity::Approximate, report.clipsText, "taken over as a text clip with the text of the file; the font, size, position, rotation, colour and outline of the Resolume text are not verified, the text clip uses the defaults of NyrexVJ");
    add("text generator clips", Fidelity::NotSupported, report.textClipsHeldBack, "the text would become a text clip, which only happens when approximate values are switched on");
    add("router clips", Fidelity::NotSupported, report.clipsRouter, "a composition router has no counterpart in a file import");
    add("other clip sources", Fidelity::NotSupported, report.clipsOther, "the kind of source is not known");
    appendEffectClasses(doc, report, out);
    appendAutomationClasses(doc, report, out);
    appendFieldClasses(doc, report, out);
    add("other content of the file", Fidelity::NotSupported, static_cast<int>(std::min<size_t>(doc.inventory.unreadNodes, 2000000000u)), "not read; grouped by element in the report. The parameter envelopes, generators and composition settings that the files hold are read and listed in the section on automation and are not taken over; outputs, slices, mapping, masks, warping, the dashboard, MIDI, OSC, DMX and a show timeline are looked for by name and reported as found or not found, and nothing of them is converted");
    return out;
}

DedupeResult dedupeByContent(const std::vector<std::string>& files) {
    DedupeResult out;
    std::map<unsigned long long, std::vector<std::string>> bySize;
    std::set<std::string> seen;
    for (const std::string& file : files) {
        if (!seen.insert(file).second) {
            continue;
        }
        std::error_code ec;
        const auto size = fs::file_size(pathFromUtf8(file), ec);
        if (ec) {
            ++out.unreadable;
            out.canonical[file] = file;
            continue;
        }
        bySize[static_cast<unsigned long long>(size)].push_back(file);
    }
    for (auto& entry : bySize) {
        std::vector<std::string>& group = entry.second;
        std::sort(group.begin(), group.end());
        if (group.size() == 1 || entry.first == 0) {
            for (const std::string& file : group) {
                out.canonical[file] = file;
            }
            continue;
        }
        std::map<std::string, std::string> byHash;
        for (const std::string& file : group) {
            std::string hex;
            if (!sha256FileHex(pathFromUtf8(file), hex)) {
                ++out.unreadable;
                out.canonical[file] = file;
                continue;
            }
            const auto placed = byHash.emplace(hex, file);
            out.canonical[file] = placed.first->second;
            if (!placed.second) {
                ++out.merged;
                out.bytesSaved += entry.first;
            }
        }
    }
    return out;
}

std::string stampNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H-%M-%S", &local);
    return buffer;
}

namespace {

nlohmann::json classificationJson(const std::vector<Classification>& list) {
    nlohmann::json out = nlohmann::json::array();
    for (const Classification& item : list) {
        nlohmann::json entry;
        entry["object"] = item.object;
        entry["state"] = fidelityName(item.fidelity);
        entry["count"] = item.count;
        if (!item.reason.empty()) {
            entry["reason"] = item.reason;
        }
        out.push_back(std::move(entry));
    }
    return out;
}

std::string libraryNameOf(const ReportContext& context, const std::string& file) {
    if (!context.libraryNames || file.empty()) {
        return std::string();
    }
    const auto found = context.libraryNames->find(file);
    return found == context.libraryNames->end() ? std::string() : found->second;
}

}

std::string reportJson(const Document& doc, const Report& report, const ReportContext& context) {
    nlohmann::json root;
    root["format"] = "nyrexvj-resoport-report";
    root["version"] = 1;
    root["created"] = context.stamp;
    nlohmann::json source;
    source["file"] = context.sourceFile;
    if (!context.sourceSha256.empty()) {
        source["sha256"] = context.sourceSha256;
    }
    source["application"] = doc.application;
    source["version"] = std::to_string(doc.versionMajor) + "." + std::to_string(doc.versionMinor) + "." + std::to_string(doc.versionMicro);
    source["name"] = doc.name;
    source["width"] = doc.width;
    source["height"] = doc.height;
    source["tempo"] = doc.bpm;
    source["declaredDecks"] = doc.declaredDecks;
    source["declaredLayers"] = doc.declaredLayers;
    source["declaredColumns"] = doc.declaredColumns;
    nlohmann::json adapter;
    adapter["id"] = doc.adapter.id;
    adapter["verified"] = doc.adapter.verified;
    adapter["verifiedVersions"] = doc.adapter.versions;
    adapter["note"] = doc.adapter.note;
    source["adapter"] = std::move(adapter);
    root["source"] = std::move(source);

    nlohmann::json counts;
    counts["decksImported"] = report.decksImported;
    counts["decksSkipped"] = report.decksSkipped;
    counts["layersSkipped"] = report.layersSkipped;
    counts["clipsImported"] = report.clipsImported;
    counts["clipsMissing"] = report.clipsMissing;
    counts["clipsUnsupported"] = report.clipsUnsupported;
    counts["clipsGenerator"] = report.clipsGenerator;
    counts["clipsText"] = report.clipsText;
    counts["textClipsHeldBack"] = report.textClipsHeldBack;
    counts["clipsRouter"] = report.clipsRouter;
    counts["clipsOther"] = report.clipsOther;
    counts["clipsOutside"] = report.clipsSkippedPosition;
    counts["clipsAmbiguous"] = report.clipsAmbiguous;
    counts["clipsExternal"] = report.clipsExternal;
    counts["clipsDeselected"] = report.clipsDeselected;
    counts["cellsCollided"] = report.cellsCollided;
    counts["columnsSkipped"] = report.columnsSkipped;
    counts["decksDeselected"] = report.decksDeselected;
    counts["decksEmpty"] = report.decksEmpty;
    counts["placeholders"] = report.placeholders;
    counts["placeholdersLost"] = report.placeholdersLost;
    counts["clipNamesKept"] = report.labelsKept;
    counts["transforms"] = report.transformPasses;
    counts["layerBlendsMapped"] = report.layerBlendsMapped;
    counts["layerBlendsNameOnly"] = report.layerBlendsNameOnly;
    counts["groupsTaken"] = report.groupsTaken;
    counts["groupsSkipped"] = report.groupsSkipped;
    counts["layersGrouped"] = report.layersGrouped;
    counts["layersGroupLost"] = report.layersGroupLost;
    counts["duplicatesMerged"] = context.duplicatesMerged;
    counts["duplicateBytes"] = context.duplicateBytes;
    counts["linksSkipped"] = context.linksSkipped;
    root["counts"] = std::move(counts);
    root["classification"] = classificationJson(classify(doc, report));

    nlohmann::json cells = nlohmann::json::array();
    for (const CellResult& cell : report.cells) {
        nlohmann::json entry;
        entry["id"] = cell.id;
        entry["deck"] = cell.deck + 1;
        entry["layer"] = cell.layer + 1;
        entry["column"] = cell.column + 1;
        entry["state"] = cellStateName(cell.state);
        entry["name"] = cell.name;
        entry["recordedPath"] = cell.recordedPath;
        if (cell.state == CellState::TextClip) {
            entry["text"] = cell.text;
            entry["generator"] = "text";
            entry["notTakenOver"] = cell.notTakenOver;
        }
        if (cell.placeholder) {
            entry["placeholder"] = true;
        }
        if (!cell.how.empty()) {
            entry["found"] = cell.how;
        }
        if (!cell.candidates.empty()) {
            entry["candidates"] = cell.candidates;
        }
        if (!cell.file.empty()) {
            entry["file"] = cell.file;
            const std::string library = libraryNameOf(context, cell.file);
            if (!library.empty()) {
                entry["libraryFile"] = library;
            }
        }
        cells.push_back(std::move(entry));
    }
    root["cells"] = std::move(cells);
    root["cellsTotal"] = report.cellsTotal;

    nlohmann::json effects = nlohmann::json::array();
    for (const EffectEntry& effect : doc.inventory.effects) {
        nlohmann::json entry;
        entry["deck"] = effect.deck < 0 ? -1 : effect.deck + 1;
        entry["layer"] = effect.layer < 0 ? -1 : effect.layer + 1;
        entry["column"] = effect.column < 0 ? -1 : effect.column + 1;
        entry["group"] = effect.group < 0 ? -1 : effect.group + 1;
        entry["name"] = effect.name;
        entry["type"] = effect.type;
        nlohmann::json parameters = nlohmann::json::array();
        for (const auto& parameter : effect.parameters) {
            parameters.push_back({{"name", parameter.first}, {"value", parameter.second}});
        }
        entry["parameters"] = std::move(parameters);
        effects.push_back(std::move(entry));
    }
    root["effects"] = std::move(effects);
    root["effectsTotal"] = doc.inventory.effectsTotal;
    root["transformsTotal"] = doc.inventory.transformsTotal;
    root["fields"] = fieldsJson(doc, report);
    root["effectMapping"] = effectsJson(doc, report);
    root["automation"] = automationJson(doc, report);

    nlohmann::json sources = nlohmann::json::array();
    for (const auto& item : doc.inventory.sourceTypes) {
        sources.push_back({{"type", item.first}, {"clips", item.second}});
    }
    root["sourceTypes"] = std::move(sources);

    nlohmann::json unread;
    unread["nodes"] = doc.inventory.unreadNodes;
    unread["readNodes"] = doc.inventory.readNodes;
    unread["totalNodes"] = doc.inventory.nodes;
    unread["paths"] = doc.inventory.unreadPaths;
    unread["pathsCapped"] = doc.inventory.pathsCapped;
    unread["pathsListed"] = doc.inventory.unread.size();
    nlohmann::json listed = nlohmann::json::array();
    for (const PathSummary& path : doc.inventory.unread) {
        nlohmann::json entry;
        entry["path"] = path.path;
        entry["count"] = path.count;
        entry["attributes"] = path.attributes;
        entry["samples"] = path.samples;
        listed.push_back(std::move(entry));
    }
    unread["listed"] = std::move(listed);
    root["notMigrated"] = std::move(unread);

    nlohmann::json media;
    media["missing"] = report.missing;
    media["unsupported"] = report.unsupported;
    media["unknownBlends"] = report.unknownBlends;
    media["blendsNameOnly"] = report.blendsNameOnly;
    media["ambiguous"] = report.ambiguous;
    media["external"] = report.external;
    media["indexCapped"] = context.indexCapped;
    root["media"] = std::move(media);
    if (!context.backupName.empty()) {
        root["backup"] = context.backupName;
    }
    if (!context.mode.empty()) {
        root["mode"] = context.mode;
    }
    if (!context.outcome.empty()) {
        root["outcome"] = context.outcome;
    }
    if (!context.failures.empty()) {
        root["failures"] = context.failures;
    }
    return root.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string reportText(const Document& doc, const Report& report, const ReportContext& context) {
    std::string out;
    out += "ResoPort report " + context.stamp + "\n";
    out += "File: " + context.sourceFile + "\n";
    if (!context.sourceSha256.empty()) {
        out += "SHA-256: " + context.sourceSha256 + "\n";
    }
    out += "Made with " + doc.application + " " + std::to_string(doc.versionMajor) + "." + std::to_string(doc.versionMinor) + "." + std::to_string(doc.versionMicro) + ", composition '" + doc.name + "', " + std::to_string(doc.width) + " x " + std::to_string(doc.height) + "\n";
    if (!context.backupName.empty()) {
        out += "Backup of the open composition: preset '" + context.backupName + "'\n";
    }
    out += "\nWhat was taken over and what was not\n";
    for (const Classification& item : classify(doc, report)) {
        out += std::string("- ") + item.object + ": " + std::to_string(item.count) + " " + fidelityName(item.fidelity);
        if (!item.reason.empty()) {
            out += " (" + item.reason + ")";
        }
        out += "\n";
    }
    out += "\nFile format adapter: " + doc.adapter.id + (doc.adapter.verified ? " (verified)" : " (not verified)") + " - " + doc.adapter.note + "\n";
    if (!context.mode.empty()) {
        out += "Mode: " + context.mode + "\n";
    }
    if (!context.outcome.empty()) {
        out += "Result: " + context.outcome + "\n";
    }
    for (const std::string& failure : context.failures) {
        out += "- problem: " + failure + "\n";
    }
    out += "\nMedia: " + std::to_string(context.duplicatesMerged) + " duplicate files merged, " + std::to_string(context.linksSkipped) + " links skipped\n";
    const auto listNames = [&out](const char* title, const std::vector<std::string>& names) {
        if (names.empty()) {
            return;
        }
        out += std::string(title) + " (" + std::to_string(names.size()) + ")\n";
        for (const std::string& name : names) {
            out += "- " + name + "\n";
        }
    };
    listNames("Media not found", report.missing);
    listNames("Several files with this name, none chosen", report.ambiguous);
    listNames("Files outside the allowed folders", report.external);
    listNames("File types NyrexVJ cannot play", report.unsupported);
    listNames("Blend modes without a counterpart", report.unknownBlends);
    listNames("Blend modes taken over by their name only, no real Resolume file shows them", report.blendsNameOnly);
    out += "\nCells (" + std::to_string(report.cellsTotal) + ", " + std::to_string(report.cells.size()) + " listed)\n";
    for (const CellResult& cell : report.cells) {
        out += "- deck " + std::to_string(cell.deck + 1) + ", layer " + std::to_string(cell.layer + 1) + ", column " + std::to_string(cell.column + 1) + ": " + cellStateName(cell.state);
        if (!cell.name.empty()) {
            out += ", '" + cell.name + "'";
        }
        if (!cell.recordedPath.empty()) {
            out += ", recorded " + cell.recordedPath;
        }
        if (cell.placeholder) {
            out += ", kept as a missing clip";
        }
        if (cell.state == CellState::TextClip) {
            out += ", text '" + cell.text + "'";
            if (!cell.notTakenOver.empty()) {
                out += "; not taken over:";
                for (size_t k = 0; k < cell.notTakenOver.size(); ++k) {
                    out += (k == 0 ? " " : ", ") + cell.notTakenOver[k];
                }
            }
        }
        for (const std::string& candidate : cell.candidates) {
            out += "\n    candidate " + candidate;
        }
        const std::string library = libraryNameOf(context, cell.file);
        if (!library.empty()) {
            out += ", library " + library;
        }
        out += "\n";
    }
    out += "\nEffects (" + std::to_string(doc.inventory.effectsTotal) + " not transform, " + std::to_string(doc.inventory.transformsTotal) + " transform, " + std::to_string(doc.inventory.effects.size()) + " listed)\n";
    for (const EffectEntry& effect : doc.inventory.effects) {
        out += "- " + std::string(effect.deck >= 0 ? "deck " + std::to_string(effect.deck + 1) + ", " : "") + (effect.layer >= 0 ? "layer " + std::to_string(effect.layer + 1) : effect.group >= 0 ? "layer group " + std::to_string(effect.group + 1) : std::string("composition")) + (effect.column >= 0 ? ", column " + std::to_string(effect.column + 1) : std::string()) + ": " + effect.name + " (" + effect.type + ")";
        for (const auto& parameter : effect.parameters) {
            out += " " + parameter.first + "=" + parameter.second;
        }
        out += "\n";
    }
    out += fieldsText(doc, report);
    out += effectsText(doc, report);
    out += automationText(doc, report);
    out += "\nContent that was not read (" + std::to_string(doc.inventory.unreadNodes) + " of " + std::to_string(doc.inventory.nodes) + " elements, " + std::to_string(doc.inventory.unreadPaths) + " kinds, " + std::to_string(doc.inventory.unread.size()) + " listed" + (doc.inventory.pathsCapped ? ", the kinds beyond the limit are summed up as other paths" : "") + ")\n";
    for (const PathSummary& path : doc.inventory.unread) {
        out += "- " + path.path + " x" + std::to_string(path.count) + "\n";
        for (const std::string& sample : path.samples) {
            out += "    " + sample + "\n";
        }
    }
    return out;
}

bool writeReportFiles(const std::string& folderUtf8, const std::string& compositionName, const std::string& stamp, const std::string& json, const std::string& text, ReportFiles& written, std::string& error) {
    const fs::path folder = pathFromUtf8(folderUtf8);
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) {
        error = "The report folder cannot be created";
        return false;
    }
    std::string safe;
    for (unsigned char c : compositionName) {
        if (std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c >= 0x80) {
            safe.push_back(static_cast<char>(c));
        } else {
            safe.push_back('_');
        }
        if (safe.size() >= 40) {
            break;
        }
    }
    while (!safe.empty() && (safe.back() == ' ' || safe.back() == '.')) {
        safe.pop_back();
    }
    if (safe.empty()) {
        safe = "composition";
    }
    const std::string base = stamp + " " + safe;
    const fs::path jsonFile = folder / pathFromUtf8(base + ".json");
    const fs::path textFile = folder / pathFromUtf8(base + ".txt");
    for (const auto& item : {std::make_pair(jsonFile, &json), std::make_pair(textFile, &text)}) {
        std::ofstream out(item.first, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "The report cannot be written";
            return false;
        }
        out.write(item.second->data(), static_cast<std::streamsize>(item.second->size()));
        out.flush();
        if (!out) {
            error = "The report cannot be written";
            return false;
        }
    }
    written.json = pathToUtf8(jsonFile);
    written.text = pathToUtf8(textFile);

    std::vector<std::string> stems;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = pathToUtf8(it->path().filename());
        const bool dated = name.size() > 24 && std::isdigit(static_cast<unsigned char>(name[0])) && name[4] == '-' && name[7] == '-' && name[10] == ' ' && name[13] == '-' && name[16] == '-';
        if (dated && name.size() > 5 && name.compare(name.size() - 5, 5, ".json") == 0) {
            stems.push_back(name.substr(0, name.size() - 5));
        }
    }
    std::sort(stems.begin(), stems.end(), std::greater<std::string>());
    for (size_t i = kMaxReportFiles; i < stems.size(); ++i) {
        fs::remove(folder / pathFromUtf8(stems[i] + ".json"), ec);
        fs::remove(folder / pathFromUtf8(stems[i] + ".txt"), ec);
    }
    return true;
}

namespace {
const char kBackupPrefix[] = "ResoPort backup ";
}

std::string backupPresetName(const std::string& stamp) {
    return std::string(kBackupPrefix) + stamp;
}

bool isBackupPresetName(const std::string& name) {
    return name.rfind(kBackupPrefix, 0) == 0;
}

std::vector<std::string> backupsToRemove(const std::vector<std::string>& presetNames, size_t keep) {
    std::vector<std::string> backups;
    for (const std::string& name : presetNames) {
        if (isBackupPresetName(name)) {
            backups.push_back(name);
        }
    }
    std::sort(backups.begin(), backups.end(), std::greater<std::string>());
    if (backups.size() <= keep) {
        return {};
    }
    return std::vector<std::string>(backups.begin() + static_cast<std::ptrdiff_t>(keep), backups.end());
}

}
