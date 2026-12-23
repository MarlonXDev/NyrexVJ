#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

struct GraphNode;
struct NodeSpec;

constexpr size_t kMaxNodeSignals = 32;
constexpr size_t kMaxNodePictures = 6;
constexpr size_t kMaxNodeLuts = 2;
constexpr size_t kMaxNodeMemory = 32;
constexpr size_t kMaxNodeInputName = 1024;
constexpr size_t kMaxNodeInputLine = 64 * 1024;
constexpr float kSignalNever = 1000.0f;

enum class NodeSignalKind : int { Macro = 0, MidiController, MidiNote, MidiLastNote, MidiBend, OscSlot, OscAddress, Program, Clock, Date };
constexpr int kNodeSignalKindCount = 10;

struct NodeSignal {
    NodeSignalKind kind = NodeSignalKind::Macro;
    int channel = 0;
    int number = 0;
    std::string name;

    bool operator==(const NodeSignal&) const = default;
};

using NodeSignalValue = std::array<float, 4>;

class NodeSignalSource {
public:
    virtual ~NodeSignalSource() = default;
    virtual NodeSignalValue nodeSignal(const NodeSignal& signal) = 0;
};

enum class NodePictureKind : int { File = 0, Ndi, Spout, Camera, Video, Text };
constexpr int kNodePictureKindCount = 6;

struct NodePicture {
    NodePictureKind kind = NodePictureKind::File;
    int number = 0;
    std::string name;
    std::string font;
    float size = 0.22f;
    int align = 1;
    std::array<float, 3> colour{1.0f, 1.0f, 1.0f};

    bool operator==(const NodePicture&) const = default;
    std::string key() const;
};

struct NodeInputs {
    std::vector<NodeSignal> signals;
    std::vector<NodePicture> pictures;
    std::vector<std::string> luts;
    int memory = 0;
    bool previous = false;
    bool depth = false;

    bool operator==(const NodeInputs&) const = default;
    bool empty() const { return signals.empty() && pictures.empty() && luts.empty() && memory == 0 && !previous && !depth; }
    int addSignal(const NodeSignal& signal);
    int addPicture(const NodePicture& picture);
    int addLut(const std::string& name);
};

bool nodeSignalOf(const GraphNode& node, const NodeSpec& spec, NodeSignal& signal);
bool nodePictureOf(const GraphNode& node, const NodeSpec& spec, NodePicture& picture);
std::string cleanOscAddress(const std::string& text);

std::string nodeInputsToLine(const NodeInputs& inputs);
bool nodeInputsFromLine(const std::string& text, NodeInputs& inputs, std::string& error);

}
