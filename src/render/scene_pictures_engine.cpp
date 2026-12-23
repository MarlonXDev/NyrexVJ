#include "render/engine.hpp"

#include "core/log.hpp"
#include "render/generators.hpp"
#include "render/scene_shaders.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace nvj {

namespace {

constexpr int kPictureMaxWidth = 1920;
constexpr int kPictureMaxHeight = 1080;
constexpr size_t kPictureMaxTargets = 12;
constexpr unsigned long long kPictureHoldFrames = 180;
constexpr int kPictureInstanceBase = 1 << 22;
constexpr int kPreviewInstance = kLayerCount * 2;
constexpr unsigned long long kMissingClipFrames = 120;
constexpr size_t kKnownClips = 256;
constexpr int kTestWidth = 256;
constexpr int kTestHeight = 144;

const char* const kCopyFragment = R"glsl(#version 330 core
uniform sampler2D uPicture;
uniform int uLinear;
uniform vec2 uSize;
out vec4 fragColor;
void main() {
    vec4 c = texture(uPicture, gl_FragCoord.xy / uSize);
    if (uLinear != 0 && c.a > 1e-4) {
        c.rgb = pow(max(c.rgb / c.a, vec3(0.0)), vec3(1.0 / 2.2)) * c.a;
    }
    fragColor = vec4(clamp(c.rgb, 0.0, 1.0), 1.0);
}
)glsl";

const char* const kTestFragment = R"glsl(#version 330 core
uniform vec2 uSize;
out vec4 fragColor;
void main() {
    vec2 at = gl_FragCoord.xy / uSize;
    vec2 cell = floor(vec2(at.x * 8.0, at.y * 4.5));
    float bar = floor(at.x * 6.0);
    vec3 color = vec3(mod(bar, 2.0), mod(floor(bar * 0.5), 2.0), step(3.0, bar)) * 0.75 + 0.1;
    color = at.y > 0.3 ? color : vec3(floor(at.x * 8.0) / 7.0);
    color *= mod(cell.x + cell.y, 2.0) > 0.5 ? 1.0 : 0.82;
    vec2 edge = min(gl_FragCoord.xy, uSize - gl_FragCoord.xy);
    vec2 arrow = (at - vec2(0.5, 0.62)) * vec2(uSize.x / uSize.y, 1.0);
    bool head = arrow.y > 0.0 && arrow.y < 0.2 && abs(arrow.x) < 0.2 - arrow.y;
    bool stem = arrow.y <= 0.0 && arrow.y > -0.2 && abs(arrow.x) < 0.06;
    fragColor = vec4(head || stem || min(edge.x, edge.y) < 3.0 ? vec3(1.0) : color, 1.0);
}
)glsl";

int pictureClipIndex(const std::string& name, unsigned long long frame) {
    struct Found {
        int index = -1;
        std::string name;
        size_t librarySize = 0;
        unsigned long long frame = 0;
    };
    static std::map<std::string, Found> known;
    const std::vector<ClipDef>& library = clipLibrary();
    const auto place = known.find(name);
    if (place != known.end()) {
        const Found& found = place->second;
        const bool there = found.index >= 0 && found.index < static_cast<int>(library.size()) && library[static_cast<size_t>(found.index)].name == found.name;
        const bool stillMissing = found.index < 0 && found.librarySize == library.size() && frame < found.frame + kMissingClipFrames;
        if (there || stillMissing) {
            return found.index;
        }
    }
    if (known.size() >= kKnownClips) {
        known.clear();
    }
    Found found;
    found.index = clipIndexByName(name);
    found.name = found.index >= 0 ? library[static_cast<size_t>(found.index)].name : std::string();
    found.librarySize = library.size();
    found.frame = frame;
    known[name] = found;
    return found.index;
}

std::string pictureKey(const PictureSource& source, int instance) {
    return source.kind == PictureKind::Below ? "below " + std::to_string(instance) : "clip " + source.clip;
}

LiveKind liveKind(ClipKind kind) {
    switch (kind) {
    case ClipKind::NdiSource:
        return LiveKind::Ndi;
    case ClipKind::PluginSource:
        return LiveKind::Plugin;
    case ClipKind::StreamSource:
        return LiveKind::Stream;
    default:
        return LiveKind::Camera;
    }
}

void smoothScaling(const RenderTarget& target) {
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

}

void Engine::initScenePictures() {
    std::string error;
    pictureProgram_ = buildProgram(sceneFullscreenVertexSource(), kCopyFragment, &error);
    if (!pictureProgram_) {
        logLine("3D picture shader failed: " + error);
    }
    pictureTexture_ = glGetUniformLocation(pictureProgram_, "uPicture");
    pictureLinear_ = glGetUniformLocation(pictureProgram_, "uLinear");
    pictureSize_ = glGetUniformLocation(pictureProgram_, "uSize");
    const GLuint pattern = buildProgram(sceneFullscreenVertexSource(), kTestFragment, &error);
    if (!pattern || !testPicture_.create(kTestWidth, kTestHeight)) {
        logLine("3D test picture failed: " + error);
        return;
    }
    testPicture_.bind();
    glDisable(GL_BLEND);
    glUseProgram(pattern);
    glUniform2f(glGetUniformLocation(pattern, "uSize"), static_cast<float>(kTestWidth), static_cast<float>(kTestHeight));
    triangle_.draw();
    glUseProgram(0);
    glDeleteProgram(pattern);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    smoothScaling(testPicture_);
}

bool Engine::drawnInLayer(int clip) const {
    const auto known = mediaDrawn_.find(clip);
    return known != mediaDrawn_.end() && known->second.frame + 2 >= frameId_;
}

void Engine::playShared(int clip, MediaPlayer& player, double clock) {
    if (sparePlayers_ && mediaBusyOnAir(clip)) {
        return;
    }
    if (!sparePlayers_) {
        mediaAirFrame_.resize(media_.size(), 0);
        mediaAirFrame_[static_cast<size_t>(clip)] = frameId_;
    }
    const auto known = sharedMedia_.find(clip);
    const bool first = known == sharedMedia_.end() || known->second != frameId_;
    sharedMedia_[clip] = frameId_;
    if (first && !drawnInLayer(clip)) {
        player.setPlayback(ClipPlayback{});
        player.update(clock, beat_);
    }
}

const char* Engine::scenePictureClip(const std::string& name, int& clip) const {
    clip = name.empty() ? -1 : pictureClipIndex(name, frameId_);
    const std::vector<ClipDef>& library = clipLibrary();
    if (name.empty()) {
        return "No clip is chosen for the picture";
    }
    if (clip < 0 || clip >= static_cast<int>(library.size())) {
        return "The clip for the picture is missing";
    }
    const ClipDef& def = library[static_cast<size_t>(clip)];
    if (isSceneClip(clip) || def.isClipList() || def.isAudio()) {
        return "This kind of clip cannot be shown on an object";
    }
    return nullptr;
}

const char* Engine::scenePictureProblem(const PictureSource& source, int layer) const {
    int clip = -1;
    if (source.kind == PictureKind::Clip) {
        if (const char* problem = scenePictureClip(source.clip, clip)) {
            return problem;
        }
    }
    const auto known = scenePictures_.find(pictureKey(source, layer));
    if (known == scenePictures_.end()) {
        return scenePictures_.size() >= kPictureMaxTargets ? "Too many different pictures are shown on 3D objects at the same time" : nullptr;
    }
    return known->second.used + 2 >= frameId_ ? known->second.problem : nullptr;
}

void Engine::addSceneRoutes(const std::array<int, kLayerCount>& clipOf, std::vector<routing::Consumer>& consumers) const {
    const std::vector<routing::Source>& sources = routing::clipSources();
    for (int l = 0; l < kLayerCount; ++l) {
        const int clip = clipOf[static_cast<size_t>(l)];
        if (!isSceneClip(clip) || scenes_[static_cast<size_t>(clip)]->state() != SceneState::Ready) {
            continue;
        }
        for (const PictureSource& picture : scenes_[static_cast<size_t>(clip)]->scene().pictures) {
            int shown = -1;
            if (picture.kind != PictureKind::Clip || scenePictureClip(picture.clip, shown) != nullptr || !clipLibrary()[static_cast<size_t>(shown)].isRoute()) {
                continue;
            }
            const int index = clipLibrary()[static_cast<size_t>(shown)].sceneIndex;
            if (index < 0 || index >= static_cast<int>(sources.size())) {
                continue;
            }
            const routing::Source source = routing::resolveSelected(routing::resolveBelow(sources[static_cast<size_t>(index)], l), l, selectedRouteLayer);
            if (!source.previousFrame) {
                consumers.push_back(routing::Consumer{routing::ConsumerKind::Layer, l, source});
            }
        }
    }
}

bool Engine::sizeScenePicture(RenderTarget& target, int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    const float shrink = std::min({1.0f, static_cast<float>(kPictureMaxWidth) / static_cast<float>(width), static_cast<float>(kPictureMaxHeight) / static_cast<float>(height)});
    const int w = std::max(static_cast<int>(std::lround(static_cast<float>(width) * shrink)), 1);
    const int h = std::max(static_cast<int>(std::lround(static_cast<float>(height) * shrink)), 1);
    if (target.fbo && target.width == w && target.height == h) {
        return true;
    }
    target.destroy();
    if (!target.create(w, h)) {
        target.destroy();
        return false;
    }
    return true;
}

void Engine::copyBackdrop(const RenderTarget& target) {
    target.bind();
    glDisable(GL_BLEND);
    glUseProgram(pictureProgram_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneBackdrop_.texture);
    glUniform1i(pictureTexture_, 0);
    glUniform1i(pictureLinear_, sceneBackdrop_.linear ? 1 : 0);
    glUniform2f(pictureSize_, static_cast<float>(target.width), static_cast<float>(target.height));
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
}

const char* Engine::drawScenePicture(const PictureSource& source, const Layer& layer, int instance, double clock, RenderTarget& target) {
    const char* const failed = "The clip for the picture could not be loaded";
    if (source.kind == PictureKind::Below) {
        if (sceneBackdrop_.texture == 0) {
            return "There is no layer below";
        }
        if (!pictureProgram_ || !sizeScenePicture(target, sceneBackdrop_.width, sceneBackdrop_.height)) {
            return failed;
        }
        copyBackdrop(target);
        return nullptr;
    }
    int clip = -1;
    if (const char* problem = scenePictureClip(source.clip, clip)) {
        return problem;
    }
    const size_t index = static_cast<size_t>(clip);
    const ClipDef& def = clipLibrary()[index];
    if (def.isLineUp() && lineUpDepth_ > 0) {
        return "This kind of clip cannot be shown on an object";
    }
    if (!ensureClip(index)) {
        const bool broken = (index < media_.size() && media_[index] && media_[index]->state() == MediaState::Failed) || (!isMediaClip(clip) && !def.isGenerator());
        return broken ? failed : "The clip for the picture is loading";
    }
    if (def.isRoute()) {
        const bool inLayer = instance >= 0 && instance < kPreviewInstance;
        const int layerIndex = inLayer ? instance % kLayerCount : 0;
        const std::vector<routing::Source>& sources = routing::clipSources();
        const bool known = def.sceneIndex >= 0 && def.sceneIndex < static_cast<int>(sources.size());
        const routing::Source route = known ? routing::resolveSelected(routing::resolveBelow(sources[static_cast<size_t>(def.sceneIndex)], layerIndex), layerIndex, selectedRouteLayer) : routing::Source{};
        const bool below = known && inLayer && !route.previousFrame && ((route.kind == routing::SourceKind::Layer && route.index < layerIndex) || (route.kind == routing::SourceKind::Group && route.index <= layerIndex));
        if (!below) {
            return "Only layers below the 3D scene can be shown on its objects";
        }
        if (!sizeScenePicture(target, airPicture().width, airPicture().height)) {
            return failed;
        }
        drawRouted(def.sceneIndex, instance, target);
        return nullptr;
    }
    if (MediaPlayer* player = mediaPlayer(clip)) {
        playShared(clip, *player, clock);
        if (player->texture() == 0 || !sizeScenePicture(target, player->width(), player->height())) {
            return player->texture() == 0 ? "The clip for the picture is loading" : failed;
        }
        target.bind();
        glDisable(GL_BLEND);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        drawMediaQuad(*player, 1.0f, false, FitMode::Stretch);
        return nullptr;
    }
    int width = airPicture().width;
    int height = airPicture().height;
    if (def.kind == ClipKind::SpoutSource) {
        prepareSpout(def.sceneIndex);
        const SpoutInput& input = spoutSlots_[static_cast<size_t>(def.sceneIndex)];
        if (!input.status().hasFrame || input.texture() == 0) {
            return "The live input for the picture sends no picture";
        }
        width = input.width();
        height = input.height();
    } else if (def.isLive()) {
        prepareLive(def);
        const LiveInput* input = liveInput(liveKind(def.kind), def.sceneIndex);
        if (input == nullptr || !input->hasPicture() || input->texture() == 0) {
            return "The live input for the picture sends no picture";
        }
        width = input->width();
        height = input->height();
    }
    if (!sizeScenePicture(target, width, height)) {
        return failed;
    }
    const ClipPlayback plain;
    drawLayerSource(clip, kPictureInstanceBase + clip, layer, plain, 1.0f, clock, target, false, false, FitMode::Stretch);
    return nullptr;
}

ScenePicture Engine::scenePicture(const PictureSource& source, const Layer& layer, int instance, double clock, SceneView view) {
    int clip = -1;
    const bool layered = source.kind == PictureKind::Below || (scenePictureClip(source.clip, clip) == nullptr && clipLibrary()[static_cast<size_t>(clip)].isRoute());
    const bool alone = view == SceneView::Editor || instance == kPreviewInstance;
    if (view == SceneView::Thumbnail || (alone && layered)) {
        return {testPicture_.texture, testPicture_.width, testPicture_.height};
    }
    std::string key = pictureKey(source, instance);
    if (clip >= 0 && lineUpPass_ != &lineUpAir_ && (clipLibrary()[static_cast<size_t>(clip)].isLineUp() || clipLibrary()[static_cast<size_t>(clip)].kind == ClipKind::TextFile)) {
        key += lineUpPass_ == &lineUpOut_ ? " of the old deck" : " prepared";
    }
    auto known = scenePictures_.find(key);
    if (known == scenePictures_.end()) {
        if (scenePictures_.size() >= kPictureMaxTargets) {
            const auto oldest = std::min_element(scenePictures_.begin(), scenePictures_.end(), [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
            if (oldest->second.used + 1 >= frameId_) {
                return {};
            }
            oldest->second.target.destroy();
            scenePictures_.erase(oldest);
        }
        known = scenePictures_.emplace(key, ScenePictureTarget{}).first;
    }
    ScenePictureTarget& entry = known->second;
    entry.used = frameId_;
    if (entry.drawn != frameId_ || !entry.shown) {
        entry.drawn = frameId_;
        entry.problem = drawScenePicture(source, layer, instance, clock, entry.target);
        entry.shown = entry.problem == nullptr && entry.target.fbo != 0;
        if (entry.shown) {
            smoothScaling(entry.target);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    return entry.shown ? ScenePicture{entry.target.texture, entry.target.width, entry.target.height} : ScenePicture{};
}

void Engine::prepareScene(ScenePlayer& player, SceneFrame& frame, const Layer& layer, int instance, double clock, SceneView view) {
    const Scene& scene = player.scene();
    for (size_t i = 0; i < scene.pictures.size() && i < frame.pictures.size(); ++i) {
        frame.pictures[i] = scenePicture(scene.pictures[i], layer, instance, clock, view);
    }
    if (scene.texts.empty() || view == SceneView::Thumbnail) {
        return;
    }
    const auto place = std::find_if(scenes_.begin(), scenes_.end(), [&player](const std::unique_ptr<ScenePlayer>& item) { return item.get() == &player; });
    if (place != scenes_.end()) {
        mediaAirFrame_.resize(scenes_.size(), 0);
        unsigned long long& wordsOnAir = mediaAirFrame_[static_cast<size_t>(place - scenes_.begin())];
        const bool onAir = !sparePlayers_ && lineUpPass_ == &lineUpAir_;
        if (onAir ? wordsOnAir == frameId_ : wordsOnAir + 1 >= frameId_) {
            return;
        }
        wordsOnAir = onAir ? frameId_ : wordsOnAir;
    }
    const GeneratorFrame words = generatorFrame(layer, 1.0f, clock, out_.width, out_.height);
    player.texts().update(scene, liveTextValues(words), words.wall, offline_);
}

void Engine::prepareScenePreview(ScenePlayer& player, SceneFrame& frame) {
    prepareScene(player, frame, Layer{}, -1, static_cast<double>(frame.time), SceneView::Editor);
}

void Engine::serviceScenePictures() {
    for (const std::unique_ptr<ScenePlayer>& player : scenes_) {
        if (player && player->state() != SceneState::Ready && player->texts().bytes() > 0) {
            player->texts().release();
        }
    }
    for (auto entry = scenePictures_.begin(); entry != scenePictures_.end();) {
        if (frameId_ > entry->second.used + kPictureHoldFrames) {
            entry->second.target.destroy();
            entry = scenePictures_.erase(entry);
        } else {
            ++entry;
        }
    }
}

void Engine::releaseScenePictures() {
    for (auto& [key, entry] : scenePictures_) {
        entry.target.destroy();
    }
    scenePictures_.clear();
    testPicture_.destroy();
    if (pictureProgram_) {
        glDeleteProgram(pictureProgram_);
        pictureProgram_ = 0;
    }
}

size_t Engine::scenePictureBytes() const {
    size_t total = testPicture_.bytes() * 4 / 3;
    for (const auto& [key, entry] : scenePictures_) {
        total += entry.target.bytes() * 4 / 3;
    }
    return total;
}

}
