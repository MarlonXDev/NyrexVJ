#include "render/clip_library.hpp"

#include "core/routing.hpp"

#include "core/particles.hpp"
#include "core/text_doc.hpp"
#include "core/clip_list.hpp"
#include "core/generator_files.hpp"
#include "core/library_gate.hpp"
#include "scene3d/material.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>

#include "core/log.hpp"
#include "core/settings.hpp"
#include "core/utf.hpp"
#include "audio/clip_audio_source.hpp"
#include "media/media_image.hpp"
#include "render/clip_library_extra.hpp"
#include "render/shader_source.hpp"
#include "render/strobe_look.hpp"
#include "scene3d/procedural.hpp"
#include "scene3d/scene_pack.hpp"

namespace nvj {

namespace {

std::string lowerCase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

int appendShaderClips(std::vector<ClipDef>& clips);
int appendGeneratorClips(std::vector<ClipDef>& clips);
int appendClipLists(std::vector<ClipDef>& clips);

int appendModelClips(std::vector<ClipDef>& clips) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = modelDirectory();
    fs::create_directories(directory, ec);
    std::vector<fs::path> files;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::string extension = lowerCase(utf::fromPath(it->path().extension()));
        if (extension == ".glb" || extension == ".gltf") {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    std::set<std::string> taken;
    size_t count = 0;
    for (const ClipDef& clip : clips) {
        taken.insert(lowerCase(clip.name));
        if (clip.kind == ClipKind::ModelFile) {
            ++count;
        }
    }
    int added = 0;
    for (const fs::path& file : files) {
        if (count >= kMaxModelClips) {
            logLine("More than " + std::to_string(kMaxModelClips) + " model files found, the rest is ignored");
            break;
        }
        const std::string name = "Model: " + utf8(file.stem());
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.is3d = true;
        def.kind = ClipKind::ModelFile;
        def.path = utf8(file);
        clips.push_back(std::move(def));
        ++count;
        ++added;
    }
    return added;
}

int appendPackClips(std::vector<ClipDef>& clips) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = clipsDirectory();
    fs::create_directories(directory, ec);
    std::vector<fs::path> files;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        if (lowerCase(utf::fromPath(it->path().extension())) == ".nyxclip") {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    std::set<std::string> taken;
    size_t count = 0;
    for (const ClipDef& clip : clips) {
        taken.insert(lowerCase(clip.name));
        if (clip.kind == ClipKind::ScenePack) {
            ++count;
        }
    }
    int added = 0;
    for (const fs::path& file : files) {
        if (count >= kMaxPackClips) {
            logLine("More than " + std::to_string(kMaxPackClips) + " clip packs found, the rest is ignored");
            break;
        }
        const std::string name = packClipName(utf8(file.stem()));
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.is3d = true;
        def.kind = ClipKind::ScenePack;
        def.path = utf8(file);
        clips.push_back(std::move(def));
        ++count;
        ++added;
    }
    return added;
}

std::vector<AssetFile> listFiles(const std::string& directory, std::initializer_list<const char*> extensions) {
    namespace fs = std::filesystem;
    std::vector<AssetFile> out;
    std::error_code ec;
    fs::create_directories(fs::path(std::u8string(directory.begin(), directory.end())), ec);
    for (fs::directory_iterator it(fs::path(std::u8string(directory.begin(), directory.end())), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::string extension = lowerCase(utf::fromPath(it->path().extension()));
        bool match = false;
        for (const char* wanted : extensions) {
            match = match || extension == wanted;
        }
        if (!match) {
            continue;
        }
        AssetFile file;
        file.name = utf8(it->path().filename());
        file.path = utf8(it->path());
        file.bytes = static_cast<unsigned long long>(it->file_size(entryEc));
        out.push_back(std::move(file));
    }
    std::sort(out.begin(), out.end(), [](const AssetFile& a, const AssetFile& b) { return lowerCase(a.name) < lowerCase(b.name); });
    return out;
}

const char* kSpoutPlaceholder = R"glsl(
void main() {
    vec2 p = centered();
    float ring = abs(length(p) - 0.55 - 0.03 * sin(uTime * 2.0));
    float r = ss(0.03, 0.0, ring);
    float stripes = ss(0.45, 0.5, abs(fract((p.x + p.y) * 3.0 - uTime * 0.2) - 0.5)) * 0.08;
    float dots = 0.0;
    for (int i = 0; i < kSlot; ++i) {
        vec2 q = p - vec2((float(i) - 0.5 * float(kSlot - 1)) * 0.18, -0.78);
        dots += ss(0.05, 0.03, length(q));
    }
    vec3 col = duo(0.3) * (r * 0.8 + stripes) + duo(0.9) * dots;
    fragColor = vec4(col, 1.0);
}
)glsl";

const char* kSilentPicture = R"glsl(
void main() {
    fragColor = vec4(0.0);
}
)glsl";

std::mutex& externalMutex() {
    static std::mutex mutex;
    return mutex;
}

std::vector<std::string>& externalStore() {
    static std::vector<std::string> files;
    return files;
}

std::vector<size_t>& resolvedStore() {
    static std::vector<size_t> resolved;
    return resolved;
}

struct FoundMedia {
    std::filesystem::path file;
    bool external = false;
    std::string sequence;
};

void fillMedia(ClipDef& def, const std::filesystem::path& file, bool external) {
    std::error_code ec;
    def.path = utf8(file);
    def.missing = false;
    def.external = external;
    def.error.clear();
    def.stamp = 0;
    def.nextStamp = 0;
    def.nextBytes = 0;
    const auto size = std::filesystem::file_size(file, ec);
    def.bytes = ec ? 0 : static_cast<unsigned long long>(size);
}

int appendMediaClips(std::vector<ClipDef>& clips) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = mediaDirectory();
    fs::create_directories(directory, ec);
    std::vector<FoundMedia> found;
    {
        std::vector<fs::path> files;
        for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (!it->is_regular_file(entryEc) || entryEc) {
                continue;
            }
            const std::string name = utf8(it->path().filename());
            if (isImageFileName(name) || isVideoFileName(name) || isAudioFileName(name)) {
                files.push_back(it->path());
            }
        }
        std::sort(files.begin(), files.end());
        for (fs::path& file : files) {
            found.push_back({std::move(file), false, std::string()});
        }
        std::vector<fs::path> folders;
        for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (it->is_directory(entryEc) && !entryEc) {
                folders.push_back(it->path());
            }
        }
        std::sort(folders.begin(), folders.end());
        for (fs::path& folder : folders) {
            ImageSequence sequence;
            if (findImageSequence(folder, sequence)) {
                found.push_back({std::move(folder), false, sequence.pattern});
            }
        }
    }
    {
        std::vector<std::string> outside;
        {
            std::lock_guard<std::mutex> lock(externalMutex());
            outside = externalStore();
        }
        for (const std::string& text : outside) {
            const fs::path file = pathFromUtf8(text);
            if (isImageFileName(utf8(file.filename())) || isVideoFileName(utf8(file.filename())) || isAudioFileName(utf8(file.filename()))) {
                found.push_back({file, true, std::string()});
            }
        }
    }
    std::set<std::string> taken;
    std::map<std::string, size_t> missingByName;
    size_t count = 0;
    size_t audioCount = 0;
    for (size_t i = 0; i < clips.size(); ++i) {
        const ClipDef& clip = clips[i];
        taken.insert(lowerCase(clip.name));
        if (clip.missing && (clip.kind == ClipKind::ImageFile || clip.kind == ClipKind::VideoFile || clip.kind == ClipKind::AudioFile)) {
            missingByName[lowerCase(clip.name)] = i;
        }
        if (clip.isFilePlaceholder()) {
            continue;
        }
        if (clip.isMedia()) {
            ++count;
        }
        if (clip.isAudio()) {
            ++audioCount;
        }
    }
    int added = 0;
    for (const FoundMedia& item : found) {
        const fs::path& file = item.file;
        const bool sequence = !item.sequence.empty();
        const bool audioFile = !sequence && isAudioFileName(utf8(file.filename()));
        const bool video = sequence || isVideoFileName(utf8(file.filename()));
        const std::string name = audioFile ? audioClipName(utf8(file.stem())) : (video ? videoClipName(utf8(file.stem())) : imageClipName(utf8(file.stem())));
        const auto waiting = missingByName.find(lowerCase(name));
        if (waiting != missingByName.end()) {
            ClipDef& def = clips[waiting->second];
            const bool wasPlaceholder = def.isFilePlaceholder();
            fillMedia(def, file, item.external);
            if (sequence) {
                def.path = item.sequence;
            }
            resolvedStore().push_back(waiting->second);
            if (wasPlaceholder) {
                if (audioFile) {
                    ++audioCount;
                } else {
                    ++count;
                }
            }
            missingByName.erase(waiting);
            ++added;
            continue;
        }
        if (audioFile) {
            if (audioCount >= kMaxAudioClips) {
                continue;
            }
            if (!taken.insert(lowerCase(name)).second) {
                continue;
            }
            ClipDef audio;
            audio.name = name;
            audio.kind = ClipKind::AudioFile;
            audio.body = kSilentPicture;
            fillMedia(audio, file, item.external);
            clips.push_back(std::move(audio));
            ++audioCount;
            ++added;
            continue;
        }
        if (count >= kMaxMediaClips) {
            logLine("More than " + std::to_string(kMaxMediaClips) + " media files found, the rest is ignored");
            break;
        }
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = video ? ClipKind::VideoFile : ClipKind::ImageFile;
        fillMedia(def, file, item.external);
        if (sequence) {
            def.path = item.sequence;
        }
        clips.push_back(std::move(def));
        ++count;
        ++added;
    }
    return added;
}

void appendSpoutClips(std::vector<ClipDef>& clips) {
    for (int slot = 0; slot < kSpoutInputSlots; ++slot) {
        ClipDef def;
        def.name = "Spout Input " + std::to_string(slot + 1);
        def.body = "const int kSlot = " + std::to_string(slot + 1) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::SpoutSource;
        def.sceneIndex = slot;
        clips.push_back(std::move(def));
    }
}

void appendLiveClips(std::vector<ClipDef>& clips) {
    for (int slot = 0; slot < kLiveInputSlots; ++slot) {
        ClipDef def;
        def.name = "NDI Input " + std::to_string(slot + 1);
        def.body = "const int kSlot = " + std::to_string(slot + 1) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::NdiSource;
        def.sceneIndex = slot;
        clips.push_back(std::move(def));
    }
    for (int slot = 0; slot < kLiveInputSlots; ++slot) {
        ClipDef def;
        def.name = "Camera " + std::to_string(slot + 1);
        def.body = "const int kSlot = " + std::to_string(slot + 1) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::CameraSource;
        def.sceneIndex = slot;
        clips.push_back(std::move(def));
    }
    for (int slot = 0; slot < kLiveInputSlots; ++slot) {
        ClipDef def;
        def.name = "Plugin Source " + std::to_string(slot + 1);
        def.body = "const int kSlot = " + std::to_string(slot + 1) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::PluginSource;
        def.sceneIndex = slot;
        clips.push_back(std::move(def));
    }
    for (int slot = 0; slot < kLiveInputSlots; ++slot) {
        ClipDef def;
        def.name = "Stream Input " + std::to_string(slot + 1);
        def.body = "const int kSlot = " + std::to_string(slot + 1) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::StreamSource;
        def.sceneIndex = slot;
        clips.push_back(std::move(def));
    }
}

void appendRouteClips(std::vector<ClipDef>& clips) {
    const std::vector<routing::Source>& list = routing::clipSources();
    for (size_t i = 0; i < list.size(); ++i) {
        ClipDef def;
        def.name = routing::sourceName(list[i]);
        const int number = list[i].kind == routing::SourceKind::Layer ? list[i].index + 1 : list[i].kind == routing::SourceKind::Group ? list[i].index : 1;
        def.body = "const int kSlot = " + std::to_string(number) + ";\n" + kSpoutPlaceholder;
        def.kind = ClipKind::RouteSource;
        def.sceneIndex = static_cast<int>(i);
        clips.push_back(std::move(def));
    }
}

void appendLineUpClips(std::vector<ClipDef>& clips) {
    int slot = 0;
    for (const char* name : kLineUpClipNames) {
        ClipDef def;
        def.name = name;
        def.body = "const int kSlot = 1;\n" + std::string(kSpoutPlaceholder);
        def.kind = ClipKind::LineUpSource;
        def.sceneIndex = slot++;
        clips.push_back(std::move(def));
    }
}

void appendSceneClips(std::vector<ClipDef>& clips) {
    const std::vector<BuiltinSceneInfo>& builtin = builtinScenes();
    for (size_t i = 0; i < builtin.size(); ++i) {
        ClipDef def;
        def.name = builtin[i].name;
        def.is3d = true;
        def.kind = ClipKind::BuiltinScene;
        def.sceneIndex = static_cast<int>(i);
        clips.push_back(std::move(def));
    }

    appendModelClips(clips);
    appendPackClips(clips);
    appendMediaClips(clips);
    appendShaderClips(clips);
    appendGeneratorClips(clips);
    appendClipLists(clips);
}


bool fillShaderDef(ClipDef& def, const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto size = fs::file_size(file, ec);
    def.bytes = ec ? 0 : static_cast<unsigned long long>(size);
    const auto time = fs::last_write_time(file, ec);
    def.stamp = ec ? 0 : static_cast<long long>(time.time_since_epoch().count());
    def.body.clear();
    def.error.clear();
    def.shadertoy = false;
    def.plan.reset();
    if (def.bytes > kMaxShaderFileBytes) {
        def.error = "The shader file is larger than 256 KiB";
        return false;
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        def.error = "The shader file cannot be read";
        return false;
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    if (isMaterialShaderText(buffer.str())) {
        def.error = "This file is a 3D material shader. Pick it in the Clip Creator under Material, Custom GLSL, not in the clip library";
        return true;
    }
    const ShaderSource prepared = prepareShaderSource(buffer.str());
    if (!prepared.ok) {
        def.error = prepared.error;
        return false;
    }
    if (prepared.plan && prepared.plan->filter) {
        def.error = "This file is an image filter. It is in the effect list as ISF or filter effect, not in the clip library";
        return true;
    }
    if (prepared.plan && prepared.plan->transition) {
        def.error = "This file is a transition. It is in the transition list of the deck, not in the clip library";
        return true;
    }
    def.body = prepared.body;
    def.shadertoy = prepared.shadertoy;
    def.plan = prepared.plan;
    return false;
}

std::map<std::string, std::pair<long long, unsigned long long>>& filterFiles() {
    static std::map<std::string, std::pair<long long, unsigned long long>> files;
    return files;
}


std::atomic<bool>& generatorFlag() {
    static std::atomic<bool> enabled{true};
    return enabled;
}

void stampOf(const std::filesystem::path& file, long long& stamp, unsigned long long& bytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    bytes = ec ? 0 : static_cast<unsigned long long>(size);
    const auto time = std::filesystem::last_write_time(file, ec);
    stamp = ec ? 0 : static_cast<long long>(time.time_since_epoch().count());
}

int appendClipLists(std::vector<ClipDef>& clips) {
    std::set<std::string> taken;
    for (const ClipDef& clip : clips) {
        taken.insert(lowerCase(clip.name));
    }
    int added = 0;
    size_t lists = 0;
    for (const std::string& stem : gen::listStems(gen::folderPath(cliplist::kFolder), cliplist::kExtension)) {
        if (lists >= 256) {
            break;
        }
        cliplist::Doc doc;
        std::string error;
        if (!cliplist::load(stem, doc, error)) {
            continue;
        }
        const std::string name = cliplist::clipName(doc.mode, stem);
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = doc.mode == cliplist::Mode::Stack ? ClipKind::Stack : ClipKind::Sequence;
        const std::filesystem::path file = cliplist::pathOf(stem);
        def.path = utf8(file);
        stampOf(file, def.stamp, def.bytes);
        clips.push_back(std::move(def));
        ++lists;
        ++added;
    }
    return added;
}

int appendGeneratorClips(std::vector<ClipDef>& clips) {
    if (!generatorFlag().load()) {
        return 0;
    }
    std::set<std::string> taken;
    size_t texts = 0;
    size_t particleCount = 0;
    for (const ClipDef& clip : clips) {
        taken.insert(lowerCase(clip.name));
        if (clip.kind == ClipKind::TextFile) {
            ++texts;
        } else if (clip.kind == ClipKind::ParticleClip) {
            ++particleCount;
        }
    }
    int added = 0;
    for (const std::vector<particles::Preset>* list : {&particles::builtinPresets(), &particles::gpuPresets()}) {
        for (const particles::Preset& preset : *list) {
            const std::string name = particleClipName(preset.name);
            if (!taken.insert(lowerCase(name)).second) {
                continue;
            }
            ClipDef def;
            def.name = name;
            def.kind = ClipKind::ParticleClip;
            clips.push_back(std::move(def));
            ++particleCount;
            ++added;
        }
    }
    for (const std::string& stem : text::listTextDocs()) {
        if (texts >= kMaxTextClips) {
            logLine("More than " + std::to_string(kMaxTextClips) + " text files found, the rest is ignored");
            break;
        }
        const std::string name = textClipName(stem);
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = ClipKind::TextFile;
        const std::filesystem::path file = text::textDocPath(stem);
        def.path = utf8(file);
        stampOf(file, def.stamp, def.bytes);
        clips.push_back(std::move(def));
        ++texts;
        ++added;
    }
    for (const text::ReadyText& ready : text::readyTexts()) {
        const std::string name = textClipName(ready.name);
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = ClipKind::TextFile;
        clips.push_back(std::move(def));
        ++texts;
        ++added;
    }
    for (const std::string& stem : particles::listParticleDocs()) {
        if (particleCount >= kMaxParticleClips) {
            logLine("More than " + std::to_string(kMaxParticleClips) + " particle files found, the rest is ignored");
            break;
        }
        const std::string name = particleClipName(stem);
        if (!taken.insert(lowerCase(name)).second) {
            logLine("The particle file '" + stem + "' has the name of a built-in preset and is ignored");
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = ClipKind::ParticleClip;
        const std::filesystem::path file = particles::particleDocPath(stem);
        def.path = utf8(file);
        stampOf(file, def.stamp, def.bytes);
        clips.push_back(std::move(def));
        ++particleCount;
        ++added;
    }
    return added;
}

int appendShaderClips(std::vector<ClipDef>& clips) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = pathFromUtf8(shaderDirectory());
    fs::create_directories(directory, ec);
    std::vector<fs::path> files;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        if (isShaderFileName(utf8(it->path().filename()))) {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    std::set<std::string> taken;
    size_t count = 0;
    for (const ClipDef& clip : clips) {
        taken.insert(lowerCase(clip.name));
        if (clip.isShaderFile()) {
            ++count;
        }
    }
    int added = 0;
    for (const fs::path& file : files) {
        if (count >= kMaxShaderClips) {
            logLine("More than " + std::to_string(kMaxShaderClips) + " shader files found, the rest is ignored");
            break;
        }
        const std::string name = shaderClipName(utf8(file.stem()));
        if (!taken.insert(lowerCase(name)).second) {
            continue;
        }
        const std::string pathText = utf8(file);
        std::error_code statEc;
        const auto fileSize = fs::file_size(file, statEc);
        const auto fileTime = fs::last_write_time(file, statEc);
        const std::pair<long long, unsigned long long> stamp{static_cast<long long>(fileTime.time_since_epoch().count()), static_cast<unsigned long long>(fileSize)};
        const auto known = filterFiles().find(pathText);
        if (known != filterFiles().end() && known->second == stamp) {
            continue;
        }
        ClipDef def;
        def.name = name;
        def.kind = ClipKind::ShaderFile;
        def.path = pathText;
        if (fillShaderDef(def, file)) {
            filterFiles()[pathText] = stamp;
            continue;
        }
        filterFiles().erase(pathText);
        if (!def.error.empty()) {
            logLine("Shader file '" + def.name + "': " + def.error);
        }
        clips.push_back(std::move(def));
        ++count;
        ++added;
    }
    return added;
}

const char* kExampleShader = R"glsl(void main() {
    vec2 p = centered();
    float r = length(p);
    float bass = uAudio.x;
    float ring = sin(r * 10.0 - uTime * 2.0 - uBeat * 0.5) * 0.5 + 0.5;
    float glow = 0.04 / (abs(r - 0.6 - bass * 0.25) + 0.002);
    vec3 col = pal(r * 0.4 + uBeat * 0.05) * ring * (0.3 + bass);
    col += duo(0.7) * glow * (0.4 + uKick);
    fragColor = vec4(col, 1.0);
}
)glsl";

const char* kVertex = R"glsl(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

const char* kHeader = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform float uTime;
uniform float uBeat;
uniform float uBpm;
uniform vec2 uRes;
uniform vec3 uColorA;
uniform vec3 uColorB;
uniform float uRainbow;
uniform float uScale;
uniform vec4 uAudio;
uniform float uKick;
uniform sampler2D uAudioTex;
const float PI = 3.14159265;

float spec(float x) {
    return texture(uAudioTex, vec2(clamp(x, 0.0, 1.0), 0.25)).r;
}

float wave(float x) {
    return texture(uAudioTex, vec2(clamp(x, 0.0, 1.0), 0.75)).r * 2.0 - 1.0;
}

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; ++i) {
        s += vnoise(p) * a;
        p = p * 2.02 + 17.3;
        a *= 0.5;
    }
    return s;
}

vec2 h22(vec2 p) {
    return vec2(hash21(p), hash21(p + 17.3));
}

float ss(float a, float b, float x) {
    float d = b - a;
    d = abs(d) < 0.00001 ? 0.00001 : d;
    float t = clamp((x - a) / d, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

mat2 rot(float a) {
    float c = cos(a);
    float s = sin(a);
    return mat2(c, -s, s, c);
}

float sdBox(vec3 p, vec3 b) {
    vec3 q = abs(p) - b;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0);
}

vec3 rainbow(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.33, 0.67)));
}

vec3 duo(float t) {
    return mix(uColorA, uColorB, clamp(t, 0.0, 1.0));
}

vec3 pal(float t) {
    return uRainbow > 0.5 ? rainbow(t) : duo(0.5 + 0.5 * cos(6.28318 * t));
}

vec2 centered() {
    return (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0) * 2.0 / max(uScale, 0.05);
}
)glsl";

const char* kShadertoyUniforms = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform float uTime;
uniform float uBeat;
uniform float uBpm;
uniform vec2 uRes;
uniform vec3 uColorA;
uniform vec3 uColorB;
uniform float uRainbow;
uniform float uScale;
uniform vec4 uAudio;
uniform float uKick;
uniform sampler2D uAudioTex;
)glsl";

const char* kShadertoyLegacyDefines = R"glsl(#define iResolution vec3(uRes, 1.0)
#define iTime uTime
#define iTimeDelta 0.016667
#define iFrame int(uTime * 60.0)
#define iMouse vec4(0.0)
#define iDate vec4(2026.0, 1.0, 1.0, 0.0)
#define iSampleRate 44100.0
#define iChannel0 uAudioTex
)glsl";

const char* kShadertoyDateDefine = R"glsl(uniform vec4 uDate;
#undef iDate
#define iDate vec4(uDate.x, uDate.y - 1.0, uDate.zw)
)glsl";

const char* kShadertoyAdvancedDefines = R"glsl(#define iResolution vec3(uRes, 1.0)
#define iTime uTime
#define iTimeDelta uDelta
#define iFrame uFrame
#define iMouse vec4(0.0)
#define iDate vec4(uDate.x, uDate.y - 1.0, uDate.zw)
#define iSampleRate 44100.0
#define iChannel0 uChannel0
#define iChannel1 uChannel1
#define iChannel2 uChannel2
#define iChannel3 uChannel3
#define iChannelResolution uChannelRes
#define iChannelTime uChannelTime
)glsl";

const char* kChannelUniforms = R"glsl(uniform sampler2D uChannel0;
uniform sampler2D uChannel1;
uniform sampler2D uChannel2;
uniform sampler2D uChannel3;
uniform vec3 uChannelRes[4];
uniform float uChannelTime[4];
uniform int uFrame;
uniform float uDelta;
)glsl";

const char* kDateUniform = "uniform vec4 uDate;\n";

const char* kTransitionUniforms = R"glsl(uniform float uProgress;
uniform float uOpaque;
#define uFrom uChannel0
#define uTo uChannel1
vec4 colFrom(vec2 uv) {
    return texture(uChannel0, uv);
}
vec4 colTo(vec2 uv) {
    return texture(uChannel1, uv);
}
)glsl";

const char* kShadertoyMain = R"glsl(
void main() {
    vec4 shaderColor = vec4(0.0, 0.0, 0.0, 1.0);
    vec2 shaderCoord = ((vUv - 0.5) / max(uScale, 0.05) + 0.5) * uRes;
    mainImage(shaderColor, shaderCoord);
    fragColor = vec4(shaderColor.rgb, 1.0);
}
)glsl";

const char* kShadertoyPassMainHead = R"glsl(
void main() {
    vec4 shaderColor = vec4(0.0, 0.0, 0.0, 1.0);
    vec2 shaderCoord = ((vUv - 0.5) / max(uScale, 0.05) + 0.5) * uRes;
    mainImage(shaderColor, shaderCoord);
)glsl";

std::string shadertoyHeader(const std::string& body) {
    return std::string(kShadertoyUniforms) + kShadertoyLegacyDefines + (body.find("iDate") != std::string::npos ? kShadertoyDateDefine : "");
}

std::string paramUniforms(const ShaderPlan& plan) {
    std::string text;
    for (const ShaderParam& param : plan.params) {
        switch (param.kind) {
        case ShaderParamKind::Float:
            text += "uniform float " + param.name + ";\n";
            break;
        case ShaderParamKind::Int:
        case ShaderParamKind::List:
            text += "uniform int " + param.name + ";\n";
            break;
        case ShaderParamKind::Bool:
            text += "uniform bool " + param.name + ";\n";
            break;
        case ShaderParamKind::Point:
            text += "uniform vec2 " + param.name + ";\n";
            break;
        case ShaderParamKind::Color:
            text += "uniform vec4 " + param.name + ";\n";
            break;
        }
    }
    return text;
}

std::string advancedHeader(const ShaderPlan& plan, bool shadertoy) {
    std::string text;
    if (shadertoy) {
        text = std::string(kShadertoyUniforms) + kChannelUniforms + kDateUniform + kShadertoyAdvancedDefines;
    } else if (plan.plain) {
        text = std::string(kShadertoyUniforms) + kChannelUniforms + kDateUniform;
    } else {
        text = std::string(kHeader) + kChannelUniforms;
    }
    if (plan.filter) {
        text += "uniform sampler2D uPicture;\nuniform float uMix;\n";
        text += effectBlendGlsl();
    }
    if (plan.transition) {
        text += kTransitionUniforms;
    }
    return text + paramUniforms(plan);
}

std::string passTail(const ShaderPlan& plan, bool imagePass, bool shadertoy) {
    if (!imagePass) {
        return shadertoy ? "    fragColor = shaderColor;\n}\n" : std::string();
    }
    if (plan.transition && !shadertoy) {
        return "\n#undef main\nvoid main() {\n    nyrexUserMain();\n    fragColor = vec4(fragColor.rgb, uOpaque > 0.5 ? 1.0 : clamp(fragColor.a, 0.0, 1.0));\n}\n";
    }
    if (plan.filter) {
        const std::string source = shadertoy ? "shaderColor" : "fragColor";
        const std::string blended = std::string("    vec4 nyrexFxBase = texture(uPicture, vUv);\n    vec4 nyrexFxOut = ") + source + ";\n    if (uFxBlend != 0) {\n        nyrexFxOut.rgb = clamp(nyrexFxBlend(nyrexFxBase.rgb, nyrexFxOut.rgb, uFxBlend), 0.0, 1.0);\n    }\n    fragColor = uMix >= 0.999 ? nyrexFxOut : mix(nyrexFxBase, nyrexFxOut, clamp(uMix, 0.0, 1.0));\n";
        if (shadertoy) {
            return blended + "}\n";
        }
        return "\n#undef main\nvoid main() {\n    nyrexUserMain();\n" + blended + "}\n";
    }
    if (shadertoy) {
        if (plan.transition) {
            return "    fragColor = vec4(shaderColor.rgb, uOpaque > 0.5 ? 1.0 : clamp(shaderColor.a, 0.0, 1.0));\n}\n";
        }
        if (!plan.alpha) {
            return "    fragColor = vec4(shaderColor.rgb, 1.0);\n}\n";
        }
        return std::string("    float alphaValue = clamp(shaderColor.a, 0.0, 1.0);\n    fragColor = ") + (plan.premultiplied ? "vec4(shaderColor.rgb, alphaValue);" : "vec4(shaderColor.rgb * alphaValue, alphaValue);") + "\n}\n";
    }
    if (!plan.alpha) {
        return std::string();
    }
    return std::string("\n#undef main\nvoid main() {\n    nyrexUserMain();\n    float alphaValue = clamp(fragColor.a, 0.0, 1.0);\n    fragColor = ") + (plan.premultiplied ? "vec4(fragColor.rgb, alphaValue);" : "vec4(fragColor.rgb * alphaValue, alphaValue);") + "\n}\n";
}

std::vector<ClipDef> buildLibrary() {
    std::vector<ClipDef> clips;

    clips.push_back({"Plasma", R"glsl(
void main() {
    vec2 p = centered() * 1.6;
    float t = uTime * 0.6;
    float v = sin(p.x * 2.0 + t) + sin(p.y * 3.0 - t * 1.3) + sin((p.x + p.y) * 2.0 + t * 0.7) + sin(length(p) * 3.0 - t * 1.5);
    fragColor = vec4(pal(v * 0.25 + uBeat * 0.04), 1.0);
}
)glsl", false});

    clips.push_back({"Tunnel", R"glsl(
void main() {
    vec2 p = centered();
    float r = max(length(p), 0.001);
    float a = atan(p.y, p.x);
    float z = 0.6 / r + uBeat * 0.5;
    float u = a / PI * 3.0;
    float c = abs(fract(u) - 0.5) * 2.0;
    float d = abs(fract(z) - 0.5) * 2.0;
    float g = ss(0.82, 1.0, max(c, d));
    vec3 col = duo(0.5 + 0.5 * sin(z * 1.5 + uTime)) * g * clamp(r * 1.8, 0.0, 1.0);
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Grid Pulse", R"glsl(
void main() {
    vec2 p = centered() * 4.0;
    vec2 g = abs(fract(p) - 0.5);
    float line = ss(0.44, 0.5, max(g.x, g.y));
    float pulse = exp(-fract(uBeat) * 4.0);
    float ring = ss(0.12, 0.0, abs(length(p) - fract(uBeat * 0.5) * 10.0));
    vec3 col = duo(0.15) * line * (0.35 + pulse) + duo(0.9) * ring;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Kaleido", R"glsl(
void main() {
    vec2 p = centered();
    float a = atan(p.y, p.x);
    float r = length(p);
    float seg = PI / 6.0;
    a = abs(mod(a, seg * 2.0) - seg);
    vec2 q = vec2(cos(a), sin(a)) * r;
    float v = sin(q.x * 14.0 + uTime * 2.0) * sin(q.y * 14.0 - uTime * 1.5);
    vec3 col = pal(v * 0.3 + r * 0.8 + uBeat * 0.05) * ss(1.6, 0.1, r);
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Bars", R"glsl(
void main() {
    float bars = step(0.5, fract(vUv.y * 12.0 + uBeat * 0.25));
    float wob = clamp(spec(vUv.x * 0.75) * 1.5, 0.0, 1.0);
    vec3 col = duo(vUv.x) * bars * (0.25 + 0.75 * wob);
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Noise Flow", R"glsl(
void main() {
    vec2 p = centered() * 1.5;
    float n = vnoise(p + vec2(uTime * 0.3, 0.0));
    n += 0.5 * vnoise(p * 2.0 - vec2(0.0, uTime * 0.4));
    n += 0.25 * vnoise(p * 4.0 + vec2(uTime * 0.2));
    n /= 1.75;
    vec3 col = duo(ss(0.3, 0.8, n)) * ss(0.25, 0.9, n);
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({kStrobeName, strobeClipText(), false});
    clips.back().plan = prepareShaderSource(strobeClipText()).plan;

    clips.push_back({"Pulse", R"glsl(
void main() {
    vec2 p = centered();
    float r = length(p);
    float rad = 0.2 + 0.3 * exp(-fract(uBeat) * 3.0);
    float disc = ss(rad, rad - 0.02, r);
    float ring = ss(0.015, 0.0, abs(r - rad - 0.1));
    vec3 col = pal(uBeat * 0.1) * disc + duo(1.0) * ring;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Cube Field 3D", R"glsl(
float cubeHash(vec3 id) {
    return hash21(id.xy * 1.37 + vec2(id.z * 7.13, id.z * 3.71));
}

float mapScene(vec3 p) {
    vec3 q = p;
    q.z += uTime * 3.0;
    vec3 id = floor((q + 2.0) / 4.0);
    q = mod(q + 2.0, 4.0) - 2.0;
    float h = cubeHash(id);
    q.xy = rot(h * 6.2831 + uTime * (h - 0.5)) * q.xy;
    q.yz = rot(h * 3.0 + uTime * 0.7) * q.yz;
    float s = 0.2 + 0.4 * h + 0.12 * exp(-fract(uBeat) * 4.0) * step(0.5, h);
    return sdBox(q, vec3(s));
}

void main() {
    vec2 p = centered();
    vec3 ro = vec3(2.0 + 0.6 * sin(uTime * 0.5), 2.0 + 0.6 * cos(uTime * 0.37), 0.0);
    vec3 rd = normalize(vec3(p, 1.6));
    rd.xy = rot(0.2 * sin(uTime * 0.3)) * rd.xy;
    float d = 0.0;
    bool hit = false;
    vec3 pos = ro;
    for (int i = 0; i < 56; ++i) {
        pos = ro + rd * d;
        float m = mapScene(pos);
        if (m < 0.003) {
            hit = true;
            break;
        }
        d += m * 0.85;
        if (d > 36.0) break;
    }
    vec3 col = duo(0.0) * 0.015;
    if (hit) {
        vec2 e = vec2(0.004, 0.0);
        vec3 n = normalize(vec3(
            mapScene(pos + e.xyy) - mapScene(pos - e.xyy),
            mapScene(pos + e.yxy) - mapScene(pos - e.yxy),
            mapScene(pos + e.yyx) - mapScene(pos - e.yyx)));
        float h = cubeHash(floor((pos + vec3(0.0, 0.0, uTime * 3.0) + 2.0) / 4.0));
        vec3 base = pal(h + pos.z * 0.01);
        float diff = 0.25 + 0.75 * max(dot(n, normalize(vec3(0.4, 0.8, -0.5))), 0.0);
        float rim = pow(1.0 - max(dot(n, -rd), 0.0), 3.0);
        col = (base * diff + duo(0.85) * rim * 0.8) * exp(-d * 0.07);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Torus 3D", R"glsl(
float sdTorus(vec3 p, vec2 t) {
    vec2 q = vec2(length(p.xz) - t.x, p.y);
    return length(q) - t.y;
}

float mapScene(vec3 p) {
    float pulse = 1.0 + 0.08 * exp(-fract(uBeat) * 4.0);
    vec3 a = p;
    a.xz = rot(uTime * 0.6) * a.xz;
    a.xy = rot(uTime * 0.4) * a.xy;
    vec3 b = p;
    b.yz = rot(uTime * 0.5 + 1.0) * b.yz;
    b.xy = rot(-uTime * 0.7) * b.xy;
    vec3 c = p;
    c.xz = rot(-uTime * 0.3 + 2.0) * c.xz;
    c.yz = rot(uTime * 0.8) * c.yz;
    float d = sdTorus(a, vec2(1.3 * pulse, 0.12));
    d = min(d, sdTorus(b, vec2(0.95 * pulse, 0.1)));
    d = min(d, sdTorus(c, vec2(0.6 * pulse, 0.09)));
    return min(d, length(p) - 0.2 * pulse);
}

void main() {
    vec2 p = centered();
    vec3 ro = vec3(0.0, 0.0, -4.2);
    vec3 rd = normalize(vec3(p, 1.8));
    float d = 0.0;
    float minD = 10.0;
    bool hit = false;
    vec3 pos = ro;
    for (int i = 0; i < 64; ++i) {
        pos = ro + rd * d;
        float m = mapScene(pos);
        minD = min(minD, m);
        if (m < 0.002) {
            hit = true;
            break;
        }
        d += m;
        if (d > 12.0) break;
    }
    vec3 col = duo(0.0) * 0.02 + duo(0.7) * exp(-minD * 6.0) * 0.35;
    if (hit) {
        vec2 e = vec2(0.003, 0.0);
        vec3 n = normalize(vec3(
            mapScene(pos + e.xyy) - mapScene(pos - e.xyy),
            mapScene(pos + e.yxy) - mapScene(pos - e.yxy),
            mapScene(pos + e.yyx) - mapScene(pos - e.yyx)));
        vec3 l = normalize(vec3(0.5, 0.7, -0.6));
        float diff = 0.2 + 0.8 * max(dot(n, l), 0.0);
        float spec = pow(max(dot(reflect(-l, n), -rd), 0.0), 24.0);
        float rim = pow(1.0 - max(dot(n, -rd), 0.0), 3.0);
        vec3 base = pal(length(pos) * 0.5 + uTime * 0.1);
        col = base * diff + vec3(spec) * 0.8 + duo(0.9) * rim * 0.7;
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Sphere Grid 3D", R"glsl(
float mapScene(vec3 p) {
    const float cell = 1.2;
    vec2 id = floor(p.xz / cell + 0.5);
    vec3 q = vec3(p.x - id.x * cell, p.y, p.z - id.y * cell);
    float w = sin(id.x * 0.55 + uTime * 1.4) * cos(id.y * 0.5 + uTime * 1.1);
    float kick = exp(-fract(uBeat) * 3.0) * hash21(id) * 0.5;
    float h = w * 0.7 + kick;
    float r = 0.28 + 0.1 * (0.5 + 0.5 * sin(id.x + id.y + uTime));
    return length(q - vec3(0.0, h, 0.0)) - r;
}

void main() {
    vec2 p = centered();
    vec3 ro = vec3(sin(uTime * 0.15) * 2.0, 2.0, uTime * 1.5);
    vec3 fwd = normalize(vec3(0.0, -0.45, 1.0));
    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), fwd));
    vec3 up = cross(fwd, right);
    vec3 rd = normalize(p.x * right + p.y * up + 1.6 * fwd);
    float d = 0.0;
    bool hit = false;
    vec3 pos = ro;
    for (int i = 0; i < 64; ++i) {
        pos = ro + rd * d;
        float m = mapScene(pos);
        if (m < 0.003) {
            hit = true;
            break;
        }
        d += m * 0.7;
        if (d > 40.0) break;
    }
    vec3 col = duo(0.0) * 0.03 + duo(0.5) * exp(-abs(rd.y) * 6.0) * 0.12;
    if (hit) {
        vec2 e = vec2(0.004, 0.0);
        vec3 n = normalize(vec3(
            mapScene(pos + e.xyy) - mapScene(pos - e.xyy),
            mapScene(pos + e.yxy) - mapScene(pos - e.yxy),
            mapScene(pos + e.yyx) - mapScene(pos - e.yyx)));
        float diff = 0.3 + 0.7 * max(dot(n, normalize(vec3(0.3, 0.9, -0.4))), 0.0);
        vec3 base = pal(pos.y * 0.5 + pos.z * 0.02 + uBeat * 0.02);
        float rim = pow(1.0 - max(dot(n, -rd), 0.0), 2.5);
        col = (base * diff + duo(0.9) * rim * 0.5) * exp(-d * 0.055);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Synthwave", R"glsl(
void main() {
    vec2 p = centered();
    float beat = exp(-fract(uBeat) * 3.0);
    vec3 col = vec3(0.0);
    if (p.y >= 0.0) {
        col = mix(duo(0.0) * 0.55, vec3(0.015, 0.0, 0.05), ss(0.0, 0.85, p.y));
        float sd = length(vec2(p.x, p.y - 0.42)) - 0.46;
        float stripes = step(0.5, fract(p.y * 11.0));
        float cutMask = mix(stripes, 1.0, ss(0.18, 0.42, p.y));
        vec3 sunCol = mix(duo(0.0), vec3(1.0, 0.95, 0.7), ss(0.0, 0.9, p.y));
        col = mix(col, sunCol, ss(0.012, -0.012, sd) * cutMask);
        float mh = 0.06 + 0.16 * vnoise(vec2(p.x * 2.2 + 3.0, 1.0)) + 0.09 * vnoise(vec2(p.x * 6.0, 4.0));
        col = mix(col, vec3(0.008, 0.0, 0.025), ss(0.004, -0.004, p.y - mh));
        col += duo(1.0) * ss(0.014, 0.0, abs(p.y - mh)) * 0.7;
    } else {
        float d = -p.y;
        float z = 0.55 / d;
        float zz = z + uTime * 1.2;
        vec2 g = abs(fract(vec2(p.x * z * 0.6, zz * 0.6)) - 0.5);
        float w = min(0.03 + 0.012 * z, 0.2);
        float line = max(ss(0.5 - w, 0.5, g.x), ss(0.5 - w, 0.5, g.y));
        float fog = ss(0.0, 0.45, d);
        col = vec3(0.02, 0.0, 0.06) * fog + duo(1.0) * line * (0.8 + 1.2 * beat) * fog + duo(0.0) * 0.5 * exp(-d * 9.0);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Starfield", R"glsl(
void main() {
    vec2 p = centered();
    vec3 col = duo(0.0) * 0.015;
    float kick = exp(-fract(uBeat) * 3.0);
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        float z = fract(fi / 5.0 + uTime * 0.12);
        float scale = mix(22.0, 2.5, z);
        vec2 q = p * scale + vec2(fi * 17.3, fi * 9.1);
        vec2 id = floor(q);
        vec2 f = fract(q) - 0.5;
        float h = hash21(id);
        vec2 off = (vec2(h, fract(h * 37.7)) - 0.5) * 0.6;
        float d = length(f - off);
        float size = mix(0.04, 0.14, z) * (0.5 + h);
        float star = ss(size, 0.0, d) * step(0.5, h);
        float fade = ss(0.0, 0.15, z) * ss(1.0, 0.8, z);
        col += pal(h * 2.0 + fi * 0.13) * star * fade * (1.0 + kick);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Laser Fan", R"glsl(
void main() {
    vec2 p = centered();
    vec2 v = p - vec2(0.0, -1.05);
    float kick = exp(-fract(uBeat) * 2.0);
    float spread = 1.3 + 0.5 * sin(uTime * 0.6);
    vec3 col = duo(0.3) * 0.06 * exp(-length(v) * 0.8);
    for (int i = 0; i < 14; ++i) {
        float fi = float(i);
        float f = fi / 13.0 - 0.5;
        float ang = 1.5708 + f * spread + 0.25 * sin(uTime * 0.9 + fi * 0.7) * (0.4 + 0.6 * kick);
        vec2 dir = vec2(cos(ang), sin(ang));
        float along = dot(v, dir);
        float perp = abs(v.x * dir.y - v.y * dir.x);
        float fwd = ss(-0.05, 0.2, along);
        float core = ss(0.01, 0.0, perp);
        float halo = 0.004 / (perp + 0.004);
        float flick = 0.7 + 0.3 * sin(uTime * 7.0 + fi * 1.9);
        col += pal(fi * 0.07 + uBeat * 0.01) * (core + halo * halo * 0.6) * fwd * flick * exp(-along * 0.25);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Equalizer", R"glsl(
void main() {
    vec2 uv = vUv;
    float bars = 32.0;
    float bi = floor(uv.x * bars);
    float fx = fract(uv.x * bars);
    float h = clamp(0.04 + 1.1 * spec(pow((bi + 0.5) / bars, 1.3) * 0.9), 0.02, 0.95);
    float base = 0.3;
    bool up = uv.y >= base;
    float y = (up ? uv.y - base : base - uv.y) / 0.7;
    float segs = 24.0;
    float seg = floor(y * segs);
    float sf = fract(y * segs);
    float lit = step((seg + 0.5) / segs, h);
    float mask = ss(0.0, 0.1, fx) * ss(1.0, 0.9, fx) * ss(0.0, 0.12, sf) * ss(1.0, 0.85, sf);
    float peak = step(h, (seg + 1.5) / segs) * lit;
    vec3 c = mix(duo(clamp(y / 0.95, 0.0, 1.0)), vec3(1.0), peak * 0.7);
    float fade = up ? 1.0 : 0.25 * clamp(1.0 - y / 0.43, 0.0, 1.0);
    fragColor = vec4(c * lit * mask * fade + duo(0.0) * 0.02, 1.0);
}
)glsl", false});

    clips.push_back({"Julia", R"glsl(
void main() {
    vec2 z = centered() * 0.9;
    float a = uTime * 0.25 + uBeat * 0.02;
    vec2 c = 0.7885 * vec2(cos(a), sin(a));
    float it = 0.0;
    for (int i = 0; i < 72; ++i) {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        if (dot(z, z) > 16.0) break;
        it += 1.0;
    }
    vec3 col = vec3(0.01);
    if (it < 71.0) {
        float sm = it - log2(max(log2(dot(z, z)), 0.0001)) + 4.0;
        col = pal(sm * 0.05 + 0.1 + uBeat * 0.02) * ss(0.0, 6.0, it);
    }
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    appendExtraClips(clips);
    appendFootageClips(clips);
    appendCrazyClipsA(clips);
    appendCrazyClipsB(clips);
    appendCrazyClipsC(clips);
    appendCrazyClipsD(clips);
    appendCrazyClipsE(clips);
    appendCrazyClipsF(clips);
    appendCrazyClipsG(clips);
    appendCrazyClipsH(clips);
    appendRound3Clips(clips);
    appendRound4Clips(clips);
    appendSpoutClips(clips);
    appendLiveClips(clips);
    appendRouteClips(clips);
    appendLineUpClips(clips);
    appendSceneClips(clips);
    return clips;
}

}

std::string modelDirectory() {
    return (std::filesystem::path(userDataDir()) / "models").string();
}

std::string texturesDirectory() {
    return (std::filesystem::path(userDataDir()) / "textures").string();
}

std::string clipsDirectory() {
    return (std::filesystem::path(userDataDir()) / "clips").string();
}

std::string mediaDirectory() {
    return (std::filesystem::path(userDataDir()) / "media").string();
}

std::string shaderDirectory() {
    return (std::filesystem::path(userDataDir()) / "shaders").string();
}

std::string packClipName(const std::string& stem) {
    return "Scene: " + stem;
}

std::string imageClipName(const std::string& stem) {
    return "Image: " + stem;
}

std::string videoClipName(const std::string& stem) {
    return "Video: " + stem;
}

std::string audioClipName(const std::string& stem) {
    return "Audio: " + stem;
}

std::vector<AssetFile> listMediaAssets() {
    std::vector<AssetFile> files = listFiles(mediaDirectory(), {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".gif", ".tif", ".tiff", ".mp4", ".mov", ".m4v", ".mkv", ".avi", ".webm", ".wav", ".mp3", ".flac", ".ogg", ".opus", ".m4a", ".aac"});
    return files;
}

std::vector<AssetFile> listModelAssets() {
    return listFiles(modelDirectory(), {".glb", ".gltf"});
}

std::vector<AssetFile> listTextureAssets() {
    return listFiles(texturesDirectory(), {".png", ".jpg", ".jpeg"});
}

std::vector<AssetFile> listPackAssets() {
    return listFiles(clipsDirectory(), {".nyxclip"});
}

namespace {

std::vector<ClipDef>& mutableLibrary() {
    static std::vector<ClipDef> library = buildLibrary();
    return library;
}

}

const std::vector<ClipDef>& clipLibrary() {
    return mutableLibrary();
}

int rescanLibrary() {
    const LibraryHold hold(libraryGate());
    return appendModelClips(mutableLibrary()) + appendPackClips(mutableLibrary()) + appendMediaClips(mutableLibrary()) + appendShaderClips(mutableLibrary()) + appendGeneratorClips(mutableLibrary()) + appendClipLists(mutableLibrary());
}

ShaderScan refreshShaderClips() {
    namespace fs = std::filesystem;
    ShaderScan scan;
    const LibraryHold hold(libraryGate());
    std::vector<ClipDef>& library = mutableLibrary();
    for (size_t i = 0; i < library.size(); ++i) {
        ClipDef& def = library[i];
        if (!def.isShaderFile()) {
            continue;
        }
        const fs::path file = pathFromUtf8(def.path);
        std::error_code ec;
        const auto size = fs::file_size(file, ec);
        if (ec) {
            if (def.error != "The shader file is gone") {
                def.error = "The shader file is gone";
                def.body.clear();
                scan.changed.push_back(i);
            }
            continue;
        }
        const auto time = fs::last_write_time(file, ec);
        const long long stamp = ec ? 0 : static_cast<long long>(time.time_since_epoch().count());
        if (stamp == def.stamp && static_cast<unsigned long long>(size) == def.bytes) {
            continue;
        }
        fillShaderDef(def, file);
        scan.changed.push_back(i);
    }
    scan.added = appendShaderClips(library);
    return scan;
}

std::string textClipName(const std::string& stem) {
    return "Text: " + stem;
}

std::string particleClipName(const std::string& stem) {
    return "Particles: " + stem;
}

std::string generatorStem(const ClipDef& clip) {
    const std::string prefix = clip.kind == ClipKind::TextFile ? "Text: " : "Particles: ";
    if (clip.name.compare(0, prefix.size(), prefix) == 0) {
        return clip.name.substr(prefix.size());
    }
    return clip.name;
}

void setGeneratorClipsEnabled(bool enabled) {
    generatorFlag().store(enabled);
}

bool generatorClipsEnabled() {
    return generatorFlag().load();
}

ShaderScan refreshGeneratorClips() {
    ShaderScan scan;
    const LibraryHold hold(libraryGate());
    std::vector<ClipDef>& library = mutableLibrary();
    for (size_t i = 0; i < library.size(); ++i) {
        ClipDef& def = library[i];
        std::error_code ec;
        const bool ready = def.kind == ClipKind::TextFile && text::readyText(generatorStem(def)) != nullptr;
        if (ready && def.path.empty()) {
            const std::filesystem::path own = text::textDocPath(generatorStem(def));
            def.path = std::filesystem::exists(own, ec) ? utf8(own) : std::string();
        }
        if ((!def.isGenerator() && !def.isClipList()) || def.path.empty()) {
            continue;
        }
        const std::filesystem::path file = pathFromUtf8(def.path);
        if (ready && !std::filesystem::exists(file, ec)) {
            def.path.clear();
            def.stamp = 0;
            def.bytes = 0;
            def.error.clear();
            scan.changed.push_back(i);
            continue;
        }
        if (!std::filesystem::exists(file, ec)) {
            if (def.error != "The file is gone") {
                def.error = "The file is gone";
                scan.changed.push_back(i);
            }
            continue;
        }
        long long stamp = 0;
        unsigned long long bytes = 0;
        stampOf(file, stamp, bytes);
        if (stamp == def.stamp && bytes == def.bytes && def.error.empty()) {
            continue;
        }
        def.stamp = stamp;
        def.bytes = bytes;
        def.error.clear();
        scan.changed.push_back(i);
    }
    scan.added = appendGeneratorClips(library) + appendClipLists(library);
    return scan;
}

std::string createExampleShader() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = pathFromUtf8(shaderDirectory());
    fs::create_directories(directory, ec);
    fs::path target = directory / "example.glsl";
    for (int i = 2; fs::exists(target, ec) && i < 1000; ++i) {
        target = directory / pathFromUtf8("example (" + std::to_string(i) + ").glsl");
    }
    if (fs::exists(target, ec)) {
        return std::string();
    }
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) {
        return std::string();
    }
    out << kExampleShader;
    out.close();
    if (!out) {
        return std::string();
    }
    return utf8(target.filename());
}

bool isFileClipName(const std::string& name) {
    return (name.compare(0, 7, "Image: ") == 0 || name.compare(0, 7, "Video: ") == 0 || name.compare(0, 7, "Audio: ") == 0) && name.size() > 7 && name.size() <= kMaxClipNameBytes;
}

size_t missingClipCount() {
    size_t count = 0;
    for (const ClipDef& clip : clipLibrary()) {
        if (clip.missing) {
            ++count;
        }
    }
    return count;
}

int clipIndexOrMissing(const std::string& name) {
    const int index = clipIndexByName(name);
    if (index >= 0 || !isFileClipName(name)) {
        return index;
    }
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7f) {
            return -1;
        }
    }
    if (missingClipCount() >= kMaxMissingClips) {
        return -1;
    }
    ClipDef def;
    def.name = name;
    def.missing = true;
    if (name.compare(0, 7, "Video: ") == 0) {
        def.kind = ClipKind::VideoFile;
    } else if (name.compare(0, 7, "Audio: ") == 0) {
        def.kind = ClipKind::AudioFile;
        def.body = kSilentPicture;
    } else {
        def.kind = ClipKind::ImageFile;
    }
    const LibraryHold hold(libraryGate());
    std::vector<ClipDef>& library = mutableLibrary();
    library.push_back(std::move(def));
    return static_cast<int>(library.size() - 1);
}

std::vector<MediaFileRef> mediaFileRefs() {
    std::vector<MediaFileRef> out;
    const std::vector<ClipDef>& library = clipLibrary();
    for (size_t i = 0; i < library.size(); ++i) {
        const ClipDef& clip = library[i];
        if ((clip.kind == ClipKind::ImageFile || clip.kind == ClipKind::VideoFile || clip.kind == ClipKind::AudioFile) && !clip.path.empty()) {
            out.push_back({i, clip.path, clip.missing ? 0 : clip.stamp, clip.bytes});
        }
    }
    return out;
}

MediaPresence readMediaPresence(const MediaFileRef& ref) {
    MediaPresence presence{ref.index, readMediaFileState(ref.path)};
    const bool same = ref.stamp == presence.state.stamp && ref.bytes == presence.state.bytes;
    presence.state.complete = presence.state.present && (same || mediaFileComplete(ref.path, presence.state));
    return presence;
}

MediaPresenceResult applyMediaPresence(const std::vector<MediaPresence>& present) {
    const LibraryHold hold(libraryGate());
    std::vector<ClipDef>& library = mutableLibrary();
    MediaPresenceResult result;
    for (const MediaPresence& item : present) {
        if (item.index >= library.size()) {
            continue;
        }
        ClipDef& clip = library[item.index];
        if (clip.path.empty()) {
            continue;
        }
        const MediaFileState& state = item.state;
        if (!state.present) {
            clip.nextStamp = 0;
            clip.nextBytes = 0;
            if (!clip.missing) {
                clip.missing = true;
                ++result.changed;
            }
            continue;
        }
        if (!clip.missing && clip.stamp == 0) {
            clip.stamp = state.stamp;
            clip.bytes = state.bytes;
            continue;
        }
        if (!clip.missing && clip.stamp == state.stamp && clip.bytes == state.bytes) {
            clip.nextStamp = 0;
            clip.nextBytes = 0;
            continue;
        }
        if (clip.nextStamp != state.stamp || clip.nextBytes != state.bytes) {
            clip.nextStamp = state.stamp;
            clip.nextBytes = state.bytes;
            clip.nextSeen = 0;
            result.waiting = true;
            continue;
        }
        if (++clip.nextSeen < (state.complete ? 1 : kUnfinishedFileChecks)) {
            result.waiting = true;
            continue;
        }
        clip.missing = false;
        clip.stamp = state.stamp;
        clip.bytes = state.bytes;
        clip.nextStamp = 0;
        clip.nextBytes = 0;
        resolvedStore().push_back(item.index);
        ++result.changed;
    }
    return result;
}

std::vector<size_t> takeResolvedClips() {
    std::vector<size_t> out;
    out.swap(resolvedStore());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void setExternalMediaFiles(std::vector<std::string> files) {
    if (files.size() > kMaxExternalFiles) {
        files.resize(kMaxExternalFiles);
    }
    std::lock_guard<std::mutex> lock(externalMutex());
    externalStore() = std::move(files);
}

std::vector<std::string> externalMediaFiles() {
    std::lock_guard<std::mutex> lock(externalMutex());
    return externalStore();
}

int clipIndexByName(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::vector<ClipDef>& library = clipLibrary();
    for (size_t i = 0; i < library.size(); ++i) {
        std::string candidate = library[i].name;
        std::transform(candidate.begin(), candidate.end(), candidate.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (candidate == lower) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const std::string& clipVertexSource() {
    static const std::string source = kVertex;
    return source;
}

std::string planPassFragmentSource(const ShaderPlan& plan, bool shadertoy, int pass) {
    const ShaderPassSource& source = plan.passes[static_cast<size_t>(std::clamp(pass, 0, static_cast<int>(plan.passes.size()) - 1))];
    std::string text = advancedHeader(plan, shadertoy);
    if (!plan.common.empty()) {
        text += "#line " + std::to_string(plan.commonLine) + "\n" + plan.common + "\n";
    }
    const bool alphaMain = source.image && (plan.alpha || plan.filter || plan.transition) && !shadertoy;
    if (alphaMain) {
        text += "#define main nyrexUserMain\n";
    }
    text += "#line " + std::to_string(source.firstLine) + "\n" + source.code + "\n";
    if (shadertoy) {
        text += kShadertoyPassMainHead;
    }
    text += passTail(plan, source.image, shadertoy);
    return text;
}

std::string clipPassFragmentSource(const ClipDef& clip, int pass) {
    if (!clip.plan || clip.plan->passes.empty()) {
        return clipFragmentSource(clip);
    }
    return planPassFragmentSource(*clip.plan, clip.shadertoy, pass);
}

std::string clipFragmentSource(const ClipDef& clip) {
    if (clip.plan && !clip.plan->passes.empty()) {
        return clipPassFragmentSource(clip, static_cast<int>(clip.plan->passes.size()) - 1);
    }
    if (clip.shadertoy) {
        return shadertoyHeader(clip.body) + "#line 1\n" + clip.body + "\n" + kShadertoyMain;
    }
    if (clip.isShaderFile()) {
        return std::string(kHeader) + "#line 1\n" + clip.body;
    }
    return std::string(kHeader) + clip.body;
}

}
