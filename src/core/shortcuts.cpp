#include "core/shortcuts.hpp"

#include "core/i18n.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace nvj::shortcuts {

namespace {

namespace fs = std::filesystem;

constexpr size_t kMaxFileBytes = 64 * 1024;

const ActionInfo kActions[] = {
    {Action::Tap, "tap", "Tap tempo", Scope::Global},
    {Action::Blackout, "blackout", "Blackout", Scope::Global},
    {Action::Fullscreen, "fullscreen", "Fullscreen output", Scope::Global},
    {Action::Undo, "undo", "Undo", Scope::Global},
    {Action::Redo, "redo", "Redo", Scope::Global},
    {Action::Copy, "copy", "Copy", Scope::Global},
    {Action::Paste, "paste", "Paste", Scope::Global},
    {Action::Cut, "cut", "Cut", Scope::Global},
    {Action::ClearCells, "cells.clear", "Clear the selected cells", Scope::Global},
    {Action::SaveShow, "show.save", "Save the show", Scope::Global},
    {Action::Settings, "settings", "Open settings", Scope::Global},
    {Action::Record, "record", "Start or stop recording", Scope::Global},
    {Action::Manual, "manual", "Open the manual", Scope::Global},
    {Action::NextDeck, "deck.next", "Next deck", Scope::Global},
    {Action::PreviousDeck, "deck.previous", "Previous deck", Scope::Global},
    {Action::InterfaceLarger, "interface.larger", "Larger interface", Scope::Global},
    {Action::InterfaceSmaller, "interface.smaller", "Smaller interface", Scope::Global},
    {Action::InterfaceReset, "interface.reset", "Normal interface size", Scope::Global},
    {Action::TimelineUndo, "timeline.undo", "Undo", Scope::Timeline},
    {Action::TimelineRedo, "timeline.redo", "Redo", Scope::Timeline},
    {Action::TimelinePlay, "timeline.play", "Play or pause", Scope::Timeline},
    {Action::TimelineStop, "timeline.stop", "Stop and go to the start", Scope::Timeline},
    {Action::TimelineDelete, "timeline.delete", "Delete the selected key or cue", Scope::Timeline},
    {Action::TimelineDeleteAlt, "timeline.delete2", "Delete the selected key or cue (second key)", Scope::Timeline},
    {Action::NodeUndo, "node.undo", "Undo", Scope::Node},
    {Action::NodeRedo, "node.redo", "Redo", Scope::Node},
    {Action::NodeCopy, "node.copy", "Copy", Scope::Node},
    {Action::NodeCut, "node.cut", "Cut", Scope::Node},
    {Action::NodePaste, "node.paste", "Paste", Scope::Node},
    {Action::NodeDuplicate, "node.duplicate", "Duplicate", Scope::Node},
    {Action::NodeGroup, "node.group", "Group the selected nodes", Scope::Node},
    {Action::NodeSelectAll, "node.selectall", "Select all", Scope::Node},
    {Action::NodeDelete, "node.delete", "Delete the selection", Scope::Node},
    {Action::NodeDeleteAlt, "node.delete2", "Delete the selection (second key)", Scope::Node},
    {Action::NodeZoomIn, "node.zoomin", "Zoom in", Scope::Node},
    {Action::NodeZoomOut, "node.zoomout", "Zoom out", Scope::Node},
    {Action::NodeZoomReset, "node.zoomreset", "Reset zoom", Scope::Node},
    {Action::NodeAddMenu, "node.add", "Open the Add menu", Scope::Node},
    {Action::GraphUndo, "graph.undo", "Undo", Scope::Graph},
    {Action::GraphRedo, "graph.redo", "Redo", Scope::Graph},
    {Action::GraphCopy, "graph.copy", "Copy", Scope::Graph},
    {Action::GraphCut, "graph.cut", "Cut", Scope::Graph},
    {Action::GraphPaste, "graph.paste", "Paste", Scope::Graph},
    {Action::GraphDuplicate, "graph.duplicate", "Duplicate", Scope::Graph},
    {Action::GraphSelectAll, "graph.selectall", "Select all", Scope::Graph},
    {Action::GraphDelete, "graph.delete", "Delete the selection", Scope::Graph},
    {Action::GraphDeleteAlt, "graph.delete2", "Delete the selection (second key)", Scope::Graph},
    {Action::GraphZoomIn, "graph.zoomin", "Zoom in", Scope::Graph},
    {Action::GraphZoomOut, "graph.zoomout", "Zoom out", Scope::Graph},
    {Action::GraphZoomReset, "graph.zoomreset", "Reset zoom", Scope::Graph},
    {Action::GraphFit, "graph.fit", "Fit to view", Scope::Graph},
    {Action::CreatorUndo, "creator.undo", "Undo", Scope::Creator},
    {Action::CreatorRedo, "creator.redo", "Redo", Scope::Creator},
    {Action::CreatorSave, "creator.save", "Save", Scope::Creator},
    {Action::CreatorToolSelect, "creator.tool.select", "Select tool", Scope::Creator},
    {Action::CreatorToolMove, "creator.tool.move", "Move tool", Scope::Creator},
    {Action::CreatorToolRotate, "creator.tool.rotate", "Rotate tool", Scope::Creator},
    {Action::CreatorToolScale, "creator.tool.scale", "Scale tool", Scope::Creator},
    {Action::CreatorDelete, "creator.delete", "Delete the selected object", Scope::Creator},
    {Action::CreatorDuplicate, "creator.duplicate", "Duplicate the selected object", Scope::Creator},
    {Action::CreatorAddMenu, "creator.add", "Open the Add menu", Scope::Creator},
    {Action::CreatorResetView, "creator.view.reset", "Reset the view", Scope::Creator},
    {Action::CreatorCopy, "creator.copy", "Copy the selected objects", Scope::Creator},
    {Action::CreatorPaste, "creator.paste", "Paste objects", Scope::Creator},
    {Action::CreatorDuplicateLinked, "creator.duplicate2", "Duplicate (second key)", Scope::Creator},
    {Action::CreatorSelectAll, "creator.select.all", "Select all objects", Scope::Creator},
    {Action::CreatorSelectNone, "creator.select.none", "Select nothing", Scope::Creator},
    {Action::CreatorHide, "creator.hide", "Hide the selected objects", Scope::Creator},
    {Action::CreatorUnhide, "creator.unhide", "Show all hidden objects", Scope::Creator},
    {Action::CreatorParent, "creator.parent", "Put the selected objects into the active one", Scope::Creator},
    {Action::CreatorClearParent, "creator.parent.clear", "Take the selected objects out of their parent", Scope::Creator},
    {Action::CreatorRename, "creator.rename", "Rename the active object", Scope::Creator},
    {Action::ShaderSave, "shader.save", "Save", Scope::Shader},
    {Action::ShaderCompile, "shader.compile", "Compile now", Scope::Shader},
    {Action::ShaderCompileAlt, "shader.compile2", "Compile now (second key)", Scope::Shader},
    {Action::PixelmapLeft, "pixelmap.left", "Move the points left", Scope::Pixelmap},
    {Action::PixelmapRight, "pixelmap.right", "Move the points right", Scope::Pixelmap},
    {Action::PixelmapUp, "pixelmap.up", "Move the points up", Scope::Pixelmap},
    {Action::PixelmapDown, "pixelmap.down", "Move the points down", Scope::Pixelmap},
    {Action::PixelmapDelete, "pixelmap.delete", "Delete the selected points", Scope::Pixelmap},
    {Action::PixelmapSelectAll, "pixelmap.selectall", "Select all points", Scope::Pixelmap},
    {Action::NextColumn, "column.next", "Trigger the next column", Scope::Global},
    {Action::PreviousColumn, "column.previous", "Trigger the previous column", Scope::Global},
    {Action::ClearLayer, "layer.clear", "Clear the selected layer", Scope::Global},
    {Action::ClearAllLayers, "layers.clear", "Clear all layers", Scope::Global},
    {Action::CrossfaderA, "crossfader.a", "Crossfader fully to A", Scope::Global},
    {Action::CrossfaderB, "crossfader.b", "Crossfader fully to B", Scope::Global},
    {Action::CrossfaderCenter, "crossfader.center", "Crossfader to the middle", Scope::Global},
    {Action::ResyncBeat, "beat.resync", "Resync the beat", Scope::Global},
    {Action::OpenCreator, "open.creator", "Open the Clip Creator", Scope::Global},
    {Action::OpenShaderEditor, "open.shader", "Open or close the shader editor", Scope::Global},
    {Action::ToggleTimeline, "window.timeline", "Show or hide the timeline", Scope::Global},
    {Action::OpenMediaManager, "open.media", "Open or close the media manager", Scope::Global},
    {Action::CloseOutputs, "outputs.close", "Close all output windows", Scope::Global},
    {Action::IdentifyOutputs, "outputs.identify", "Show the number of each output", Scope::Global},
    {Action::TimelineSplit, "timeline.split", "Split the selected blocks at the playhead", Scope::Timeline},
    {Action::TimelineSelectAll, "timeline.selectall", "Select all blocks", Scope::Timeline},
    {Action::TimelineCopy, "timeline.copy", "Copy the selected blocks", Scope::Timeline},
    {Action::TimelineCut, "timeline.cut", "Cut the selected blocks", Scope::Timeline},
    {Action::TimelinePaste, "timeline.paste", "Paste blocks at the playhead", Scope::Timeline},
    {Action::TimelineDuplicate, "timeline.duplicate", "Duplicate the selected blocks", Scope::Timeline},
    {Action::TimelineZoomIn, "timeline.zoomin", "Zoom in", Scope::Timeline},
    {Action::TimelineZoomOut, "timeline.zoomout", "Zoom out", Scope::Timeline},
    {Action::TimelineFit, "timeline.fit", "Show the whole show", Scope::Timeline},
    {Action::TimelineStepBack, "timeline.stepback", "Playhead one second back", Scope::Timeline},
    {Action::TimelineStepForward, "timeline.stepforward", "Playhead one second forward", Scope::Timeline},
    {Action::TimelineJumpBack, "timeline.jumpback", "Playhead ten seconds back", Scope::Timeline},
    {Action::TimelineJumpForward, "timeline.jumpforward", "Playhead ten seconds forward", Scope::Timeline},
    {Action::TimelineToEnd, "timeline.end", "Playhead to the end of the last block", Scope::Timeline},
    {Action::TimelineAddCue, "timeline.addcue", "Add a cue at the playhead", Scope::Timeline},
    {Action::TimelineSnap, "timeline.snap", "Snapping on or off", Scope::Timeline},
    {Action::TimelineNudgeLeft, "timeline.nudgeleft", "Move the selected blocks a grid step left", Scope::Timeline},
    {Action::TimelineNudgeRight, "timeline.nudgeright", "Move the selected blocks a grid step right", Scope::Timeline},
    {Action::TimelineNextBlock, "timeline.nextblock", "Playhead to the next block edge", Scope::Timeline},
    {Action::TimelinePreviousBlock, "timeline.previousblock", "Playhead to the previous block edge", Scope::Timeline},
    {Action::NodeSelectUnused, "node.selectunused", "Select the nodes that do not reach the output", Scope::Node},
    {Action::NodeComment, "node.comment", "Put a comment around the selection", Scope::Node},
    {Action::NodePack, "node.pack", "Pack the selected numbers into a vector or colour", Scope::Node},
    {Action::NodeArrange, "node.arrange", "Arrange the selected nodes", Scope::Node},
    {Action::NodeRename, "node.rename", "Rename the selected node", Scope::Node},
    {Action::NodeFrame, "node.frame", "Show the selection, or everything", Scope::Node},
    {Action::NodeBypass, "node.bypass", "Pass the first input through the selected node", Scope::Node},
    {Action::NodeFind, "node.find", "Find a node in the graph", Scope::Node},
    {Action::NodeInsertOnLink, "node.insertlink", "Add a node into the link under the mouse", Scope::Node},
    {Action::NodeDisconnect, "node.disconnect", "Remove all links of the selected nodes", Scope::Node},
    {Action::CreatorFrameSelected, "creator.view.selected", "Frame the selected objects", Scope::Creator},
    {Action::CreatorViewFront, "creator.view.front", "View from the front", Scope::Creator},
    {Action::CreatorViewSide, "creator.view.side", "View from the side", Scope::Creator},
    {Action::CreatorViewTop, "creator.view.top", "View from the top", Scope::Creator},
    {Action::CreatorViewCamera, "creator.view.camera", "Look through the scene camera", Scope::Creator},
    {Action::CreatorToggleWire, "creator.wire", "Wireframe on or off", Scope::Creator},
    {Action::CreatorToggleGrid, "creator.grid", "Floor grid on or off", Scope::Creator},
    {Action::CreatorSnapToggle, "creator.snap", "Snapping on or off", Scope::Creator},
    {Action::CreatorMirrorX, "creator.mirror", "Mirror the selected objects on X", Scope::Creator},
    {Action::CreatorDropToFloor, "creator.floor", "Put the selected objects on the floor", Scope::Creator},
    {Action::CreatorToCenter, "creator.center", "Move the selected objects to the middle", Scope::Creator},
    {Action::CreatorArray, "creator.array", "Make a row of copies", Scope::Creator},
    {Action::CreatorIsolate, "creator.isolate", "Show only the selected objects", Scope::Creator},
    {Action::CreatorAddCube, "creator.add.cube", "Add a cube", Scope::Creator},
    {Action::CreatorAddSphere, "creator.add.sphere", "Add a sphere", Scope::Creator},
    {Action::CreatorAddLight, "creator.add.light", "Add a light", Scope::Creator},
    {Action::ToggleNodeEditor, "window.nodes", "Open or close the node effect editor", Scope::Global},
    {Action::OpenOutputs, "window.outputs", "Open or close the output windows", Scope::Global},
    {Action::ToggleMultiview, "window.multiview", "Open or close the Multiview", Scope::Global},
    {Action::MuteMasterAudio, "audio.mute", "Mute or unmute the clip sound", Scope::Global},
    {Action::BlackoutAnywhere, "blackout.anywhere", "Blackout, works in every window", Scope::Global},
    {Action::EmergencyAnywhere, "emergency.anywhere", "Emergency picture, works in every window", Scope::Global},
    {Action::StillPicture, "still", "Still picture", Scope::Global},
    {Action::NextDj, "dj.next", "Next DJ", Scope::Global},
    {Action::PreviousDj, "dj.previous", "Previous DJ", Scope::Global},
    {Action::ToggleLineUp, "window.lineup", "Line-up", Scope::Global},
    {Action::PrepareDeck, "deck.prepare", "Prepare a deck", Scope::Global},
    {Action::TakeDeck, "deck.take", "Take on air", Scope::Global},
    {Action::TriggerColumn1, "column.1", "Column 1", Scope::Global},
    {Action::TriggerColumn2, "column.2", "Column 2", Scope::Global},
    {Action::TriggerColumn3, "column.3", "Column 3", Scope::Global},
    {Action::TriggerColumn4, "column.4", "Column 4", Scope::Global},
    {Action::TriggerColumn5, "column.5", "Column 5", Scope::Global},
    {Action::TriggerColumn6, "column.6", "Column 6", Scope::Global},
    {Action::TriggerColumn7, "column.7", "Column 7", Scope::Global},
    {Action::TriggerColumn8, "column.8", "Column 8", Scope::Global},
    {Action::GoToDeck1, "deck.1", "Deck 1", Scope::Global},
    {Action::GoToDeck2, "deck.2", "Deck 2", Scope::Global},
    {Action::GoToDeck3, "deck.3", "Deck 3", Scope::Global},
    {Action::GoToDeck4, "deck.4", "Deck 4", Scope::Global},
    {Action::GoToDeck5, "deck.5", "Deck 5", Scope::Global},
    {Action::GoToDeck6, "deck.6", "Deck 6", Scope::Global},
    {Action::GoToDeck7, "deck.7", "Deck 7", Scope::Global},
    {Action::GoToDeck8, "deck.8", "Deck 8", Scope::Global},
    {Action::GoToDeck9, "deck.9", "Deck 9", Scope::Global},
    {Action::GoToDeck10, "deck.10", "Deck 10", Scope::Global},
    {Action::GoToDeck11, "deck.11", "Deck 11", Scope::Global},
    {Action::GoToDeck12, "deck.12", "Deck 12", Scope::Global},
    {Action::GoToDeck13, "deck.13", "Deck 13", Scope::Global},
    {Action::GoToDeck14, "deck.14", "Deck 14", Scope::Global},
    {Action::GoToDeck15, "deck.15", "Deck 15", Scope::Global},
    {Action::GoToDeck16, "deck.16", "Deck 16", Scope::Global},
};

static_assert(sizeof(kActions) / sizeof(kActions[0]) == static_cast<size_t>(kActionCount), "every action needs an entry");

const ScopeInfo kScopes[] = {
    {Scope::Global, "global", "Main window"},
    {Scope::Timeline, "timeline", "Timeline"},
    {Scope::Node, "node", "Node effect editor"},
    {Scope::Graph, "graph", "Event and geometry graph"},
    {Scope::Creator, "creator", "Clip Creator"},
    {Scope::Shader, "shader", "Shader editor"},
    {Scope::Pixelmap, "pixelmap", "Pixel mapping"},
};

static_assert(sizeof(kScopes) / sizeof(kScopes[0]) == static_cast<size_t>(kScopeCount), "every scope needs an entry");

struct LabelPair {
    const char* name;
    const char* label;
};

const LabelPair kNamedKeys[] = {
    {"Space", "Space bar"},
    {"PageUp", "PgUp"},
    {"PageDown", "PgDn"},
    {"Home", "Home key"},
    {"End", "End"},
    {"Insert", "Ins"},
    {"Delete", "Del"},
    {"Backspace", "Backspace"},
    {"Left", "Left"},
    {"Right", "Right"},
    {"Up", "Up"},
    {"Down", "Down"},
};

const LabelPair kSymbols[] = {
    {"Comma", ","},
    {"Period", "."},
    {"Minus", "-"},
    {"Equal", "="},
    {"Slash", "/"},
    {"Semicolon", ";"},
};

std::string lower(const std::string& text) {
    std::string out = text;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::vector<std::string> buildKeyNames() {
    std::vector<std::string> names;
    for (char c = 'A'; c <= 'Z'; ++c) {
        names.emplace_back(1, c);
    }
    for (char c = '0'; c <= '9'; ++c) {
        names.emplace_back(1, c);
    }
    for (int i = 1; i <= 12; ++i) {
        names.push_back("F" + std::to_string(i));
    }
    for (const char* name : {"Space", "Comma", "Period", "Minus", "Equal", "Slash", "Semicolon", "PageUp", "PageDown", "Home", "End", "Insert",
                             "Delete", "Backspace", "Enter", "Tab", "Left", "Right", "Up", "Down"}) {
        names.emplace_back(name);
    }
    return names;
}

bool canonicalKey(const std::string& text, std::string& canonical) {
    const std::string wanted = lower(text);
    for (const std::string& name : keyNames()) {
        if (lower(name) == wanted) {
            canonical = name;
            return true;
        }
    }
    for (const LabelPair& symbol : kSymbols) {
        if (text == symbol.label) {
            canonical = symbol.name;
            return true;
        }
    }
    return false;
}

std::string storedLabel(const std::string& name) {
    for (const LabelPair& symbol : kSymbols) {
        if (name == symbol.name) {
            return symbol.label;
        }
    }
    return name;
}

std::string storedText(const Binding& binding) {
    if (binding.empty()) {
        return std::string();
    }
    return std::string(binding.ctrl ? "Ctrl+" : "") + (binding.shift ? "Shift+" : "") + (binding.alt ? "Alt+" : "") + storedLabel(binding.key);
}

bool readText(const fs::path& path, std::string& text) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec || size > kMaxFileBytes) {
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

}

const ActionInfo& info(Action action) {
    return kActions[static_cast<int>(action)];
}

int actionIndex(const std::string& id) {
    for (int i = 0; i < kActionCount; ++i) {
        if (id == kActions[i].id) {
            return i;
        }
    }
    return -1;
}

const std::vector<std::string>& keyNames() {
    static const std::vector<std::string> names = buildKeyNames();
    return names;
}

bool knownKey(const std::string& name) {
    const std::vector<std::string>& names = keyNames();
    return std::find(names.begin(), names.end(), name) != names.end();
}

std::string keyLabel(const std::string& name) {
    for (const LabelPair& key : kNamedKeys) {
        if (name == key.name) {
            const char* text = tr(key.label);
            return text == key.label ? name : std::string(text);
        }
    }
    return storedLabel(name);
}

std::string format(const Binding& binding) {
    if (binding.empty()) {
        return std::string();
    }
    std::string text;
    if (binding.ctrl) {
        text += tr("Ctrl+");
    }
    if (binding.shift) {
        text += tr("Shift+");
    }
    if (binding.alt) {
        text += "Alt+";
    }
    return text + keyLabel(binding.key);
}

bool parse(const std::string& text, Binding& out, std::string& error) {
    out = Binding{};
    const std::string clean = trim(text);
    if (clean.empty()) {
        return true;
    }
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        const size_t plus = clean.find('+', start);
        if (plus == std::string::npos) {
            parts.push_back(trim(clean.substr(start)));
            break;
        }
        parts.push_back(trim(clean.substr(start, plus - start)));
        start = plus + 1;
    }
    if (parts.back().empty()) {
        error = "A shortcut needs a key";
        return false;
    }
    Binding result;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        const std::string modifier = lower(parts[i]);
        bool* target = nullptr;
        if (modifier == "ctrl" || modifier == "control") {
            target = &result.ctrl;
        } else if (modifier == "shift") {
            target = &result.shift;
        } else if (modifier == "alt") {
            target = &result.alt;
        }
        if (target == nullptr) {
            error = "Unknown modifier '" + parts[i] + "'";
            return false;
        }
        if (*target) {
            error = "The modifier '" + parts[i] + "' is given twice";
            return false;
        }
        *target = true;
    }
    if (!canonicalKey(parts.back(), result.key)) {
        error = "Unknown key '" + parts.back() + "'";
        return false;
    }
    out = result;
    return true;
}

Binding defaultBinding(Action action) {
    Binding binding;
    if (const int column = columnOf(action); column >= 0) {
        binding.key = std::to_string(column + 1);
        return binding;
    }
    if (const int deck = deckOf(action); deck >= 0) {
        binding.key = std::to_string(deck % kColumnKeyCount + 1);
        binding.ctrl = true;
        binding.shift = deck >= kColumnKeyCount;
        return binding;
    }
    switch (action) {
    case Action::Tap:
        binding.key = "Space";
        break;
    case Action::Blackout:
        binding.key = "B";
        break;
    case Action::Fullscreen:
        binding.key = "F11";
        break;
    case Action::Undo:
        binding.key = "Z";
        binding.ctrl = true;
        break;
    case Action::Redo:
        binding.key = "Y";
        binding.ctrl = true;
        break;
    case Action::Copy:
        binding.key = "C";
        binding.ctrl = true;
        break;
    case Action::Paste:
        binding.key = "V";
        binding.ctrl = true;
        break;
    case Action::Cut:
        binding.key = "X";
        binding.ctrl = true;
        break;
    case Action::ClearCells:
        binding.key = "Delete";
        break;
    case Action::SaveShow:
        binding.key = "S";
        binding.ctrl = true;
        break;
    case Action::Settings:
        binding.key = "Comma";
        binding.ctrl = true;
        break;
    case Action::Record:
        binding.key = "R";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::Manual:
        binding.key = "F1";
        break;
    case Action::NextDeck:
        binding.key = "PageDown";
        break;
    case Action::PreviousDeck:
        binding.key = "PageUp";
        break;
    case Action::InterfaceLarger:
        binding.key = "Equal";
        binding.ctrl = true;
        break;
    case Action::InterfaceSmaller:
        binding.key = "Minus";
        binding.ctrl = true;
        break;
    case Action::InterfaceReset:
        binding.key = "0";
        binding.ctrl = true;
        break;
    case Action::TimelineUndo:
    case Action::NodeUndo:
    case Action::GraphUndo:
    case Action::CreatorUndo:
        binding.key = "Z";
        binding.ctrl = true;
        break;
    case Action::TimelineRedo:
    case Action::NodeRedo:
    case Action::GraphRedo:
    case Action::CreatorRedo:
        binding.key = "Y";
        binding.ctrl = true;
        break;
    case Action::TimelinePlay:
        binding.key = "Space";
        break;
    case Action::TimelineStop:
        binding.key = "Home";
        break;
    case Action::TimelineDelete:
    case Action::NodeDelete:
    case Action::GraphDelete:
    case Action::PixelmapDelete:
        binding.key = "Delete";
        break;
    case Action::TimelineDeleteAlt:
    case Action::NodeDeleteAlt:
    case Action::GraphDeleteAlt:
        binding.key = "Backspace";
        break;
    case Action::NodeAddMenu:
        binding.key = "A";
        binding.shift = true;
        break;
    case Action::NodeCopy:
    case Action::GraphCopy:
        binding.key = "C";
        binding.ctrl = true;
        break;
    case Action::NodeCut:
    case Action::GraphCut:
        binding.key = "X";
        binding.ctrl = true;
        break;
    case Action::NodePaste:
    case Action::GraphPaste:
        binding.key = "V";
        binding.ctrl = true;
        break;
    case Action::NodeDuplicate:
    case Action::GraphDuplicate:
        binding.key = "D";
        binding.ctrl = true;
        break;
    case Action::NodeGroup:
        binding.key = "G";
        binding.ctrl = true;
        break;
    case Action::NodeSelectAll:
    case Action::GraphSelectAll:
    case Action::PixelmapSelectAll:
        binding.key = "A";
        binding.ctrl = true;
        break;
    case Action::NodeZoomIn:
    case Action::GraphZoomIn:
        binding.key = "Equal";
        break;
    case Action::NodeZoomOut:
    case Action::GraphZoomOut:
        binding.key = "Minus";
        break;
    case Action::NodeZoomReset:
    case Action::GraphZoomReset:
        binding.key = "0";
        break;
    case Action::GraphFit:
        binding.key = "F";
        break;
    case Action::CreatorSave:
    case Action::ShaderSave:
        binding.key = "S";
        binding.ctrl = true;
        break;
    case Action::ShaderCompile:
        binding.key = "F5";
        break;
    case Action::NextColumn:
        binding.key = "Right";
        binding.ctrl = true;
        break;
    case Action::PreviousColumn:
        binding.key = "Left";
        binding.ctrl = true;
        break;
    case Action::ClearLayer:
        binding.key = "Delete";
        binding.ctrl = true;
        break;
    case Action::ClearAllLayers:
        binding.key = "Delete";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::CrossfaderA:
        binding.key = "Left";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::CrossfaderB:
        binding.key = "Right";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::CrossfaderCenter:
        binding.key = "Down";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::ResyncBeat:
        binding.key = "B";
        binding.ctrl = true;
        break;
    case Action::OpenCreator:
        binding.key = "F2";
        break;
    case Action::OpenShaderEditor:
        binding.key = "F3";
        break;
    case Action::ToggleTimeline:
        binding.key = "F4";
        break;
    case Action::OpenMediaManager:
        binding.key = "F6";
        break;
    case Action::CloseOutputs:
        binding.key = "D";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::IdentifyOutputs:
        binding.key = "I";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::CreatorToolSelect:
        binding.key = "Q";
        break;
    case Action::CreatorToolMove:
        binding.key = "G";
        break;
    case Action::CreatorToolRotate:
        binding.key = "R";
        break;
    case Action::CreatorToolScale:
        binding.key = "S";
        break;
    case Action::CreatorDelete:
        binding.key = "X";
        break;
    case Action::CreatorDuplicate:
        binding.key = "D";
        binding.shift = true;
        break;
    case Action::CreatorAddMenu:
        binding.key = "A";
        binding.shift = true;
        break;
    case Action::CreatorResetView:
        binding.key = "Home";
        break;
    case Action::CreatorCopy:
        binding.key = "C";
        binding.ctrl = true;
        break;
    case Action::CreatorPaste:
        binding.key = "V";
        binding.ctrl = true;
        break;
    case Action::CreatorDuplicateLinked:
        binding.key = "D";
        binding.ctrl = true;
        break;
    case Action::CreatorSelectAll:
        binding.key = "A";
        break;
    case Action::CreatorSelectNone:
        binding.key = "A";
        binding.alt = true;
        break;
    case Action::CreatorHide:
        binding.key = "H";
        break;
    case Action::CreatorUnhide:
        binding.key = "H";
        binding.alt = true;
        break;
    case Action::CreatorParent:
        binding.key = "P";
        binding.ctrl = true;
        break;
    case Action::CreatorClearParent:
        binding.key = "P";
        binding.alt = true;
        break;
    case Action::CreatorRename:
        binding.key = "R";
        binding.ctrl = true;
        break;
    case Action::ShaderCompileAlt:
        binding.key = "Enter";
        binding.ctrl = true;
        break;
    case Action::PixelmapLeft:
        binding.key = "Left";
        break;
    case Action::PixelmapRight:
        binding.key = "Right";
        break;
    case Action::PixelmapUp:
        binding.key = "Up";
        break;
    case Action::PixelmapDown:
        binding.key = "Down";
        break;
    case Action::TimelineSplit:
        binding.key = "K";
        binding.ctrl = true;
        break;
    case Action::TimelineSelectAll:
        binding.key = "A";
        binding.ctrl = true;
        break;
    case Action::TimelineCopy:
        binding.key = "C";
        binding.ctrl = true;
        break;
    case Action::TimelineCut:
        binding.key = "X";
        binding.ctrl = true;
        break;
    case Action::TimelinePaste:
        binding.key = "V";
        binding.ctrl = true;
        break;
    case Action::TimelineDuplicate:
        binding.key = "D";
        binding.ctrl = true;
        break;
    case Action::TimelineZoomIn:
        binding.key = "Equal";
        break;
    case Action::TimelineZoomOut:
        binding.key = "Minus";
        break;
    case Action::TimelineFit:
        binding.key = "F";
        break;
    case Action::TimelineStepBack:
        binding.key = "Left";
        break;
    case Action::TimelineStepForward:
        binding.key = "Right";
        break;
    case Action::TimelineJumpBack:
        binding.key = "Left";
        binding.shift = true;
        break;
    case Action::TimelineJumpForward:
        binding.key = "Right";
        binding.shift = true;
        break;
    case Action::TimelineToEnd:
        binding.key = "End";
        break;
    case Action::TimelineAddCue:
        binding.key = "M";
        break;
    case Action::TimelineSnap:
        binding.key = "N";
        break;
    case Action::TimelineNudgeLeft:
        binding.key = "Comma";
        break;
    case Action::TimelineNudgeRight:
        binding.key = "Period";
        break;
    case Action::TimelineNextBlock:
        binding.key = "Down";
        break;
    case Action::TimelinePreviousBlock:
        binding.key = "Up";
        break;
    case Action::NodeSelectUnused:
        binding.key = "A";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::NodeComment:
        binding.key = "M";
        binding.ctrl = true;
        break;
    case Action::NodePack:
        binding.key = "P";
        binding.ctrl = true;
        break;
    case Action::NodeArrange:
        binding.key = "L";
        binding.ctrl = true;
        break;
    case Action::NodeRename:
        binding.key = "R";
        binding.alt = true;
        break;
    case Action::NodeFrame:
        binding.key = "F";
        break;
    case Action::NodeBypass:
        binding.key = "B";
        binding.alt = true;
        break;
    case Action::NodeFind:
        binding.key = "F";
        binding.ctrl = true;
        break;
    case Action::NodeInsertOnLink:
        binding.key = "I";
        break;
    case Action::NodeDisconnect:
        binding.key = "K";
        binding.ctrl = true;
        break;
    case Action::CreatorFrameSelected:
        binding.key = "Period";
        break;
    case Action::CreatorViewFront:
        binding.key = "1";
        binding.alt = true;
        break;
    case Action::CreatorViewSide:
        binding.key = "3";
        binding.alt = true;
        break;
    case Action::CreatorViewTop:
        binding.key = "7";
        binding.alt = true;
        break;
    case Action::CreatorViewCamera:
        binding.key = "0";
        binding.alt = true;
        break;
    case Action::CreatorToggleWire:
        binding.key = "Z";
        binding.shift = true;
        break;
    case Action::CreatorToggleGrid:
        binding.key = "G";
        binding.shift = true;
        break;
    case Action::CreatorSnapToggle:
        binding.key = "S";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::CreatorMirrorX:
        binding.key = "M";
        binding.ctrl = true;
        break;
    case Action::CreatorDropToFloor:
        binding.key = "F";
        binding.shift = true;
        break;
    case Action::CreatorToCenter:
        binding.key = "C";
        binding.shift = true;
        break;
    case Action::CreatorArray:
        binding.key = "D";
        binding.alt = true;
        break;
    case Action::CreatorIsolate:
        binding.key = "Slash";
        break;
    case Action::CreatorAddCube:
        binding.key = "1";
        binding.shift = true;
        binding.alt = true;
        break;
    case Action::CreatorAddSphere:
        binding.key = "2";
        binding.shift = true;
        binding.alt = true;
        break;
    case Action::CreatorAddLight:
        binding.key = "L";
        binding.shift = true;
        binding.alt = true;
        break;
    case Action::ToggleNodeEditor:
        binding.key = "F7";
        break;
    case Action::OpenOutputs:
        binding.key = "F8";
        break;
    case Action::ToggleMultiview:
        binding.key = "F9";
        break;
    case Action::MuteMasterAudio:
        binding.key = "M";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::BlackoutAnywhere:
        binding.key = "B";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::EmergencyAnywhere:
        binding.key = "E";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::StillPicture:
        binding.key = "F";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::NextDj:
        binding.key = "PageDown";
        binding.ctrl = true;
        break;
    case Action::PreviousDj:
        binding.key = "PageUp";
        binding.ctrl = true;
        break;
    case Action::ToggleLineUp:
        binding.key = "L";
        binding.ctrl = true;
        binding.shift = true;
        break;
    case Action::PrepareDeck:
        binding.key = "E";
        binding.ctrl = true;
        break;
    case Action::TakeDeck:
        binding.key = "T";
        binding.ctrl = true;
        binding.shift = true;
        break;
    default:
        break;
    }
    return binding;
}

std::string reservedReason(const Binding& binding, Scope scope) {
    if (!knownKey(binding.key)) {
        return "That key cannot be used for a shortcut";
    }
    if (binding.key == "Z" && binding.ctrl && binding.shift && !binding.alt) {
        return "Ctrl+Shift+Z always redoes";
    }
    if (binding.key == "F4" && binding.alt && !binding.ctrl && !binding.shift) {
        return "Alt+F4 closes the window";
    }
    if (scope == Scope::Global && binding.key == "F" && binding.ctrl && !binding.shift && !binding.alt) {
        return "Ctrl+F searches in the manual";
    }
    if (scope == Scope::Shader) {
        const bool functionKey = isFunctionKey(binding.key);
        if (!functionKey && (!binding.ctrl || binding.alt)) {
            return "In the shader editor a shortcut needs Ctrl or a function key, other keys type text";
        }
        static const char* const typing[] = {"A", "L", "Z", "Y", "C", "X", "V", "D", "F", "G", "H", "Slash", "Left", "Right", "Up", "Down", "Home", "End", "PageUp", "PageDown", "Backspace", "Delete"};
        if (binding.ctrl && !functionKey) {
            for (const char* key : typing) {
                if (binding.key == key) {
                    return "That key combination edits the text in the shader editor";
                }
            }
        }
    }
    return std::string();
}

bool usedByKeyboardNavigation(const Binding& binding) {
    if (binding.ctrl || binding.alt) {
        return false;
    }
    if (binding.key == "Space") {
        return !binding.shift;
    }
    static const char* const keys[] = {"Enter", "Tab", "Left", "Right", "Up", "Down", "PageUp", "PageDown", "Home", "End"};
    for (const char* key : keys) {
        if (binding.key == key) {
            return true;
        }
    }
    return false;
}

const ScopeInfo& scopeInfo(Scope scope) {
    return kScopes[static_cast<int>(scope)];
}

Scope scopeOf(Action action) {
    return kActions[static_cast<int>(action)].scope;
}

std::vector<Action> actionsIn(Scope scope) {
    std::vector<Action> list;
    for (int i = 0; i < kActionCount; ++i) {
        if (kActions[i].scope == scope) {
            list.push_back(kActions[i].action);
        }
    }
    return list;
}

bool conflictsWith(Action first, Action second) {
    if (first == second) {
        return false;
    }
    const Scope a = scopeOf(first);
    const Scope b = scopeOf(second);
    if (a == b) {
        return true;
    }
    if (a == Scope::Global || b == Scope::Global) {
        const Action global = a == Scope::Global ? first : second;
        const Scope editor = a == Scope::Global ? b : a;
        if (actsOnProject(global) && editor != Scope::Pixelmap) {
            return false;
        }
        if (global == Action::ClearCells || (global == Action::SaveShow && (editor == Scope::Creator || editor == Scope::Shader))) {
            return false;
        }
        if (global == Action::Tap && editor == Scope::Timeline) {
            return false;
        }
        return true;
    }
    if ((a == Scope::Creator && b == Scope::Graph) || (a == Scope::Graph && b == Scope::Creator)) {
        const Action graph = a == Scope::Graph ? first : second;
        return graph != Action::GraphUndo && graph != Action::GraphRedo && graph != Action::GraphCopy && graph != Action::GraphPaste && graph != Action::GraphDuplicate && graph != Action::GraphSelectAll;
    }
    return false;
}

bool conflictsWith(Action first, Action second, const Binding& binding) {
    if (!conflictsWith(first, second)) {
        return false;
    }
    const Scope a = scopeOf(first);
    const Scope b = scopeOf(second);
    if (!isSingleKey(binding) || (a == Scope::Global) == (b == Scope::Global)) {
        return true;
    }
    return a == Scope::Graph || b == Scope::Graph;
}

bool actsOnProject(Action action) {
    return action == Action::Undo || action == Action::Redo || action == Action::Copy || action == Action::Paste || action == Action::Cut || action == Action::ClearCells;
}

bool worksEverywhere(Action action) {
    return action == Action::BlackoutAnywhere || action == Action::EmergencyAnywhere;
}

bool isFunctionKey(const std::string& key) {
    return key.size() >= 2 && key[0] == 'F' && key[1] >= '0' && key[1] <= '9';
}

bool isSingleKey(const Binding& binding) {
    return !binding.empty() && !binding.ctrl && !binding.alt && !isFunctionKey(binding.key);
}

Action columnAction(int index) {
    return static_cast<Action>(static_cast<int>(Action::TriggerColumn1) + std::clamp(index, 0, kColumnKeyCount - 1));
}

Action deckAction(int index) {
    return static_cast<Action>(static_cast<int>(Action::GoToDeck1) + std::clamp(index, 0, kDeckKeyCount - 1));
}

int columnOf(Action action) {
    const int index = static_cast<int>(action) - static_cast<int>(Action::TriggerColumn1);
    return index >= 0 && index < kColumnKeyCount ? index : -1;
}

int deckOf(Action action) {
    const int index = static_cast<int>(action) - static_cast<int>(Action::GoToDeck1);
    return index >= 0 && index < kDeckKeyCount ? index : -1;
}

bool available(Action action, const Binding& binding, const Focus& focus) {
    if (worksEverywhere(action)) {
        return !focus.capturing;
    }
    if (!available(action, focus)) {
        return false;
    }
    return scopeOf(action) != Scope::Global || !focus.editor() || !isSingleKey(binding);
}

bool available(Action action, const Focus& focus) {
    if (focus.textInput || focus.capturing) {
        return false;
    }
    if (actsOnProject(action)) {
        return !focus.editor();
    }
    if (action == Action::Tap) {
        return !focus.timeline;
    }
    if (action == Action::SaveShow) {
        return !focus.creator && !focus.nodes;
    }
    return true;
}

Table::Table() {
    resetAll();
}

const Binding& Table::get(Action action) const {
    return bindings_[static_cast<size_t>(action)];
}

SetResult Table::set(Action action, const Binding& binding) {
    SetResult result;
    const size_t index = static_cast<size_t>(action);
    if (binding.empty()) {
        bindings_[index] = Binding{};
        result.ok = true;
        return result;
    }
    const std::string reason = reservedReason(binding, scopeOf(action));
    if (!reason.empty()) {
        result.error = reason;
        return result;
    }
    if (worksEverywhere(action) && isSingleKey(binding)) {
        result.error = "This shortcut also works while you type, so it needs Ctrl, Alt or a function key";
        return result;
    }
    const int other = conflict(action, binding);
    if (other >= 0) {
        result.error = "That shortcut is already used";
        result.conflict = other;
        return result;
    }
    bindings_[index] = binding;
    result.ok = true;
    return result;
}

void Table::reset(Action action) {
    bindings_[static_cast<size_t>(action)] = defaultBinding(action);
}

void Table::resetAll() {
    for (int i = 0; i < kActionCount; ++i) {
        bindings_[static_cast<size_t>(i)] = defaultBinding(static_cast<Action>(i));
    }
}

bool Table::isDefault() const {
    for (int i = 0; i < kActionCount; ++i) {
        if (!isDefault(static_cast<Action>(i))) {
            return false;
        }
    }
    return true;
}

bool Table::isDefault(Action action) const {
    return bindings_[static_cast<size_t>(action)] == defaultBinding(action);
}

bool Table::isDefault(Scope scope) const {
    for (int i = 0; i < kActionCount; ++i) {
        if (kActions[i].scope == scope && !isDefault(static_cast<Action>(i))) {
            return false;
        }
    }
    return true;
}

int Table::find(const Binding& binding) const {
    if (binding.empty()) {
        return -1;
    }
    for (int i = 0; i < kActionCount; ++i) {
        if (bindings_[static_cast<size_t>(i)] == binding) {
            return i;
        }
    }
    return -1;
}

int Table::conflict(Action action, const Binding& binding) const {
    if (binding.empty()) {
        return -1;
    }
    for (int i = 0; i < kActionCount; ++i) {
        if (i != static_cast<int>(action) && bindings_[static_cast<size_t>(i)] == binding && conflictsWith(action, static_cast<Action>(i), binding)) {
            return i;
        }
    }
    return -1;
}

bool Table::matches(Action action, const std::string& key, bool ctrl, bool shift, bool alt) const {
    const Binding& binding = bindings_[static_cast<size_t>(action)];
    return !binding.empty() && binding.key == key && binding.ctrl == ctrl && binding.shift == shift && binding.alt == alt;
}

std::string Table::toJson() const {
    nlohmann::json doc;
    doc["version"] = kFormat;
    nlohmann::json map = nlohmann::json::object();
    for (int i = 0; i < kActionCount; ++i) {
        map[kActions[i].id] = storedText(bindings_[static_cast<size_t>(i)]);
    }
    doc["bindings"] = map;
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n";
}

LoadResult Table::fromJson(const std::string& text) {
    LoadResult result;
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        result.state = LoadState::Damaged;
        result.error = "The file is damaged";
        return result;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer()) {
        result.state = LoadState::Damaged;
        result.error = "The file is damaged";
        return result;
    }
    if (version->get<int>() > kFormat) {
        result.state = LoadState::Newer;
        result.error = "This file was made by a newer version of NyrexVJ";
        return result;
    }
    const auto map = doc.find("bindings");
    if (map == doc.end() || !map->is_object()) {
        result.state = LoadState::Damaged;
        result.error = "The file is damaged";
        return result;
    }
    Table loaded;
    std::array<bool, kActionCount> given{};
    for (int i = 0; i < kActionCount; ++i) {
        loaded.bindings_[static_cast<size_t>(i)] = Binding{};
    }
    for (int i = 0; i < kActionCount; ++i) {
        const auto entry = map->find(kActions[i].id);
        if (entry == map->end()) {
            continue;
        }
        given[static_cast<size_t>(i)] = true;
        Binding binding;
        std::string error;
        if (!entry->is_string() || !parse(entry->get<std::string>(), binding, error)) {
            result.notes.push_back(std::string(kActions[i].id) + ": " + (entry->is_string() ? error : std::string("not a text")) + ", the default is used");
            given[static_cast<size_t>(i)] = false;
            continue;
        }
        const SetResult set = loaded.set(static_cast<Action>(i), binding);
        if (!set.ok) {
            result.notes.push_back(std::string(kActions[i].id) + ": " + set.error + ", the default is used");
            given[static_cast<size_t>(i)] = false;
        }
    }
    for (int i = 0; i < kActionCount; ++i) {
        if (given[static_cast<size_t>(i)]) {
            continue;
        }
        const Binding fallback = defaultBinding(static_cast<Action>(i));
        const SetResult set = loaded.set(static_cast<Action>(i), fallback);
        if (!set.ok) {
            result.notes.push_back(std::string(kActions[i].id) + ": the default is taken by another action, so none is assigned");
        }
    }
    bindings_ = loaded.bindings_;
    result.state = LoadState::Loaded;
    return result;
}

LoadResult loadFile(const fs::path& path, Table& table) {
    LoadResult result;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        return result;
    }
    std::string text;
    if (!readText(path, text)) {
        result.state = LoadState::Damaged;
        result.error = "The file could not be read";
        return result;
    }
    Table candidate;
    result = candidate.fromJson(text);
    if (result.state == LoadState::Loaded) {
        table = candidate;
    }
    return result;
}

bool saveFile(const fs::path& path, const Table& table) {
    return writeFileAtomic(path, table.toJson());
}

const std::vector<PresetInfo>& builtinPresets() {
    static const std::vector<PresetInfo> list = {
        {"default", "Default"},
        {"left-hand", "Left hand"},
    };
    return list;
}

bool builtinPreset(const std::string& id, Table& table) {
    if (id == "default") {
        table.resetAll();
        return true;
    }
    if (id == "left-hand") {
        Table result;
        struct Change {
            Action action;
            Binding binding;
        };
        const Change changes[] = {
            {Action::CreatorSelectAll, Binding{"A", true, false, false}},
            {Action::CreatorRename, Binding{"T", false, false, false}},
            {Action::CreatorToolSelect, Binding{"Z", false, false, false}},
            {Action::CreatorToolMove, Binding{"A", false, false, false}},
            {Action::GraphFit, Binding{"G", false, false, false}},
            {Action::TimelineFit, Binding{"G", false, false, false}},
            {Action::NodeFrame, Binding{"G", false, false, false}},
            {Action::Redo, Binding{"R", true, false, false}},
            {Action::TimelineRedo, Binding{"R", true, false, false}},
            {Action::NodeRedo, Binding{"R", true, false, false}},
            {Action::GraphRedo, Binding{"R", true, false, false}},
            {Action::CreatorRedo, Binding{"R", true, false, false}},
            {Action::PrepareDeck, Binding{"W", true, false, false}},
            {Action::EmergencyAnywhere, Binding{"X", true, true, false}},
            {Action::Settings, Binding{"E", true, false, false}},
            {Action::Fullscreen, Binding{"F", false, false, false}},
            {Action::NextDeck, Binding{"E", false, false, false}},
            {Action::PreviousDeck, Binding{"Q", false, false, false}},
            {Action::InterfaceLarger, Binding{"E", true, true, false}},
            {Action::InterfaceSmaller, Binding{"Q", true, true, false}},
            {Action::InterfaceReset, Binding{"W", true, true, false}},
        };
        for (const Change& change : changes) {
            if (!result.set(change.action, change.binding).ok) {
                return false;
            }
        }
        table = result;
        return true;
    }
    return false;
}

bool validPresetName(const std::string& name, std::string& error) {
    const std::string clean = trim(name);
    if (clean.empty()) {
        error = "A preset needs a name";
        return false;
    }
    if (clean != name) {
        error = "The name must not start or end with a space";
        return false;
    }
    if (clean.size() > kMaxPresetName) {
        error = "The name is too long";
        return false;
    }
    for (unsigned char c : clean) {
        if (c < 32 || c == 127 || std::string("/\\:*?\"<>|").find(static_cast<char>(c)) != std::string::npos) {
            error = "The name contains a character that is not allowed";
            return false;
        }
    }
    if (clean.front() == '.' || clean.back() == '.') {
        error = "The name must not start or end with a dot";
        return false;
    }
    const std::string folded = lower(clean);
    static const char* const reserved[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
                                           "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    for (const char* word : reserved) {
        if (folded == word) {
            error = "The name contains a character that is not allowed";
            return false;
        }
    }
    for (const PresetInfo& preset : builtinPresets()) {
        std::string label = lower(preset.label);
        std::string id = lower(preset.id);
        if (folded == label || folded == id) {
            error = "That name belongs to a built-in preset";
            return false;
        }
    }
    return true;
}

namespace {

fs::path presetPath(const fs::path& folder, const std::string& name) {
    return folder / utf::toPath(name + ".json");
}

}

std::vector<std::string> userPresets(const fs::path& folder) {
    std::vector<std::string> names;
    std::error_code ec;
    if (!fs::is_directory(folder, ec)) {
        return names;
    }
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc || it->path().extension() != ".json") {
            continue;
        }
        const std::string stem = utf::fromPath(it->path().stem());
        std::string error;
        if (validPresetName(stem, error)) {
            names.push_back(stem);
        }
    }
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a);
        const std::string lb = lower(b);
        return la == lb ? a < b : la < lb;
    });
    if (names.size() > kMaxUserPresets) {
        names.resize(kMaxUserPresets);
    }
    return names;
}

LoadResult loadPreset(const fs::path& folder, const std::string& name, Table& table) {
    std::string error;
    if (!validPresetName(name, error)) {
        LoadResult result;
        result.state = LoadState::Damaged;
        result.error = error;
        return result;
    }
    return loadFile(presetPath(folder, name), table);
}

bool savePreset(const fs::path& folder, const std::string& name, const Table& table, std::string& error) {
    if (!validPresetName(name, error)) {
        return false;
    }
    const fs::path path = presetPath(folder, name);
    std::error_code ec;
    if (!fs::exists(path, ec) && userPresets(folder).size() >= kMaxUserPresets) {
        error = "There are too many presets";
        return false;
    }
    if (!saveFile(path, table)) {
        error = "The preset could not be saved";
        return false;
    }
    return true;
}

bool removePreset(const fs::path& folder, const std::string& name) {
    std::string error;
    if (!validPresetName(name, error)) {
        return false;
    }
    const fs::path path = presetPath(folder, name);
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) {
        return false;
    }
    return fs::remove(path, ec) && !ec;
}

}
