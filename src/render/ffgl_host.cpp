#include "render/ffgl_host.hpp"

#include "core/dynlib.hpp"
#include "core/log.hpp"
#include "render/effect_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj::ffgl {

namespace {

constexpr std::uint32_t kGetInfo = 0;
constexpr std::uint32_t kDeinitialise = 2;
constexpr std::uint32_t kGetNumParameters = 4;
constexpr std::uint32_t kGetParameterName = 5;
constexpr std::uint32_t kGetParameterDefault = 6;
constexpr std::uint32_t kSetParameter = 8;
constexpr std::uint32_t kGetPluginCaps = 10;
constexpr std::uint32_t kGetParameterType = 15;
constexpr std::uint32_t kProcessOpenGL = 17;
constexpr std::uint32_t kInstantiateGL = 18;
constexpr std::uint32_t kDeinstantiateGL = 19;
constexpr std::uint32_t kSetTime = 20;
constexpr std::uint32_t kResize = 23;
constexpr std::uint32_t kInitialiseV2 = 34;
constexpr std::uint32_t kSetBeatInfo = 38;
constexpr std::uint32_t kSetHostInfo = 39;
constexpr std::uint32_t kGetRange = 41;
constexpr std::uint32_t kSuccess = 0;
constexpr std::uint32_t kFail = 0xFFFFFFFFu;
constexpr std::uint32_t kTypeEffectPlugin = 0;
constexpr std::uint32_t kCapSetTime = 5;
constexpr std::uint32_t kCapMinimumInputFrames = 10;
constexpr std::uint64_t kInstanceIdleFrames = 600;

union Mixed {
    std::uint32_t uintValue;
    void* pointerValue;
};

using MainFunc = Mixed (*)(std::uint32_t, Mixed, void*);

struct PluginInfoStruct {
    std::uint32_t apiMajorVersion;
    std::uint32_t apiMinorVersion;
    char pluginUniqueId[4];
    char pluginName[16];
    std::uint32_t pluginType;
};

struct SetParameterStruct {
    std::uint32_t parameterNumber;
    Mixed newParameterValue;
};

struct SetBeatInfoStruct {
    float bpm;
    float barPhase;
};

struct SetHostInfoStruct {
    const char* name;
    const char* version;
};

struct RangeStruct {
    float min;
    float max;
};

struct GetRangeStruct {
    std::uint32_t parameterNumber;
    RangeStruct range;
};

struct ViewportStruct {
    GLuint x;
    GLuint y;
    GLuint width;
    GLuint height;
};

struct TextureStruct {
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t hardwareWidth;
    std::uint32_t hardwareHeight;
    GLuint handle;
};

struct ProcessOpenGLStruct {
    std::uint32_t numInputTextures;
    TextureStruct** inputTextures;
    GLuint hostFbo;
};

Mixed uintMixed(std::uint32_t value) {
    Mixed m;
    m.pointerValue = nullptr;
    m.uintValue = value;
    return m;
}

Mixed pointerMixed(void* pointer) {
    Mixed m;
    m.pointerValue = pointer;
    return m;
}

float floatFrom(Mixed m) {
    float value = 0.0f;
    std::memcpy(&value, &m.uintValue, sizeof(value));
    return value;
}

std::uint32_t floatBits(float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool failedPointer(void* pointer) {
    return pointer == nullptr || reinterpret_cast<std::uintptr_t>(pointer) == static_cast<std::uintptr_t>(kFail);
}

void resetState() {
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    for (int unit = 7; unit >= 0; --unit) {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

}

struct Host::Module {
    DynamicLibrary library;
    MainFunc main = nullptr;
    PluginInfo info;
    bool initialised = false;
    bool setTime = false;
    bool broken = false;
};

namespace {

std::array<float, kMaxMappedParams> unsentParams() {
    std::array<float, kMaxMappedParams> values{};
    values.fill(-1.0f);
    return values;
}

}

struct Host::Instance {
    Module* module = nullptr;
    const void* owner = nullptr;
    void* id = nullptr;
    int width = 0;
    int height = 0;
    RenderTarget target;
    std::array<float, kMaxMappedParams> sent = unsentParams();
    std::uint64_t lastFrame = 0;
};

Host::Host() = default;

Host::~Host() = default;

Host& Host::instance() {
    static Host host;
    return host;
}

std::filesystem::path Host::folder() const {
    return pathFromUtf8(userDataDir()) / "ffgl";
}

void Host::setEnabled(bool enabled) {
    if (enabled_ && !enabled) {
        releaseAll();
    }
    enabled_ = enabled;
}

const PluginInfo* Host::find(const std::string& key) const {
    for (const PluginInfo& info : infos_) {
        if (info.key == key) {
            return &info;
        }
    }
    return nullptr;
}

int Host::scan(std::string& message) {
    namespace fs = std::filesystem;
    if (!enabled_) {
        message = "FFGL plugins are switched off";
        return 0;
    }
    std::error_code ec;
    fs::create_directories(folder(), ec);
    std::vector<fs::path> files;
    std::vector<fs::path> roots{folder()};
    for (const std::string& extra : extraFolders_) {
        roots.push_back(pathFromUtf8(extra));
    }
    for (const fs::path& root : roots) {
        std::vector<fs::path> found;
        std::error_code listError;
        for (fs::directory_iterator it(root, listError), end; !listError && it != end; it.increment(listError)) {
            std::error_code entryError;
            if (it->is_regular_file(entryError) && isPluginFileName(pathToUtf8(it->path().filename()))) {
                found.push_back(it->path());
            }
        }
        std::sort(found.begin(), found.end());
        files.insert(files.end(), found.begin(), found.end());
    }
    int added = 0;
    for (const fs::path& file : files) {
        const std::string fileName = pathToUtf8(file.filename());
        bool known = false;
        for (const std::unique_ptr<Module>& module : modules_) {
            known = known || module->info.file == fileName;
        }
        if (known) {
            continue;
        }
        if (static_cast<int>(modules_.size()) >= kMaxPlugins) {
            message = "Only the first 64 FFGL plugins are loaded";
            break;
        }
        auto module = std::make_unique<Module>();
        module->info.file = fileName;
        std::string error;
        if (!module->library.open(file, error)) {
            module->info.error = "The file could not be loaded: " + error;
            module->broken = true;
        } else {
            module->main = reinterpret_cast<MainFunc>(module->library.symbol("plugMain"));
            if (module->main == nullptr) {
                module->info.error = "This file is not an FFGL plugin (no plugMain)";
                module->broken = true;
            }
        }
        if (!module->broken) {
            const Mixed infoResult = module->main(kGetInfo, uintMixed(0), nullptr);
            if (failedPointer(infoResult.pointerValue)) {
                module->info.error = "The plugin gave no information about itself";
                module->broken = true;
            } else {
                const PluginInfoStruct* raw = static_cast<const PluginInfoStruct*>(infoResult.pointerValue);
                module->info.apiMajor = raw->apiMajorVersion;
                module->info.apiMinor = raw->apiMinorVersion;
                module->info.id = cleanName(raw->pluginUniqueId, 4);
                module->info.name = cleanName(raw->pluginName, 16);
                module->info.effect = raw->pluginType == kTypeEffectPlugin;
                if (module->info.name.empty()) {
                    module->info.name = pathToUtf8(file.stem());
                }
                module->info.key = module->info.name;
                if (module->info.apiMajor < 2) {
                    module->info.error = "This is an FFGL 1 plugin; NyrexVJ loads FFGL 2 plugins";
                    module->broken = true;
                } else if (!module->info.effect) {
                    module->info.error = "This plugin is a source or a mixer; NyrexVJ loads FFGL effects only";
                    module->broken = true;
                }
            }
        }
        if (!module->broken) {
            SetHostInfoStruct hostInfo{"NyrexVJ", "0.123.0"};
            module->main(kSetHostInfo, pointerMixed(&hostInfo), nullptr);
            const Mixed init = module->main(kInitialiseV2, uintMixed(0), nullptr);
            if (init.uintValue != kSuccess) {
                module->info.error = "The plugin refused to start";
                module->broken = true;
            } else {
                module->initialised = true;
            }
        }
        if (!module->broken) {
            const std::uint32_t minimumInputs = module->main(kGetPluginCaps, uintMixed(kCapMinimumInputFrames), nullptr).uintValue;
            module->setTime = module->main(kGetPluginCaps, uintMixed(kCapSetTime), nullptr).uintValue == 1u;
            if (minimumInputs != kFail && minimumInputs > 1u) {
                module->info.error = "This plugin needs more than one input picture";
                module->broken = true;
            }
        }
        if (!module->broken) {
            const std::uint32_t count = std::min<std::uint32_t>(module->main(kGetNumParameters, uintMixed(0), nullptr).uintValue, 256u);
            for (std::uint32_t p = 0; p < count; ++p) {
                ParamInfo param;
                param.index = p;
                const Mixed name = module->main(kGetParameterName, uintMixed(p), nullptr);
                param.name = failedPointer(name.pointerValue) ? std::string() : cleanName(static_cast<const char*>(name.pointerValue), 64);
                if (param.name.empty()) {
                    param.name = "Parameter " + std::to_string(p + 1);
                }
                param.type = module->main(kGetParameterType, uintMixed(p), nullptr).uintValue;
                if (param.type == kTypeOption || param.type == kTypeInteger) {
                    GetRangeStruct range{p, {0.0f, 1.0f}};
                    if (module->main(kGetRange, pointerMixed(&range), nullptr).uintValue == kSuccess && std::isfinite(range.range.min) && std::isfinite(range.range.max) && range.range.max > range.range.min) {
                        param.low = range.range.min;
                        param.high = range.range.max;
                    }
                }
                if (isMappableType(param.type)) {
                    param.defaultValue = floatFrom(module->main(kGetParameterDefault, uintMixed(p), nullptr));
                }
                module->info.params.push_back(param);
            }
            module->info.mapped = mapParams(module->info.params);
        }
        if (!module->info.error.empty()) {
            logLine("FFGL " + fileName + ": " + module->info.error);
        }
        infos_.push_back(module->info);
        modules_.push_back(std::move(module));
        ++added;
    }
    if (message.empty()) {
        message = std::to_string(added) + " FFGL plugins found";
    }
    return added;
}

bool Host::process(const std::string& key, const void* owner, GLuint inputTexture, int width, int height, const std::array<float, kMaxMappedParams>& params, double seconds, float bpm, float barPhase, GLuint& outputTexture) {
    outputTexture = 0;
    if (!enabled_ || width <= 0 || height <= 0 || inputTexture == 0) {
        return false;
    }
    Module* module = nullptr;
    for (const std::unique_ptr<Module>& candidate : modules_) {
        if (candidate->info.key == key && !candidate->broken && candidate->initialised) {
            module = candidate.get();
            break;
        }
    }
    if (module == nullptr) {
        return false;
    }
    Instance* instance = nullptr;
    for (const std::unique_ptr<Instance>& candidate : instances_) {
        if (candidate->owner == owner && candidate->module == module) {
            instance = candidate.get();
            break;
        }
    }
    if (instance == nullptr) {
        auto created = std::make_unique<Instance>();
        created->module = module;
        created->owner = owner;
        if (!created->target.create(width, height)) {
            return false;
        }
        ViewportStruct viewport{0, 0, static_cast<GLuint>(width), static_cast<GLuint>(height)};
        created->target.bind();
        const Mixed id = module->main(kInstantiateGL, pointerMixed(&viewport), nullptr);
        resetState();
        if (failedPointer(id.pointerValue)) {
            created->target.destroy();
            module->broken = true;
            for (PluginInfo& info : infos_) {
                if (info.key == key) {
                    info.error = "The plugin could not create an instance on this graphics card";
                }
            }
            logLine("FFGL " + module->info.file + ": instance failed");
            return false;
        }
        created->id = id.pointerValue;
        created->width = width;
        created->height = height;
        instances_.push_back(std::move(created));
        instance = instances_.back().get();
    }
    if (instance->width != width || instance->height != height) {
        instance->target.destroy();
        if (!instance->target.create(width, height)) {
            return false;
        }
        ViewportStruct viewport{0, 0, static_cast<GLuint>(width), static_cast<GLuint>(height)};
        module->main(kResize, pointerMixed(&viewport), instance->id);
        instance->width = width;
        instance->height = height;
    }
    instance->lastFrame = frame_;
    for (size_t slot = 0; slot < module->info.mapped.size(); ++slot) {
        const int index = module->info.mapped[slot];
        if (index < 0) {
            continue;
        }
        if (instance->sent[slot] == params[slot]) {
            continue;
        }
        const ParamInfo& param = module->info.params[static_cast<size_t>(index)];
        SetParameterStruct set{param.index, uintMixed(floatBits(toPluginValue(param, params[slot])))};
        module->main(kSetParameter, pointerMixed(&set), instance->id);
        instance->sent[slot] = params[slot];
    }
    if (module->setTime) {
        double time = seconds;
        module->main(kSetTime, pointerMixed(&time), instance->id);
    }
    SetBeatInfoStruct beat{bpm, barPhase};
    module->main(kSetBeatInfo, pointerMixed(&beat), instance->id);
    TextureStruct texture{static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), inputTexture};
    TextureStruct* textures[1] = {&texture};
    ProcessOpenGLStruct processing{1u, textures, instance->target.fbo};
    instance->target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const Mixed result = module->main(kProcessOpenGL, pointerMixed(&processing), instance->id);
    resetState();
    if (result.uintValue != kSuccess) {
        return false;
    }
    outputTexture = instance->target.texture;
    return true;
}

void Host::collect(std::uint64_t frame) {
    frame_ = frame;
    for (size_t i = 0; i < instances_.size();) {
        Instance& instance = *instances_[i];
        if (frame_ > instance.lastFrame + kInstanceIdleFrames) {
            instance.module->main(kDeinstantiateGL, uintMixed(0), instance.id);
            resetState();
            instance.target.destroy();
            instances_.erase(instances_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void Host::releaseAll() {
    for (const std::unique_ptr<Instance>& instance : instances_) {
        instance->module->main(kDeinstantiateGL, uintMixed(0), instance->id);
        instance->target.destroy();
    }
    if (!instances_.empty()) {
        resetState();
    }
    instances_.clear();
}

size_t Host::instanceCount() const {
    return instances_.size();
}


std::string& ffglMessage() {
    static std::string message;
    return message;
}

int refreshFfglEffects(std::string& message) {
    Host& host = Host::instance();
    if (!host.enabled()) {
        message = "FFGL plugins are switched off";
        return 0;
    }
    host.scan(message);
    int registered = 0;
    for (const PluginInfo& info : host.plugins()) {
        if (info.key.empty()) {
            continue;
        }
        std::vector<std::string> names;
        std::array<float, kParamCount> defaults{0.5f, 0.5f, 0.5f, 0.5f};
        for (size_t slot = 0; slot < info.mapped.size(); ++slot) {
            const int index = info.mapped[slot];
            if (index < 0) {
                names.emplace_back();
                continue;
            }
            const ParamInfo& param = info.params[static_cast<size_t>(index)];
            names.push_back(param.name);
            defaults[slot] = toUnitValue(param, param.defaultValue);
        }
        if (registerFfglEffect(info.key, info.name, names, defaults, info.error) >= 0) {
            ++registered;
        }
    }
    return registered;
}
}
