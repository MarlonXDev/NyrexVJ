#include "core/show_references.hpp"

#include "core/json_field.hpp"
#include "core/mask_images.hpp"
#include "core/node_inputs.hpp"
#include "core/node_transition.hpp"
#include "core/transition_names.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <functional>
#include <regex>

namespace nvj::show {

namespace {

using json = nlohmann::json;

constexpr size_t kMaxJsonText = 8u * 1024u * 1024u;
constexpr size_t kMaxShaderText = 256u * 1024u;
constexpr int kJsonDepth = 32;
constexpr const char* kSubtitleToken = "{subtitle ";
constexpr const char* kNodeInputsMark = "#pragma nyrexvj node ";

enum class Named {
    Clip,
    Effect,
    Transition,
    Mentioned,
    Mixer,
    Lut,
    Mask,
    Font,
    Subtitle,
    NodePicture,
    Live
};

using Visitor = std::function<bool(Named, std::string&)>;

bool visitName(std::string& name, Named what, const Visitor& visit) {
    return !name.empty() && visit(what, name);
}

bool visitName(json& value, Named what, const Visitor& visit) {
    if (!value.is_string()) {
        return false;
    }
    std::string name = value.get<std::string>();
    if (!visitName(name, what, visit)) {
        return false;
    }
    value = name;
    return true;
}

bool visitMember(json& node, const char* key, Named what, const Visitor& visit) {
    const auto member = node.find(key);
    return member != node.end() && visitName(*member, what, visit);
}

std::string endingOf(const std::string& name) {
    std::string ending = name.size() > 4 ? name.substr(name.size() - 4) : std::string();
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ending;
}

bool isFontFile(const std::string& name) {
    const std::string ending = endingOf(name);
    return ending == ".ttf" || ending == ".otf" || ending == ".ttc";
}

bool visitWords(std::string& words, const Visitor& visit) {
    const size_t markBytes = std::char_traits<char>::length(kSubtitleToken);
    bool changed = false;
    for (size_t at = words.find(kSubtitleToken); at != std::string::npos; at = words.find(kSubtitleToken, at)) {
        const size_t from = at + markBytes;
        const size_t to = words.find('}', from);
        if (to == std::string::npos) {
            break;
        }
        std::string name = words.substr(from, to - from);
        if (endingOf(name) == ".srt" && visit(Named::Subtitle, name)) {
            words.replace(from, to - from, name);
            changed = true;
        }
        at = from + name.size();
    }
    return changed;
}

bool visitWords(json& value, const Visitor& visit) {
    if (!value.is_string() || value.get_ref<const std::string&>().find(kSubtitleToken) == std::string::npos) {
        return false;
    }
    std::string words = value.get<std::string>();
    if (!visitWords(words, visit)) {
        return false;
    }
    value = words;
    return true;
}

bool visitFont(std::string& font, const Visitor& visit) {
    return isFontFile(font) && visit(Named::Font, font);
}

bool visitFont(json& value, const Visitor& visit) {
    return value.is_string() && isFontFile(value.get_ref<const std::string&>()) && visitName(value, Named::Font, visit);
}

template <typename VisitItem>
bool visitList(json& node, const char* key, const VisitItem& visitItem) {
    const auto list = node.is_object() ? node.find(key) : node.end();
    if (list == node.end() || !list->is_array()) {
        return false;
    }
    bool changed = false;
    for (json& item : *list) {
        changed = (item.is_object() && visitItem(item)) || changed;
    }
    return changed;
}

bool visitShow(json& node, const Visitor& visit);

bool visitShowMember(const std::string& key, json& value, const std::string& effect, const Visitor& visit) {
    if (key == "cells" && value.is_array()) {
        bool changed = false;
        for (json& cell : value) {
            changed = visitName(cell, Named::Clip, visit) || changed;
        }
        return changed;
    }
    if (!value.is_string()) {
        return visitShow(value, visit);
    }
    if (key == "effect") {
        return visitName(value, Named::Effect, visit);
    }
    if (key == "mixer") {
        return visitName(value, Named::Mixer, visit);
    }
    if (key == "resource" && effect == "LUT") {
        return visitName(value, Named::Lut, visit);
    }
    if (key == "resource" && effectReadsMaskImage(effect)) {
        return visitName(value, Named::Mask, visit);
    }
    if (key == "font") {
        return visitFont(value, visit);
    }
    if (isTransitionLibraryName(value.get_ref<const std::string&>())) {
        return visitName(value, key == "transition" || key == "customTransition" ? Named::Transition : Named::Mentioned, visit);
    }
    return visitWords(value, visit);
}

bool visitShow(json& node, const Visitor& visit) {
    bool changed = false;
    if (node.is_array()) {
        for (json& item : node) {
            changed = visitShow(item, visit) || changed;
        }
        return changed;
    }
    if (!node.is_object()) {
        return false;
    }
    const std::string effect = field::text(node, "effect");
    const bool effectOfLook = node.contains("slot") && node.contains("params");
    for (auto it = node.begin(); it != node.end(); ++it) {
        if (it.key() == "djs" && it.value().is_array()) {
            changed = visitList(node, "djs", [&visit](json& dj) {
                const bool logo = visitMember(dj, "logo", Named::Clip, visit);
                return visitMember(dj, "source", Named::Clip, visit) || logo;
            }) || changed;
        } else if (it.key() == "name" && effectOfLook) {
            changed = visitName(it.value(), Named::Mentioned, visit) || changed;
        } else {
            changed = visitShowMember(it.key(), it.value(), effect, visit) || changed;
        }
    }
    return changed;
}

bool visitTimeline(json& doc, const Visitor& visit) {
    return visitList(doc, "tracks", [&visit](json& track) {
        const std::string kind = field::text(track, "kind");
        if (kind == "column") {
            return false;
        }
        const Named what = kind == "effect" ? Named::Effect : Named::Clip;
        return visitList(track, "blocks", [&visit, what](json& block) { return visitMember(block, "source", what, visit); });
    });
}

bool visitClipList(json& doc, const Visitor& visit) {
    return visitList(doc, "items", [&visit](json& item) { return visitMember(item, "clip", Named::Clip, visit); });
}

bool visitMasks(json& node, const Visitor& visit) {
    bool changed = false;
    if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            const bool image = it.key() == "image" && it.value().is_string();
            changed = (image ? visitName(it.value(), Named::Mask, visit) : visitMasks(it.value(), visit)) || changed;
        }
    } else if (node.is_array()) {
        for (json& item : node) {
            changed = visitMasks(item, visit) || changed;
        }
    }
    return changed;
}

bool visitGraphNode(json& node, const Visitor& visit) {
    const std::string type = field::text(node, "type");
    if (type == "image") {
        return visitMember(node, "code", Named::NodePicture, visit);
    }
    if (type == "lut") {
        return visitMember(node, "code", Named::Lut, visit);
    }
    if (type == "video_picture") {
        return visitMember(node, "code", Named::Clip, visit);
    }
    if (type == "text_picture") {
        const auto font = node.find("font");
        const auto words = node.find("code");
        const bool fontChanged = font != node.end() && visitFont(*font, visit);
        return (words != node.end() && visitWords(*words, visit)) || fontChanged;
    }
    std::string source = type == "ndi_picture" ? "NDI" : type == "spout_picture" ? "Spout" : type == "camera_picture" ? "Camera" : "";
    visitName(source, Named::Live, visit);
    return false;
}

bool visitGraph(json& graph, const Visitor& visit) {
    const bool nodes = visitList(graph, "nodes", [&visit](json& node) { return visitGraphNode(node, visit); });
    return visitList(graph, "subgraphs", [&visit](json& body) { return visitGraph(body, visit); }) || nodes;
}

bool visitNodePicture(NodePicture& picture, const Visitor& visit) {
    switch (picture.kind) {
        case NodePictureKind::File:
            return visitName(picture.name, Named::NodePicture, visit);
        case NodePictureKind::Video:
            return visitName(picture.name, Named::Clip, visit);
        case NodePictureKind::Text: {
            const bool font = visitFont(picture.font, visit);
            return visitWords(picture.name, visit) || font;
        }
        default:
            return false;
    }
}

bool visitShader(std::string& text, const Visitor& visit) {
    const size_t at = text.find(kNodeInputsMark);
    if (at == std::string::npos || (at > 0 && text[at - 1] != '\n')) {
        return false;
    }
    const size_t from = at + std::char_traits<char>::length(kNodeInputsMark);
    const size_t to = std::min(text.find_first_of("\r\n", from), text.size());
    NodeInputs inputs;
    std::string error;
    if (!nodeInputsFromLine(text.substr(from, to - from), inputs, error)) {
        return false;
    }
    bool changed = false;
    for (NodePicture& picture : inputs.pictures) {
        changed = visitNodePicture(picture, visit) || changed;
    }
    for (std::string& lut : inputs.luts) {
        changed = visitName(lut, Named::Lut, visit) || changed;
    }
    if (changed) {
        text.replace(from, to - from, nodeInputsToLine(inputs));
    }
    return changed;
}

bool visitDocument(Kind kind, json& doc, const Visitor& visit) {
    switch (kind) {
        case Kind::Venue:
            return visitMasks(doc, visit);
        case Kind::Timeline:
            return visitTimeline(doc, visit);
        case Kind::ClipList:
            return visitClipList(doc, visit);
        case Kind::Wipe:
            return doc.is_object() && visitMember(doc, "clip", Named::Clip, visit);
        case Kind::Node:
        case Kind::Graph:
            return visitGraph(doc, visit);
        default:
            return visitShow(doc, visit);
    }
}

bool readJson(const std::string& text, json& doc, std::string& error) {
    if (text.size() > kMaxJsonText || !jsonNestingOk(text, kJsonDepth)) {
        error = "The file is too large or nested too deeply";
        return false;
    }
    doc = json::parse(text, nullptr, false);
    if (doc.is_discarded()) {
        error = "The file cannot be read";
        return false;
    }
    return true;
}

std::string writeJson(const json& doc) {
    return doc.dump(2, ' ', false, json::error_handler_t::replace);
}

bool visitFile(Kind kind, std::string& text, const Visitor& visit, std::string& error) {
    if (kind == Kind::Shader) {
        visitShader(text, visit);
        return true;
    }
    json doc;
    if (!readJson(text, doc, error)) {
        return false;
    }
    if (visitDocument(kind, doc, visit)) {
        text = writeJson(doc);
    }
    return true;
}

Visitor collectInto(References& out) {
    return [&out](Named what, std::string& name) {
        switch (what) {
            case Named::Clip: out.clips.insert(name); break;
            case Named::Effect: out.effects.insert(name); break;
            case Named::Transition: out.transitions.insert(name); break;
            case Named::Mixer: out.mixers.insert(name); break;
            case Named::Lut: out.luts.insert(name); break;
            case Named::Mask: out.masks.insert(name); break;
            case Named::Font: out.fonts.insert(name); break;
            case Named::Subtitle: out.subtitles.insert(name); break;
            case Named::NodePicture: out.nodePictures.insert(name); break;
            case Named::Live: out.live.insert(name); break;
            case Named::Mentioned: break;
        }
        return false;
    };
}

const NameMap* mapFor(const Renames& renames, Named what) {
    switch (what) {
        case Named::Clip: return &renames.clips;
        case Named::Effect:
        case Named::Transition:
        case Named::Mentioned: return &renames.effects;
        case Named::Mixer: return &renames.mixers;
        case Named::Lut: return &renames.luts;
        case Named::Mask: return &renames.masks;
        case Named::Font: return &renames.fonts;
        case Named::Subtitle: return &renames.subtitles;
        case Named::NodePicture: return &renames.nodePictures;
        case Named::Live: break;
    }
    return nullptr;
}

Visitor renameWith(const Renames& renames) {
    return [&renames](Named what, std::string& name) {
        const NameMap* names = mapFor(renames, what);
        const auto found = names != nullptr ? names->find(name) : NameMap::const_iterator();
        if (names == nullptr || found == names->end()) {
            return false;
        }
        name = found->second;
        return true;
    };
}

std::string percentDecode(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() && std::isxdigit(static_cast<unsigned char>(text[i + 1])) && std::isxdigit(static_cast<unsigned char>(text[i + 2]))) {
            out.push_back(static_cast<char>(std::stoi(text.substr(i + 1, 2), nullptr, 16)));
            i += 2;
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

}

bool Renames::empty() const {
    return clips.empty() && effects.empty() && mixers.empty() && luts.empty() && masks.empty() && fonts.empty() && subtitles.empty() && nodePictures.empty();
}

bool collectReferencesOf(Kind kind, const std::string& text, References& out, std::string& error) {
    std::string copy = text;
    if (kind == Kind::Shader) {
        collectShaderMediaReferences(text, out.clips);
    }
    return visitFile(kind, copy, collectInto(out), error);
}

bool renameReferencesOf(Kind kind, const std::string& text, const Renames& renames, std::string& out, std::string& error) {
    out = text;
    return renames.empty() || visitFile(kind, out, renameWith(renames), error);
}

bool collectReferences(const std::string& jsonText, References& out, std::string& error) {
    return collectReferencesOf(Kind::Composition, jsonText, out, error);
}

bool renameReferences(const std::string& jsonText, const NameMap& clips, const NameMap& effects, std::string& out, std::string& error) {
    Renames renames;
    renames.clips = clips;
    renames.effects = effects;
    return renameReferencesOf(Kind::Composition, jsonText, renames, out, error);
}

std::string renamedOwnName(Kind kind, const std::string& text, const std::string& stem, const std::string& newStem) {
    if (stem == newStem) {
        return text;
    }
    if (kind == Kind::Shader) {
        for (const auto& [generated, marker] : {std::pair{isGeneratedSource(text, stem), sourceMarkerLine(stem)}, std::pair{isGeneratedTransition(text, stem), transitionMarkerLine(stem)}}) {
            if (generated) {
                return marker.substr(0, marker.size() - stem.size()) + newStem + text.substr(marker.size());
            }
        }
        return text;
    }
    json doc;
    std::string error;
    if ((kind != Kind::Node && kind != Kind::Graph) || !readJson(text, doc, error) || field::text(doc, "name") != stem) {
        return text;
    }
    doc["name"] = newStem;
    return writeJson(doc);
}

void collectShaderMediaReferences(const std::string& shaderText, std::set<std::string>& clips) {
    if (shaderText.size() > kMaxShaderText) {
        return;
    }
    static const std::regex pattern("channel[ \\t]+[0-9]+[ \\t]+media[ \\t]+\"([^\"\\r\\n]{1,200})\"");
    for (std::sregex_iterator it(shaderText.begin(), shaderText.end(), pattern), end; it != end; ++it) {
        clips.insert((*it)[1].str());
    }
}

std::vector<std::string> gltfExternalFiles(const std::string& gltfText) {
    std::vector<std::string> files;
    json doc;
    std::string error;
    if (!readJson(gltfText, doc, error) || !doc.is_object()) {
        return files;
    }
    for (const char* key : {"buffers", "images"}) {
        visitList(doc, key, [&files](json& entry) {
            const std::string uri = field::text(entry, "uri");
            const std::string decoded = percentDecode(uri);
            if (!uri.empty() && uri.compare(0, 5, "data:") != 0 && std::find(files.begin(), files.end(), decoded) == files.end()) {
                files.push_back(decoded);
            }
            return false;
        });
    }
    return files;
}

std::vector<std::string> venueMaskImages(const std::string& venueText) {
    std::vector<std::string> images;
    std::string text = venueText;
    std::string error;
    visitFile(Kind::Venue, text, [&images](Named, std::string& name) {
        if (std::find(images.begin(), images.end(), name) == images.end()) {
            images.push_back(name);
        }
        return false;
    }, error);
    return images;
}

}
