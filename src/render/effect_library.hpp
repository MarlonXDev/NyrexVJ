#pragma once

#include "core/composition.hpp"
#include "render/shader_source.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

constexpr int kNodeLiveCamera = 32;
constexpr int kNodeLiveText = 48;
constexpr int kNodeLiveVideo = 1000;

class PluginHost;

constexpr int kTransformEffect = 1;
constexpr int kSliceTransformEffect = 2;
constexpr int kSmoothTransformEffect = 3;

constexpr int kEffectAlphaLegacy = 0;
constexpr int kEffectAlphaBody = 1;
constexpr int kEffectAlphaColor = 2;

struct ParamDisplay {
    int kind = 0;
    int unit = 0;
    float low = 0.0f;
    float high = 1.0f;
    std::string group;
};

struct EffectDef {
    std::string name;
    std::array<const char*, kParamCount> paramNames;
    std::array<float, kParamCount> defaults;
    std::string body;
    bool is3d = false;
    bool usesPrevious = false;
    bool isGraph = false;
    bool isIsf = false;
    bool usesMacros = false;
    bool writesAlpha = false;
    int alphaKind = 0;
    int transformKind = 0;
    int graphSlot = -1;
    int textureReads = 0;
    std::shared_ptr<const ShaderPlan> plan{};
    std::string path{};
    std::string error{};
    long long stamp = 0;
    unsigned long long bytes = 0;
    unsigned long long hash = 0;
    bool isPlugin = false;
    std::string pluginKey{};
    bool isFfgl = false;
    std::string ffglKey{};
    std::string rateBody{};
    bool hidden = false;
    std::string nodeImage{};
    std::string nodeLut{};
    int nodeLive = -1;
    std::string nodeText{};
    bool nodeDepth = false;
    bool nodeFlux = false;
    std::array<ParamDisplay, kParamCount> display{};

    int paramCount() const;
};

struct NodeScan {
    std::vector<size_t> changed;
    int added = 0;
};

constexpr size_t kMaxIsfEffects = 64;

struct IsfScan {
    std::vector<size_t> changed;
    int added = 0;
};

struct PluginEffectScan {
    std::vector<size_t> changed;
    int added = 0;
};

constexpr size_t kMaxPluginEffects = 64;

std::string pluginEffectName(const std::string& key);
bool pluginEffectKey(const std::string& name, std::string& key);
PluginEffectScan refreshPluginEffects(const PluginHost* host);
int registerPluginEffectPlaceholder(const std::string& name);
int registerFfglEffect(const std::string& key, const std::string& name, const std::vector<std::string>& params, const std::array<float, kParamCount>& defaults, const std::string& error);
std::string ffglEffectName(const std::string& pluginName);
NodeScan refreshNodeEffects(const std::string& forceName = std::string());
IsfScan refreshIsfEffects();
std::string isfEffectName(const std::string& stem);
std::string assembleEffectSource(const std::string& body, bool writesAlpha = false);
std::string assembleMixerSource(const std::string& body);
int registerEffect(const std::string& name, const std::string& body, bool usesPrevious, const std::array<float, kParamCount>& defaults, bool usesMacros = false);
int setMonitorEffect(const std::string& body, bool usesPrevious, bool usesMacros, unsigned long long hash);

const std::vector<EffectDef>& effectLibrary();
int effectIndexByName(const std::string& name);
void setEffect(EffectSlot& slot, int effectIndex);
const std::string& effectFragmentSource(int effectIndex);
const std::string& effectFragmentSource(int effectIndex, bool rateIndependent);
const char* gradeGlsl();

}
