#include "core/show_workflow.hpp"

#include "core/clip_list.hpp"
#include "core/log.hpp"
#include "core/node_files.hpp"
#include "core/node_graph.hpp"
#include "core/node_transition.hpp"
#include "core/preset.hpp"
#include "core/sha256.hpp"
#include "core/utf.hpp"
#include "media/media_image.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"
#include "render/transition_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace nvj::show {

namespace fs = std::filesystem;

namespace {

constexpr size_t kMaxJsonText = 8u * 1024u * 1024u;
constexpr size_t kMaxShaderText = 256u * 1024u;
constexpr int kMaxReferenceDepth = 8;
constexpr size_t kMaxGraphNameBytes = 60;
constexpr size_t kMaxClipNameBytes = 64;

fs::path u8path(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string u8text(const fs::path& path) {
    return utf::fromPath(path);
}

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

std::string extensionOf(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? std::string() : lower(name.substr(dot));
}

std::string stemOf(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

std::string folderOfItem(Kind kind, const std::string& name) {
    const size_t slash = kindUsesFolder(kind) ? name.find('/') : std::string::npos;
    return slash == std::string::npos ? std::string() : name.substr(0, slash);
}

bool readText(const fs::path& file, size_t maxBytes, std::string& out) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        return false;
    }
    const auto size = fs::file_size(file, ec);
    if (ec || size > maxBytes) {
        return false;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

bool writeBinary(const fs::path& file, const std::string& data) {
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
    }
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.flush();
    return static_cast<bool>(out);
}

std::string pairKey(Kind kind, const std::string& name) {
    return std::string(kindName(kind)) + ":" + lower(name);
}

bool isVideoName(const std::string& name) {
    const std::string extension = extensionOf(name);
    return extension == ".mp4" || extension == ".mov" || extension == ".m4v" || extension == ".mkv" || extension == ".avi" || extension == ".webm";
}

bool namesOtherFiles(Kind kind) {
    switch (kind) {
        case Kind::Preset:
        case Kind::Shader:
        case Kind::Node:
        case Kind::Venue:
        case Kind::Timeline:
        case Kind::Text:
        case Kind::ClipList:
        case Kind::Wipe:
        case Kind::Graph:
            return true;
        default:
            return false;
    }
}

bool shippedTransition(const std::string& name) {
    return name.rfind(transitionClipName(kCollectionFolder), 0) == 0;
}

References textsOfScene(const fs::path& file) {
    ScenePack pack;
    std::string error;
    References scene;
    References texts;
    if (readScenePackFile(file, pack, error) && collectReferences(docToJson(pack.doc), scene, error)) {
        texts.fonts = scene.fonts;
        texts.subtitles = scene.subtitles;
    }
    return texts;
}

class PlanBuilder {
public:
    PlanBuilder(const Catalogue& catalogue, const Layout& layout, const Limits& limits)
        : catalogue_(catalogue), layout_(layout), limits_(limits) {}

    ExportPlan plan;

    void addFile(Kind kind, const std::string& name, const fs::path& file, const std::string& neededBy) {
        if (alreadyPlanned(kind, name, neededBy)) {
            return;
        }
        PlanItem item;
        item.source.kind = kind;
        item.source.name = name;
        item.source.file = file;
        std::error_code ec;
        std::string reason;
        if (!isSafeItemName(kind, name, &reason)) {
            item.problem = Problem::UnsafeName;
            item.detail = reason;
        } else if (!fs::is_regular_file(file, ec) || ec) {
            item.problem = Problem::Missing;
        } else {
            const auto size = fs::file_size(file, ec);
            item.size = ec ? 0 : static_cast<unsigned long long>(size);
            item.problem = ec ? Problem::Missing : Problem::None;
        }
        place(std::move(item), neededBy);
    }

    void addData(Kind kind, const std::string& name, const std::string& data, const std::string& neededBy) {
        if (alreadyPlanned(kind, name, neededBy)) {
            return;
        }
        PlanItem item;
        item.source.kind = kind;
        item.source.name = name;
        item.source.data = data;
        item.source.fromData = true;
        item.size = data.size();
        place(std::move(item), neededBy);
    }

    void addDocument(Kind kind, const std::string& name, const fs::path& file, const std::string& neededBy, const std::string& owner, int depth = 0) {
        if (alreadyPlanned(kind, name, neededBy)) {
            return;
        }
        std::string text;
        std::string error;
        References references;
        if (!readText(file, kMaxJsonText, text) || !collectReferencesOf(kind, text, references, error)) {
            std::error_code ec;
            if (fs::exists(file, ec)) {
                plan.warnings.push_back({Warn::UnreadableFile, name});
            }
            addFile(kind, name, file, neededBy);
            return;
        }
        Renames inPackage;
        for (const std::string& picture : references.nodePictures) {
            inPackage.nodePictures[picture] = pictureInPackage(stemOf(name), picture);
        }
        std::string portable;
        if (renameReferencesOf(kind, text, inPackage, portable, error) && portable != text) {
            addData(kind, name, portable, neededBy);
        } else {
            addFile(kind, name, file, neededBy);
        }
        for (const auto& [picture, packed] : inPackage.nodePictures) {
            addFile(Kind::NodePicture, packed, pictureFile(picture), owner);
        }
        addReferences(references, owner, depth + 1);
    }

    void addReferences(const References& references, const std::string& neededBy, int depth = 0) {
        if (depth > kMaxReferenceDepth) {
            return;
        }
        for (const std::string& clip : references.clips) {
            addClip(clip, neededBy, depth);
        }
        for (const std::string& effect : references.effects) {
            addEffect(effect, neededBy, depth);
        }
        for (const std::string& transition : references.transitions) {
            addTransition(transition, neededBy, depth);
        }
        for (const std::string& mixer : references.mixers) {
            addGraph(graphFileNameFor(mixer, GraphMode::Mixer), neededBy, depth);
        }
        addNamedFiles(Kind::Lut, references.luts, neededBy);
        addNamedFiles(Kind::Mask, references.masks, neededBy);
        addNamedFiles(Kind::Font, references.fonts, neededBy);
        addNamedFiles(Kind::Subtitles, references.subtitles, neededBy);
        for (const std::string& source : references.live) {
            plan.live.push_back(source + ": " + neededBy);
        }
    }

    void finish() {
        std::sort(plan.plugins.begin(), plan.plugins.end());
        plan.plugins.erase(std::unique(plan.plugins.begin(), plan.plugins.end()), plan.plugins.end());
        std::sort(plan.live.begin(), plan.live.end());
        plan.live.erase(std::unique(plan.live.begin(), plan.live.end()), plan.live.end());
    }

private:
    bool alreadyPlanned(Kind kind, const std::string& name, const std::string& neededBy) {
        const auto found = index_.find(pairKey(kind, name));
        if (found == index_.end()) {
            return false;
        }
        plan.items[found->second].neededBy.insert(neededBy);
        return true;
    }

    void place(PlanItem item, const std::string& neededBy) {
        if (item.problem == Problem::None && item.size > limits_.maxBytesFor(item.source.kind)) {
            item.problem = Problem::TooLarge;
        }
        item.source.include = item.problem == Problem::None;
        item.neededBy.insert(neededBy);
        index_[pairKey(item.source.kind, item.source.name)] = plan.items.size();
        plan.items.push_back(std::move(item));
    }

    void addNamedFiles(Kind kind, const std::set<std::string>& names, const std::string& neededBy) {
        for (const std::string& name : names) {
            addFile(kind, name, layout_.pathFor(kind, name), neededBy);
        }
    }

    fs::path pictureFile(const std::string& picture) const {
        const fs::path known = u8path(picture);
        std::error_code ec;
        if (known.is_absolute() && fs::is_regular_file(known, ec)) {
            return known;
        }
        const fs::path beside = pictureBeside(layout_.nodes, picture);
        return beside.empty() ? known : beside;
    }

    std::string pictureInPackage(const std::string& stem, const std::string& picture) {
        const fs::path file = pictureFile(picture);
        std::string& name = pictureNames_[{stem, file}];
        if (!name.empty()) {
            return name;
        }
        const std::string folder = graphFilesFolder(stem) + "/";
        const std::string fileName = picture.substr(picture.find_last_of("/\\") + 1);
        const std::string extension = fileName.substr(stemOf(fileName).size());
        const size_t room = kMaxNameBytes - std::min(folder.size() + extension.size() + 4, kMaxNameBytes - 8);
        const std::string clean = sanitizeGraphName(utf::cut(stemOf(fileName), std::min(room, kMaxGraphNameBytes)));
        const std::string base = clean.empty() ? "picture" : clean;
        name = folder + base + extension;
        for (int number = 2; !takenPictures_.insert(lower(name)).second; ++number) {
            name = folder + base + " " + std::to_string(number) + extension;
        }
        return name;
    }

    void addGraph(const std::string& fileName, const std::string& neededBy, int depth) {
        GraphMode mode = GraphMode::Effect;
        graphFileModeOf(fileName, mode);
        const Kind kind = mode == GraphMode::Effect ? Kind::Node : Kind::Graph;
        addDocument(kind, fileName, layout_.nodes / u8path(fileName), neededBy, std::string(kindName(kind)) + " " + fileName, depth);
    }

    void addShader(const CatalogueEntry& shader, const std::string& neededBy, int depth) {
        addDocument(shader.kind, shader.fileName, shader.path, neededBy, "shader " + shader.fileName, depth);
        std::string text;
        if (!readText(shader.path, kMaxShaderText, text)) {
            return;
        }
        const std::string stem = stemOf(shader.fileName);
        const GraphMode mode = isGeneratedSource(text, stem) ? GraphMode::Source : isGeneratedTransition(text, stem) ? GraphMode::Transition : GraphMode::Effect;
        const std::string graph = graphFileNameFor(stem, mode);
        std::error_code ec;
        if (mode != GraphMode::Effect && fs::is_regular_file(layout_.nodes / u8path(graph), ec)) {
            addGraph(graph, neededBy, depth);
        }
    }

    void addClipFile(const std::string& clip, const CatalogueEntry& entry, const std::string& neededBy, int depth) {
        if (entry.kind == Kind::Media && isSequencePattern(u8text(entry.path))) {
            addSequence(clip, entry, neededBy);
        } else if (entry.kind == Kind::Shader) {
            addShader(entry, neededBy, depth);
        } else if (namesOtherFiles(entry.kind)) {
            addDocument(entry.kind, entry.fileName, entry.path, neededBy, std::string(kindName(entry.kind)) + " " + entry.fileName, depth);
        } else {
            addFile(entry.kind, entry.fileName, entry.path, neededBy);
        }
        if (entry.kind == Kind::ScenePack) {
            addReferences(textsOfScene(entry.path), "scene " + entry.fileName, depth + 1);
        }
        std::string text;
        if (entry.kind == Kind::Model && extensionOf(entry.fileName) == ".gltf" && readText(entry.path, kMaxJsonText, text)) {
            for (const std::string& external : gltfExternalFiles(text)) {
                addFile(Kind::Model, external, entry.path.parent_path() / u8path(external), neededBy);
            }
        }
    }

    void addClip(const std::string& clip, const std::string& neededBy, int depth) {
        const auto entry = catalogue_.clips.find(clip);
        if (entry != catalogue_.clips.end()) {
            addClipFile(clip, entry->second, neededBy, depth);
            return;
        }
        if (catalogue_.builtInClips.count(clip) != 0) {
            return;
        }
        auto live = catalogue_.liveClips.find(clip);
        if (live != catalogue_.liveClips.end()) {
            plan.live.push_back(live->second + ": " + clip);
            return;
        }
        auto plugin = catalogue_.pluginClips.find(clip);
        if (plugin != catalogue_.pluginClips.end()) {
            plan.plugins.push_back(plugin->second);
            return;
        }
        plan.warnings.push_back({Warn::UnknownClip, clip});
    }

    void addSequence(const std::string& clip, const CatalogueEntry& entry, const std::string& neededBy) {
        const std::string folder = clip.substr(clip.find(' ') + 1);
        const std::vector<fs::path> frames = sequenceFiles(u8text(entry.path), kMaxSequenceFrames);
        if (frames.size() > limits_.maxEntries / 2) {
            PlanItem item;
            item.source.kind = Kind::Frame;
            item.source.name = folder;
            item.source.file = entry.path;
            item.source.include = false;
            item.problem = Problem::TooLarge;
            item.neededBy.insert(neededBy);
            plan.items.push_back(std::move(item));
            return;
        }
        if (frames.empty()) {
            addFile(Kind::Frame, folder + "/" + entry.fileName, entry.path, neededBy);
            return;
        }
        for (const fs::path& frame : frames) {
            addFile(Kind::Frame, folder + "/" + u8text(frame.filename()), frame, neededBy);
        }
    }

    void addEffect(const std::string& effect, const std::string& neededBy, int depth) {
        const auto entry = catalogue_.effects.find(effect);
        if (entry != catalogue_.effects.end()) {
            const CatalogueEntry& found = entry->second;
            addDocument(found.kind, found.fileName, found.path, neededBy, std::string(kindName(found.kind)) + " " + found.fileName, depth);
        } else if (catalogue_.builtInEffects.count(effect) == 0) {
            plan.warnings.push_back({Warn::UnknownEffect, effect});
        }
    }

    void addTransition(const std::string& transition, const std::string& neededBy, int depth) {
        const auto entry = catalogue_.transitions.find(transition);
        if (entry == catalogue_.transitions.end()) {
            if (!shippedTransition(transition)) {
                plan.warnings.push_back({Warn::UnknownEffect, transition});
            }
        } else if (entry->second.kind == Kind::Shader) {
            addShader(entry->second, neededBy, depth);
        } else {
            addDocument(entry->second.kind, entry->second.fileName, entry->second.path, neededBy, "transition " + entry->second.fileName, depth);
        }
    }

    const Catalogue& catalogue_;
    const Layout& layout_;
    const Limits& limits_;
    std::map<std::string, size_t> index_;
    std::map<std::pair<std::string, fs::path>, std::string> pictureNames_;
    std::set<std::string> takenPictures_;
};

bool movePath(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::rename(from, to, ec);
    if (!ec) {
        return true;
    }
    ec.clear();
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        return false;
    }
    fs::remove(from, ec);
    return true;
}

bool sameFile(const fs::path& file, unsigned long long size, const std::string& sha) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        return false;
    }
    const auto onDisk = fs::file_size(file, ec);
    if (ec || static_cast<unsigned long long>(onDisk) != size || sha.empty()) {
        return false;
    }
    std::string hex;
    return sha256FileHex(file, hex) && hex == sha;
}

size_t stemLimit(Kind kind) {
    switch (kind) {
        case Kind::Node:
        case Kind::Graph:
            return kMaxGraphNameBytes;
        case Kind::Text:
        case Kind::Particles:
        case Kind::ClipList:
            return kMaxClipNameBytes;
        default:
            return kMaxNameBytes;
    }
}

std::string numberedName(Kind kind, const std::string& name, int number) {
    const std::string stem = stemOf(name);
    const std::string mark = " (" + std::to_string(number) + ")";
    return utf::cut(stem, stemLimit(kind) - mark.size()) + mark + name.substr(stem.size());
}

}

Layout Layout::underRoot(const fs::path& root) {
    Layout layout;
    layout.root = root;
    layout.media = root / "media";
    layout.models = root / "models";
    layout.scenePacks = root / "clips";
    layout.shaders = root / "shaders";
    layout.nodes = root / "nodes";
    layout.venues = root / "venues";
    layout.masks = root / "masks";
    layout.texts = root / "texts";
    layout.particles = root / "particles";
    layout.clipLists = root / "cliplists";
    layout.transitions = root / "transitions";
    layout.luts = root / "luts";
    layout.fonts = root / "fonts";
    layout.subtitles = root / "subtitles";
    layout.presets = root / "presets";
    layout.cues = root / "cues.json";
    layout.timeline = root / "timeline.json";
    layout.controls = root / "controls.json";
    layout.keys = root / "keys.json";
    return layout;
}

Layout Layout::standard() {
    Layout layout = underRoot(u8path(userDataDir()));
    layout.media = u8path(mediaDirectory());
    layout.models = u8path(modelDirectory());
    layout.scenePacks = u8path(clipsDirectory());
    layout.shaders = u8path(shaderDirectory());
    layout.nodes = u8path(graphDirectory());
    layout.presets = u8path(presetsDirectory());
    return layout;
}

bool Layout::placesFile(Kind kind) const {
    return kind != Kind::Composition;
}

fs::path Layout::folderFor(Kind kind) const {
    switch (kind) {
        case Kind::Media:
        case Kind::Frame: return media;
        case Kind::Model: return models;
        case Kind::ScenePack: return scenePacks;
        case Kind::Shader: return shaders;
        case Kind::Node:
        case Kind::Graph:
        case Kind::NodePicture: return nodes;
        case Kind::Venue: return venues;
        case Kind::Mask: return masks;
        case Kind::Text: return texts;
        case Kind::Particles: return particles;
        case Kind::ClipList: return clipLists;
        case Kind::Wipe: return transitions;
        case Kind::Lut: return luts;
        case Kind::Font: return fonts;
        case Kind::Subtitles: return subtitles;
        case Kind::Preset: return presets;
        case Kind::Cues: return cues.parent_path();
        case Kind::Timeline: return timeline.parent_path();
        case Kind::Controls: return controls.parent_path();
        case Kind::Keys: return keys.parent_path();
        case Kind::Composition:
        case Kind::Plugin:
        case Kind::Preview:
        case Kind::License: break;
    }
    return fs::path();
}

fs::path Layout::pathFor(Kind kind, const std::string& name) const {
    if (kind == Kind::Cues) {
        return cues;
    }
    if (kind == Kind::Timeline) {
        return timeline;
    }
    if (kind == Kind::Controls) {
        return controls;
    }
    if (kind == Kind::Keys) {
        return keys;
    }
    if (kind == Kind::Composition) {
        return fs::path();
    }
    return folderFor(kind) / u8path(name);
}

fs::path Layout::placeOf(Kind kind, const std::string& name) const {
    const fs::path usual = pathFor(kind, name);
    std::error_code ec;
    if ((kind != Kind::Shader && kind != Kind::Wipe) || fs::exists(usual, ec)) {
        return usual;
    }
    const fs::path other = (kind == Kind::Wipe ? shaders : transitions) / u8path(name);
    return fs::exists(other, ec) ? other : usual;
}

Catalogue Catalogue::fromLibraries() {
    Catalogue catalogue;
    for (const ClipDef& clip : clipLibrary()) {
        CatalogueEntry entry;
        entry.path = u8path(clip.path);
        entry.fileName = u8text(entry.path.filename());
        switch (clip.kind) {
            case ClipKind::ImageFile:
            case ClipKind::VideoFile:
            case ClipKind::AudioFile:
                if (clip.isFilePlaceholder()) {
                    break;
                }
                entry.kind = Kind::Media;
                catalogue.clips[clip.name] = entry;
                break;
            case ClipKind::ModelFile:
                entry.kind = Kind::Model;
                catalogue.clips[clip.name] = entry;
                break;
            case ClipKind::ScenePack:
                entry.kind = Kind::ScenePack;
                catalogue.clips[clip.name] = entry;
                break;
            case ClipKind::ShaderFile:
                entry.kind = Kind::Shader;
                catalogue.clips[clip.name] = entry;
                break;
            case ClipKind::SpoutSource:
                catalogue.liveClips[clip.name] = "Spout";
                break;
            case ClipKind::NdiSource:
                catalogue.liveClips[clip.name] = "NDI";
                break;
            case ClipKind::CameraSource:
                catalogue.liveClips[clip.name] = "Camera";
                break;
            case ClipKind::PluginSource:
                catalogue.pluginClips[clip.name] = clip.name;
                break;
            case ClipKind::StreamSource:
                catalogue.liveClips[clip.name] = "Stream";
                break;
            case ClipKind::TextFile:
            case ClipKind::ParticleClip:
            case ClipKind::Sequence:
            case ClipKind::Stack:
                if (clip.path.empty()) {
                    catalogue.builtInClips.insert(clip.name);
                } else {
                    entry.kind = clip.kind == ClipKind::TextFile ? Kind::Text : clip.kind == ClipKind::ParticleClip ? Kind::Particles : Kind::ClipList;
                    catalogue.clips[clip.name] = entry;
                }
                break;
            case ClipKind::Shader:
            case ClipKind::BuiltinScene:
            case ClipKind::RouteSource:
            case ClipKind::LineUpSource:
                catalogue.builtInClips.insert(clip.name);
                break;
        }
    }
    for (const EffectDef& effect : effectLibrary()) {
        if (effect.isGraph || effect.isIsf) {
            CatalogueEntry entry;
            entry.kind = effect.isGraph ? Kind::Node : Kind::Shader;
            entry.path = u8path(effect.path);
            entry.fileName = u8text(entry.path.filename());
            catalogue.effects[effect.name] = entry;
        } else {
            catalogue.builtInEffects.insert(effect.name);
        }
    }
    for (const TransitionDef& transition : transitionLibrary()) {
        if (transition.origin == TransitionOrigin::Collection || transition.gone) {
            continue;
        }
        CatalogueEntry entry;
        entry.kind = transition.video ? Kind::Wipe : Kind::Shader;
        entry.path = u8path(transition.path);
        entry.fileName = u8text(entry.path.filename());
        catalogue.transitions[transition.name] = entry;
    }
    return catalogue;
}

std::string clipNameForFile(Kind kind, const std::string& fileName) {
    const std::string stem = stemOf(fileName);
    switch (kind) {
        case Kind::Frame:
            return videoClipName(stemOf(folderOfItem(kind, fileName)));
        case Kind::Media:
            return isVideoName(fileName) ? videoClipName(stem) : imageClipName(stem);
        case Kind::Model: {
            const std::string extension = extensionOf(fileName);
            return extension == ".glb" || extension == ".gltf" ? "Model: " + stem : std::string();
        }
        case Kind::ScenePack:
            return packClipName(stem);
        case Kind::Shader:
            return shaderClipName(stem);
        case Kind::Text:
            return textClipName(stem);
        case Kind::Particles:
            return particleClipName(stem);
        default:
            break;
    }
    return std::string();
}

std::string effectNameForFile(Kind kind, const std::string& fileName) {
    if (kind == Kind::Node) {
        return graphEffectName(stemOf(fileName));
    }
    if (kind == Kind::Shader) {
        return isfEffectName(stemOf(fileName));
    }
    return std::string();
}

std::string transitionNameForFile(Kind kind, const std::string& fileName) {
    if (kind == Kind::Wipe) {
        return videoTransitionName(stemOf(fileName));
    }
    return kind == Kind::Shader ? transitionClipName(stemOf(fileName)) : std::string();
}

int compareVersions(const std::string& left, const std::string& right) {
    auto parts = [](const std::string& text) {
        std::vector<long> numbers;
        size_t i = 0;
        while (i < text.size() && numbers.size() < 4) {
            if (std::isdigit(static_cast<unsigned char>(text[i]))) {
                long value = 0;
                while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
                    value = std::min(value * 10 + (text[i] - '0'), 1000000L);
                    ++i;
                }
                numbers.push_back(value);
                if (i < text.size() && text[i] == '.') {
                    ++i;
                    continue;
                }
                break;
            }
            break;
        }
        numbers.resize(4, 0);
        return numbers;
    };
    const std::vector<long> a = parts(left);
    const std::vector<long> b = parts(right);
    for (size_t i = 0; i < 4; ++i) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

unsigned long long ExportPlan::includedBytes() const {
    unsigned long long total = 0;
    for (const PlanItem& item : items) {
        if (item.problem == Problem::None && item.source.include) {
            total += item.size;
        }
    }
    return total;
}

size_t ExportPlan::includedCount() const {
    return static_cast<size_t>(std::count_if(items.begin(), items.end(), [](const PlanItem& item) { return item.problem == Problem::None && item.source.include; }));
}

size_t ExportPlan::missingCount() const {
    return static_cast<size_t>(std::count_if(items.begin(), items.end(), [](const PlanItem& item) { return item.problem == Problem::Missing; }));
}

size_t ExportPlan::blockedCount() const {
    return static_cast<size_t>(std::count_if(items.begin(), items.end(), [](const PlanItem& item) { return item.problem == Problem::TooLarge || item.problem == Problem::UnsafeName; }));
}

size_t ExportPlan::withoutLicenseCount() const {
    return static_cast<size_t>(std::count_if(items.begin(), items.end(), [](const PlanItem& item) {
        const bool media = item.source.kind == Kind::Media || item.source.kind == Kind::Frame;
        return item.problem == Problem::None && item.source.include && media && item.source.license.empty();
    }));
}

WriteRequest ExportPlan::toRequest(const std::string& name, const std::string& notes, const std::string& appVersion, const std::string& created) const {
    WriteRequest request;
    request.name = name;
    request.notes = notes;
    request.appVersion = appVersion;
    request.created = created;
    request.plugins = plugins;
    request.live = live;
    for (const PlanItem& item : items) {
        if (item.problem == Problem::UnsafeName || item.problem == Problem::TooLarge) {
            continue;
        }
        request.items.push_back(item.source);
    }
    return request;
}

ExportPlan planExport(const ExportRequest& request, const Catalogue& catalogue, const Layout& layout, const Limits& limits) {
    PlanBuilder builder(catalogue, layout, limits);
    if (!request.compositionJson.empty()) {
        builder.addData(Kind::Composition, "composition.json", request.compositionJson, "show");
        References references;
        std::string error;
        if (collectReferences(request.compositionJson, references, error)) {
            builder.addReferences(references, "composition");
        } else {
            builder.plan.warnings.push_back({Warn::UnreadableFile, "composition.json"});
        }
    }
    for (const std::string& preset : request.presets) {
        const std::string fileName = preset + ".json";
        builder.addDocument(Kind::Preset, fileName, layout.presets / u8path(fileName), "show", "preset " + preset);
    }
    for (const std::string& venue : request.venues) {
        const std::string fileName = venue + ".json";
        builder.addDocument(Kind::Venue, fileName, layout.venues / u8path(fileName), "show", "venue " + venue);
    }
    if (request.includeCues) {
        builder.addFile(Kind::Cues, "cues.json", layout.cues, "show");
    }
    if (request.includeTimeline) {
        builder.addDocument(Kind::Timeline, "timeline.json", layout.timeline, "show", "timeline");
    }
    if (request.includeControls) {
        std::error_code ec;
        if (fs::exists(layout.controls, ec)) {
            builder.addFile(Kind::Controls, "controls.json", layout.controls, "show");
        }
        builder.addFile(Kind::Keys, "keys.json", layout.keys, "show");
    }
    builder.finish();
    return std::move(builder.plan);
}

size_t ImportPlan::count(State state) const {
    return static_cast<size_t>(std::count_if(entries.begin(), entries.end(), [&](const ImportEntry& entry) { return entry.state == state; }));
}

size_t ImportPlan::count(Action action) const {
    return static_cast<size_t>(std::count_if(entries.begin(), entries.end(), [&](const ImportEntry& entry) { return entry.action == action; }));
}

namespace {

struct FolderChoice {
    bool different = false;
    std::string renamed;
};

bool isWritten(const ImportEntry& entry) {
    return entry.action == Action::Copy || entry.action == Action::CopyRenamed || entry.action == Action::ReplaceFile;
}

bool isGraphKind(Kind kind) {
    return kind == Kind::Node || kind == Kind::Graph;
}

std::map<std::string, FolderChoice> chooseFolders(const Manifest& manifest, const Layout& layout) {
    std::map<std::string, FolderChoice> folders;
    for (const Item& item : manifest.items) {
        if (item.kind != Kind::Frame || !item.included) {
            continue;
        }
        const std::string folder = folderOfItem(item.kind, item.name);
        std::error_code ec;
        const fs::path target = layout.media / u8path(folder);
        FolderChoice& choice = folders[folder];
        if (!choice.different && fs::exists(target, ec) && !fs::is_empty(target, ec) && !sameFile(layout.pathFor(item.kind, item.name), item.size, item.sha256)) {
            choice.different = true;
            for (int number = 2; number < 1000 && choice.renamed.empty(); ++number) {
                const std::string candidate = folder + " (" + std::to_string(number) + ")";
                if (!fs::exists(layout.media / u8path(candidate), ec) && isSafeItemName(Kind::Frame, candidate + "/1.png")) {
                    choice.renamed = candidate;
                }
            }
        }
    }
    return folders;
}

class FreeNames {
public:
    FreeNames(const Manifest& manifest, const Layout& layout) : layout_(layout) {
        for (const Item& item : manifest.items) {
            taken_.insert(keyOf(item.kind, item.name));
        }
    }

    bool graphOfAnotherKind(const Item& item) const {
        if (!isGraphKind(item.kind)) {
            return false;
        }
        const fs::path other = findGraphPath(layout_.nodes, stemOf(item.name));
        return !other.empty() && lower(u8text(other.filename())) != lower(item.name);
    }

    bool rename(ImportEntry& entry) {
        return rename({&entry});
    }

    bool rename(const std::vector<ImportEntry*>& together) {
        for (const ImportEntry* entry : together) {
            if (entry->action == Action::CopyRenamed) {
                taken_.erase(keyOf(entry->item.kind, entry->finalName));
            }
        }
        for (int number = 2; number < 10000; ++number) {
            bool safe = true;
            bool free = true;
            for (const ImportEntry* entry : together) {
                const std::string candidate = numberedName(entry->item.kind, entry->item.name, number);
                safe = safe && isSafeItemName(entry->item.kind, candidate);
                free = free && isFree(entry->item.kind, candidate);
            }
            if (!safe) {
                return false;
            }
            if (!free) {
                continue;
            }
            for (ImportEntry* entry : together) {
                entry->finalName = numberedName(entry->item.kind, entry->item.name, number);
                entry->target = layout_.pathFor(entry->item.kind, entry->finalName);
                entry->action = Action::CopyRenamed;
                taken_.insert(keyOf(entry->item.kind, entry->finalName));
            }
            return true;
        }
        return false;
    }

private:
    static std::string keyOf(Kind kind, const std::string& name) {
        return isGraphKind(kind) ? pairKey(Kind::Graph, stemOf(name)) : pairKey(kind, name);
    }

    bool isFree(Kind kind, const std::string& name) const {
        std::error_code ec;
        const bool onDisk = isGraphKind(kind) ? !findGraphPath(layout_.nodes, stemOf(name)).empty() : fs::exists(layout_.placeOf(kind, name), ec);
        return !onDisk && taken_.count(keyOf(kind, name)) == 0;
    }

    const Layout& layout_;
    std::set<std::string> taken_;
};

void renameGraphsWithTheirShaders(ImportPlan& plan, FreeNames& names) {
    std::map<std::string, ImportEntry*> shaders;
    for (ImportEntry& entry : plan.entries) {
        if (entry.item.kind == Kind::Shader && entry.item.included) {
            shaders[entry.item.name] = &entry;
        }
    }
    for (ImportEntry& graph : plan.entries) {
        const auto shader = shaders.find(transitionShaderFileName(stemOf(graph.item.name)));
        const bool pair = graph.item.kind == Kind::Graph && graph.item.included && shader != shaders.end();
        if (pair && (graph.action == Action::CopyRenamed || shader->second->action == Action::CopyRenamed)) {
            names.rename({&graph, shader->second});
        }
    }
}

std::string clipListName(const fs::path& package, const Item& item, const std::string& fileName) {
    std::string text;
    std::string error;
    cliplist::Doc doc;
    const bool readable = item.included && readItemData(package, item, kMaxJsonText, text, error) && cliplist::fromJson(text, doc, error);
    return readable ? cliplist::clipName(doc.mode, stemOf(fileName)) : std::string();
}

void noteRename(Renames& renames, const fs::path& package, const ImportEntry& entry) {
    const Kind kind = entry.item.kind;
    const std::string& from = entry.item.name;
    const std::string& to = entry.finalName;
    const auto note = [](NameMap& names, const std::string& before, const std::string& after) {
        if (!before.empty() && !after.empty()) {
            names[before] = after;
        }
    };
    const bool list = kind == Kind::ClipList;
    note(renames.clips, list ? clipListName(package, entry.item, from) : clipNameForFile(kind, from), list ? clipListName(package, entry.item, to) : clipNameForFile(kind, to));
    note(renames.effects, effectNameForFile(kind, from), effectNameForFile(kind, to));
    note(renames.effects, transitionNameForFile(kind, from), transitionNameForFile(kind, to));
    switch (kind) {
        case Kind::Graph:
            if (extensionOf(from) == graphFileExtension(GraphMode::Mixer)) {
                note(renames.mixers, stemOf(from), stemOf(to));
            }
            break;
        case Kind::Lut:
            note(renames.luts, from, to);
            break;
        case Kind::Mask:
            note(renames.masks, from, to);
            break;
        case Kind::Font:
            note(renames.fonts, from, to);
            break;
        case Kind::Subtitles:
            note(renames.subtitles, from, to);
            break;
        case Kind::NodePicture:
            note(renames.nodePictures, from, to);
            break;
        default:
            break;
    }
}

class KnownNames {
public:
    KnownNames(const fs::path& package, const ImportPlan& plan, const Layout& layout, const Catalogue& catalogue)
        : renames_(plan.renames), layout_(layout), catalogue_(catalogue) {
        for (const ImportEntry& entry : plan.entries) {
            const Item& item = entry.item;
            std::error_code ec;
            const bool here = entry.state == State::Identical || entry.state == State::Different || (entry.state == State::NotIncluded && fs::exists(entry.target, ec));
            if (item.kind == Kind::Composition || (!isWritten(entry) && !here)) {
                continue;
            }
            if (item.kind != Kind::ClipList) {
                clips_.insert(clipNameForFile(item.kind, entry.finalName));
            } else if (isWritten(entry)) {
                clips_.insert(clipListName(package, item, entry.finalName));
            }
            effects_.insert(effectNameForFile(item.kind, entry.finalName));
            effects_.insert(transitionNameForFile(item.kind, entry.finalName));
            files_.insert(pairKey(item.kind, entry.finalName));
        }
    }

    void findMissing(const References& references, std::set<std::string>& missing) const {
        for (const std::string& clip : references.clips) {
            const std::string name = newName(renames_.clips, clip);
            if (catalogue_.clips.count(name) == 0 && catalogue_.builtInClips.count(name) == 0 && catalogue_.liveClips.count(name) == 0 && catalogue_.pluginClips.count(name) == 0 && clips_.count(name) == 0) {
                missing.insert(name);
            }
        }
        for (const std::string& effect : references.effects) {
            const std::string name = newName(renames_.effects, effect);
            if (catalogue_.effects.count(name) == 0 && catalogue_.builtInEffects.count(name) == 0 && effects_.count(name) == 0) {
                missing.insert(name);
            }
        }
        for (const std::string& transition : references.transitions) {
            const std::string name = newName(renames_.effects, transition);
            if (!shippedTransition(name) && catalogue_.transitions.count(name) == 0 && effects_.count(name) == 0) {
                missing.insert(name);
            }
        }
        for (const std::string& mixer : references.mixers) {
            findMissingFile(Kind::Graph, graphFileNameFor(newName(renames_.mixers, mixer), GraphMode::Mixer), missing);
        }
        findMissingFiles(Kind::Lut, references.luts, renames_.luts, missing);
        findMissingFiles(Kind::Mask, references.masks, renames_.masks, missing);
        findMissingFiles(Kind::Font, references.fonts, renames_.fonts, missing);
        findMissingFiles(Kind::Subtitles, references.subtitles, renames_.subtitles, missing);
        findMissingFiles(Kind::NodePicture, references.nodePictures, renames_.nodePictures, missing);
    }

private:
    static std::string newName(const NameMap& names, const std::string& name) {
        const auto found = names.find(name);
        return found == names.end() ? name : found->second;
    }

    void findMissingFile(Kind kind, const std::string& name, std::set<std::string>& missing) const {
        std::error_code ec;
        if (files_.count(pairKey(kind, name)) == 0 && !fs::exists(layout_.pathFor(kind, name), ec)) {
            missing.insert(name);
        }
    }

    void findMissingFiles(Kind kind, const std::set<std::string>& names, const NameMap& renames, std::set<std::string>& missing) const {
        for (const std::string& name : names) {
            findMissingFile(kind, newName(renames, name), missing);
        }
    }

    const Renames& renames_;
    const Layout& layout_;
    const Catalogue& catalogue_;
    std::set<std::string> clips_;
    std::set<std::string> effects_;
    std::set<std::string> files_;
};

}

ImportPlan planImport(const fs::path& package, const Inspection& inspection, const Layout& layout, const Catalogue& catalogue, const ImportOptions& options, const ProgressFn& progress) {
    ImportPlan plan;
    if (!inspection.ok) {
        plan.error = inspection.error;
        return plan;
    }
    plan.manifest = inspection.manifest;
    const Manifest& manifest = plan.manifest;
    const std::map<std::string, FolderChoice> folders = chooseFolders(manifest, layout);
    FreeNames names(manifest, layout);

    Progress state;
    state.total = manifest.items.size();
    size_t index = 0;
    for (const Item& item : manifest.items) {
        state.done = index++;
        state.current = item.name;
        if (progress && !progress(state)) {
            plan.cancelled = true;
            plan.error = "Cancelled";
            return plan;
        }
        ImportEntry entry;
        entry.item = item;
        entry.finalName = item.name;
        if (item.kind == Kind::Composition) {
            entry.state = State::New;
            entry.action = item.included ? Action::Apply : Action::Skip;
            if (!item.included) {
                entry.state = State::NotIncluded;
            }
            plan.entries.push_back(std::move(entry));
            continue;
        }
        entry.target = layout.placeOf(item.kind, item.name);
        const bool controlKind = item.kind == Kind::Controls || item.kind == Kind::Keys;
        const bool stateKind = item.kind == Kind::Cues || item.kind == Kind::Timeline || controlKind;
        const bool wanted = !stateKind || (controlKind ? options.applyControls : item.kind == Kind::Cues ? options.applyCues : options.applyTimeline);
        std::error_code ec;
        const bool exists = fs::exists(entry.target, ec);
        if (exists && fs::is_directory(entry.target, ec)) {
            entry.state = State::Blocked;
            entry.action = Action::Skip;
            plan.entries.push_back(std::move(entry));
            continue;
        }
        if (!wanted) {
            entry.state = State::NotApplied;
            entry.action = Action::Skip;
            plan.entries.push_back(std::move(entry));
            continue;
        }
        const auto folder = item.kind == Kind::Frame ? folders.find(folderOfItem(item.kind, item.name)) : folders.end();
        if (item.included && folder != folders.end() && folder->second.different) {
            entry.state = State::Different;
            entry.action = options.policy == Policy::Replace ? Action::ReplaceFile : Action::Skip;
            if (options.policy == Policy::KeepBoth && !folder->second.renamed.empty()) {
                entry.action = Action::CopyRenamed;
                entry.finalName = folder->second.renamed + item.name.substr(item.name.find('/'));
                entry.target = layout.pathFor(item.kind, entry.finalName);
            }
            plan.entries.push_back(std::move(entry));
            continue;
        }
        if (!item.included) {
            if (exists && sameFile(entry.target, item.size, item.sha256)) {
                entry.state = State::Identical;
            } else {
                entry.state = State::NotIncluded;
            }
            entry.action = Action::Skip;
            plan.entries.push_back(std::move(entry));
            continue;
        }
        if (!exists) {
            entry.state = State::New;
            entry.action = Action::Copy;
            if (names.graphOfAnotherKind(item) && !names.rename(entry)) {
                entry.action = Action::Skip;
            }
        } else if (sameFile(entry.target, item.size, item.sha256)) {
            entry.state = State::Identical;
            entry.action = Action::Skip;
        } else {
            entry.state = State::Different;
            entry.action = stateKind || options.policy == Policy::Replace ? Action::ReplaceFile : Action::Skip;
            if (!stateKind && options.policy == Policy::KeepBoth) {
                names.rename(entry);
            }
        }
        plan.entries.push_back(std::move(entry));
    }
    renameGraphsWithTheirShaders(plan, names);
    for (const ImportEntry& entry : plan.entries) {
        if (entry.action == Action::CopyRenamed) {
            noteRename(plan.renames, package, entry);
        }
    }

    const KnownNames known(package, plan, layout, catalogue);
    std::set<std::string> unresolved;
    std::set<std::string> renamedShaders;
    for (const ImportEntry& entry : plan.entries) {
        const Item& item = entry.item;
        if (!item.included || (item.kind != Kind::Composition && !(namesOtherFiles(item.kind) && isWritten(entry)))) {
            continue;
        }
        std::string text;
        std::string error;
        References references;
        if (!readItemData(package, item, kMaxJsonText, text, error) || !collectReferencesOf(item.kind, text, references, error)) {
            plan.warnings.push_back({Warn::UnreadableFile, item.name});
            continue;
        }
        known.findMissing(references, unresolved);
        std::set<std::string> media;
        if (item.kind == Kind::Shader) {
            collectShaderMediaReferences(text, media);
        }
        if (std::any_of(media.begin(), media.end(), [&plan](const std::string& name) { return plan.renames.clips.count(name) != 0; })) {
            renamedShaders.insert(entry.finalName);
        }
    }
    plan.unresolved.assign(unresolved.begin(), unresolved.end());
    for (const std::string& shader : renamedShaders) {
        plan.warnings.push_back({Warn::UnsafeExternalFile, shader});
    }

    if (!options.appVersion.empty() && !manifest.appVersion.empty() && compareVersions(manifest.appVersion, options.appVersion) > 0) {
        plan.warnings.push_back({Warn::NewerApp, manifest.appVersion});
    }
    for (const std::string& plugin : manifest.plugins) {
        if (catalogue.pluginClips.count(plugin) == 0) {
            plan.warnings.push_back({Warn::PluginNeeded, plugin});
        }
    }

    for (const ImportEntry& entry : plan.entries) {
        if (isWritten(entry)) {
            plan.copyBytes += entry.item.size;
        }
    }
    std::error_code spaceEc;
    fs::path probe = layout.root;
    while (!probe.empty() && !fs::exists(probe, spaceEc) && probe.has_parent_path() && probe.parent_path() != probe) {
        probe = probe.parent_path();
    }
    const fs::space_info space = fs::space(probe, spaceEc);
    if (!spaceEc) {
        plan.freeBytes = static_cast<unsigned long long>(space.available);
        plan.enoughSpace = plan.copyBytes + plan.copyBytes / 20 + 1024 * 1024 <= plan.freeBytes;
    }
    plan.ok = true;
    return plan;
}

namespace {

struct Staged {
    const ImportEntry* entry = nullptr;
    fs::path temporary;
};

struct Committed {
    fs::path target;
    fs::path backup;
    bool hadBackup = false;
};

void discard(std::vector<Staged>& staged) {
    std::error_code ec;
    for (const Staged& item : staged) {
        if (!item.temporary.empty()) {
            fs::remove(item.temporary, ec);
        }
    }
    staged.clear();
}

std::string withNewNames(const ImportEntry& entry, const Renames& renames, const std::string& text) {
    std::string renamed;
    std::string error;
    if (!renameReferencesOf(entry.item.kind, text, renames, renamed, error)) {
        return text;
    }
    return renamedOwnName(entry.item.kind, renamed, stemOf(entry.item.name), stemOf(entry.finalName));
}

void rollBack(std::vector<Committed>& done) {
    std::error_code ec;
    for (auto it = done.rbegin(); it != done.rend(); ++it) {
        fs::remove(it->target, ec);
        if (it->hadBackup) {
            movePath(it->backup, it->target);
        }
    }
    done.clear();
}

}

ImportResult applyImport(const fs::path& package, const ImportPlan& plan, const Layout& layout, const std::string& backupStamp, const ProgressFn& progress) {
    ImportResult result;
    if (!plan.ok) {
        result.error = plan.error.empty() ? "The import was not planned" : plan.error;
        return result;
    }
    if (!plan.enoughSpace) {
        result.error = "There is not enough free space for this show";
        return result;
    }
    std::vector<Staged> staged;
    Progress state;
    state.total = plan.copyBytes;
    unsigned long long base = 0;
    bool cancelled = false;
    auto relay = [&](const Progress& inner) {
        state.done = base + inner.done;
        state.current = inner.current;
        if (progress && !progress(state)) {
            cancelled = true;
            return false;
        }
        return true;
    };

    for (const ImportEntry& entry : plan.entries) {
        const Item& item = entry.item;
        if (item.kind == Kind::Composition && entry.action == Action::Apply) {
            std::string text;
            std::string error;
            if (!readItemData(package, item, kMaxJsonText, text, error) || !renameReferencesOf(item.kind, text, plan.renames, result.compositionJson, error)) {
                discard(staged);
                result.error = error;
                return result;
            }
            continue;
        }
        if (!isWritten(entry)) {
            continue;
        }
        fs::path temporary = entry.target;
        temporary += ".nyxshow-new";
        std::string error;
        std::string text;
        if (namesOtherFiles(item.kind) && !plan.renames.empty()) {
            if (!readItemData(package, item, kMaxJsonText, text, error)) {
                discard(staged);
                result.error = error;
                return result;
            }
            const std::string renamed = withNewNames(entry, plan.renames, text);
            if (renamed != text) {
                if (!writeBinary(temporary, renamed)) {
                    discard(staged);
                    std::error_code ec;
                    fs::remove(temporary, ec);
                    result.error = "The file could not be written";
                    return result;
                }
                staged.push_back({&entry, temporary});
                base += item.size;
                continue;
            }
        }
        if (!extractItem(package, item, temporary, true, relay, error)) {
            discard(staged);
            std::error_code ec;
            fs::remove(temporary, ec);
            result.cancelled = cancelled;
            result.error = cancelled ? "Cancelled" : error;
            return result;
        }
        staged.push_back({&entry, temporary});
        base += item.size;
    }

    std::vector<Committed> committed;
    fs::path backupRoot;
    for (Staged& item : staged) {
        const ImportEntry& entry = *item.entry;
        std::error_code ec;
        Committed op;
        op.target = entry.target;
        if (fs::is_directory(entry.target, ec)) {
            discard(staged);
            rollBack(committed);
            result.rolledBack = true;
            result.error = "A folder is in the way of a file of the show";
            return result;
        }
        if (fs::exists(entry.target, ec)) {
            if (backupRoot.empty()) {
                backupRoot = layout.root / "show_backups" / u8path(backupStamp);
                int suffix = 2;
                while (fs::exists(backupRoot, ec)) {
                    backupRoot = layout.root / "show_backups" / u8path(backupStamp + "-" + std::to_string(suffix++));
                }
            }
            const bool stateFile = entry.item.kind == Kind::Cues || entry.item.kind == Kind::Timeline || entry.item.kind == Kind::Controls || entry.item.kind == Kind::Keys;
            const fs::path folder = stateFile ? backupRoot : backupRoot / u8path(kindName(entry.item.kind));
            fs::create_directories(folder, ec);
            op.backup = folderOfItem(entry.item.kind, entry.finalName).empty() ? folder / entry.target.filename() : folder / u8path(entry.finalName);
            fs::create_directories(op.backup.parent_path(), ec);
            if (!movePath(entry.target, op.backup)) {
                discard(staged);
                rollBack(committed);
                result.rolledBack = true;
                result.error = "An existing file could not be saved before it was replaced";
                return result;
            }
            op.hadBackup = true;
        }
        if (entry.target.has_parent_path()) {
            fs::create_directories(entry.target.parent_path(), ec);
        }
        fs::rename(item.temporary, entry.target, ec);
        if (ec) {
            if (op.hadBackup) {
                movePath(op.backup, op.target);
            }
            discard(staged);
            rollBack(committed);
            result.rolledBack = true;
            result.error = "A file could not be moved to its place";
            return result;
        }
        item.temporary.clear();
        committed.push_back(op);
        result.written.push_back(u8text(entry.target.filename()));
        if (entry.action == Action::ReplaceFile) {
            ++result.replaced;
        } else if (entry.action == Action::CopyRenamed) {
            ++result.renamed;
        } else {
            ++result.copied;
        }
        if (entry.item.kind == Kind::Cues || entry.item.kind == Kind::Timeline || entry.item.kind == Kind::Controls || entry.item.kind == Kind::Keys) {
            ++result.applied;
        }
    }
    for (const ImportEntry& entry : plan.entries) {
        if (entry.state == State::Different && entry.action == Action::Skip) {
            ++result.kept;
        }
    }
    result.backupFolder = backupRoot;
    result.unresolved = plan.unresolved;
    result.ok = true;
    return result;
}

RepairScan findMissingFiles(const ImportPlan& plan, const fs::path& folder, const ProgressFn& progress) {
    RepairScan scan;
    std::map<std::string, std::vector<size_t>> wanted;
    for (size_t i = 0; i < plan.entries.size(); ++i) {
        const ImportEntry& entry = plan.entries[i];
        if (entry.state == State::NotIncluded && entry.item.kind != Kind::Composition) {
            wanted[lower(entry.item.name)].push_back(i);
            if (entry.item.kind == Kind::NodePicture) {
                wanted[lower(entry.item.name.substr(entry.item.name.find('/') + 1))].push_back(i);
            }
        }
    }
    if (wanted.empty()) {
        return scan;
    }
    std::error_code ec;
    if (!fs::is_directory(folder, ec)) {
        return scan;
    }
    std::vector<std::pair<size_t, fs::path>> found;
    fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
    const fs::recursive_directory_iterator end;
    Progress state;
    for (; !ec && it != end; it.increment(ec)) {
        if (++scan.scanned > kRepairMaxEntries) {
            scan.truncated = true;
            break;
        }
        std::error_code entryEc;
        if (it->is_symlink(entryEc)) {
            it.disable_recursion_pending();
            continue;
        }
        if (it->is_directory(entryEc)) {
            if (it.depth() >= kRepairMaxDepth) {
                it.disable_recursion_pending();
            }
            continue;
        }
        if (!it->is_regular_file(entryEc)) {
            continue;
        }
        if ((scan.scanned % 200) == 0 && progress) {
            state.done = scan.scanned;
            state.total = kRepairMaxEntries;
            state.current = u8text(it->path().filename());
            if (!progress(state)) {
                scan.cancelled = true;
                return scan;
            }
        }
        auto match = wanted.find(lower(u8text(it->path().filename())));
        if (match == wanted.end()) {
            match = wanted.find(lower(u8text(it->path().parent_path().filename()) + "/" + u8text(it->path().filename())));
        }
        if (match == wanted.end()) {
            continue;
        }
        for (size_t entry : match->second) {
            found.emplace_back(entry, it->path());
        }
    }
    std::map<size_t, RepairCandidate> best;
    for (const auto& [entryIndex, path] : found) {
        const Item& item = plan.entries[entryIndex].item;
        RepairCandidate candidate;
        candidate.entry = entryIndex;
        candidate.found = path;
        const bool checksumKnown = !item.sha256.empty();
        candidate.verified = checksumKnown && sameFile(path, item.size, item.sha256);
        if (checksumKnown && !candidate.verified) {
            continue;
        }
        auto existing = best.find(entryIndex);
        if (existing == best.end() || (candidate.verified && !existing->second.verified)) {
            best[entryIndex] = candidate;
        }
    }
    for (auto& [entryIndex, candidate] : best) {
        scan.candidates.push_back(candidate);
    }
    return scan;
}

bool applyRepair(const ImportPlan& plan, const std::vector<RepairCandidate>& accepted, std::vector<std::string>& copied, std::string& error, const ProgressFn& progress) {
    Progress state;
    state.total = accepted.size();
    size_t index = 0;
    for (const RepairCandidate& candidate : accepted) {
        state.done = index++;
        if (candidate.entry >= plan.entries.size()) {
            error = "The file does not belong to this show";
            return false;
        }
        const ImportEntry& entry = plan.entries[candidate.entry];
        if (entry.state != State::NotIncluded || entry.item.kind == Kind::Composition) {
            error = "The file does not belong to this show";
            return false;
        }
        state.current = entry.item.name;
        if (progress && !progress(state)) {
            error = "Cancelled";
            return false;
        }
        std::error_code ec;
        if (fs::exists(entry.target, ec)) {
            continue;
        }
        if (candidate.verified && !sameFile(candidate.found, entry.item.size, entry.item.sha256)) {
            error = "The file changed while it was being checked: " + entry.item.name;
            return false;
        }
        if (entry.target.has_parent_path()) {
            fs::create_directories(entry.target.parent_path(), ec);
        }
        fs::path temporary = entry.target;
        temporary += ".nyxshow-new";
        fs::copy_file(candidate.found, temporary, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            fs::remove(temporary, ec);
            error = "The file could not be copied: " + entry.item.name;
            return false;
        }
        if (candidate.verified && !sameFile(temporary, entry.item.size, entry.item.sha256)) {
            fs::remove(temporary, ec);
            error = "The copy does not match its checksum: " + entry.item.name;
            return false;
        }
        fs::rename(temporary, entry.target, ec);
        if (ec) {
            fs::remove(temporary, ec);
            error = "The file could not be moved to its place: " + entry.item.name;
            return false;
        }
        copied.push_back(entry.item.name);
    }
    return true;
}

}
