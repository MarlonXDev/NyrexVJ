#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nvj {

enum class MaterialShading { Standard, Glass, Custom };
constexpr int kMaterialShadingCount = 3;

enum class MaterialBlend { Opaque, Alpha, Replace };

constexpr int kMaterialShaderVersion = 1;
constexpr int kMaterialMaxParams = 8;
constexpr size_t kMaterialMaxShaderBytes = 64u * 1024u;
constexpr size_t kMaterialMaxParamNameBytes = 24;
constexpr size_t kMaterialMaxLabelBytes = 48;
constexpr size_t kMaterialMaxNameBytes = 48;
constexpr int kMaterialMaxPrograms = 16;

using MaterialValues = std::array<float, kMaterialMaxParams * 4>;

struct GlassSettings {
    float ior = 1.5f;
    float refraction = 1.0f;
    float dispersion = 0.05f;
    float fresnel = 0.5f;
    std::array<float, 3> tint{1.0f, 1.0f, 1.0f};
    float transmission = 0.95f;
    float blur = 0.0f;
};

bool operator==(const GlassSettings& a, const GlassSettings& b);
inline bool operator!=(const GlassSettings& a, const GlassSettings& b) { return !(a == b); }

constexpr float kGlassMinIor = 1.0f;
constexpr float kGlassMaxIor = 2.4f;
constexpr float kGlassMaxRefraction = 2.0f;

void clampGlass(GlassSettings& glass);

struct GlassPreset {
    const char* key;
    const char* name;
    GlassSettings settings;
};

const std::vector<GlassPreset>& glassPresets();
int glassPresetIndex(std::string_view key);

enum class GlassSlot { Ior = 0, Refraction = 1, Dispersion = 2, Fresnel = 3, Tint = 4, Transmission = 5, Blur = 6 };

MaterialValues glassValues(const GlassSettings& glass);

enum class MaterialParamKind { Float, Color };

struct MaterialParam {
    std::string name;
    std::string label;
    MaterialParamKind kind = MaterialParamKind::Float;
    float low = 0.0f;
    float high = 1.0f;
    std::array<float, 4> fallback{0.0f, 0.0f, 0.0f, 0.0f};
};

struct MaterialShaderInfo {
    bool ok = false;
    std::string error;
    int errorLine = 0;
    int version = kMaterialShaderVersion;
    std::string name;
    bool background = false;
    MaterialBlend blend = MaterialBlend::Opaque;
    std::vector<MaterialParam> params;
    std::string shared;
    std::string vertex;
    std::string fragment;
    int sharedLine = 1;
    int vertexLine = 1;
    int fragmentLine = 1;
    bool hasVertex = false;
};

bool isMaterialShaderText(std::string_view text);
MaterialShaderInfo parseMaterialShader(std::string_view text);
int materialParamIndex(const MaterialShaderInfo& info, std::string_view name);
MaterialValues materialDefaults(const MaterialShaderInfo& info);
float clampParamValue(const MaterialParam& param, float value);
std::string materialParamDefines(const MaterialShaderInfo& info);
std::string materialCompileLog(std::string_view pass, std::string_view driverLog);

const std::string& glassShaderText();
const std::string& exampleMaterialShaderText();

const char* materialShadingKey(MaterialShading shading);
bool materialShadingFromKey(std::string_view key, MaterialShading& shading);
const char* materialBlendKey(MaterialBlend blend);

}
