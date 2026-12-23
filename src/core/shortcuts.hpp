#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj::shortcuts {

enum class Action {
    Tap,
    Blackout,
    Fullscreen,
    Undo,
    Redo,
    Copy,
    Paste,
    Cut,
    ClearCells,
    SaveShow,
    Settings,
    Record,
    Manual,
    NextDeck,
    PreviousDeck,
    InterfaceLarger,
    InterfaceSmaller,
    InterfaceReset,
    TimelineUndo,
    TimelineRedo,
    TimelinePlay,
    TimelineStop,
    TimelineDelete,
    TimelineDeleteAlt,
    NodeUndo,
    NodeRedo,
    NodeCopy,
    NodeCut,
    NodePaste,
    NodeDuplicate,
    NodeGroup,
    NodeSelectAll,
    NodeDelete,
    NodeDeleteAlt,
    NodeZoomIn,
    NodeZoomOut,
    NodeZoomReset,
    NodeAddMenu,
    GraphUndo,
    GraphRedo,
    GraphCopy,
    GraphCut,
    GraphPaste,
    GraphDuplicate,
    GraphSelectAll,
    GraphDelete,
    GraphDeleteAlt,
    GraphZoomIn,
    GraphZoomOut,
    GraphZoomReset,
    GraphFit,
    CreatorUndo,
    CreatorRedo,
    CreatorSave,
    CreatorToolSelect,
    CreatorToolMove,
    CreatorToolRotate,
    CreatorToolScale,
    CreatorDelete,
    CreatorDuplicate,
    CreatorAddMenu,
    CreatorResetView,
    CreatorCopy,
    CreatorPaste,
    CreatorDuplicateLinked,
    CreatorSelectAll,
    CreatorSelectNone,
    CreatorHide,
    CreatorUnhide,
    CreatorParent,
    CreatorClearParent,
    CreatorRename,
    ShaderSave,
    ShaderCompile,
    ShaderCompileAlt,
    PixelmapLeft,
    PixelmapRight,
    PixelmapUp,
    PixelmapDown,
    PixelmapDelete,
    PixelmapSelectAll,
    NextColumn,
    PreviousColumn,
    ClearLayer,
    ClearAllLayers,
    CrossfaderA,
    CrossfaderB,
    CrossfaderCenter,
    ResyncBeat,
    OpenCreator,
    OpenShaderEditor,
    ToggleTimeline,
    OpenMediaManager,
    CloseOutputs,
    IdentifyOutputs,
    TimelineSplit,
    TimelineSelectAll,
    TimelineCopy,
    TimelineCut,
    TimelinePaste,
    TimelineDuplicate,
    TimelineZoomIn,
    TimelineZoomOut,
    TimelineFit,
    TimelineStepBack,
    TimelineStepForward,
    TimelineJumpBack,
    TimelineJumpForward,
    TimelineToEnd,
    TimelineAddCue,
    TimelineSnap,
    TimelineNudgeLeft,
    TimelineNudgeRight,
    TimelineNextBlock,
    TimelinePreviousBlock,
    NodeSelectUnused,
    NodeComment,
    NodePack,
    NodeArrange,
    NodeRename,
    NodeFrame,
    NodeBypass,
    NodeFind,
    NodeInsertOnLink,
    NodeDisconnect,
    CreatorFrameSelected,
    CreatorViewFront,
    CreatorViewSide,
    CreatorViewTop,
    CreatorViewCamera,
    CreatorToggleWire,
    CreatorToggleGrid,
    CreatorSnapToggle,
    CreatorMirrorX,
    CreatorDropToFloor,
    CreatorToCenter,
    CreatorArray,
    CreatorIsolate,
    CreatorAddCube,
    CreatorAddSphere,
    CreatorAddLight,
    ToggleNodeEditor,
    OpenOutputs,
    ToggleMultiview,
    MuteMasterAudio,
    BlackoutAnywhere,
    EmergencyAnywhere,
    StillPicture,
    NextDj,
    PreviousDj,
    ToggleLineUp,
    PrepareDeck,
    TakeDeck,
    TriggerColumn1,
    TriggerColumn2,
    TriggerColumn3,
    TriggerColumn4,
    TriggerColumn5,
    TriggerColumn6,
    TriggerColumn7,
    TriggerColumn8,
    GoToDeck1,
    GoToDeck2,
    GoToDeck3,
    GoToDeck4,
    GoToDeck5,
    GoToDeck6,
    GoToDeck7,
    GoToDeck8,
    GoToDeck9,
    GoToDeck10,
    GoToDeck11,
    GoToDeck12,
    GoToDeck13,
    GoToDeck14,
    GoToDeck15,
    GoToDeck16,
    Count
};

enum class Scope {
    Global,
    Timeline,
    Node,
    Graph,
    Creator,
    Shader,
    Pixelmap,
    Count
};

constexpr int kActionCount = static_cast<int>(Action::Count);
constexpr int kScopeCount = static_cast<int>(Scope::Count);
constexpr int kGlobalActionCount = static_cast<int>(Action::InterfaceReset) + 1;
constexpr int kFormat = 1;
constexpr int kColumnKeyCount = 8;
constexpr int kDeckKeyCount = 16;

struct Binding {
    std::string key;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;

    bool empty() const {
        return key.empty();
    }
    bool operator==(const Binding& other) const {
        return key == other.key && ctrl == other.ctrl && shift == other.shift && alt == other.alt;
    }
    bool operator!=(const Binding& other) const {
        return !(*this == other);
    }
};

struct ActionInfo {
    Action action;
    const char* id;
    const char* label;
    Scope scope;
};

struct ScopeInfo {
    Scope scope;
    const char* id;
    const char* label;
};

struct SetResult {
    bool ok = false;
    std::string error;
    int conflict = -1;
};

enum class LoadState {
    Missing,
    Loaded,
    Damaged,
    Newer
};

struct LoadResult {
    LoadState state = LoadState::Missing;
    std::string error;
    std::vector<std::string> notes;
};

struct Focus {
    bool textInput = false;
    bool capturing = false;
    bool creator = false;
    bool nodes = false;
    bool timeline = false;
    bool shader = false;
    bool pixelmap = false;
    bool slices = false;

    bool editor() const {
        return creator || nodes || timeline || shader || pixelmap || slices;
    }
};

bool actsOnProject(Action action);
bool worksEverywhere(Action action);
bool isFunctionKey(const std::string& key);
bool isSingleKey(const Binding& binding);
bool available(Action action, const Focus& focus);
bool available(Action action, const Binding& binding, const Focus& focus);

Action columnAction(int index);
Action deckAction(int index);
int columnOf(Action action);
int deckOf(Action action);

struct PresetInfo {
    const char* id;
    const char* label;
};

constexpr size_t kMaxUserPresets = 64;
constexpr size_t kMaxPresetName = 40;

const ActionInfo& info(Action action);
int actionIndex(const std::string& id);
const ScopeInfo& scopeInfo(Scope scope);
Scope scopeOf(Action action);
std::vector<Action> actionsIn(Scope scope);
bool conflictsWith(Action first, Action second);
bool conflictsWith(Action first, Action second, const Binding& binding);

const std::vector<std::string>& keyNames();
bool knownKey(const std::string& name);
std::string keyLabel(const std::string& name);

std::string format(const Binding& binding);
bool parse(const std::string& text, Binding& out, std::string& error);
Binding defaultBinding(Action action);
std::string reservedReason(const Binding& binding, Scope scope = Scope::Global);
bool usedByKeyboardNavigation(const Binding& binding);

class Table {
public:
    Table();

    const Binding& get(Action action) const;
    SetResult set(Action action, const Binding& binding);
    void reset(Action action);
    void resetAll();
    bool isDefault() const;
    bool isDefault(Action action) const;
    bool isDefault(Scope scope) const;
    int find(const Binding& binding) const;
    int conflict(Action action, const Binding& binding) const;
    bool matches(Action action, const std::string& key, bool ctrl, bool shift, bool alt) const;

    std::string toJson() const;
    LoadResult fromJson(const std::string& text);

private:
    std::array<Binding, kActionCount> bindings_;
};

LoadResult loadFile(const std::filesystem::path& path, Table& table);
bool saveFile(const std::filesystem::path& path, const Table& table);

const std::vector<PresetInfo>& builtinPresets();
bool builtinPreset(const std::string& id, Table& table);
bool validPresetName(const std::string& name, std::string& error);
std::vector<std::string> userPresets(const std::filesystem::path& folder);
LoadResult loadPreset(const std::filesystem::path& folder, const std::string& name, Table& table);
bool savePreset(const std::filesystem::path& folder, const std::string& name, const Table& table, std::string& error);
bool removePreset(const std::filesystem::path& folder, const std::string& name);

}
