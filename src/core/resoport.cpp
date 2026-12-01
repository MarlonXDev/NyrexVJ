#include "core/resoport.hpp"

#include "core/sha256.hpp"
#include "media/media_image.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <ctime>
#include <fstream>
#include <system_error>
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
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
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

std::string tidyName(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (c >= 0x20 && c != 0x7F) {
            out.push_back(static_cast<char>(c));
        }
        if (out.size() >= 64) {
            break;
        }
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
            readBlend(childWithTag(xml, child, "VideoTrack"), layer.blend, layer.opacity);
            out.layers.push_back(std::move(layer));
        } else if (tag == "Group") {
            GroupInfo group;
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
            if (param >= 0 && toFloat(attr(xml, param, "value"), value) && value >= 40.0f && value <= 240.0f) {
                out.bpm = value;
                markNode(xml, used, param);
                break;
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
    std::string key;
    for (unsigned char c : resolumeName) {
        if (std::isalnum(c) != 0) {
            key.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    known = true;
    if (key.empty() || key == "alpha" || key == "normal" || key == "over") {
        return BlendNormal;
    }
    if (key == "add") {
        return BlendAdd;
    }
    if (key == "screen") {
        return BlendScreen;
    }
    if (key == "multiply") {
        return BlendMultiply;
    }
    if (key == "subtract") {
        return BlendSubtract;
    }
    if (key == "difference") {
        return BlendDifference;
    }
    if (key == "exclusion") {
        return BlendExclusion;
    }
    if (key == "overlay") {
        return BlendOverlay;
    }
    if (key == "softlight") {
        return BlendSoftLight;
    }
    if (key == "hardlight") {
        return BlendHardLight;
    }
    if (key == "lighten") {
        return BlendLighten;
    }
    if (key == "darken") {
        return BlendDarken;
    }
    if (key == "colordodge") {
        return BlendColorDodge;
    }
    if (key == "linearburn") {
        return BlendLinearBurn;
    }
    known = false;
    return BlendNormal;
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

void MediaFinder::buildIndex() {
    indexed_ = true;
    size_t visited = 0;
    for (const std::string& root : roots_) {
        std::error_code ec;
        fs::recursive_directory_iterator it(pathFromUtf8(root), fs::directory_options::skip_permission_denied, ec);
        const fs::recursive_directory_iterator end;
        while (!ec && it != end && visited < kMaxSearchEntries) {
            ++visited;
            if (it.depth() >= kMaxSearchDepth) {
                it.disable_recursion_pending();
            }
            const std::string name = pathToUtf8(it->path().filename());
            if (mediaName(name)) {
                const FileKind kind = kindOf(it->path());
                if (kind == FileKind::Regular) {
                    byName_.emplace(lowerCase(name), pathToUtf8(it->path()));
                } else if (kind == FileKind::Link) {
                    ++linksSkipped_;
                }
            }
            it.increment(ec);
        }
    }
}

std::string MediaFinder::find(const std::string& recordedPath) {
    std::string path = recordedPath;
    if (path.rfind("file://", 0) == 0) {
        path.erase(0, 7);
    }
    if (path.empty() || !mediaName(fileNameOf(path))) {
        return std::string();
    }
    const fs::path direct = pathFromUtf8(path);
    if (direct.is_absolute()) {
        const FileKind kind = kindOf(direct);
        if (kind == FileKind::Regular) {
            return onDiskPath(direct);
        }
        linksSkipped_ += kind == FileKind::Link ? 1 : 0;
    } else if (!hasParentSteps(path)) {
        for (const std::string& root : roots_) {
            const fs::path candidate = pathFromUtf8(root) / direct;
            const FileKind kind = kindOf(candidate);
            if (kind == FileKind::Regular) {
                return onDiskPath(candidate);
            }
            linksSkipped_ += kind == FileKind::Link ? 1 : 0;
        }
    }
    const std::string name = fileNameOf(path);
    if (name.empty()) {
        return std::string();
    }
    for (const std::string& root : roots_) {
        const fs::path candidate = pathFromUtf8(root) / pathFromUtf8(name);
        const FileKind kind = kindOf(candidate);
        if (kind == FileKind::Regular) {
            return onDiskPath(candidate);
        }
        linksSkipped_ += kind == FileKind::Link ? 1 : 0;
    }
    if (!indexed_) {
        buildIndex();
    }
    const auto found = byName_.find(lowerCase(name));
    return found == byName_.end() ? std::string() : found->second;
}

std::vector<ResolvedClip> resolveClips(const Document& doc, MediaFinder& finder) {
    std::vector<ResolvedClip> out(doc.clips.size());
    std::unordered_map<std::string, ResolvedClip> memo;
    for (size_t i = 0; i < doc.clips.size(); ++i) {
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
        if (!mediaName(fileNameOf(clip.path))) {
            resolved.unsupported = true;
        } else {
            resolved.file = finder.find(clip.path);
            resolved.missing = resolved.file.empty();
        }
        memo.emplace(clip.path, resolved);
        out[i] = resolved;
    }
    return out;
}

nvj::Composition buildComposition(const Document& doc, const std::vector<ResolvedClip>& resolved, const std::function<int(const std::string& file)>& clipIndexFor, Report& report) {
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
        } else if (unknown.insert(layer.blend).second && report.unknownBlends.size() < kMaxListed) {
            report.unknownBlends.push_back(layer.blend);
        }
    }
    const int layerTotal = std::max(static_cast<int>(doc.layers.size()), doc.declaredLayers);
    report.layersSkipped = std::max(0, layerTotal - kLayerCount);
    const int deckTotal = std::max(static_cast<int>(doc.decks.size()), doc.declaredDecks);
    report.decksSkipped = std::max(0, deckTotal - kDeckCount);
    report.effectPasses = doc.effectPasses;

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
        if (!known && unknown.insert(source.blend).second && report.unknownBlends.size() < kMaxListed) {
            report.unknownBlends.push_back(source.blend);
        }
    }
    report.groupsSkipped = std::max(0, static_cast<int>(doc.groups.size()) - report.groupsTaken);

    std::array<DeckData, kDeckCount> decks;
    std::array<bool, kDeckCount> used{};
    used[0] = true;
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
    const auto addCell = [&report](const ClipInfo& clip, CellState state, const std::string& file) {
        ++report.cellsTotal;
        if (report.cells.size() < kMaxCellEntries) {
            CellResult cell;
            cell.deck = clip.deck;
            cell.layer = clip.layer;
            cell.column = clip.column;
            cell.state = state;
            cell.name = clip.name;
            cell.recordedPath = clip.path.size() > 260 ? clip.path.substr(0, 260) : clip.path;
            cell.file = file;
            report.cells.push_back(std::move(cell));
        }
    };
    for (size_t i = 0; i < doc.clips.size(); ++i) {
        const ClipInfo& clip = doc.clips[i];
        if (clip.deck < 0 || clip.deck >= kDeckCount) {
            addCell(clip, CellState::Outside, std::string());
            continue;
        }
        if (clip.source == SourceKind::Generator) {
            ++report.clipsGenerator;
            addCell(clip, CellState::Generator, std::string());
            continue;
        }
        if (clip.source == SourceKind::Router) {
            ++report.clipsRouter;
            addCell(clip, CellState::Router, std::string());
            continue;
        }
        if (clip.source != SourceKind::Media) {
            ++report.clipsOther;
            addCell(clip, CellState::Other, std::string());
            continue;
        }
        const ResolvedClip item = i < resolved.size() ? resolved[i] : ResolvedClip{};
        const std::string shown = fileNameOf(clip.path);
        if (item.unsupported) {
            addCell(clip, CellState::Unsupported, std::string());
            ++report.clipsUnsupported;
            if (unsupportedNames.insert(shown).second && report.unsupported.size() < kMaxListed) {
                report.unsupported.push_back(shown);
            }
            continue;
        }
        if (item.missing || item.file.empty()) {
            addCell(clip, CellState::Missing, std::string());
            ++report.clipsMissing;
            if (missingNames.insert(shown).second && report.missing.size() < kMaxListed) {
                report.missing.push_back(shown);
            }
            continue;
        }
        if (clip.layer < 0 || clip.layer >= kLayerCount || clip.column < 0 || clip.column >= kColumnCount) {
            addCell(clip, CellState::Outside, item.file);
            ++report.clipsSkippedPosition;
            continue;
        }
        const int index = clipIndexFor(item.file);
        if (index < 0) {
            addCell(clip, CellState::Missing, item.file);
            ++report.clipsMissing;
            if (missingNames.insert(shown).second && report.missing.size() < kMaxListed) {
                report.missing.push_back(shown);
            }
            continue;
        }
        decks[static_cast<size_t>(clip.deck)].layers[static_cast<size_t>(clip.layer)].setCell(static_cast<size_t>(clip.column), index);
        used[static_cast<size_t>(clip.deck)] = true;
        addCell(clip, CellState::Imported, item.file);
        ++report.clipsImported;
    }

    for (int d = 0; d < kDeckCount; ++d) {
        const size_t di = static_cast<size_t>(d);
        comp.deckUsed[di] = used[di];
        if (!used[di]) {
            continue;
        }
        comp.decks[di] = decks[di];
        if (d < static_cast<int>(doc.decks.size())) {
            comp.deckNames[di] = doc.decks[di].name;
        }
        ++report.decksImported;
    }
    restoreDeck(comp, comp.decks[0]);
    comp.activeDeck = 0;
    normalizeDecks(comp);
    return comp;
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
    add("tempo", Fidelity::Exact, report.tempoTaken ? 1 : 0, "");
    add("tempo", Fidelity::NotSupported, !report.tempoTaken && doc.bpm <= 0.0f ? 1 : 0, doc.tempoControllerEmpty ? "the file stores no tempo, its tempo controller is empty, so the tempo of the open composition stays" : "no tempo between 40 and 240 BPM was found, the tempo of the open composition stays");
    if (doc.width > 0 && doc.height > 0) {
        add("picture size", report.resolutionMatched ? Fidelity::Exact : Fidelity::Approximate, 1, report.resolutionMatched ? "" : "the size is not offered, the nearest one is used");
    }
    add("decks", Fidelity::Exact, report.decksImported, "");
    add("decks", Fidelity::NotSupported, report.decksSkipped, "NyrexVJ has 16 decks");
    const int layersTaken = std::min(static_cast<int>(doc.layers.size()), kLayerCount);
    add("layers (blend and opacity)", Fidelity::Exact, layersTaken, "");
    add("layers", Fidelity::NotSupported, report.layersSkipped, "NyrexVJ has 4 layers");
    add("layer blend mode", Fidelity::Exact, report.layerBlendsMapped, "");
    add("layer groups (membership, blend mode, opacity)", Fidelity::Exact, report.groupsTaken, "");
    add("layer groups", Fidelity::NotSupported, report.groupsSkipped, "NyrexVJ has 2 groups, or no layer of the group is one of the 4 layers NyrexVJ has");
    add("layers in a group", Fidelity::NotSupported, report.layersGroupLost, "the group is beyond the 2 groups NyrexVJ has, the layer stays outside a group");
    add("layer blend mode", Fidelity::Approximate, static_cast<int>(report.unknownBlends.size()), "the blend mode has no known counterpart, Normal is used");
    add("media clips", Fidelity::Exact, report.clipsImported, "");
    add("media clips", Fidelity::NotSupported, report.clipsMissing, "the file was not found, the cell stays empty");
    add("media clips", Fidelity::NotSupported, report.clipsUnsupported, "the file type cannot be played by NyrexVJ");
    add("media clips", Fidelity::NotSupported, report.clipsSkippedPosition, "the cell lies outside the 4 layers and 8 columns");
    add("generator clips", Fidelity::NotSupported, report.clipsGenerator, "no verified counterpart, the parameters of a Resolume generator are not known");
    add("router clips", Fidelity::NotSupported, report.clipsRouter, "a composition router has no counterpart in a file import");
    add("other clip sources", Fidelity::NotSupported, report.clipsOther, "the kind of source is not known");
    add("effects", Fidelity::NotSupported, static_cast<int>(doc.inventory.effectsTotal), "the parameter layout of Resolume effects is not verified with real files, so no effect is mapped; names and values are in the report");
    add("transform of layers and clips", Fidelity::NotSupported, static_cast<int>(doc.inventory.transformsTotal), "the transform is not read");
    add("other content of the file", Fidelity::NotSupported, static_cast<int>(std::min<size_t>(doc.inventory.unreadNodes, 2000000000u)), "not read; grouped by element in the report. Clip transport, triggers, autopilot, envelopes, dashboard, audio, MIDI, OSC, DMX, outputs, slices and fixtures are not verified with real files");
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
    root["source"] = std::move(source);

    nlohmann::json counts;
    counts["decksImported"] = report.decksImported;
    counts["decksSkipped"] = report.decksSkipped;
    counts["layersSkipped"] = report.layersSkipped;
    counts["clipsImported"] = report.clipsImported;
    counts["clipsMissing"] = report.clipsMissing;
    counts["clipsUnsupported"] = report.clipsUnsupported;
    counts["clipsGenerator"] = report.clipsGenerator;
    counts["clipsRouter"] = report.clipsRouter;
    counts["clipsOther"] = report.clipsOther;
    counts["clipsOutside"] = report.clipsSkippedPosition;
    counts["layerBlendsMapped"] = report.layerBlendsMapped;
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
        entry["deck"] = cell.deck + 1;
        entry["layer"] = cell.layer + 1;
        entry["column"] = cell.column + 1;
        entry["state"] = cellStateName(cell.state);
        entry["name"] = cell.name;
        entry["recordedPath"] = cell.recordedPath;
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
    root["media"] = std::move(media);
    if (!context.backupName.empty()) {
        root["backup"] = context.backupName;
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
    out += "\nMedia: " + std::to_string(context.duplicatesMerged) + " duplicate files merged, " + std::to_string(context.linksSkipped) + " links skipped\n";
    out += "\nCells (" + std::to_string(report.cellsTotal) + ", " + std::to_string(report.cells.size()) + " listed)\n";
    for (const CellResult& cell : report.cells) {
        out += "- deck " + std::to_string(cell.deck + 1) + ", layer " + std::to_string(cell.layer + 1) + ", column " + std::to_string(cell.column + 1) + ": " + cellStateName(cell.state);
        if (!cell.name.empty()) {
            out += ", '" + cell.name + "'";
        }
        if (!cell.recordedPath.empty()) {
            out += ", recorded " + cell.recordedPath;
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
    out += "\nContent that was not read (" + std::to_string(doc.inventory.unreadNodes) + " of " + std::to_string(doc.inventory.nodes) + " elements, " + std::to_string(doc.inventory.unreadPaths) + " kinds)\n";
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
