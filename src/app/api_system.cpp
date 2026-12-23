#include "app/api_system.hpp"
#include "control/media_sync.hpp"
#include "core/composition_shape.hpp"
#include <fstream>
#include <memory>
#include <filesystem>
#include "nyrexvj_build_info.h"

#include "control/api_security.hpp"
#include "control/control_targets.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/redact.hpp"
#include "core/transform_control.hpp"
#include "scene3d/scene_pack.hpp"
#include "render/media_player.hpp"
#include "core/param_animation.hpp"
#include "render/shader_source.hpp"
#include "scene3d/scene_doc.hpp"
#include "audio/clip_audio_source.hpp"
#include "media/media_image.hpp"
#include "core/media_manager.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>

namespace nvj {

namespace {

constexpr double kPublishInterval = 0.25;
constexpr double kPublishIntervalWithSockets = 0.05;
constexpr int kCommandsPerFrame = 16;

static_assert(api::kLayers == kLayerCount);
static_assert(api::kColumns == kColumnCount);
static_assert(api::kSlots == kMaxEffectSlots);
static_assert(api::kParams == kParamCount);
static_assert(api::kDecks == kDeckCount);

const char* clipKindName(ClipKind kind) {
    switch (kind) {
    case ClipKind::Shader:
        return "shader";
    case ClipKind::BuiltinScene:
        return "scene";
    case ClipKind::ModelFile:
        return "model";
    case ClipKind::ScenePack:
        return "scenePack";
    case ClipKind::SpoutSource:
        return "spout";
    case ClipKind::ImageFile:
        return "image";
    case ClipKind::VideoFile:
        return "video";
    case ClipKind::ShaderFile:
        return "shaderFile";
    case ClipKind::NdiSource:
        return "ndi";
    case ClipKind::CameraSource:
        return "camera";
    case ClipKind::PluginSource:
        return "plugin";
    case ClipKind::StreamSource:
        return "stream";
    case ClipKind::TextFile:
        return "text";
    case ClipKind::ParticleClip:
        return "particles";
    case ClipKind::RouteSource:
        return "route";
    case ClipKind::AudioFile:
        return "audio";
    case ClipKind::Sequence:
        return "sequence";
    case ClipKind::Stack:
        return "stack";
    case ClipKind::LineUpSource:
        return "lineup";
    }
    return "shader";
}

void mix(std::uint64_t& hash, const std::string& text) {
    for (const char c : text) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ull;
    }
    hash ^= 0xff;
    hash *= 1099511628211ull;
}

api::SlotInfo slotInfo(const EffectSlot& slot) {
    api::SlotInfo info;
    info.effect = slot.effect;
    info.enabled = slot.enabled;
    int count = kBaseParamCount;
    if (slot.effect >= 0 && slot.effect < static_cast<int>(effectLibrary().size())) {
        count = std::max(count, effectLibrary()[static_cast<size_t>(slot.effect)].paramCount());
    }
    count = std::min(count, kParamCount);
    info.params.reserve(static_cast<size_t>(count));
    for (int param = 0; param < count; ++param) {
        info.params.push_back(effectControl(slot, param));
    }
    return info;
}

std::string limitName(const std::string& text) {
    return text.size() > 120 ? utf::cut(text, 120) : text;
}

}

ApiSystem::ApiSystem(Engine& engine, ControlSystem& control, OutputManager& outputs, LoadFn load) : engine_(engine), control_(control), outputs_(outputs), load_(std::move(load)) {}

ApiSystem::~ApiSystem() {
    shutdown();
}

void ApiSystem::shutdown() {
    stopServer();
    wanted_ = ApiConfig{};
    attempted_ = false;
}

void ApiSystem::stopServer() {
    server_.stop();
    hub_.reset();
    router_.reset();
    active_ = ApiConfig{};
    publishTimer_ = 0.0;
}

void ApiSystem::restart() {
    restartRequested_ = true;
}

bool ApiSystem::ensureToken() {
    if (api::validTokenFormat(token_)) {
        return true;
    }
    warning_.clear();
    if (api::loadToken(token_)) {
        redact::registerSecret(token_);
        return true;
    }
    if (!api::generateToken(token_)) {
        token_.clear();
        error_ = "Could not create a secure token";
        return false;
    }
    redact::registerSecret(token_);
    if (!api::saveToken(token_)) {
        warning_ = "The token could not be saved and will change at the next start";
        logLine("API: the token file could not be written to " + api::tokenPath());
    }
    return true;
}

bool ApiSystem::regenerateToken() {
    std::string fresh;
    if (!api::generateToken(fresh)) {
        error_ = "Could not create a secure token";
        return false;
    }
    warning_.clear();
    if (!api::saveToken(fresh)) {
        warning_ = "The token could not be saved and will change at the next start";
        logLine("API: the token file could not be written to " + api::tokenPath());
    }
    redact::registerSecret(fresh);
    token_ = fresh;
    if (server_.running()) {
        restartRequested_ = true;
    }
    return true;
}

std::string ApiSystem::browserUrl() const {
    if (!server_.running() || token_.empty()) {
        return std::string();
    }
    return "http://127.0.0.1:" + std::to_string(server_.port()) + "/#token=" + token_;
}

void ApiSystem::configure(const ApiConfig& config) {
    if (!(config == wanted_)) {
        wanted_ = config;
        attempted_ = false;
        error_.clear();
    }
    if (restartRequested_) {
        restartRequested_ = false;
        attempted_ = false;
        error_.clear();
        if (server_.running()) {
            stopServer();
        }
    }
    if (!wanted_.enabled) {
        if (server_.running() || router_) {
            stopServer();
            logLine("API: stopped");
        }
        return;
    }
    if (server_.running() && active_ == wanted_) {
        return;
    }
    if (attempted_) {
        return;
    }
    attempted_ = true;
    if (server_.running()) {
        stopServer();
    }
    if (!ensureToken()) {
        return;
    }
    api::RouterConfig routerConfig;
    routerConfig.port = wanted_.port;
    routerConfig.allowRemote = wanted_.allowRemote;
    routerConfig.token = token_;
    routerConfig.appVersion = NYREXVJ_VERSION;
    {
        std::error_code ec;
        const std::filesystem::path web = std::filesystem::path(userDataDir()) / "web";
        if (std::filesystem::is_regular_file(web / "index.html", ec)) {
            routerConfig.webRoot = web.string();
        }
    }
    routerConfig.webSocket = wanted_.webSocket;
    routerConfig.webSocketWrite = wanted_.webSocketWrite;
    const api::OriginList origins = api::parseAllowedOrigins(wanted_.allowedOrigins);
    routerConfig.allowedOrigins = origins.origins;
    router_ = std::make_unique<api::Router>(hub_, routerConfig);
    api::ServerConfig serverConfig;
    serverConfig.port = wanted_.port;
    serverConfig.allowRemote = wanted_.allowRemote;
    std::string failure;
    if (!server_.start(serverConfig, *router_, failure)) {
        router_.reset();
        error_ = failure.empty() ? "Could not start the web interface" : failure;
        return;
    }
    active_ = wanted_;
    error_.clear();
    publishTimer_ = kPublishInterval;
    logLine(std::string("API: listening on ") + (wanted_.allowRemote ? "all interfaces" : "127.0.0.1") + " port " + std::to_string(server_.port()));
    if (!origins.origins.empty() || !origins.invalid.empty()) {
        logLine("API: " + std::to_string(origins.origins.size()) + " allowed web origin(s), " + std::to_string(origins.invalid.size()) + " entr" + (origins.invalid.size() == 1 ? "y" : "ies") + " ignored");
    }
}

void ApiSystem::update(double dt, float fps) {
    if (!server_.running()) {
        return;
    }
    const int applied = hub_.drain(kCommandsPerFrame, [this](const api::Command& command) { return execute(command); });
    applied_ += static_cast<std::uint64_t>(applied);
    publishTimer_ += dt;
    const double interval = active_.webSocket && server_.stats().webSockets > 0 ? kPublishIntervalWithSockets : kPublishInterval;
    if (applied > 0 || publishTimer_ >= interval || !hub_.snapshot()) {
        hub_.publish(buildSnapshot(fps));
        publishTimer_ = 0.0;
    }
}

std::shared_ptr<const api::Snapshot> ApiSystem::buildSnapshot(float fps) {
    auto snapshot = std::make_shared<api::Snapshot>();
    const Composition& comp = engine_.comp;
    snapshot->revision = ++revision_;
    snapshot->appVersion = NYREXVJ_VERSION;
    snapshot->composition = limitName(comp.name);
    snapshot->bpm = comp.bpm;
    snapshot->beatsPerBar = comp.beatsPerBar;
    snapshot->activeDeck = comp.activeDeck;
    snapshot->blackout = engine_.blackout;
    snapshot->masterLevel = comp.master.level;
    snapshot->fps = fps;
    snapshot->width = engine_.width();
    snapshot->height = engine_.height();
    snapshot->audioActive = engine_.audio().active;
    for (int deck = 0; deck < api::kDecks; ++deck) {
        snapshot->deckNames[static_cast<size_t>(deck)] = limitName(deckDisplayName(comp, deck));
        snapshot->deckUsed[static_cast<size_t>(deck)] = comp.deckUsed[static_cast<size_t>(deck)];
    }
    snapshot->layerCount = std::clamp(comp.layerCount, 1, api::kLayers);
    snapshot->columnCount = std::clamp(comp.columnCount, 1, api::kColumns);
    for (int layer = 0; layer < api::kLayers; ++layer) {
        const Layer& source = comp.layers[static_cast<size_t>(layer)];
        api::LayerInfo& info = snapshot->layers[static_cast<size_t>(layer)];
        info.cells = source.cells;
        info.activeColumn = source.activeColumn;
        info.opacity = source.opacity;
        info.bypass = source.bypass;
        info.solo = source.solo;
        info.speed = source.speed;
        info.scale = source.scale;
        info.fx.clear();
        for (const EffectSlot& slot : source.fx) {
            info.fx.push_back(slotInfo(slot));
        }
    }
    snapshot->masterFx.clear();
    for (const EffectSlot& slot : comp.master.fx) {
        snapshot->masterFx.push_back(slotInfo(slot));
    }
    const size_t targets = controlTargets().size();
    snapshot->controlValues.resize(targets);
    for (size_t i = 0; i < targets; ++i) {
        snapshot->controlValues[i] = control_.router().value(static_cast<int>(i));
    }
    const auto& specs = outputs_.specs();
    for (int i = 0; i < kMaxOutputs; ++i) {
        const OutputSpec& spec = specs[static_cast<size_t>(i)];
        api::OutputInfo info;
        info.name = limitName(spec.name);
        info.enabled = spec.enabled;
        info.open = outputs_.isOpen(i);
        info.fullscreen = outputs_.isFullscreen(i);
        info.monitor = spec.monitor;
        info.ndi = spec.ndi;
        info.ndiName = limitName(spec.ndiName);
        snapshot->outputs.push_back(info);
    }

    const std::vector<ClipDef>& clips = clipLibrary();
    const std::vector<EffectDef>& effects = effectLibrary();
    const std::vector<Composition>& presets = factoryPresets();
    std::uint64_t signature = 1469598103934665603ull;
    for (const ClipDef& clip : clips) {
        mix(signature, clip.name);
        mix(signature, clipKindName(clip.kind));
    }
    for (const EffectDef& effect : effects) {
        mix(signature, effect.name);
        for (const char* param : effect.paramNames) {
            mix(signature, param != nullptr ? param : "");
        }
    }
    for (const Composition& preset : presets) {
        mix(signature, preset.name);
    }
    if (!library_ || library_->signature != signature) {
        auto library = std::make_shared<api::Library>();
        library->signature = signature;
        library->clips.reserve(clips.size());
        for (const ClipDef& clip : clips) {
            library->clips.push_back({limitName(clip.name), clipKindName(clip.kind)});
        }
        library->effects.reserve(effects.size());
        for (const EffectDef& effect : effects) {
            api::EffectInfo info;
            info.name = limitName(effect.name);
            const int count = effect.paramCount();
            for (int param = 0; param < kParamCount; ++param) {
                const char* name = effect.paramNames[static_cast<size_t>(param)];
                info.params.push_back(param < count && name != nullptr ? name : "");
            }
            info.graph = effect.isGraph;
            library->effects.push_back(std::move(info));
        }
        for (const Composition& preset : presets) {
            library->factoryPresets.push_back(preset.name);
        }
        library_ = library;
    }
    snapshot->library = library_;
    return snapshot;
}

api::Result ApiSystem::execute(const api::Command& command) {
    api::Result result;
    switch (command.type) {
    case api::CommandType::Control: {
        const auto& targets = controlTargets();
        if (command.control < 0 || static_cast<size_t>(command.control) >= targets.size()) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This control does not exist";
            return result;
        }
        const std::string& id = targets[static_cast<size_t>(command.control)].id;
        if (!control_.fireTarget(id, command.value)) {
            result.status = 400;
            result.code = "rejected";
            result.message = "The control did not accept the value";
            return result;
        }
        result.ok = true;
        result.status = 200;
        result.value = control_.router().value(command.control);
        return result;
    }
    case api::CommandType::LoadFactoryPreset: {
        const int index = factoryPresetIndex(command.name);
        if (index < 0) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This preset does not exist";
            return result;
        }
        load_(factoryPresets()[static_cast<size_t>(index)], command.name);
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::LoadUserPreset: {
        auto compStore = std::make_unique<Composition>();
        Composition& comp = *compStore;
        std::string error;
        if (!parseUserPreset(command.name, command.text, comp, error)) {
            result.status = 422;
            result.code = "invalid_preset";
            result.message = error.empty() ? "The preset could not be read" : error;
            return result;
        }
        load_(comp, command.name);
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::SetCell: {
        if (command.layer < 0 || command.layer >= kLayerCount || command.column < 0 || command.column >= kColumnCount || command.control >= static_cast<int>(clipLibrary().size())) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This cell or clip does not exist";
            return result;
        }
        Layer& layer = engine_.comp.layers[static_cast<size_t>(command.layer)];
        if (layer.locked) {
            result.status = 409;
            result.code = "locked";
            result.message = "This layer is locked";
            return result;
        }
        if (cellLocked(layer, command.column)) {
            result.status = 409;
            result.code = "locked";
            result.message = "This cell is locked";
            return result;
        }
        const int clip = command.control < 0 ? -1 : command.control;
        layer.setCell(static_cast<size_t>(command.column), clip);
        if (clip < 0 && layer.activeColumn == command.column) {
            engine_.clearLayer(command.layer);
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::SetEffect: {
        if (command.layer < 0 || command.layer >= kLayerCount || command.column < 0 || command.column >= kMaxEffectSlots || command.control >= static_cast<int>(effectLibrary().size())) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This slot or effect does not exist";
            return result;
        }
        EffectChain& chain = engine_.comp.layers[static_cast<size_t>(command.layer)].fx;
        if (static_cast<size_t>(command.column) >= chain.size()) {
            chain.resize(static_cast<size_t>(command.column) + 1);
        }
        EffectSlot& slot = chain[static_cast<size_t>(command.column)];
        if (command.control < 0) {
            slot = EffectSlot{};
        } else {
            setEffect(slot, command.control);
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::SetBlend: {
        if (command.layer < 0 || command.layer >= kLayerCount) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This layer does not exist";
            return result;
        }
        const int blend = blendFromName(command.name);
        std::string wanted = command.name;
        std::string found = blendName(blend);
        std::transform(wanted.begin(), wanted.end(), wanted.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(found.begin(), found.end(), found.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (wanted != found) {
            result.status = 404;
            result.code = "not_found";
            result.message = "No blend mode has this name";
            return result;
        }
        engine_.comp.layers[static_cast<size_t>(command.layer)].blend = blend;
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::Structure: {
        Composition& comp = engine_.comp;
        bool done = false;
        int at = command.layer;
        if (command.name == "add-layer") {
            at = at < 0 ? comp.layerCount : std::clamp(at, 0, comp.layerCount);
            done = insertLayer(comp, at);
        } else if (command.name == "remove-layer") {
            done = removeLayer(comp, at);
        } else if (command.name == "add-column") {
            at = at < 0 ? comp.columnCount : std::clamp(at, 0, comp.columnCount);
            done = insertColumn(comp, at);
        } else if (command.name == "remove-column") {
            done = removeColumn(comp, at);
        } else if (command.name == "move-layer") {
            done = moveLayer(comp, at, command.column);
        } else if (command.name == "move-column") {
            done = moveColumn(comp, at, command.column);
        } else if (command.name == "swap-layer" || command.name == "swap-column") {
            const bool layers = command.name == "swap-layer";
            const int low = std::min(at, command.column);
            const int high = std::max(at, command.column);
            done = low != high && (layers ? moveLayer(comp, low, high) : moveColumn(comp, low, high));
            if (done && high - 1 != low) {
                done = layers ? moveLayer(comp, high - 1, low) : moveColumn(comp, high - 1, low);
            }
        } else if (command.name == "swap-cells") {
            const int otherColumn = static_cast<int>(command.value);
            done = command.control < comp.layerCount && otherColumn < comp.columnCount && media::swapCells(comp.layers, at, command.column, command.control, otherColumn);
        }
        if (!done) {
            result.status = 409;
            result.code = "not_possible";
            result.message = command.name.rfind("add", 0) == 0 ? "There is no room for another one" : (command.name.rfind("remove", 0) == 0 ? "This one cannot be removed, the last layer or column always stays" : "This move is not possible, check the numbers");
            return result;
        }
        result.ok = true;
        result.status = 200;
        result.value = static_cast<float>(at);
        return result;
    }
    case api::CommandType::SetOwnedEffect: {
        if (command.column < 0 || command.column >= kMaxEffectSlots || command.control >= static_cast<int>(effectLibrary().size())) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This slot or effect does not exist";
            return result;
        }
        Composition& comp = engine_.comp;
        EffectChain* chain = nullptr;
        ClipChain* clipChain = nullptr;
        if (command.name == "master") {
            chain = &comp.master.fx;
        } else if (command.name == "group" && command.layer >= 0 && command.layer < kGroupCount) {
            chain = &comp.groups[static_cast<size_t>(command.layer)].fx;
        } else if (command.name == "clip" && command.layer >= 0 && command.layer < kLayerCount) {
            const int column = static_cast<int>(command.value);
            Layer& layer = comp.layers[static_cast<size_t>(command.layer)];
            if (column < 0 || column >= kColumnCount || layer.cells[static_cast<size_t>(column)] < 0) {
                result.status = 404;
                result.code = "not_found";
                result.message = "This cell is empty";
                return result;
            }
            clipChain = &layer.clipFx[static_cast<size_t>(column)];
        }
        if (chain == nullptr && clipChain == nullptr) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This owner does not exist";
            return result;
        }
        if (clipChain != nullptr) {
            if (static_cast<size_t>(command.column) >= clipChain->size()) {
                clipChain->resize(static_cast<size_t>(command.column) + 1);
            }
            EffectSlot& slot = (*clipChain)[static_cast<size_t>(command.column)];
            if (command.control < 0) {
                slot = EffectSlot{};
            } else {
                setEffect(slot, command.control);
            }
        } else {
            if (static_cast<size_t>(command.column) >= chain->size()) {
                chain->resize(static_cast<size_t>(command.column) + 1);
            }
            EffectSlot& slot = (*chain)[static_cast<size_t>(command.column)];
            if (command.control < 0) {
                slot = EffectSlot{};
            } else {
                setEffect(slot, command.control);
            }
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::ImportFiles: {
        std::vector<std::string> paths;
        size_t start = 0;
        while (start < command.text.size()) {
            const size_t end = command.text.find('\n', start);
            const std::string path = command.text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!path.empty()) {
                paths.push_back(path);
            }
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        const int imported = import_ ? import_(paths) : 0;
        if (imported <= 0) {
            result.status = 404;
            result.code = "not_found";
            result.message = "None of the paths is a picture, video, sound, shader or model file that exists on this computer";
            return result;
        }
        result.ok = true;
        result.status = 200;
        result.value = static_cast<float>(imported);
        return result;
    }
    case api::CommandType::Monitor: {
        result.data = monitor_ ? monitor_(command.name == "preview", command.value > 0.5f) : std::string();
        if (result.data.empty()) {
            result.status = 503;
            result.code = "unavailable";
            result.message = "There is no picture yet";
            return result;
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::Animation: {
        if (controlTargetIndex(command.name) < 0) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This control does not exist";
            return result;
        }
        std::vector<TargetAnimation>& list = engine_.comp.animations;
        auto found = std::find_if(list.begin(), list.end(), [&](const TargetAnimation& item) { return item.target == command.name; });
        if (command.value > 1.5f) {
            if (found == list.end()) {
                result.status = 404;
                result.code = "not_found";
                result.message = "This control has no animation";
                return result;
            }
            result.data = animationToJson(found->anim);
        } else if (command.value > 0.5f) {
            ParamAnimation anim;
            if (!animationFromJson(command.text, anim)) {
                result.status = 400;
                result.code = "bad_request";
                result.message = "The body is not an animation, see GET of an animated control for the fields";
                return result;
            }
            anim = clampedAnimation(anim);
            if (found != list.end()) {
                found->anim = anim;
            } else if (list.size() >= kMaxTargetAnimations) {
                result.status = 409;
                result.code = "full";
                result.message = "There are already 128 animations";
                return result;
            } else {
                list.push_back({command.name, anim});
            }
            result.data = animationToJson(anim);
        } else {
            if (found != list.end()) {
                list.erase(found);
            }
            result.data = "{\"removed\":true}";
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::AudioEffects: {
        if (command.value > 0.5f) {
            AudioFxSettings fx;
            if (!audioFxSettingsFromText(command.text, fx)) {
                result.status = 400;
                result.code = "bad_request";
                result.message = "The body must be the JSON object that GET returns";
                return result;
            }
            engine_.comp.audioMix.fx = fx;
        }
        result.data = audioFxSettingsText(engine_.comp.audioMix.fx);
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::LayerText: {
        if (!layerText_ || !layerText_(command.layer, command.text)) {
            result.status = 409;
            result.code = "no_text";
            result.message = "This layer plays no text clip and has no Text effect";
            return result;
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::Title: {
        if (!title_) {
            return result;
        }
        const std::string now = title_(command.value > 0.5f ? &command.text : nullptr);
        result.data = nlohmann::json{{"title", now}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        result.value = 1.0f;
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::CheckFiles: {
        nlohmann::json list = nlohmann::json::array();
        size_t start = 0;
        while (start < command.text.size()) {
            const size_t end = command.text.find('\n', start);
            const std::string path = command.text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            start = end == std::string::npos ? command.text.size() : end + 1;
            if (path.empty()) {
                continue;
            }
            std::error_code ec;
            const std::filesystem::path file = pathFromUtf8(path);
            const bool exists = file.is_absolute() && std::filesystem::is_regular_file(file, ec);
            const std::string name = pathToUtf8(file.filename());
            const char* kind = isVideoFileName(name) ? "video" : (isImageFileName(name) ? "picture" : (isAudioFileName(path) ? "sound" : (isModelAssetName(name) ? "model" : (isShaderFileName(name) ? "shader" : "unknown"))));
            nlohmann::json entry;
            entry["path"] = path;
            entry["exists"] = exists;
            entry["kind"] = kind;
            entry["canOpen"] = exists && std::string(kind) != "unknown";
            list.push_back(entry);
        }
        result.data = nlohmann::json{{"files", list}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::MediaList: {
        nlohmann::json list = nlohmann::json::array();
        const std::vector<ClipDef>& clips = clipLibrary();
        for (size_t i = 0; i < clips.size() && list.size() < 2048; ++i) {
            const ClipDef& clip = clips[i];
            if (clip.kind != ClipKind::VideoFile) {
                continue;
            }
            nlohmann::json entry;
            entry["clip"] = static_cast<int>(i) + 1;
            entry["name"] = clip.name;
            entry["missing"] = clip.missing;
            if (MediaPlayer* player = engine_.mediaPlayer(static_cast<int>(i))) {
                const VideoInfo& info = player->videoInfo();
                if (info.width > 0) {
                    entry["codec"] = info.codec;
                    entry["width"] = info.width;
                    entry["height"] = info.height;
                    entry["fps"] = info.fps;
                    entry["seconds"] = info.duration;
                    entry["alpha"] = info.hasAlpha;
                }
            }
            list.push_back(entry);
        }
        result.data = nlohmann::json{{"videos", list}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        result.ok = true;
        result.status = 200;
        return result;
    }
    case api::CommandType::MediaChunk: {
        const int index = clipIndexByName(command.name);
        const std::vector<ClipDef>& clips = clipLibrary();
        if (index < 0 || index >= static_cast<int>(clips.size())) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This clip does not exist";
            return result;
        }
        const ClipDef& clip = clips[static_cast<size_t>(index)];
        if ((clip.kind != ClipKind::VideoFile && clip.kind != ClipKind::ImageFile && clip.kind != ClipKind::AudioFile) || clip.missing || clip.path.empty()) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This clip is not a media file on this computer";
            return result;
        }
        const std::filesystem::path file = pathFromUtf8(clip.path);
        std::error_code ec;
        const unsigned long long size = static_cast<unsigned long long>(std::filesystem::file_size(file, ec));
        const unsigned long long offset = std::strtoull(command.text.c_str(), nullptr, 10);
        if (ec || size == 0 || offset > size) {
            result.status = ec ? 404 : 416;
            result.code = ec ? "not_found" : "range";
            result.message = ec ? "The file cannot be read" : "The offset is past the end of the file";
            return result;
        }
        std::ifstream in(file, std::ios::binary);
        in.seekg(static_cast<std::streamoff>(offset));
        const unsigned long long want = std::min<unsigned long long>(mediasync::kChunkBytes, size - offset);
        result.data.resize(static_cast<size_t>(want));
        in.read(result.data.data(), static_cast<std::streamsize>(want));
        if (!in && want > 0) {
            result.status = 500;
            result.code = "read_failed";
            result.message = "The file could not be read";
            result.data.clear();
            return result;
        }
        result.ok = true;
        result.status = 200;
        result.code = std::to_string(size);
        result.message = mediasync::safeFileName(pathToUtf8(file.filename()));
        return result;
    }
    case api::CommandType::ClipThumbnail: {
        if (command.control < 0 || command.control >= static_cast<int>(clipLibrary().size()) || !thumbnail_) {
            result.status = 404;
            result.code = "not_found";
            result.message = "This clip does not exist";
            return result;
        }
        result.data = thumbnail_(command.control);
        if (result.data.empty()) {
            result.status = 503;
            result.code = "unavailable";
            result.message = "The thumbnail is not ready";
            return result;
        }
        result.ok = true;
        result.status = 200;
        return result;
    }
    }
    result.status = 500;
    result.code = "internal";
    result.message = "Unknown command";
    return result;
}

}
