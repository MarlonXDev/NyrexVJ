#include "render/transition_library.hpp"

#include "core/generator_files.hpp"
#include "core/log.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/gl_transition.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

extern const unsigned char nvjTransitionPack[];
extern const unsigned long long nvjTransitionPackSize;

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr size_t kMaxScannedFiles = 4096;
constexpr char kPackMark = '\x01';

struct Library {
    std::vector<TransitionDef> defs;
    std::unordered_map<std::string, int> places;
    std::unordered_map<std::string, std::string> texts;
    std::map<std::string, FileStamp> others;
    size_t own = 0;

    void add(TransitionDef def) {
        places.emplace(def.name, static_cast<int>(defs.size()));
        own += def.origin == TransitionOrigin::Collection ? 0u : 1u;
        defs.push_back(std::move(def));
    }
};

void addCollection(Library& library) {
    const char* data = reinterpret_cast<const char*>(nvjTransitionPack);
    const std::string pack(data, static_cast<size_t>(nvjTransitionPackSize));
    size_t at = pack.find(kPackMark);
    while (at != std::string::npos) {
        const size_t lineEnd = pack.find('\n', at);
        if (lineEnd == std::string::npos) {
            return;
        }
        const size_t next = pack.find(kPackMark, lineEnd);
        const std::string stem = pack.substr(at + 1, lineEnd - at - 1);
        TransitionDef def;
        def.name = transitionClipName(kCollectionFolder + stem);
        def.title = spacedName(stem);
        def.origin = TransitionOrigin::Collection;
        std::string text = pack.substr(lineEnd + 1, next == std::string::npos ? next : next - lineEnd - 1);
        def.about = readGlTransitionInfo(text);
        library.texts.emplace(def.name, std::move(text));
        library.add(std::move(def));
        at = next;
    }
}

Library& library() {
    static Library value = [] {
        Library fresh;
        addCollection(fresh);
        return fresh;
    }();
    return value;
}

FileStamp stampOf(const fs::path& file) {
    std::error_code ec;
    const auto size = fs::file_size(file, ec);
    const unsigned long long bytes = ec ? 0 : static_cast<unsigned long long>(size);
    const auto time = fs::last_write_time(file, ec);
    return {ec ? 0 : static_cast<long long>(time.time_since_epoch().count()), bytes};
}

bool sniffsTransition(const std::string& text) {
    return text.find("nyrexvj transition") != std::string::npos || (text.find("startImage") != std::string::npos && text.find("endImage") != std::string::npos) || looksLikeGlTransition(text);
}

struct Found {
    fs::path path;
    std::string stem;
    std::string name;
    FileStamp stamp;
    bool video = false;
    bool onlyTransitions = false;
};

std::vector<Found> listFiles(const std::vector<std::string>& folders) {
    std::vector<Found> files;
    std::unordered_set<std::string> names;
    for (size_t f = 0; f < folders.size(); ++f) {
        std::error_code ec;
        std::vector<Found> here;
        for (fs::directory_iterator it(utf::toPath(folders[f]), ec), end; !ec && it != end && here.size() < kMaxScannedFiles; it.increment(ec)) {
            std::error_code entryError;
            if (!it->is_regular_file(entryError) || entryError) {
                continue;
            }
            const bool video = it->path().extension() == videotrans::kExtension;
            if (!video && !isShaderFileName(utf::fromPath(it->path().filename()))) {
                continue;
            }
            Found file;
            file.path = it->path();
            file.stem = utf::fromPath(it->path().stem());
            file.name = video ? videoTransitionName(file.stem) : transitionClipName(file.stem);
            file.video = video;
            file.onlyTransitions = f > 0;
            here.push_back(std::move(file));
        }
        std::sort(here.begin(), here.end(), [](const Found& a, const Found& b) { return a.path < b.path; });
        for (Found& file : here) {
            if (isTransitionLibraryName(file.name) && names.insert(file.name).second) {
                file.stamp = stampOf(file.path);
                files.push_back(std::move(file));
            }
        }
    }
    return files;
}

enum class Read { Transition, Other, Broken };

Read broken(TransitionDef& def, const std::string& error) {
    def.error = error;
    return Read::Broken;
}

Read readVideo(const Found& file, TransitionDef& def) {
    std::string text;
    std::string error;
    videotrans::Doc doc;
    if (!gen::readLimited(file.path, text, error) || !videotrans::fromJson(text, doc, error)) {
        return broken(def, error);
    }
    def.video = std::make_shared<const videotrans::Doc>(doc);
    return Read::Transition;
}

Read readShader(const Found& file, TransitionDef& def) {
    if (def.bytes > kMaxShaderFileBytes) {
        return broken(def, "The shader file is larger than 256 KiB");
    }
    std::ifstream stream(file.path, std::ios::binary);
    if (!stream) {
        return broken(def, "The shader file cannot be read");
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    const std::string text = buffer.str();
    const ShaderSource prepared = prepareShaderSource(text);
    if (!prepared.ok) {
        return sniffsTransition(text) || file.onlyTransitions ? broken(def, prepared.error) : Read::Other;
    }
    if (!prepared.plan || !prepared.plan->transition) {
        return file.onlyTransitions ? broken(def, "This file is not a transition") : Read::Other;
    }
    def.plan = prepared.plan;
    def.shadertoy = prepared.shadertoy;
    def.about = prepared.plan->info;
    if (looksLikeGlTransition(text)) {
        def.title = spacedName(file.stem);
    }
    return Read::Transition;
}

Read readFile(const Found& file, TransitionDef& def) {
    def.name = file.name;
    def.title = file.stem;
    def.origin = file.video ? TransitionOrigin::Video : TransitionOrigin::Folder;
    def.path = utf::fromPath(file.path);
    def.stamp = file.stamp.first;
    def.bytes = file.stamp.second;
    return file.video ? readVideo(file, def) : readShader(file, def);
}

}

std::string transitionClipName(const std::string& stem) {
    return kTransitionPrefix + stem;
}

std::string videoTransitionName(const std::string& stem) {
    return transitionClipName(kVideoFolder + stem);
}

std::string transitionDirectory() {
    return utf::fromPath(fs::path(userDataDir()) / "transitions");
}

const std::vector<TransitionDef>& transitionLibrary() {
    return library().defs;
}

int customTransitionIndex(const std::string& name) {
    const auto found = library().places.find(name);
    return found == library().places.end() ? -1 : found->second;
}

std::string transitionTitle(const std::string& name) {
    const int index = customTransitionIndex(name);
    if (index >= 0) {
        return library().defs[static_cast<size_t>(index)].title;
    }
    const size_t slash = name.rfind('/');
    const size_t prefix = std::char_traits<char>::length(kTransitionPrefix);
    return name.size() > prefix ? name.substr(slash == std::string::npos ? prefix : slash + 1) : name;
}

const std::string& collectionTransitionText(size_t index) {
    static const std::string none;
    if (index >= library().defs.size()) {
        return none;
    }
    const auto found = library().texts.find(library().defs[index].name);
    return found == library().texts.end() ? none : found->second;
}

bool loadTransitionPlan(size_t index) {
    if (index >= library().defs.size()) {
        return false;
    }
    TransitionDef& def = library().defs[index];
    if (def.plan || !def.error.empty() || def.origin != TransitionOrigin::Collection) {
        return def.plan != nullptr;
    }
    const ShaderSource prepared = prepareShaderSource(collectionTransitionText(index));
    if (!prepared.ok || !prepared.plan || !prepared.plan->transition) {
        def.error = prepared.error.empty() ? "This file is not a transition" : prepared.error;
        logLine("Transition '" + def.name + "': " + def.error);
        return false;
    }
    def.plan = prepared.plan;
    return true;
}

bool fileIsTransition(const std::string& pathUtf8) {
    const fs::path path = utf::toPath(pathUtf8);
    if (stampOf(path).second > kMaxShaderFileBytes) {
        return false;
    }
    std::ifstream stream(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return stream && sniffsTransition(buffer.str());
}

bool addVideoTransition(const std::string& stem, const videotrans::Doc& doc) {
    TransitionDef def;
    def.name = videoTransitionName(stem);
    if (!isTransitionLibraryName(def.name) || library().own >= kMaxCustomTransitions) {
        return false;
    }
    if (const int index = customTransitionIndex(def.name); index >= 0) {
        def.version = library().defs[static_cast<size_t>(index)].version;
    } else {
        library().add(def);
    }
    TransitionDef& place = library().defs[static_cast<size_t>(customTransitionIndex(def.name))];
    def.title = stem;
    def.origin = TransitionOrigin::Video;
    def.path = utf::fromPath(utf::toPath(transitionDirectory()) / utf::toPath(stem + videotrans::kExtension));
    place = std::move(def);
    return setVideoTransition(place.name, doc);
}

TransitionScan forgetTransition(const std::string& name) {
    TransitionNews news;
    news.gone.push_back(name);
    return adoptTransitionNews(std::move(news));
}

bool setVideoTransition(const std::string& name, const videotrans::Doc& doc) {
    const int index = customTransitionIndex(name);
    if (index < 0 || library().defs[static_cast<size_t>(index)].origin != TransitionOrigin::Video) {
        return false;
    }
    TransitionDef& def = library().defs[static_cast<size_t>(index)];
    def.video = std::make_shared<const videotrans::Doc>(doc);
    def.error.clear();
    def.gone = false;
    ++def.version;
    return true;
}

TransitionSnapshot transitionSnapshot() {
    TransitionSnapshot snapshot;
    snapshot.folders = {shaderDirectory(), transitionDirectory()};
    for (const TransitionDef& def : library().defs) {
        if (def.origin != TransitionOrigin::Collection) {
            snapshot.known.push_back({def.name, def.path, {def.stamp, def.bytes}, def.gone});
        }
    }
    snapshot.others = library().others;
    return snapshot;
}

TransitionNews readTransitionNews(const TransitionSnapshot& snapshot) {
    TransitionNews news;
    std::unordered_map<std::string, const TransitionSnapshot::Known*> known;
    for (const TransitionSnapshot::Known& item : snapshot.known) {
        known.emplace(item.name, &item);
    }
    std::unordered_set<std::string> present;
    for (const Found& file : listFiles(snapshot.folders)) {
        const std::string path = utf::fromPath(file.path);
        const auto match = known.find(file.name);
        if (match != known.end()) {
            present.insert(file.name);
            if (!match->second->gone && match->second->stamp == file.stamp && match->second->path == path) {
                continue;
            }
        } else {
            const auto other = snapshot.others.find(path);
            if (other != snapshot.others.end() && other->second == file.stamp) {
                continue;
            }
            if (snapshot.known.size() + news.read.size() >= kMaxCustomTransitions) {
                continue;
            }
        }
        TransitionDef def;
        const Read state = readFile(file, def);
        if (state == Read::Other && match == known.end()) {
            news.others[path] = file.stamp;
            continue;
        }
        if (state == Read::Other) {
            def.error = "This file is not a transition any more";
        }
        news.read.push_back(std::move(def));
    }
    for (const TransitionSnapshot::Known& item : snapshot.known) {
        if (!item.gone && item.stamp != FileStamp{} && present.find(item.name) == present.end()) {
            news.gone.push_back(item.name);
        }
    }
    return news;
}

TransitionScan adoptTransitionNews(TransitionNews news) {
    TransitionScan scan;
    Library& all = library();
    for (auto& [path, stamp] : news.others) {
        all.others[path] = stamp;
    }
    for (const std::string& name : news.gone) {
        const int index = customTransitionIndex(name);
        if (index < 0) {
            continue;
        }
        TransitionDef& def = all.defs[static_cast<size_t>(index)];
        def.error = "The transition file is gone";
        def.gone = true;
        def.plan.reset();
        def.video.reset();
        ++def.version;
        scan.changed.push_back(static_cast<size_t>(index));
    }
    for (TransitionDef& def : news.read) {
        all.others.erase(def.path);
        if (!def.error.empty()) {
            logLine("Transition file '" + def.name + "': " + def.error);
        }
        const int index = customTransitionIndex(def.name);
        if (index >= 0) {
            def.version = all.defs[static_cast<size_t>(index)].version + 1;
            all.defs[static_cast<size_t>(index)] = std::move(def);
            scan.changed.push_back(static_cast<size_t>(index));
        } else if (all.own < kMaxCustomTransitions) {
            all.add(std::move(def));
            scan.changed.push_back(all.defs.size() - 1);
            ++scan.added;
        }
    }
    return scan;
}

TransitionScan refreshCustomTransitions() {
    return adoptTransitionNews(readTransitionNews(transitionSnapshot()));
}

const char* exampleTransitionText() {
    return R"glsl(#pragma nyrexvj transition
#pragma nyrexvj param softness float "Softness" 0 0.5 0.15
#pragma nyrexvj param angle float "Angle" 0 360 30
void main() {
    float a = radians(angle);
    vec2 dir = vec2(cos(a), sin(a));
    float x = dot(vUv - 0.5, dir) / (abs(dir.x) + abs(dir.y)) + 0.5;
    float t = mix(-softness, 1.0 + softness, uProgress);
    float m = 1.0 - ss(t - softness, t + softness, x);
    fragColor = mix(colFrom(vUv), colTo(vUv), m);
}
)glsl";
}

std::string createExampleTransition() {
    std::error_code ec;
    const fs::path directory = utf::toPath(transitionDirectory());
    fs::create_directories(directory, ec);
    fs::path target = directory / "example_transition.glsl";
    for (int i = 2; fs::exists(target, ec) && i < 1000; ++i) {
        target = directory / ("example_transition (" + std::to_string(i) + ").glsl");
    }
    if (fs::exists(target, ec) || !writeFileAtomic(target, exampleTransitionText())) {
        return std::string();
    }
    return utf::fromPath(target.filename());
}

}
