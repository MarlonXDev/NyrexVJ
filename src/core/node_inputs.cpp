#include "core/node_inputs.hpp"

#include "core/node_graph.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <sstream>

namespace nvj {

namespace {

using json = nlohmann::json;

int constInt(const std::vector<float>& values, const NodeSpec& spec, size_t index, int low, int high) {
    const size_t at = spec.inputs.size() + index;
    const float value = at < values.size() && std::isfinite(values[at]) ? values[at] : static_cast<float>(low);
    return std::clamp(static_cast<int>(std::lround(value)), low, high);
}

float constFloat(const std::vector<float>& values, const NodeSpec& spec, size_t index, float low, float high) {
    const size_t at = spec.inputs.size() + index;
    const float value = at < values.size() && std::isfinite(values[at]) ? values[at] : low;
    return std::clamp(value, low, high);
}

template <typename T>
int addUnique(std::vector<T>& list, const T& value, size_t limit) {
    const auto found = std::find(list.begin(), list.end(), value);
    if (found != list.end()) {
        return static_cast<int>(found - list.begin());
    }
    if (list.size() >= limit) {
        return -1;
    }
    list.push_back(value);
    return static_cast<int>(list.size()) - 1;
}

const char* const kSignalNames[kNodeSignalKindCount] = {"macro", "midi-control", "midi-note", "midi-last-note", "midi-bend", "osc-slot", "osc", "program", "clock", "date"};
const char* const kPictureNames[kNodePictureKindCount] = {"file", "ndi", "spout", "camera", "video", "text"};

int nameIndex(const char* const* names, int count, const std::string& name) {
    for (int i = 0; i < count; ++i) {
        if (name == names[i]) {
            return i;
        }
    }
    return -1;
}

std::string readText(const json& item, const char* key) {
    const auto it = item.find(key);
    return it != item.end() && it->is_string() ? utf::cut(it->get<std::string>(), kMaxNodeInputName) : std::string();
}

float readNumber(const json& item, const char* key, float fallback, float low, float high) {
    const auto it = item.find(key);
    if (it == item.end() || !it->is_number() || !std::isfinite(it->get<double>())) {
        return fallback;
    }
    return static_cast<float>(std::clamp(it->get<double>(), static_cast<double>(low), static_cast<double>(high)));
}

}

std::string NodePicture::key() const {
    std::ostringstream out;
    out << static_cast<int>(kind) << '|' << number << '|' << name;
    if (kind == NodePictureKind::Text) {
        out << '|' << font << '|' << size << '|' << align << '|' << colour[0] << ',' << colour[1] << ',' << colour[2];
    }
    return out.str();
}

int NodeInputs::addSignal(const NodeSignal& signal) {
    return addUnique(signals, signal, kMaxNodeSignals);
}

int NodeInputs::addPicture(const NodePicture& picture) {
    return addUnique(pictures, picture, kMaxNodePictures);
}

int NodeInputs::addLut(const std::string& name) {
    return addUnique(luts, name, kMaxNodeLuts);
}

std::string cleanOscAddress(const std::string& text) {
    std::string out;
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u <= 0x20 || u >= 0x7F || c == '#' || c == ',') {
            continue;
        }
        out.push_back(c);
        if (out.size() >= 128) {
            break;
        }
    }
    if (!out.empty() && out.front() != '/') {
        out.insert(out.begin(), '/');
    }
    return out;
}

bool nodeSignalOf(const GraphNode& node, const NodeSpec& spec, NodeSignal& signal) {
    std::vector<float> values = node.values;
    fillNodeValues(spec, values);
    signal = NodeSignal{};
    if (node.type == "macro") {
        signal.kind = NodeSignalKind::Macro;
        signal.number = constInt(values, spec, 0, 1, 64);
    } else if (node.type == "midi_cc") {
        signal.kind = NodeSignalKind::MidiController;
        signal.number = constInt(values, spec, 0, 0, 127);
        signal.channel = constInt(values, spec, 1, 0, 16);
    } else if (node.type == "midi_note") {
        signal.kind = NodeSignalKind::MidiNote;
        signal.number = constInt(values, spec, 0, 0, 127);
        signal.channel = constInt(values, spec, 1, 0, 16);
    } else if (node.type == "midi_last_note") {
        signal.kind = NodeSignalKind::MidiLastNote;
        signal.channel = constInt(values, spec, 0, 0, 16);
    } else if (node.type == "midi_bend") {
        signal.kind = NodeSignalKind::MidiBend;
        signal.channel = constInt(values, spec, 0, 0, 16);
    } else if (node.type == "osc_value") {
        signal.kind = NodeSignalKind::OscSlot;
        signal.number = constInt(values, spec, 0, 1, 16);
    } else if (node.type == "osc_address") {
        signal.kind = NodeSignalKind::OscAddress;
        signal.number = constInt(values, spec, 0, 1, 16);
        signal.name = cleanOscAddress(node.code);
    } else if (node.type == "program_value") {
        signal.kind = NodeSignalKind::Program;
        signal.name = utf::cut(node.code, 64);
    } else if (node.type == "clock") {
        signal.kind = NodeSignalKind::Clock;
    } else if (node.type == "date") {
        signal.kind = NodeSignalKind::Date;
    } else {
        return false;
    }
    return true;
}

bool nodePictureOf(const GraphNode& node, const NodeSpec& spec, NodePicture& picture) {
    std::vector<float> values = node.values;
    fillNodeValues(spec, values);
    picture = NodePicture{};
    if (node.type == "image") {
        picture.kind = NodePictureKind::File;
        picture.name = utf::cut(node.code, kMaxNodeInputName);
    } else if (node.type == "video_picture") {
        picture.kind = NodePictureKind::Video;
        picture.name = utf::cut(node.code, kMaxNodeInputName);
    } else if (node.type == "ndi_picture" || node.type == "spout_picture" || node.type == "camera_picture") {
        picture.kind = node.type == "ndi_picture" ? NodePictureKind::Ndi : (node.type == "spout_picture" ? NodePictureKind::Spout : NodePictureKind::Camera);
        picture.number = constInt(values, spec, 0, 1, 4);
    } else if (node.type == "text_picture") {
        picture.kind = NodePictureKind::Text;
        picture.name = node.code.empty() ? std::string("NyrexVJ") : utf::cut(node.code, 240);
        picture.font = node.font;
        picture.size = constFloat(values, spec, 0, 0.02f, 0.9f);
        picture.align = constInt(values, spec, 1, 0, 2);
        picture.colour = {constFloat(values, spec, 2, 0.0f, 1.0f), constFloat(values, spec, 3, 0.0f, 1.0f), constFloat(values, spec, 4, 0.0f, 1.0f)};
    } else {
        return false;
    }
    return true;
}

std::string nodeInputsToLine(const NodeInputs& inputs) {
    json doc = json::object();
    if (!inputs.signals.empty()) {
        json list = json::array();
        for (const NodeSignal& signal : inputs.signals) {
            json item{{"kind", kSignalNames[static_cast<size_t>(signal.kind)]}};
            if (signal.channel != 0) {
                item["channel"] = signal.channel;
            }
            if (signal.number != 0) {
                item["number"] = signal.number;
            }
            if (!signal.name.empty()) {
                item["name"] = signal.name;
            }
            list.push_back(item);
        }
        doc["signals"] = list;
    }
    if (!inputs.pictures.empty()) {
        json list = json::array();
        for (const NodePicture& picture : inputs.pictures) {
            json item{{"kind", kPictureNames[static_cast<size_t>(picture.kind)]}};
            if (picture.number != 0) {
                item["number"] = picture.number;
            }
            if (!picture.name.empty()) {
                item["name"] = picture.name;
            }
            if (picture.kind == NodePictureKind::Text) {
                if (!picture.font.empty()) {
                    item["font"] = picture.font;
                }
                item["size"] = picture.size;
                item["align"] = picture.align;
                item["colour"] = picture.colour;
            }
            list.push_back(item);
        }
        doc["pictures"] = list;
    }
    if (!inputs.luts.empty()) {
        doc["luts"] = inputs.luts;
    }
    if (inputs.memory > 0) {
        doc["memory"] = inputs.memory;
    }
    if (inputs.previous) {
        doc["previous"] = true;
    }
    if (inputs.depth) {
        doc["depth"] = true;
    }
    const std::string text = doc.dump(-1, ' ', true, json::error_handler_t::replace);
    std::string line;
    line.reserve(text.size() + 16);
    for (const char c : text) {
        if (c == '/') {
            line += "\\u002f";
        } else {
            line.push_back(c);
        }
    }
    return line;
}

bool nodeInputsFromLine(const std::string& text, NodeInputs& inputs, std::string& error) {
    inputs = NodeInputs{};
    if (text.size() > kMaxNodeInputLine) {
        error = "the inputs of the nodes are too long";
        return false;
    }
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        error = "the inputs of the nodes are damaged";
        return false;
    }
    const auto signals = doc.find("signals");
    if (signals != doc.end() && signals->is_array()) {
        for (const json& item : *signals) {
            const int kind = item.is_object() ? nameIndex(kSignalNames, kNodeSignalKindCount, readText(item, "kind")) : -1;
            if (kind < 0 || inputs.signals.size() >= kMaxNodeSignals) {
                error = "the inputs of the nodes have an unknown signal or too many of them";
                return false;
            }
            NodeSignal signal;
            signal.kind = static_cast<NodeSignalKind>(kind);
            signal.channel = static_cast<int>(readNumber(item, "channel", 0.0f, 0.0f, 16.0f));
            signal.number = static_cast<int>(readNumber(item, "number", 0.0f, 0.0f, 127.0f));
            signal.name = readText(item, "name");
            inputs.signals.push_back(std::move(signal));
        }
    }
    const auto pictures = doc.find("pictures");
    if (pictures != doc.end() && pictures->is_array()) {
        for (const json& item : *pictures) {
            const int kind = item.is_object() ? nameIndex(kPictureNames, kNodePictureKindCount, readText(item, "kind")) : -1;
            if (kind < 0 || inputs.pictures.size() >= kMaxNodePictures) {
                error = "the inputs of the nodes have an unknown picture or too many of them";
                return false;
            }
            NodePicture picture;
            picture.kind = static_cast<NodePictureKind>(kind);
            picture.number = static_cast<int>(readNumber(item, "number", 0.0f, 0.0f, 4.0f));
            picture.name = readText(item, "name");
            picture.font = utf::cut(readText(item, "font"), 120);
            picture.size = readNumber(item, "size", 0.22f, 0.02f, 0.9f);
            picture.align = static_cast<int>(readNumber(item, "align", 1.0f, 0.0f, 2.0f));
            const auto colour = item.find("colour");
            if (colour != item.end() && colour->is_array()) {
                for (size_t c = 0; c < 3 && c < colour->size(); ++c) {
                    const json& part = (*colour)[c];
                    picture.colour[c] = part.is_number() && std::isfinite(part.get<double>()) ? static_cast<float>(std::clamp(part.get<double>(), 0.0, 1.0)) : 1.0f;
                }
            }
            inputs.pictures.push_back(std::move(picture));
        }
    }
    const auto luts = doc.find("luts");
    if (luts != doc.end() && luts->is_array()) {
        for (const json& item : *luts) {
            if (!item.is_string() || inputs.luts.size() >= kMaxNodeLuts) {
                error = "the inputs of the nodes have too many LUTs";
                return false;
            }
            inputs.luts.push_back(utf::cut(item.get<std::string>(), kMaxNodeInputName));
        }
    }
    inputs.memory = static_cast<int>(readNumber(doc, "memory", 0.0f, 0.0f, static_cast<float>(kMaxNodeMemory)));
    const auto flag = [&doc](const char* key) {
        const auto it = doc.find(key);
        return it != doc.end() && it->is_boolean() && it->get<bool>();
    };
    inputs.previous = flag("previous");
    inputs.depth = flag("depth");
    return true;
}

}
