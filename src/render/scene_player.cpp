#include "render/scene_player.hpp"

#include "core/log.hpp"
#include "scene3d/geometry_graph.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace nvj {

namespace {

const char* kSceneVertex = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aColor;
layout(location = 4) in uvec4 aJoints;
layout(location = 5) in vec4 aWeights;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform int uSkinned;
uniform sampler2D uJointTex;
uniform int uJointBase;
uniform int uMorphCount;
uniform int uMorphVerts;
uniform sampler2D uMorphTex;
uniform int uMorphIndex[8];
uniform float uMorphWeight[8];
uniform float uInflate;
uniform float uRipple;
uniform float uDeformRadius;
uniform float uTime;
out vec3 vNormal;
out vec3 vWorld;
out vec2 vUv;
out vec4 vColor;
mat4 jointMatrix(uint joint) {
    int row = uJointBase + int(joint);
    return mat4(texelFetch(uJointTex, ivec2(0, row), 0), texelFetch(uJointTex, ivec2(1, row), 0), texelFetch(uJointTex, ivec2(2, row), 0), texelFetch(uJointTex, ivec2(3, row), 0));
}
vec3 morphFetch(int texel) {
    return texelFetch(uMorphTex, ivec2(texel % 2048, texel / 2048), 0).rgb;
}
void main() {
    vec3 position = aPos;
    vec3 normal = aNormal;
    for (int i = 0; i < 8; ++i) {
        if (i >= uMorphCount) {
            break;
        }
        int base = (uMorphIndex[i] * uMorphVerts + gl_VertexID) * 2;
        position += uMorphWeight[i] * morphFetch(base);
        normal += uMorphWeight[i] * morphFetch(base + 1);
    }
    if (uInflate != 0.0 || uRipple != 0.0) {
        float radius = max(uDeformRadius, 1e-4);
        vec3 direction = normalize(normal + vec3(1e-6));
        float shift = uInflate * 0.25;
        if (uRipple != 0.0) {
            shift += uRipple * 0.12 * sin(dot(position / radius, vec3(3.1, 4.3, 2.7)) + uTime * 5.0);
        }
        position += direction * (shift * radius);
    }
    vec4 local = vec4(position, 1.0);
    if (uSkinned != 0) {
        mat4 skin = aWeights.x * jointMatrix(aJoints.x) + aWeights.y * jointMatrix(aJoints.y) + aWeights.z * jointMatrix(aJoints.z) + aWeights.w * jointMatrix(aJoints.w);
        local = skin * local;
        normal = mat3(skin) * normal;
    }
    vec4 world = uModel * local;
    vWorld = world.xyz;
    vNormal = uNormalMat * normal;
    vUv = aUv;
    vColor = aColor;
    gl_Position = uViewProj * world;
}
)glsl";

const char* kSceneFragment = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
uniform int uOit;
uniform vec2 uOitRange;
void writeOutput(vec3 color, float alpha) {
    if (uOit != 0) {
        float depth = clamp((1.0 / gl_FragCoord.w - uOitRange.x) / max(uOitRange.y - uOitRange.x, 1e-6), 0.0, 1.0);
        float weight = alpha * clamp(0.03 / (1e-5 + depth * depth * depth * depth), 1e-2, 1e3);
        fragColor = vec4(color * alpha * weight, alpha * weight);
        fragReveal = vec4(log(1.0 - clamp(alpha, 0.0, 0.999)), 0.0, 0.0, 0.0);
    } else {
        fragColor = vec4(color, alpha);
        fragReveal = vec4(0.0);
    }
}
uniform vec4 uBase;
uniform int uHasTex;
uniform sampler2D uTex;
uniform vec3 uCamera;
uniform float uPalette;
uniform vec3 uColorA;
uniform vec3 uColorB;
uniform float uRainbow;
uniform float uTime;
uniform float uKick;
uniform int uBlend;
uniform int uSplit;
void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
    vec4 albedo = uBase * vColor;
    if (uHasTex != 0) {
        albedo *= texture(uTex, vUv);
    }
    if (uSplit == 1 && albedo.a < 0.98) {
        discard;
    }
    if (uSplit == 2 && albedo.a >= 0.98) {
        discard;
    }
    vec3 base = albedo.rgb;
    if (uPalette > 0.5) {
        float l = clamp(base.r, 0.0, 1.0);
        vec3 tint = mix(uColorA, uColorB, l);
        if (uRainbow > 0.5) {
            tint = 0.5 + 0.5 * cos(6.28318 * (l * 0.6 + uTime * 0.05 + vec3(0.0, 0.33, 0.67)));
        }
        base = tint * (0.55 + 0.7 * l);
    }
    vec3 keyDir = normalize(vec3(0.5, 0.8, 0.6));
    vec3 fillDir = normalize(vec3(-0.6, -0.2, -0.5));
    float diffuse = max(dot(n, keyDir), 0.0) * 0.85 + max(dot(n, fillDir), 0.0) * 0.25 + 0.18;
    vec3 view = normalize(uCamera - vWorld);
    float rim = pow(1.0 - max(dot(n, view), 0.0), 3.0);
    vec3 rimColor = uPalette > 0.5 ? mix(uColorA, uColorB, 0.5) : vec3(0.6);
    vec3 col = base * diffuse + rimColor * rim * (0.3 + uKick * 0.6);
    writeOutput(col, uBlend != 0 ? albedo.a : 1.0);
}
)glsl";

const char* kScenePbrFragment = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
uniform int uOit;
uniform vec2 uOitRange;
void writeOutput(vec3 color, float alpha) {
    if (uOit != 0) {
        float depth = clamp((1.0 / gl_FragCoord.w - uOitRange.x) / max(uOitRange.y - uOitRange.x, 1e-6), 0.0, 1.0);
        float weight = alpha * clamp(0.03 / (1e-5 + depth * depth * depth * depth), 1e-2, 1e3);
        fragColor = vec4(color * alpha * weight, alpha * weight);
        fragReveal = vec4(log(1.0 - clamp(alpha, 0.0, 0.999)), 0.0, 0.0, 0.0);
    } else {
        fragColor = vec4(color, alpha);
        fragReveal = vec4(0.0);
    }
}
uniform vec4 uBase;
uniform float uMetal;
uniform float uRough;
uniform vec4 uEmissive;
uniform float uBoost;
uniform int uFlags;
uniform float uCutoff;
uniform float uNormalScale;
uniform sampler2D uTex;
uniform sampler2D uTexMr;
uniform sampler2D uTexNormal;
uniform sampler2D uTexEmissive;
uniform vec3 uCamera;
uniform float uFollow;
uniform vec3 uColorA;
uniform vec3 uColorB;
uniform float uRainbow;
uniform float uTime;
uniform float uKick;
uniform float uHue;
uniform float uRoughAdd;
uniform vec2 uUvShift;
uniform int uLightCount;
uniform vec4 uLightPos[4];
uniform vec3 uLightColor[4];
uniform vec3 uSkyTop;
uniform vec3 uSkyHorizon;
uniform vec3 uSkyGround;
uniform float uSkyIntensity;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uExposure;
uniform int uSplit;
const float PI = 3.14159265;

vec3 toLinear(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(2.2));
}

vec3 skyEnv(vec3 d) {
    float h = d.y;
    vec3 c = h >= 0.0 ? mix(uSkyHorizon, uSkyTop, pow(h, 0.45)) : mix(uSkyHorizon, uSkyGround, pow(-h, 0.45));
    float sun = pow(max(dot(d, uSunDir), 0.0), 96.0);
    float card = smoothstep(0.30, 0.0, abs(h - 0.25)) * 0.55;
    c += uSunColor * sun * 5.0 + uSkyHorizon * card;
    return c * uSkyIntensity;
}

vec3 diffuseEnv(vec3 n) {
    vec3 c = mix(uSkyGround, uSkyTop, smoothstep(-0.8, 0.8, n.y));
    c = mix(c, uSkyHorizon, 0.35 * (1.0 - abs(n.y)));
    return c * uSkyIntensity;
}

vec3 envBrdf(vec3 f0, float rough, float nov) {
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
    vec4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * nov)) * r.x + r.y;
    vec2 ab = vec2(-1.04, 1.04) * a004 + r.zw;
    return f0 * ab.x + ab.y;
}

vec3 perturb(vec3 n, vec3 p, vec2 uv, vec3 m) {
    vec3 dp1 = dFdx(p);
    vec3 dp2 = dFdy(p);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, n);
    vec3 dp1perp = cross(n, dp1);
    vec3 t = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 b = dp2perp * duv1.y + dp1perp * duv2.y;
    float inv = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-12));
    return normalize(mat3(t * inv, b * inv, n) * m);
}

vec3 hueRotate(vec3 c, float turns) {
    float a = 6.28318 * turns;
    float cs = cos(a);
    float sn = sin(a);
    vec3 k = vec3(0.57735);
    return max(c * cs + cross(k, c) * sn + k * dot(k, c) * (1.0 - cs), vec3(0.0));
}

vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
    vec2 uv = vUv + uUvShift;
    vec4 albedo = uBase * vColor;
    if ((uFlags & 1) != 0) {
        vec4 t = texture(uTex, uv);
        if ((uFlags & 64) != 0) {
            t.rgb = t.a > 0.0 ? min(t.rgb / t.a, vec3(1.0)) : vec3(0.0);
        }
        albedo.rgb *= toLinear(t.rgb);
        albedo.a *= t.a;
    }
    if ((uFlags & 16) != 0 && albedo.a < uCutoff) {
        discard;
    }
    if (uSplit == 1 && albedo.a < 0.98) {
        discard;
    }
    if (uSplit == 2 && albedo.a >= 0.98) {
        discard;
    }
    float metal = uMetal;
    float rough = uRough;
    if ((uFlags & 2) != 0) {
        vec4 mr = texture(uTexMr, uv);
        rough *= mr.g;
        metal *= mr.b;
    }
    rough = clamp(rough + uRoughAdd, 0.045, 1.0);
    metal = clamp(metal, 0.0, 1.0);
    if ((uFlags & 4) != 0) {
        vec3 m = texture(uTexNormal, uv).xyz * 2.0 - 1.0;
        m.xy *= uNormalScale;
        n = perturb(n, vWorld, uv, m);
    }
    vec3 base = albedo.rgb;
    if (uFollow > 0.5) {
        float l = clamp(pow(dot(base, vec3(0.2126, 0.7152, 0.0722)), 0.4545), 0.0, 1.0);
        vec3 tint = mix(uColorA, uColorB, l);
        if (uRainbow > 0.5) {
            tint = 0.5 + 0.5 * cos(6.28318 * (l * 0.6 + uTime * 0.05 + vec3(0.0, 0.33, 0.67)));
        }
        base = toLinear(tint) * (0.1 + 0.9 * l);
    }
    vec3 emissiveTint = uEmissive.rgb;
    if (uHue != 0.0) {
        base = hueRotate(base, uHue);
        emissiveTint = hueRotate(emissiveTint, uHue);
    }
    float glowColor = max(max(uEmissive.r, uEmissive.g), uEmissive.b);
    vec3 emissive = emissiveTint * uEmissive.a;
    if ((uFlags & 8) != 0) {
        vec3 glowTexture = toLinear(texture(uTexEmissive, uv).rgb);
        emissive *= uHue != 0.0 ? hueRotate(glowTexture, uHue) : glowTexture;
    }
    emissive += glowColor > 0.001 ? emissiveTint * uBoost : base * uBoost;

    vec3 v = normalize(uCamera - vWorld);
    float nov = max(dot(n, v), 1e-4);
    vec3 f0 = mix(vec3(0.04), base, metal);
    vec3 diffuseColor = base * (1.0 - metal);
    float a = rough * rough;
    float a2 = a * a;
    vec3 color = vec3(0.0);
    for (int i = 0; i < 4; ++i) {
        if (i >= uLightCount) {
            break;
        }
        vec3 l;
        float atten = 1.0;
        if (uLightPos[i].w > 0.5) {
            vec3 d = uLightPos[i].xyz - vWorld;
            float dist2 = dot(d, d);
            l = d * inversesqrt(max(dist2, 1e-6));
            atten = 1.0 / (1.0 + dist2);
        } else {
            l = normalize(uLightPos[i].xyz);
        }
        float nol = max(dot(n, l), 0.0);
        if (nol <= 0.0) {
            continue;
        }
        vec3 h = normalize(l + v);
        float noh = max(dot(n, h), 0.0);
        float voh = max(dot(v, h), 0.0);
        float dd = noh * noh * (a2 - 1.0) + 1.0;
        float D = a2 / (PI * dd * dd);
        float vis = 0.5 / (nol * sqrt(nov * nov * (1.0 - a2) + a2) + nov * sqrt(nol * nol * (1.0 - a2) + a2));
        vec3 F = f0 + (1.0 - f0) * pow(1.0 - voh, 5.0);
        vec3 spec = D * vis * F;
        vec3 diff = (1.0 - F) * diffuseColor / PI;
        color += (diff + spec) * uLightColor[i] * atten * nol;
    }
    vec3 r = reflect(-v, n);
    vec3 specEnv = mix(skyEnv(r), diffuseEnv(r), clamp(rough * 1.15, 0.0, 1.0));
    color += diffuseColor * diffuseEnv(n) + specEnv * envBrdf(f0, rough, nov);
    color += emissive;
    color *= uExposure * (1.0 + 0.12 * uKick);
    color = aces(color);
    color = pow(color, vec3(1.0 / 2.2));
    writeOutput(color, (uFlags & 32) != 0 ? albedo.a : 1.0);
}
)glsl";

const char* kResolveFragment = R"glsl(#version 330 core
uniform sampler2D uAccum;
uniform sampler2D uReveal;
out vec4 fragColor;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 accum = texelFetch(uAccum, pixel, 0);
    if (accum.a <= 0.0) {
        discard;
    }
    float coverage = 1.0 - exp(texelFetch(uReveal, pixel, 0).r);
    fragColor = vec4(accum.rgb / accum.a, coverage);
}
)glsl";

const char* kScaleVertex = R"glsl(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

const char* kScaleFragment = R"glsl(#version 330 core
out vec4 fragColor;
void main() {
    fragColor = vec4(0.0);
}
)glsl";

const char* kMaterialCommon = R"glsl(
uniform float uBeat;
uniform float uBpm;
uniform float uBass;
uniform float uMid;
uniform float uHigh;
uniform float uLevel;
uniform float uKick;
uniform float uBeatPulse;
uniform vec4 uParam[8];
uniform vec2 uScreenSize;
uniform vec2 uPixelSize;
uniform vec3 uCamera;
uniform float uObjectRadius;
uniform vec3 uObjectCenter;
)glsl";

const char* kMaterialVertexHead = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aColor;
layout(location = 4) in uvec4 aJoints;
layout(location = 5) in vec4 aWeights;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform int uSkinned;
uniform sampler2D uJointTex;
uniform int uJointBase;
uniform int uMorphCount;
uniform int uMorphVerts;
uniform sampler2D uMorphTex;
uniform int uMorphIndex[8];
uniform float uMorphWeight[8];
uniform float uInflate;
uniform float uRipple;
uniform float uDeformRadius;
uniform float uTime;
out vec3 vNormal;
out vec3 vWorld;
out vec2 vUv;
out vec4 vColor;
mat4 jointMatrix(uint joint) {
    int row = uJointBase + int(joint);
    return mat4(texelFetch(uJointTex, ivec2(0, row), 0), texelFetch(uJointTex, ivec2(1, row), 0), texelFetch(uJointTex, ivec2(2, row), 0), texelFetch(uJointTex, ivec2(3, row), 0));
}
vec3 morphFetch(int texel) {
    return texelFetch(uMorphTex, ivec2(texel % 2048, texel / 2048), 0).rgb;
}
#define uMeshRadius uDeformRadius
)glsl";

const char* kMaterialVertexMainA = R"glsl(
void main() {
    vec3 position = aPos;
    vec3 normal = aNormal;
    for (int i = 0; i < 8; ++i) {
        if (i >= uMorphCount) {
            break;
        }
        int base = (uMorphIndex[i] * uMorphVerts + gl_VertexID) * 2;
        position += uMorphWeight[i] * morphFetch(base);
        normal += uMorphWeight[i] * morphFetch(base + 1);
    }
    if (uInflate != 0.0 || uRipple != 0.0) {
        float radius = max(uDeformRadius, 1e-4);
        vec3 direction = normalize(normal + vec3(1e-6));
        float shift = uInflate * 0.25;
        if (uRipple != 0.0) {
            shift += uRipple * 0.12 * sin(dot(position / radius, vec3(3.1, 4.3, 2.7)) + uTime * 5.0);
        }
        position += direction * (shift * radius);
    }
)glsl";

const char* kMaterialVertexMainB = R"glsl(
    vec4 local = vec4(position, 1.0);
    if (uSkinned != 0) {
        mat4 skin = aWeights.x * jointMatrix(aJoints.x) + aWeights.y * jointMatrix(aJoints.y) + aWeights.z * jointMatrix(aJoints.z) + aWeights.w * jointMatrix(aJoints.w);
        local = skin * local;
        normal = mat3(skin) * normal;
    }
    vec4 world = uModel * local;
    vWorld = world.xyz;
    vNormal = uNormalMat * normal;
    vUv = aUv;
    vColor = aColor;
    gl_Position = uViewProj * world;
}
)glsl";

const char* kMaterialFragmentHead = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
uniform float uTime;
uniform mat4 uViewProj;
uniform float uRipple;
)glsl";

const char* kMaterialFragmentHelpers = R"glsl(
uniform vec4 uBaseColor;
uniform sampler2D uTex;
uniform int uHasBaseTex;
uniform sampler2D uTexNormal;
uniform int uHasNormalTex;
uniform float uNormalScale;
uniform sampler2D uTexEmissive;
uniform int uHasEmissiveTex;
uniform vec3 uEmissiveColor;
uniform sampler2D uBackdrop;
uniform int uHasBackdrop;
uniform int uBackdropLinear;
uniform sampler2D uOwn;
uniform int uHasOwn;
uniform vec3 uSkyTop;
uniform vec3 uSkyHorizon;
uniform vec3 uSkyGround;
uniform float uSkyIntensity;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform int uBlendMode;
#define uMeshRadius uObjectRadius
struct MaterialInput {
    vec3 position;
    vec3 normal;
    vec2 uv;
    vec4 color;
    vec3 view;
    vec2 screenUv;
    float depth;
    bool frontFacing;
};
vec2 nyrexProject(vec3 world) {
    vec4 clip = uViewProj * vec4(world, 1.0);
    return clip.xy / max(clip.w, 1e-5) * 0.5 + 0.5;
}
vec3 nyrexSky(vec3 d) {
    float h = d.y;
    vec3 c = h >= 0.0 ? mix(uSkyHorizon, uSkyTop, pow(max(h, 0.0), 0.45)) : mix(uSkyHorizon, uSkyGround, pow(max(-h, 0.0), 0.45));
    float sun = pow(max(dot(d, uSunDir), 0.0), 96.0);
    c += uSunColor * sun * 5.0;
    c *= uSkyIntensity;
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    return pow(c, vec3(1.0 / 2.2));
}
vec3 nyrexPattern(vec2 uv) {
    vec2 cells = vec2(12.0, 12.0 * uScreenSize.y / max(uScreenSize.x, 1.0));
    vec2 cell = floor(uv * cells);
    float check = mod(cell.x + cell.y, 2.0);
    vec3 a = mix(vec3(0.10, 0.12, 0.18), vec3(0.20, 0.55, 0.95), clamp(uv.x, 0.0, 1.0));
    vec3 b = mix(vec3(0.95, 0.35, 0.20), vec3(0.95, 0.90, 0.85), clamp(uv.y, 0.0, 1.0));
    return mix(a, b, check * 0.85);
}
bool nyrexHasBackground() {
    return uHasBackdrop != 0;
}
vec4 nyrexBackground(vec2 uv) {
    vec2 c = clamp(uv, vec2(0.0), vec2(1.0));
    if (uHasBackdrop == 0) {
        return vec4(nyrexPattern(c), 1.0);
    }
    vec4 b = texture(uBackdrop, c);
    if (uBackdropLinear != 0 && b.a > 1e-4) {
        b.rgb = pow(max(b.rgb / b.a, vec3(0.0)), vec3(1.0 / 2.2)) * b.a;
    }
    return clamp(b, 0.0, 1.0);
}
vec4 nyrexScene(vec2 uv) {
    vec4 back = nyrexBackground(uv);
    if (uHasOwn == 0) {
        return back;
    }
    vec4 own = texture(uOwn, clamp(uv, vec2(0.0), vec2(1.0)));
    return own + back * (1.0 - clamp(own.a, 0.0, 1.0));
}
vec3 nyrexNormalMap(vec3 n, vec3 p, vec2 uv) {
    vec3 result = n;
    if (uHasNormalTex != 0) {
        vec3 m = texture(uTexNormal, uv).xyz * 2.0 - 1.0;
        m.xy *= uNormalScale;
        vec3 dp1 = dFdx(p);
        vec3 dp2 = dFdy(p);
        vec2 duv1 = dFdx(uv);
        vec2 duv2 = dFdy(uv);
        vec3 dp2perp = cross(dp2, n);
        vec3 dp1perp = cross(n, dp1);
        vec3 t = dp2perp * duv1.x + dp1perp * duv2.x;
        vec3 b = dp2perp * duv1.y + dp1perp * duv2.y;
        float inv = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-12));
        result = normalize(mat3(t * inv, b * inv, n) * m);
    }
    if (uRipple != 0.0) {
        vec3 q = p / max(uObjectRadius, 1e-4);
        vec3 wobble = vec3(sin(dot(q, vec3(3.1, 4.3, 2.7)) * 2.0 + uTime * 5.0), sin(dot(q, vec3(4.7, 2.3, 3.9)) * 2.0 + uTime * 4.0), sin(dot(q, vec3(2.9, 3.7, 4.1)) * 2.0 + uTime * 4.5));
        result = normalize(result + wobble * uRipple * 0.35);
    }
    return result;
}
vec4 nyrexBaseColor(vec2 uv) {
    vec4 c = vec4(pow(max(uBaseColor.rgb, vec3(0.0)), vec3(1.0 / 2.2)), uBaseColor.a) * vColor;
    if (uHasBaseTex != 0) {
        c *= texture(uTex, uv);
    }
    return c;
}
vec3 nyrexEmissive(vec2 uv) {
    vec3 e = uEmissiveColor;
    if (uHasEmissiveTex != 0) {
        e *= texture(uTexEmissive, uv).rgb;
    }
    return e;
}
)glsl";

const char* kMaterialFragmentMain = R"glsl(
void main() {
    MaterialInput m;
    m.position = vWorld;
    m.frontFacing = gl_FrontFacing;
    m.normal = normalize(vNormal);
    if (!gl_FrontFacing) {
        m.normal = -m.normal;
    }
    m.uv = vUv;
    m.color = vColor;
    m.view = normalize(uCamera - vWorld);
    m.screenUv = gl_FragCoord.xy * uPixelSize;
    m.depth = gl_FragCoord.z;
    vec4 c = materialFragment(m);
    if (any(isnan(c)) || any(isinf(c))) {
        c = vec4(1.0, 0.0, 1.0, 1.0);
    }
    c.rgb = clamp(c.rgb, 0.0, 64.0);
    c.a = clamp(c.a, 0.0, 1.0);
    fragColor = uBlendMode == 0 ? vec4(c.rgb, 1.0) : vec4(c.rgb * c.a, c.a);
    fragReveal = vec4(0.0);
}
)glsl";

std::string materialVertexSource(const MaterialShaderInfo& info) {
    std::string source = kMaterialVertexHead;
    source += kMaterialCommon;
    if (info.hasVertex) {
        source += materialParamDefines(info);
        if (!info.shared.empty()) {
            source += "#line " + std::to_string(info.sharedLine) + "\n" + info.shared;
        }
        source += "#line " + std::to_string(info.vertexLine) + "\n" + info.vertex;
        source += "#line 100000\n";
    }
    source += kMaterialVertexMainA;
    if (info.hasVertex) {
        source += "    position = materialVertex(position, normalize(normal + vec3(1e-6)));\n";
    }
    source += kMaterialVertexMainB;
    return source;
}

std::string materialFragmentSource(const MaterialShaderInfo& info) {
    std::string source = kMaterialFragmentHead;
    source += kMaterialCommon;
    source += kMaterialFragmentHelpers;
    source += materialParamDefines(info);
    if (!info.shared.empty()) {
        source += "#line " + std::to_string(info.sharedLine) + "\n" + info.shared;
    }
    source += "#line " + std::to_string(info.fragmentLine) + "\n" + info.fragment;
    source += "#line 100000\n";
    source += kMaterialFragmentMain;
    return source;
}

constexpr const char* kGlassName = "<glass>";

double nowMs() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count();
}

constexpr float kFov = 0.8f;

}

void SceneFrame::setAudio(const AudioFeatures& features, double beatPosition) {
    bass = features.bass;
    mid = features.mid;
    high = features.high;
    level = features.level;
    kick = features.kick;
    beat = beatPosition;
    beatPulse = nvj::beatPulse(beatPosition);
    bands = spectrumBands(features.spectrum.data(), kSpectrumBins);
}

void ScenePlayer::touch() {
    lastUse_ = nowMs();
}

double ScenePlayer::idleSeconds() const {
    return (nowMs() - lastUse_) * 0.001;
}

ScenePlayer::ScenePlayer(std::string label, Loader loader) : label_(std::move(label)), loader_(std::move(loader)) {}

ScenePlayer::~ScenePlayer() {
    cancel_.store(true);
    if (pending_.valid()) {
        pending_.wait();
    }
    freeGpu();
}

void ScenePlayer::start() {
    if (state_ != SceneState::Idle) {
        return;
    }
    state_ = SceneState::Loading;
    cancel_.store(false);
    pending_ = std::async(std::launch::async, [loader = loader_, &flag = cancel_]() {
        const double begin = nowMs();
        GltfLimits limits;
        limits.cancel = &flag;
        limits.allowGraphs = geometryGraphsEnabled();
        GltfResult result = loader(limits);
        result.milliseconds = nowMs() - begin;
        return result;
    });
}

SceneState ScenePlayer::poll() {
    if (state_ == SceneState::Idle) {
        start();
    }
    if (state_ != SceneState::Loading) {
        return state_;
    }
    if (pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return state_;
    }
    GltfResult result;
    try {
        result = pending_.get();
    } catch (const std::exception& e) {
        result.ok = false;
        result.error = e.what();
    }
    loadMs_ = result.milliseconds;
    warnings_ = result.warnings;
    if (!result.ok) {
        error_ = result.error;
        state_ = SceneState::Failed;
        logLine("3D scene '" + label_ + "' could not be loaded: " + error_);
        return state_;
    }
    scene_ = std::move(result.scene);
    const double uploadStart = nowMs();
    if (!upload()) {
        state_ = SceneState::Failed;
        logLine("3D scene '" + label_ + "' could not be uploaded: " + error_);
        return state_;
    }
    uploadMs_ = nowMs() - uploadStart;
    state_ = SceneState::Ready;
    lastUse_ = nowMs();
    for (const std::string& warning : warnings_) {
        logLine("3D scene '" + label_ + "': " + warning);
    }
    logLine("3D scene '" + label_ + "' ready: " + std::to_string(stats_.vertices) + " vertices, " + std::to_string(stats_.triangles) + " triangles, " + std::to_string(stats_.gpuBytes / 1024) + " KiB GPU, load " + std::to_string(static_cast<int>(loadMs_)) + " ms");
    return state_;
}

bool ScenePlayer::wait() {
    if (state_ == SceneState::Idle) {
        start();
    }
    if (state_ == SceneState::Loading && pending_.valid()) {
        pending_.wait();
    }
    return poll() == SceneState::Ready;
}

void ScenePlayer::cancel() {
    if (state_ == SceneState::Loading) {
        cancel_.store(true);
    }
}

void ScenePlayer::retry() {
    if (state_ == SceneState::Failed) {
        release();
    }
}

void ScenePlayer::release() {
    cancel_.store(true);
    if (pending_.valid()) {
        pending_.wait();
        pending_ = std::future<GltfResult>();
    }
    freeGpu();
    scene_ = Scene{};
    state_ = SceneState::Idle;
    error_.clear();
}

void ScenePlayer::freeGpu() {
    for (GpuMesh& mesh : meshes_) {
        if (mesh.vao) {
            glDeleteVertexArrays(1, &mesh.vao);
        }
        if (mesh.vbo) {
            glDeleteBuffers(1, &mesh.vbo);
        }
        if (mesh.ebo) {
            glDeleteBuffers(1, &mesh.ebo);
        }
        if (mesh.skinVbo) {
            glDeleteBuffers(1, &mesh.skinVbo);
        }
        if (mesh.morphTex) {
            glDeleteTextures(1, &mesh.morphTex);
        }
    }
    meshes_.clear();
    if (!textures_.empty()) {
        glDeleteTextures(static_cast<GLsizei>(textures_.size()), textures_.data());
        textures_.clear();
        premultiplied_.clear();
    }
}

void ScenePlayer::uploadMorph(const SceneMesh& mesh, GpuMesh& gpu) {
    constexpr int kWidth = 2048;
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    const size_t vertices = mesh.positions.size();
    const size_t targets = std::min(mesh.targets.size(), kSceneMaxMorphTargets);
    const size_t texels = vertices * targets * 2;
    const size_t rows = (texels + kWidth - 1) / kWidth;
    if (rows > static_cast<size_t>(maxSize)) {
        warnings_.push_back("the morph targets of a mesh are too large for this graphics card and are ignored");
        return;
    }
    glGenTextures(1, &gpu.morphTex);
    glBindTexture(GL_TEXTURE_2D, gpu.morphTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, kWidth, static_cast<GLsizei>(rows), 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    constexpr size_t kChunkRows = 128;
    std::vector<float> chunk(static_cast<size_t>(kWidth) * kChunkRows * 3);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (size_t row = 0; row < rows; row += kChunkRows) {
        const size_t count = std::min(kChunkRows, rows - row);
        std::fill(chunk.begin(), chunk.end(), 0.0f);
        for (size_t r = 0; r < count; ++r) {
            for (size_t x = 0; x < static_cast<size_t>(kWidth); ++x) {
                const size_t texel = (row + r) * kWidth + x;
                if (texel >= texels) {
                    break;
                }
                const size_t pair = texel / 2;
                const size_t target = pair / vertices;
                const size_t vertex = pair % vertices;
                const SceneMorphTarget& source = mesh.targets[target];
                const std::vector<Vec3>& list = texel % 2 == 0 ? source.positions : source.normals;
                if (list.empty()) {
                    continue;
                }
                float* out = &chunk[(r * kWidth + x) * 3];
                out[0] = list[vertex].x;
                out[1] = list[vertex].y;
                out[2] = list[vertex].z;
            }
        }
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, static_cast<GLint>(row), kWidth, static_cast<GLsizei>(count), GL_RGB, GL_FLOAT, chunk.data());
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    gpu.morphTargets = static_cast<int>(targets);
}

bool ScenePlayer::upload() {
    stats_ = sceneStats(scene_);
    if (stats_.gpuBytes > kSceneMaxGpuBytes) {
        error_ = "the scene needs about " + std::to_string(stats_.gpuBytes / (1024 * 1024)) + " MiB of graphics memory, the limit is " + std::to_string(kSceneMaxGpuBytes / (1024 * 1024)) + " MiB";
        return false;
    }
    animation_ = scene_.animations.empty() ? -1 : 0;
    const SceneSphere sphere = sceneSphere(scene_, animation_, animation_ >= 0 ? 12 : 1);
    if (!sphere.valid) {
        error_ = "the scene has no geometry";
        return false;
    }
    center_ = sphere.center;
    radius_ = sphere.radius;

    while (glGetError() != GL_NO_ERROR) {
    }
    const std::vector<bool> premultipliedImage = premultipliedImages(scene_);
    premultiplied_.assign(scene_.images.size(), 0);
    size_t imageIndex = 0;
    for (const SceneImage& image : scene_.images) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        const bool premultiply = premultipliedImage[imageIndex];
        premultiplied_[imageIndex] = premultiply ? 1 : 0;
        ++imageIndex;
        if (premultiply) {
            const std::vector<uint8_t> converted = premultiplyRgba(image.rgba);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, converted.data());
        } else {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
        }
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        textures_.push_back(id);
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    constexpr size_t stride = kSceneVertexFloats * sizeof(float);
    for (const SceneMesh& mesh : scene_.meshes) {
        std::vector<float> data(mesh.positions.size() * kSceneVertexFloats);
        for (size_t i = 0; i < mesh.positions.size(); ++i) {
            float* v = &data[i * kSceneVertexFloats];
            v[0] = mesh.positions[i].x;
            v[1] = mesh.positions[i].y;
            v[2] = mesh.positions[i].z;
            v[3] = mesh.normals[i].x;
            v[4] = mesh.normals[i].y;
            v[5] = mesh.normals[i].z;
            v[6] = mesh.uvs.empty() ? 0.0f : mesh.uvs[i * 2];
            v[7] = mesh.uvs.empty() ? 0.0f : mesh.uvs[i * 2 + 1];
            for (size_t c = 0; c < 4; ++c) {
                v[8 + c] = mesh.colors.empty() ? 1.0f : mesh.colors[i * 4 + c];
            }
        }
        GpuMesh gpu;
        gpu.indexCount = static_cast<GLsizei>(mesh.indices.size());
        gpu.vertexCount = static_cast<GLsizei>(mesh.positions.size());
        gpu.material = mesh.material;
        Vec3 low = mesh.positions[0];
        Vec3 high = mesh.positions[0];
        for (const Vec3& point : mesh.positions) {
            low = {std::min(low.x, point.x), std::min(low.y, point.y), std::min(low.z, point.z)};
            high = {std::max(high.x, point.x), std::max(high.y, point.y), std::max(high.z, point.z)};
        }
        gpu.centre = (low + high) * 0.5f;
        gpu.radius = std::max(length((high - low) * 0.5f), 1e-4f);
        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(float)), data.data(), GL_STATIC_DRAW);
        const int widths[4] = {3, 3, 2, 4};
        size_t offset = 0;
        for (int a = 0; a < 4; ++a) {
            glEnableVertexAttribArray(static_cast<GLuint>(a));
            glVertexAttribPointer(static_cast<GLuint>(a), widths[a], GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride), reinterpret_cast<const void*>(offset * sizeof(float)));
            offset += static_cast<size_t>(widths[a]);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(uint32_t)), mesh.indices.data(), GL_STATIC_DRAW);
        if (!mesh.joints.empty()) {
            std::vector<uint16_t> skinData(mesh.positions.size() * 8);
            for (size_t i = 0; i < mesh.positions.size(); ++i) {
                for (size_t k = 0; k < 4; ++k) {
                    skinData[i * 8 + k] = mesh.joints[i * 4 + k];
                    skinData[i * 8 + 4 + k] = static_cast<uint16_t>(std::lround(std::clamp(mesh.weights[i * 4 + k], 0.0f, 1.0f) * 65535.0f));
                }
            }
            glGenBuffers(1, &gpu.skinVbo);
            glBindBuffer(GL_ARRAY_BUFFER, gpu.skinVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(skinData.size() * sizeof(uint16_t)), skinData.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(4);
            glVertexAttribIPointer(4, 4, GL_UNSIGNED_SHORT, 16, nullptr);
            glEnableVertexAttribArray(5);
            glVertexAttribPointer(5, 4, GL_UNSIGNED_SHORT, GL_TRUE, 16, reinterpret_cast<const void*>(8));
            gpu.skinned = true;
        }
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (!mesh.targets.empty()) {
            uploadMorph(mesh, gpu);
        }
        meshes_.push_back(gpu);
    }
    if (glGetError() == GL_OUT_OF_MEMORY) {
        error_ = "the graphics card ran out of memory";
        freeGpu();
        return false;
    }
    for (SceneMesh& mesh : scene_.meshes) {
        mesh.rememberAnimationData();
        std::vector<Vec3>().swap(mesh.positions);
        std::vector<Vec3>().swap(mesh.normals);
        std::vector<float>().swap(mesh.uvs);
        std::vector<float>().swap(mesh.colors);
        std::vector<uint32_t>().swap(mesh.indices);
        std::vector<uint16_t>().swap(mesh.joints);
        std::vector<float>().swap(mesh.weights);
        std::vector<SceneMorphTarget>().swap(mesh.targets);
    }
    std::vector<SceneImage>().swap(scene_.images);
    return true;
}

void SceneRenderer::locate(Program& p) {
    const auto at = [&](const char* name) { return glGetUniformLocation(p.id, name); };
    p.viewProj = at("uViewProj");
    p.model = at("uModel");
    p.normalMat = at("uNormalMat");
    p.base = at("uBase");
    p.hasTex = at("uHasTex");
    p.tex = at("uTex");
    p.camera = at("uCamera");
    p.palette = at("uPalette");
    p.colorA = at("uColorA");
    p.colorB = at("uColorB");
    p.rainbow = at("uRainbow");
    p.time = at("uTime");
    p.kick = at("uKick");
    p.hue = at("uHue");
    p.roughAdd = at("uRoughAdd");
    p.uvShift = at("uUvShift");
    p.inflate = at("uInflate");
    p.ripple = at("uRipple");
    p.deformRadius = at("uDeformRadius");
    p.metal = at("uMetal");
    p.rough = at("uRough");
    p.emissive = at("uEmissive");
    p.boost = at("uBoost");
    p.flags = at("uFlags");
    p.cutoff = at("uCutoff");
    p.normalScale = at("uNormalScale");
    p.texMr = at("uTexMr");
    p.texNormal = at("uTexNormal");
    p.texEmissive = at("uTexEmissive");
    p.follow = at("uFollow");
    p.lightCount = at("uLightCount");
    p.lightPos = at("uLightPos");
    p.lightColor = at("uLightColor");
    p.skyTop = at("uSkyTop");
    p.skyHorizon = at("uSkyHorizon");
    p.skyGround = at("uSkyGround");
    p.skyIntensity = at("uSkyIntensity");
    p.sunDir = at("uSunDir");
    p.sunColor = at("uSunColor");
    p.exposure = at("uExposure");
    p.blend = at("uBlend");
    p.split = at("uSplit");
    p.oit = at("uOit");
    p.oitRange = at("uOitRange");
    p.skinned = at("uSkinned");
    p.jointTex = at("uJointTex");
    p.jointBase = at("uJointBase");
    p.morphCount = at("uMorphCount");
    p.morphVerts = at("uMorphVerts");
    p.morphTex = at("uMorphTex");
    p.morphIndex = at("uMorphIndex");
    p.morphWeight = at("uMorphWeight");
}

bool SceneRenderer::init() {
    std::string error;
    classic_.id = buildProgram(kSceneVertex, kSceneFragment, &error);
    if (!classic_.id) {
        logLine("3D scene shader failed: " + error);
        return false;
    }
    locate(classic_);
    pbr_.id = buildProgram(kSceneVertex, kScenePbrFragment, &error);
    if (!pbr_.id) {
        logLine("3D PBR shader failed: " + error);
    } else {
        locate(pbr_);
    }
    scaleProgram_ = buildProgram(kScaleVertex, kScaleFragment, &error);
    if (!scaleProgram_) {
        logLine("3D scene opacity shader failed: " + error);
    } else {
        glGenVertexArrays(1, &scaleVao_);
    }
    if (scaleVao_) {
        resolveProgram_ = buildProgram(kScaleVertex, kResolveFragment, &error);
        if (!resolveProgram_) {
            logLine("3D weighted blending shader failed: " + error);
        } else {
            resolveAccum_ = glGetUniformLocation(resolveProgram_, "uAccum");
            resolveReveal_ = glGetUniformLocation(resolveProgram_, "uReveal");
        }
    }
    glGenTextures(1, &jointTexture_);
    glBindTexture(GL_TEXTURE_2D, jointTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, static_cast<GLsizei>(kSceneMaxJointsPerFrame), 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glassInfo_ = parseMaterialShader(glassShaderText());
    if (!glassInfo_.ok) {
        logLine("3D glass material description failed: " + glassInfo_.error);
    }
    return true;
}

void SceneRenderer::releaseWeighted(Surface& surface) {
    if (surface.weightedFbo) {
        glDeleteFramebuffers(1, &surface.weightedFbo);
    }
    if (surface.weightedAccum) {
        glDeleteTextures(1, &surface.weightedAccum);
    }
    if (surface.weightedReveal) {
        glDeleteTextures(1, &surface.weightedReveal);
    }
    surface.weightedFbo = 0;
    surface.weightedAccum = 0;
    surface.weightedReveal = 0;
    surface.weightedWidth = 0;
    surface.weightedHeight = 0;
}

bool SceneRenderer::prepareWeighted(Surface& surface) {
    if (!resolveProgram_ || weightedFailed_) {
        return false;
    }
    if (surface.weightedFbo && surface.weightedWidth == surface.width && surface.weightedHeight == surface.height) {
        surface.weightedUsed = frame_;
        return true;
    }
    releaseWeighted(surface);
    while (glGetError() != GL_NO_ERROR) {
    }
    glGenFramebuffers(1, &surface.weightedFbo);
    glGenTextures(1, &surface.weightedAccum);
    glGenTextures(1, &surface.weightedReveal);
    const auto allocate = [&](GLuint texture, GLint internalFormat, GLenum format) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, surface.width, surface.height, 0, format, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    allocate(surface.weightedAccum, GL_RGBA16F, GL_RGBA);
    allocate(surface.weightedReveal, GL_R16F, GL_RED);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.weightedFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface.weightedAccum, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, surface.weightedReveal, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, surface.depth);
    const GLenum buffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, buffers);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR;
    glBindFramebuffer(GL_FRAMEBUFFER, surface.fbo);
    if (!complete) {
        logLine("3D weighted blending is not available on this graphics card (float render targets are incomplete), translucent objects are sorted instead");
        releaseWeighted(surface);
        weightedFailed_ = true;
        return false;
    }
    surface.weightedWidth = surface.width;
    surface.weightedHeight = surface.height;
    surface.weightedUsed = frame_;
    return true;
}

void SceneRenderer::resolveWeighted(const Surface& surface, bool alphaOutput) {
    glBindFramebuffer(GL_FRAMEBUFFER, surface.fbo);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    if (alphaOutput) {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    }
    glUseProgram(resolveProgram_);
    glUniform1i(resolveAccum_, 0);
    glUniform1i(resolveReveal_, 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, surface.weightedReveal);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, surface.weightedAccum);
    glBindVertexArray(scaleVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_BLEND);
}

size_t SceneRenderer::weightedBytes() const {
    size_t total = 0;
    for (const Surface* surface : {&main_, &thumb_, &editor_}) {
        total += static_cast<size_t>(surface->weightedWidth) * static_cast<size_t>(surface->weightedHeight) * 10;
    }
    for (const Surface& surface : worlds_) {
        total += static_cast<size_t>(surface.weightedWidth) * static_cast<size_t>(surface.weightedHeight) * 10;
    }
    return total;
}

void SceneRenderer::destroy(Surface& surface) {
    releaseWeighted(surface);
    releaseCopy(surface);
    if (surface.fbo) {
        glDeleteFramebuffers(1, &surface.fbo);
    }
    if (surface.depth) {
        glDeleteRenderbuffers(1, &surface.depth);
    }
    surface = Surface{};
}

void SceneRenderer::scaleOutput(float factor) {
    if (!scaleProgram_ || !scaleVao_) {
        return;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendColor(factor, factor, factor, factor);
    glBlendFunc(GL_ZERO, GL_CONSTANT_COLOR);
    glUseProgram(scaleProgram_);
    glBindVertexArray(scaleVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

void SceneRenderer::shutdown() {
    if (scaleProgram_) {
        glDeleteProgram(scaleProgram_);
        scaleProgram_ = 0;
    }
    if (scaleVao_) {
        glDeleteVertexArrays(1, &scaleVao_);
        scaleVao_ = 0;
    }
    if (resolveProgram_) {
        glDeleteProgram(resolveProgram_);
        resolveProgram_ = 0;
    }
    weightedFailed_ = false;
    if (jointTexture_) {
        glDeleteTextures(1, &jointTexture_);
        jointTexture_ = 0;
    }
    destroy(main_);
    destroy(thumb_);
    destroy(editor_);
    for (Surface& surface : worlds_) {
        destroy(surface);
    }
    resetWorlds();
    releaseMaterials();
    for (Program* program : {&classic_, &pbr_}) {
        if (program->id) {
            glDeleteProgram(program->id);
        }
        *program = Program{};
    }
}

size_t SceneRenderer::worldDepthBytes() const {
    size_t total = 0;
    for (const Surface& surface : worlds_) {
        total += static_cast<size_t>(surface.width) * static_cast<size_t>(surface.height) * 4;
    }
    return total;
}

size_t SceneRenderer::depthBytes() const {
    size_t total = worldDepthBytes();
    for (const Surface* surface : {&main_, &thumb_, &editor_}) {
        total += static_cast<size_t>(surface->width) * static_cast<size_t>(surface->height) * 4;
    }
    return total;
}

void SceneRenderer::resetWorlds() {
    for (WorldState& state : worldState_) {
        state.valid = false;
    }
}

void SceneRenderer::beginFrame() {
    ++frame_;
    resetWorlds();
    constexpr uint64_t kIdleFrames = 180;
    for (size_t i = 0; i < worlds_.size(); ++i) {
        if (worlds_[i].fbo && frame_ > worldUsed_[i] + kIdleFrames) {
            destroy(worlds_[i]);
        }
    }
    for (Surface* surface : {&main_, &thumb_, &editor_}) {
        if (surface->weightedFbo && frame_ > surface->weightedUsed + kIdleFrames) {
            releaseWeighted(*surface);
        }
        if (surface->copyFbo && frame_ > surface->copyUsed + kIdleFrames) {
            releaseCopy(*surface);
        }
    }
    for (Surface& surface : worlds_) {
        if (surface.copyFbo && frame_ > surface.copyUsed + kIdleFrames) {
            releaseCopy(surface);
        }
    }
    for (Surface& surface : worlds_) {
        if (surface.weightedFbo && frame_ > surface.weightedUsed + kIdleFrames) {
            releaseWeighted(surface);
        }
    }
}

SceneRenderer::LightSetup SceneRenderer::makeLights(const Scene& scene, const SceneAudio& audio) {
    LightSetup setup;
    bool sunSet = false;
    const auto addLight = [&](bool point, Vec3 position, std::array<float, 3> color, float intensity) {
        if (setup.count >= static_cast<int>(kSceneMaxLights)) {
            return;
        }
        const size_t at = static_cast<size_t>(setup.count);
        setup.positions[at * 4 + 0] = position.x;
        setup.positions[at * 4 + 1] = position.y;
        setup.positions[at * 4 + 2] = position.z;
        setup.positions[at * 4 + 3] = point ? 1.0f : 0.0f;
        for (size_t c = 0; c < 3; ++c) {
            setup.colors[at * 3 + c] = color[c] * intensity;
        }
        if (!point && !sunSet) {
            setup.sunDir = normalize(position);
            setup.sunColor = color;
            sunSet = true;
        }
        ++setup.count;
    };
    if (scene.lights.empty()) {
        addLight(false, {0.5f, 0.8f, 0.6f}, {1.0f, 0.96f, 0.9f}, 3.2f);
        addLight(false, {-0.6f, -0.2f, -0.5f}, {0.6f, 0.7f, 1.0f}, 0.8f);
        addLight(false, {0.0f, 0.3f, -1.0f}, {1.0f, 1.0f, 1.0f}, 1.5f);
    } else {
        for (const SceneLight& light : scene.lights) {
            const float reactive = std::max(1.0f + bindingSum(light.bindings, BindTarget::Light, audio), 0.0f);
            addLight(light.point, light.position, light.color, light.intensity * reactive);
        }
    }
    setup.skyTop = {scene.sky.top[0], scene.sky.top[1], scene.sky.top[2]};
    setup.skyHorizon = {scene.sky.horizon[0], scene.sky.horizon[1], scene.sky.horizon[2]};
    setup.skyGround = {scene.sky.ground[0], scene.sky.ground[1], scene.sky.ground[2]};
    setup.skyIntensity = scene.sky.intensity;
    setup.exposure = scene.exposure;
    return setup;
}

void SceneRenderer::releaseCopy(Surface& surface) {
    if (surface.copyFbo) {
        glDeleteFramebuffers(1, &surface.copyFbo);
    }
    if (surface.copyTexture) {
        glDeleteTextures(1, &surface.copyTexture);
    }
    surface.copyFbo = 0;
    surface.copyTexture = 0;
    surface.copyWidth = 0;
    surface.copyHeight = 0;
}

bool SceneRenderer::prepareCopy(Surface& surface) {
    if (surface.copyFbo && surface.copyWidth == surface.width && surface.copyHeight == surface.height) {
        surface.copyUsed = frame_;
        return true;
    }
    releaseCopy(surface);
    while (glGetError() != GL_NO_ERROR) {
    }
    glGenFramebuffers(1, &surface.copyFbo);
    glGenTextures(1, &surface.copyTexture);
    glBindTexture(GL_TEXTURE_2D, surface.copyTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, surface.width, surface.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.copyFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface.copyTexture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR;
    glBindFramebuffer(GL_FRAMEBUFFER, surface.fbo);
    if (!complete) {
        logLine("3D material snapshot target is incomplete, glass and shader materials do not see the objects of their own scene");
        releaseCopy(surface);
        return false;
    }
    surface.copyWidth = surface.width;
    surface.copyHeight = surface.height;
    surface.copyUsed = frame_;
    return true;
}

size_t SceneRenderer::snapshotBytes() const {
    size_t total = 0;
    for (const Surface* surface : {&main_, &thumb_, &editor_}) {
        total += static_cast<size_t>(surface->copyWidth) * static_cast<size_t>(surface->copyHeight) * 4;
    }
    for (const Surface& surface : worlds_) {
        total += static_cast<size_t>(surface.copyWidth) * static_cast<size_t>(surface.copyHeight) * 4;
    }
    return total;
}

void SceneRenderer::locateMaterial(MaterialProgram& m) {
    const auto at = [&](const char* name) { return glGetUniformLocation(m.base.id, name); };
    m.params = at("uParam");
    m.beat = at("uBeat");
    m.bpm = at("uBpm");
    m.bass = at("uBass");
    m.mid = at("uMid");
    m.high = at("uHigh");
    m.level = at("uLevel");
    m.beatPulse = at("uBeatPulse");
    m.screenSize = at("uScreenSize");
    m.pixelSize = at("uPixelSize");
    m.objectRadius = at("uObjectRadius");
    m.objectCenter = at("uObjectCenter");
    m.baseColor = at("uBaseColor");
    m.hasBaseTex = at("uHasBaseTex");
    m.hasNormalTex = at("uHasNormalTex");
    m.emissiveColor = at("uEmissiveColor");
    m.hasEmissiveTex = at("uHasEmissiveTex");
    m.backdrop = at("uBackdrop");
    m.hasBackdrop = at("uHasBackdrop");
    m.backdropLinear = at("uBackdropLinear");
    m.own = at("uOwn");
    m.hasOwn = at("uHasOwn");
    m.blendMode = at("uBlendMode");
}

GLuint SceneRenderer::compileMaterial(const std::string& text, const MaterialShaderInfo& info, std::string& log) {
    (void)text;
    StageLogs logs;
    const GLuint id = buildProgramStages(materialVertexSource(info), materialFragmentSource(info), logs);
    if (!id) {
        log.clear();
        if (!logs.vertex.empty()) {
            log += materialCompileLog("Vertex", logs.vertex);
        }
        if (!logs.fragment.empty()) {
            log += materialCompileLog("Fragment", logs.fragment);
        }
        if (!logs.link.empty()) {
            log += "Link:\n" + logs.link + "\n";
        }
        if (log.empty()) {
            log = "The graphics driver did not accept the material shader";
        }
        if (log.size() > 8192) {
            log.resize(8192);
        }
    }
    return id;
}

const SceneRenderer::MaterialProgram* SceneRenderer::materialProgram(const std::string& name, const std::string& text, const MaterialShaderInfo& info) {
    const uint64_t hash = static_cast<uint64_t>(std::hash<std::string>{}(name + '\n' + text));
    const auto lastGood = [&]() -> const MaterialProgram* {
        const auto good = lastGood_.find(name);
        if (good == lastGood_.end()) {
            return nullptr;
        }
        const auto program = materialPrograms_.find(good->second);
        if (program == materialPrograms_.end()) {
            return nullptr;
        }
        program->second.used = frame_;
        return &program->second;
    };
    const auto known = materialPrograms_.find(hash);
    if (known != materialPrograms_.end()) {
        known->second.used = frame_;
        lastGood_[name] = hash;
        materialErrors_.erase(name);
        return &known->second;
    }
    const auto failed = failedHashes_.find(hash);
    if (failed != failedHashes_.end()) {
        materialErrors_[name] = failed->second;
        return lastGood();
    }
    if (!info.ok) {
        const std::string message = "0:" + std::to_string(std::max(info.errorLine, 1)) + ": error: " + info.error + "\n";
        if (failedHashes_.size() > 64) {
            failedHashes_.clear();
        }
        failedHashes_[hash] = message;
        materialErrors_[name] = message;
        return lastGood();
    }
    std::string log;
    const GLuint id = compileMaterial(text, info, log);
    if (!id) {
        if (failedHashes_.size() > 64) {
            failedHashes_.clear();
        }
        failedHashes_[hash] = log;
        materialErrors_[name] = log;
        logLine("3D material shader '" + name + "' does not compile" + (lastGood() ? ", the last working version keeps running" : ", the standard material is used"));
        return lastGood();
    }
    MaterialProgram program;
    program.base.id = id;
    locate(program.base);
    locateMaterial(program);
    program.name = name;
    program.blend = info.blend;
    program.background = info.background;
    program.used = frame_;
    GLint previousProgram = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glUseProgram(id);
    glUniform1i(program.base.tex, 0);
    glUniform1i(program.base.texNormal, 2);
    glUniform1i(program.base.texEmissive, 3);
    glUniform1i(program.base.jointTex, 4);
    glUniform1i(program.base.morphTex, 5);
    glUniform1i(program.backdrop, 6);
    glUniform1i(program.own, 7);
    glUseProgram(static_cast<GLuint>(previousProgram));
    materialPrograms_[hash] = program;
    lastGood_[name] = hash;
    materialErrors_.erase(name);
    while (materialPrograms_.size() > static_cast<size_t>(kMaterialMaxPrograms)) {
        auto oldest = materialPrograms_.end();
        for (auto it = materialPrograms_.begin(); it != materialPrograms_.end(); ++it) {
            bool isGood = false;
            for (const auto& [goodName, goodHash] : lastGood_) {
                isGood = isGood || goodHash == it->first;
            }
            if (!isGood && it->first != hash && (oldest == materialPrograms_.end() || it->second.used < oldest->second.used)) {
                oldest = it;
            }
        }
        if (oldest == materialPrograms_.end()) {
            for (auto it = materialPrograms_.begin(); it != materialPrograms_.end(); ++it) {
                if (it->first != hash && (oldest == materialPrograms_.end() || it->second.used < oldest->second.used)) {
                    oldest = it;
                }
            }
        }
        if (oldest == materialPrograms_.end()) {
            break;
        }
        for (auto good = lastGood_.begin(); good != lastGood_.end();) {
            good = good->second == oldest->first ? lastGood_.erase(good) : std::next(good);
        }
        glDeleteProgram(oldest->second.base.id);
        materialPrograms_.erase(oldest);
    }
    return &materialPrograms_[hash];
}

void SceneRenderer::releaseMaterials() {
    for (auto& [hash, program] : materialPrograms_) {
        if (program.base.id) {
            glDeleteProgram(program.base.id);
        }
    }
    materialPrograms_.clear();
    lastGood_.clear();
    failedHashes_.clear();
    materialErrors_.clear();
}

std::string SceneRenderer::checkMaterialShader(const std::string& text) {
    const MaterialShaderInfo info = parseMaterialShader(text);
    if (!info.ok) {
        return "Material:\n0:" + std::to_string(std::max(info.errorLine, 1)) + ": error: " + info.error + "\n";
    }
    std::string log;
    const GLuint id = compileMaterial(text, info, log);
    if (!id) {
        return log;
    }
    glDeleteProgram(id);
    return std::string();
}

std::string SceneRenderer::materialShaderError(const std::string& name) const {
    const auto found = materialErrors_.find(name);
    return found == materialErrors_.end() ? std::string() : found->second;
}

bool SceneRenderer::prepare(Surface& surface, const RenderTarget& target) {
    if (!surface.fbo) {
        glGenFramebuffers(1, &surface.fbo);
        glGenRenderbuffers(1, &surface.depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, surface.fbo);
    bool changed = false;
    if (surface.width != target.width || surface.height != target.height) {
        glBindRenderbuffer(GL_RENDERBUFFER, surface.depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, target.width, target.height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, surface.depth);
        surface.width = target.width;
        surface.height = target.height;
        changed = true;
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    if (surface.color != target.texture) {
        surface.color = target.texture;
        changed = true;
    }
    if (changed && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        logLine("3D scene framebuffer is incomplete");
        surface.color = 0;
        surface.width = 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    return true;
}

void SceneRenderer::draw(const ScenePlayer& player, const SceneFrame& frame, const RenderTarget& target) {
    if (!classic_.id || player.state() != SceneState::Ready || !target.texture) {
        return;
    }
    const Scene& scene = player.scene_;
    materialDraws_ = 0;
    materialFallbacks_ = 0;
    lastBackdropUsed_ = false;
    lastSnapshot_ = false;
    const bool usePbr = scene.shading == Shading::Pbr && pbr_.id != 0;
    const Program& p = usePbr ? pbr_ : classic_;
    int worldIndex = -1;
    bool worldOwner = false;
    if (frame.world >= 1 && frame.world <= kWorldCount && !frame.editor) {
        const size_t candidate = static_cast<size_t>(frame.world - 1);
        if (frame.worldOwner) {
            worldIndex = static_cast<int>(candidate);
            worldOwner = true;
            worldState_[candidate].valid = false;
        } else if (worldState_[candidate].valid && worlds_[candidate].width == target.width && worlds_[candidate].height == target.height) {
            worldIndex = static_cast<int>(candidate);
        }
    }
    const bool shared = worldIndex >= 0;
    const bool member = shared && !worldOwner;
    Surface& surface = shared ? worlds_[static_cast<size_t>(worldIndex)] : (frame.editor ? editor_ : (target.width >= 512 ? main_ : thumb_));
    if (!prepare(surface, target)) {
        return;
    }
    if (shared) {
        worldUsed_[static_cast<size_t>(worldIndex)] = frame_;
    }
    lastShared_ = shared;
    const SceneBackground& background = scene.background;
    const bool transparentBackground = background.transparent && !frame.solidBackground;
    const bool alphaOutput = transparentBackground || member;
    lastAlpha_ = alphaOutput;
    glViewport(0, 0, target.width, target.height);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    if (alphaOutput) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    } else {
        glClearColor(background.color[0], background.color[1], background.color[2], 1.0f);
    }
    glClearDepth(1.0);
    glClear(member ? GL_COLOR_BUFFER_BIT : (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT));

    SceneAudio audio;
    audio.bass = frame.bass;
    audio.mid = frame.mid;
    audio.high = frame.high;
    audio.level = frame.level;
    audio.kick = frame.kick;
    audio.beat = frame.beatPulse;
    audio.bands = frame.bands;
    audio.materials = frame.materialBindings;

    const WorldState* ownerState = member ? &worldState_[static_cast<size_t>(worldIndex)] : nullptr;
    const bool moves = frame.cameraMoves;
    const SceneCamera& camera = activeSceneCamera(scene, frame.beat);
    Mat4 viewProj;
    Vec3 eye;
    Vec3 forward;
    float nearPlane = 0.01f;
    float farPlane = 100.0f;
    if (member) {
        viewProj = ownerState->viewProj;
        eye = ownerState->eye;
        forward = ownerState->forward;
        nearPlane = ownerState->nearPlane;
        farPlane = ownerState->farPlane;
    } else {
        CameraPose pose = cameraPoseAt(scene, frame.beat, frame.time, audio, moves);
        if (moves) {
            if (frame.cameraOrbit != 0.0f) {
                pose.yaw += frame.cameraOrbit * kSceneRadians;
            }
            if (frame.cameraTilt != 0.0f) {
                pose.pitch = std::clamp(pose.pitch + frame.cameraTilt * kSceneRadians, -kSceneMaxPitch, kSceneMaxPitch);
            }
            if (frame.cameraFov != 0.0f) {
                pose.fov = std::clamp(pose.fov + frame.cameraFov * kSceneRadians, 15.0f * kSceneRadians, 110.0f * kSceneRadians);
            }
        }
        float zoom = std::clamp(frame.scale, 0.2f, 4.0f);
        if (frame.editorCamera) {
            pose.yaw = frame.editYaw;
            pose.pitch = std::clamp(frame.editPitch, -1.5f, 1.5f);
            pose.distance = std::clamp(frame.editDistance, 0.05f, 20.0f);
            pose.roll = 0.0f;
            pose.move = frame.editMove;
            zoom = 1.0f;
        }
        const CameraView view = cameraView(pose, player.center_, player.radius_, zoom);
        eye = view.eye;
        const float distance = view.distance;
        const float aspect = static_cast<float>(target.width) / static_cast<float>(std::max(target.height, 1));
        const SceneDepthPlanes planes = sceneDepthPlanes(distance, player.radius_, length(pose.move));
        nearPlane = planes.nearPlane;
        farPlane = planes.farPlane;
        viewProj = perspective(view.fov, aspect, nearPlane, farPlane) * lookAt(eye, view.target, view.up);
        forward = normalize(player.center_ - eye);
    }
    Mat4 place;
    bool placed = false;
    if (member) {
        place = worldPlacementMatrix(ownerState->ownerCenter, ownerState->ownerRadius, player.center_, player.radius_, frame.placement);
        placed = true;
    } else if (shared && !worldPlacementIsIdentity(frame.placement)) {
        place = worldPlacementMatrix(player.center_, player.radius_, player.center_, player.radius_, frame.placement);
        placed = true;
    }
    LightSetup ownLights;
    if (worldOwner || !member) {
        ownLights = makeLights(scene, audio);
    }
    const LightSetup& lights = member ? ownerState->lights : ownLights;
    if (worldOwner) {
        WorldState& state = worldState_[static_cast<size_t>(worldIndex)];
        state.viewProj = viewProj;
        state.eye = eye;
        state.forward = forward;
        state.nearPlane = nearPlane;
        state.farPlane = farPlane;
        state.ownerCenter = player.center_;
        state.ownerRadius = player.radius_;
        state.lights = ownLights;
        state.valid = true;
    }
    const FrustumPlanes frustum = frustumFromViewProjection(viewProj);
    if (frame.editor && !member) {
        lastEditorViewProj_ = viewProj;
        lastEditorCenter_ = player.center_;
        lastEditorRadius_ = player.radius_;
        lastEditorValid_ = true;
    }
    const float pulse = camera.authored || frame.steady ? 1.0f : 1.0f + 0.07f * frame.kick + 0.04f * frame.bass;
    const Mat4 pivot = translation(player.center_) * scaling({pulse, pulse, pulse}) * translation(player.center_ * -1.0f);

    glUseProgram(p.id);
    glUniformMatrix4fv(p.viewProj, 1, GL_FALSE, viewProj.m.data());
    glUniform3f(p.camera, eye.x, eye.y, eye.z);
    glUniform1f(p.palette, scene.paletteTint ? 1.0f : 0.0f);
    glUniform3f(p.colorA, frame.colorA[0], frame.colorA[1], frame.colorA[2]);
    glUniform3f(p.colorB, frame.colorB[0], frame.colorB[1], frame.colorB[2]);
    glUniform1f(p.rainbow, frame.rainbow ? 1.0f : 0.0f);
    glUniform1f(p.time, frame.time);
    glUniform1f(p.kick, frame.kick);
    glUniform1i(p.tex, 0);
    glActiveTexture(GL_TEXTURE0);

    if (usePbr) {
        glUniform1i(p.lightCount, lights.count);
        glUniform4fv(p.lightPos, 4, lights.positions.data());
        glUniform3fv(p.lightColor, 4, lights.colors.data());
        glUniform3f(p.skyTop, lights.skyTop[0], lights.skyTop[1], lights.skyTop[2]);
        glUniform3f(p.skyHorizon, lights.skyHorizon[0], lights.skyHorizon[1], lights.skyHorizon[2]);
        glUniform3f(p.skyGround, lights.skyGround[0], lights.skyGround[1], lights.skyGround[2]);
        glUniform1f(p.skyIntensity, lights.skyIntensity);
        glUniform3f(p.sunDir, lights.sunDir.x, lights.sunDir.y, lights.sunDir.z);
        glUniform3f(p.sunColor, lights.sunColor[0], lights.sunColor[1], lights.sunColor[2]);
        glUniform1f(p.exposure, lights.exposure);
        glUniform1i(p.texMr, 1);
        glUniform1i(p.texNormal, 2);
        glUniform1i(p.texEmissive, 3);
    }

    glUniform1i(p.jointTex, 4);
    glUniform1i(p.morphTex, 5);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    int cullMode = 1;
    const auto setCull = [&](int mode) {
        if (mode == cullMode) {
            return;
        }
        if (mode == 0) {
            glDisable(GL_CULL_FACE);
        } else {
            glEnable(GL_CULL_FACE);
            glCullFace(mode == 1 ? GL_BACK : GL_FRONT);
        }
        cullMode = mode;
    };
    const auto textureOf = [&](int index) -> GLuint {
        return index >= 0 && index < static_cast<int>(player.textures_.size()) ? player.textures_[static_cast<size_t>(index)] : 0;
    };
    const SceneEval eval = evaluateSceneFull(scene, player.animation_, frame.time, &audio);
    if (!eval.joints.empty()) {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, jointTexture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, static_cast<GLsizei>(eval.joints.size()), GL_RGBA, GL_FLOAT, eval.joints.data());
        glActiveTexture(GL_TEXTURE0);
    }
    skippedSkinned_ = eval.skippedSkinned;
    if (eval.skippedSkinned > 0 && !skipLogged_) {
        skipLogged_ = true;
        logLine("3D scene '" + player.label() + "': " + std::to_string(eval.skippedSkinned) + " animated figures were skipped because the limit of " + std::to_string(kSceneMaxJointsPerFrame) + " joints per frame was reached");
    }
    const auto materialOf = [&](const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) {
        SceneMaterial material;
        if (mesh.material >= 0 && mesh.material < static_cast<int>(scene.materials.size())) {
            material = scene.materials[static_cast<size_t>(mesh.material)];
        }
        if (instance.materialOverride >= 0 && instance.materialOverride < static_cast<int>(scene.materials.size()) && (instance.overrideSlot < 0 || instance.overrideSlot == mesh.material)) {
            const SceneMaterial& replacement = scene.materials[static_cast<size_t>(instance.materialOverride)];
            material.shading = replacement.shading;
            material.shader = replacement.shader;
            material.values = replacement.values;
        }
        return material;
    };
    const auto specialProgram = [&](const SceneMaterial& material) -> const MaterialProgram* {
        if (material.shading == MaterialShading::Glass) {
            return materialProgram(kGlassName, glassShaderText(), glassInfo_);
        }
        if (material.shading == MaterialShading::Custom && material.shader >= 0 && material.shader < static_cast<int>(scene.materialShaders.size())) {
            const SceneMaterialShader& shader = scene.materialShaders[static_cast<size_t>(material.shader)];
            return materialProgram(shader.name, shader.text, shader.info);
        }
        return nullptr;
    };
    const auto modelOf = [&](const SceneInstance& instance) {
        return placed ? place * pivot * instance.world : pivot * instance.world;
    };
    const auto outsideView = [&](const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) {
        if (!culling_ || instance.skin >= 0 || instance.inflate != 0.0f || instance.ripple != 0.0f || instance.weightCount > 0) {
            return false;
        }
        const Mat4 model = modelOf(instance);
        return !sphereMayBeVisible(frustum, transformPoint(model, mesh.centre), mesh.radius * largestAxisScale(model) * 1.02f + 1e-4f);
    };
    const auto bindGeometry = [&](const Program& q, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh, const Mat4& model) {
        const std::array<float, 9> normal = normalMatrix(model);
        glUniformMatrix4fv(q.model, 1, GL_FALSE, model.m.data());
        glUniformMatrix3fv(q.normalMat, 1, GL_FALSE, normal.data());
        glUniform1f(q.inflate, instance.inflate);
        glUniform1f(q.ripple, instance.ripple);
        glUniform1f(q.deformRadius, mesh.radius);
        const bool skinned = instance.skin >= 0 && mesh.skinned;
        glUniform1i(q.skinned, skinned ? 1 : 0);
        if (skinned) {
            glUniform1i(q.jointBase, instance.jointOffset);
        }
        int active = 0;
        int morphIndex[kSceneMaxActiveMorphs] = {};
        float morphWeight[kSceneMaxActiveMorphs] = {};
        if (mesh.morphTex && instance.weightCount > 0) {
            const size_t count = std::min(static_cast<size_t>(instance.weightCount), static_cast<size_t>(mesh.morphTargets));
            for (size_t t = 0; t < count; ++t) {
                const float w = eval.weights[static_cast<size_t>(instance.weightOffset) + t];
                if (std::fabs(w) < 1e-4f) {
                    continue;
                }
                size_t slot = static_cast<size_t>(active);
                if (active < static_cast<int>(kSceneMaxActiveMorphs)) {
                    ++active;
                } else {
                    slot = 0;
                    for (size_t k = 1; k < kSceneMaxActiveMorphs; ++k) {
                        if (std::fabs(morphWeight[k]) < std::fabs(morphWeight[slot])) {
                            slot = k;
                        }
                    }
                    if (std::fabs(morphWeight[slot]) >= std::fabs(w)) {
                        continue;
                    }
                }
                morphIndex[slot] = static_cast<int>(t);
                morphWeight[slot] = w;
            }
        }
        glUniform1i(q.morphCount, active);
        if (active > 0) {
            glUniform1i(q.morphVerts, mesh.vertexCount);
            glUniform1iv(q.morphIndex, static_cast<GLsizei>(kSceneMaxActiveMorphs), morphIndex);
            glUniform1fv(q.morphWeight, static_cast<GLsizei>(kSceneMaxActiveMorphs), morphWeight);
            glActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_2D, mesh.morphTex);
            glActiveTexture(GL_TEXTURE0);
        }
        glBindVertexArray(mesh.vao);
    };
    const auto drawInstance = [&](const SceneInstance& instance, int pass) {
        const ScenePlayer::GpuMesh& mesh = player.meshes_[static_cast<size_t>(instance.mesh)];
        const Mat4 model = modelOf(instance);
        const SceneMaterial material = materialOf(instance, mesh);
        const bool blended = material.alphaMode == AlphaMode::Blend && pass == 1;
        glUniform1i(p.split, pass == 2 ? 1 : (pass == 1 && material.alphaMode == AlphaMode::Blend ? 2 : 0));
        glUniform4f(p.base, material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]);
        const GLuint baseTexture = textureOf(material.baseTexture);
        if (usePbr) {
            const GLuint mrTexture = textureOf(material.metallicRoughnessTexture);
            const GLuint normalTexture = textureOf(material.normalTexture);
            const GLuint emissiveTexture = textureOf(material.emissiveTexture);
            int flags = 0;
            flags |= baseTexture ? 1 : 0;
            flags |= baseTexture && material.baseTexture < static_cast<int>(player.premultiplied_.size()) && player.premultiplied_[static_cast<size_t>(material.baseTexture)] ? 64 : 0;
            flags |= mrTexture ? 2 : 0;
            flags |= normalTexture ? 4 : 0;
            flags |= emissiveTexture ? 8 : 0;
            flags |= material.alphaMode == AlphaMode::Mask ? 16 : 0;
            flags |= blended ? 32 : 0;
            glUniform1i(p.flags, flags);
            glUniform1f(p.metal, material.metallic);
            glUniform1f(p.rough, material.roughness);
            glUniform4f(p.emissive, material.emissive[0], material.emissive[1], material.emissive[2], material.emissiveStrength);
            glUniform1f(p.boost, instance.emissive);
            glUniform1f(p.cutoff, material.alphaCutoff);
            glUniform1f(p.normalScale, material.normalScale);
            glUniform1f(p.follow, material.followPalette ? 1.0f : 0.0f);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, mrTexture);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, normalTexture);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, emissiveTexture);
            glActiveTexture(GL_TEXTURE0);
        } else {
            glUniform1i(p.hasTex, baseTexture ? 1 : 0);
            glUniform1i(p.blend, blended ? 1 : 0);
        }
        if (usePbr) {
            glUniform1f(p.hue, instance.hue);
            glUniform1f(p.roughAdd, instance.roughness);
            glUniform2f(p.uvShift, instance.uvX, instance.uvY);
        }
        glBindTexture(GL_TEXTURE_2D, baseTexture);
        bindGeometry(p, instance, mesh, model);
        if (pass != 1) {
            setCull(material.doubleSided ? 0 : 1);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
        } else if (material.doubleSided) {
            setCull(2);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
            setCull(1);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
        } else {
            setCull(1);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    };

    std::vector<size_t> blendInstances;
    std::vector<TranslucentItem> blendItems;
    struct Special {
        size_t instance = 0;
        const MaterialProgram* program = nullptr;
        float depth = 0.0f;
    };
    std::vector<Special> specials;
    const bool wire = frame.editor && frame.wireframe;
    if (wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }
    drawnInstances_ = 0;
    culledInstances_ = 0;
    const Mat4 placedPivot = placed ? place * pivot : pivot;
    for (size_t i = 0; i < eval.instances.size(); ++i) {
        const SceneInstance& instance = eval.instances[i];
        if (instance.mesh < 0 || instance.mesh >= static_cast<int>(player.meshes_.size())) {
            continue;
        }
        const ScenePlayer::GpuMesh& mesh = player.meshes_[static_cast<size_t>(instance.mesh)];
        if (outsideView(instance, mesh)) {
            ++culledInstances_;
            continue;
        }
        ++drawnInstances_;
        const SceneMaterial material = materialOf(instance, mesh);
        if (material.shading != MaterialShading::Standard) {
            const MaterialProgram* program = specialProgram(material);
            if (program != nullptr) {
                const Mat4 instanceWorld = placedPivot * instance.world;
                const Vec3 centre = transformPoint(instanceWorld, mesh.centre);
                specials.push_back({i, program, dot(centre - eye, forward)});
                continue;
            }
            ++materialFallbacks_;
        }
        if (material.alphaMode == AlphaMode::Blend) {
            const Mat4 instanceWorld = placedPivot * instance.world;
            Vec3 centre = transformPoint(instanceWorld, mesh.centre);
            if (instance.skin >= 0 && instance.jointCount > 0) {
                Vec3 sum{0.0f, 0.0f, 0.0f};
                for (int k = 0; k < instance.jointCount; ++k) {
                    sum = sum + transformPoint(placedPivot * eval.joints[static_cast<size_t>(instance.jointOffset + k)], mesh.centre);
                }
                centre = sum * (1.0f / static_cast<float>(instance.jointCount));
            }
            if (material.baseColor[3] >= 0.98f) {
                drawInstance(instance, 2);
            }
            TranslucentItem item;
            item.centre = centre;
            item.radius = mesh.radius * largestAxisScale(instanceWorld);
            item.key = translucentKey({static_cast<float>(mesh.vertexCount), static_cast<float>(mesh.indexCount), material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3], material.metallic, material.roughness, material.emissive[0], material.emissive[1], material.emissive[2], material.emissiveStrength, material.doubleSided ? 1.0f : 0.0f, material.baseTexture >= 0 ? 1.0f : 0.0f, mesh.skinned ? 1.0f : 0.0f});
            blendInstances.push_back(i);
            blendItems.push_back(item);
            continue;
        }
        drawInstance(instance, 0);
    }
    if (!specials.empty()) {
        std::stable_sort(specials.begin(), specials.end(), [](const Special& a, const Special& b) { return a.depth > b.depth; });
        bool wantsBackground = false;
        for (const Special& special : specials) {
            wantsBackground = wantsBackground || special.program->background;
        }
        bool ownReady = false;
        if (wantsBackground && prepareCopy(surface)) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, surface.fbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, surface.copyFbo);
            glBlitFramebuffer(0, 0, surface.width, surface.height, 0, 0, surface.width, surface.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_FRAMEBUFFER, surface.fbo);
            ownReady = true;
        }
        lastSnapshot_ = ownReady;
        lastBackdropUsed_ = wantsBackground && frame.backdrop != 0;
        const float audioValues[] = {frame.bass, frame.mid, frame.high, frame.level, frame.kick, frame.beatPulse};
        const MaterialProgram* bound = nullptr;
        for (const Special& special : specials) {
            const SceneInstance& instance = eval.instances[special.instance];
            const ScenePlayer::GpuMesh& mesh = player.meshes_[static_cast<size_t>(instance.mesh)];
            const MaterialProgram& m = *special.program;
            const Program& q = m.base;
            if (bound != &m) {
                glUseProgram(q.id);
                glUniformMatrix4fv(q.viewProj, 1, GL_FALSE, viewProj.m.data());
                glUniform3f(q.camera, eye.x, eye.y, eye.z);
                glUniform1f(q.time, frame.time);
                glUniform1f(q.kick, frame.kick);
                glUniform1f(m.beat, static_cast<float>(std::fmod(std::isfinite(frame.beat) ? frame.beat : 0.0, 1024.0)));
                glUniform1f(m.bpm, frame.bpm);
                glUniform1f(m.bass, audioValues[0]);
                glUniform1f(m.mid, audioValues[1]);
                glUniform1f(m.high, audioValues[2]);
                glUniform1f(m.level, audioValues[3]);
                glUniform1f(m.beatPulse, audioValues[5]);
                glUniform2f(m.screenSize, static_cast<float>(target.width), static_cast<float>(target.height));
                glUniform2f(m.pixelSize, 1.0f / static_cast<float>(std::max(target.width, 1)), 1.0f / static_cast<float>(std::max(target.height, 1)));
                glUniform3f(q.skyTop, lights.skyTop[0], lights.skyTop[1], lights.skyTop[2]);
                glUniform3f(q.skyHorizon, lights.skyHorizon[0], lights.skyHorizon[1], lights.skyHorizon[2]);
                glUniform3f(q.skyGround, lights.skyGround[0], lights.skyGround[1], lights.skyGround[2]);
                glUniform1f(q.skyIntensity, lights.skyIntensity);
                glUniform3f(q.sunDir, lights.sunDir.x, lights.sunDir.y, lights.sunDir.z);
                glUniform3f(q.sunColor, lights.sunColor[0], lights.sunColor[1], lights.sunColor[2]);
                glUniform1i(m.hasBackdrop, frame.backdrop != 0 ? 1 : 0);
                glUniform1i(m.backdropLinear, frame.backdropLinear ? 1 : 0);
                glUniform1i(m.hasOwn, ownReady ? 1 : 0);
                glUniform1i(m.blendMode, static_cast<int>(m.blend));
                glActiveTexture(GL_TEXTURE6);
                glBindTexture(GL_TEXTURE_2D, frame.backdrop);
                glActiveTexture(GL_TEXTURE7);
                glBindTexture(GL_TEXTURE_2D, ownReady ? surface.copyTexture : 0);
                glActiveTexture(GL_TEXTURE0);
                if (m.blend == MaterialBlend::Alpha) {
                    glEnable(GL_BLEND);
                    if (alphaOutput) {
                        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                    } else {
                        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
                    }
                    glDepthMask(GL_FALSE);
                    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                } else {
                    glDisable(GL_BLEND);
                    glDepthMask(GL_TRUE);
                    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, m.blend == MaterialBlend::Opaque || alphaOutput ? GL_TRUE : GL_FALSE);
                }
                bound = &m;
            }
            const Mat4 model = modelOf(instance);
            const SceneMaterial material = materialOf(instance, mesh);
            MaterialValues values = material.values;
            if (material.shading == MaterialShading::Glass) {
                const auto slot = [&](GlassSlot s) -> float& { return values[static_cast<size_t>(s) * 4]; };
                slot(GlassSlot::Refraction) = std::clamp((slot(GlassSlot::Refraction) + instance.refraction) * std::clamp(frame.glassRefraction, 0.0f, 2.0f), 0.0f, 2.0f * kGlassMaxRefraction);
                slot(GlassSlot::Dispersion) = std::clamp((slot(GlassSlot::Dispersion) + instance.dispersion) * std::clamp(frame.glassDispersion, 0.0f, 2.0f), 0.0f, 1.0f);
                slot(GlassSlot::Fresnel) = std::clamp(slot(GlassSlot::Fresnel) + instance.fresnel, 0.0f, 1.0f);
                slot(GlassSlot::Blur) = std::clamp(slot(GlassSlot::Blur) + instance.roughness, 0.0f, 1.0f);
                const float strength = std::clamp(1.0f + instance.tint, 0.0f, 2.0f);
                for (size_t c = 0; c < 3; ++c) {
                    float& tint = values[static_cast<size_t>(GlassSlot::Tint) * 4 + c];
                    tint = std::clamp(1.0f + (tint - 1.0f) * strength, 0.0f, 1.0f);
                }
            } else if (material.shader >= 0 && material.shader < static_cast<int>(scene.materialShaders.size())) {
                const MaterialShaderInfo& info = scene.materialShaders[static_cast<size_t>(material.shader)].info;
                const float mods[2] = {instance.shaderA, instance.shaderB};
                for (size_t k = 0; k < 2 && k < info.params.size(); ++k) {
                    if (mods[k] != 0.0f) {
                        const MaterialParam& param = info.params[k];
                        values[k * 4] = clampParamValue(param, values[k * 4] + mods[k] * (param.kind == MaterialParamKind::Color ? 1.0f : param.high - param.low));
                    }
                }
            }
            glUniform4fv(m.params, kMaterialMaxParams, values.data());
            glUniform4f(m.baseColor, material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]);
            const GLuint baseTexture = textureOf(material.baseTexture);
            const GLuint normalTexture = textureOf(material.normalTexture);
            const GLuint emissiveTexture = textureOf(material.emissiveTexture);
            glUniform1i(m.hasBaseTex, baseTexture ? 1 : 0);
            glUniform1i(m.hasNormalTex, normalTexture ? 1 : 0);
            glUniform1i(m.hasEmissiveTex, emissiveTexture ? 1 : 0);
            glUniform1f(q.normalScale, material.normalScale);
            glUniform3f(m.emissiveColor, material.emissive[0] * material.emissiveStrength, material.emissive[1] * material.emissiveStrength, material.emissive[2] * material.emissiveStrength);
            glUniform1f(m.objectRadius, mesh.radius * largestAxisScale(model));
            const Vec3 centre = transformPoint(model, mesh.centre);
            glUniform3f(m.objectCenter, centre.x, centre.y, centre.z);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, normalTexture);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, emissiveTexture);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, baseTexture);
            bindGeometry(q, instance, mesh, model);
            if (material.doubleSided) {
                setCull(2);
                glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
            }
            setCull(1);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
        }
        materialDraws_ = specials.size();
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        for (const GLenum unit : {GL_TEXTURE7, GL_TEXTURE6}) {
            glActiveTexture(unit);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(p.id);
    }
    blendedDraws_ = blendItems.size();
    report_ = DrawReport{};
    report_.eye = eye;
    report_.axis = forward;
    report_.nearPlane = nearPlane;
    report_.farPlane = farPlane;
    report_.sceneScale = player.radius_ * largestAxisScale(placedPivot);
    report_.requested = scene.translucency;
    report_.used = scene.translucency;
    report_.translucent = blendItems.size();
    if (!blendItems.empty()) {
        const bool weighted = scene.translucency == TranslucentOrder::Weighted && prepareWeighted(surface);
        if (weighted) {
            glBindFramebuffer(GL_FRAMEBUFFER, surface.weightedFbo);
            const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            glClearBufferfv(GL_COLOR, 0, zero);
            glClearBufferfv(GL_COLOR, 1, zero);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            glDepthMask(GL_FALSE);
            glUniform1i(p.oit, 1);
            glUniform2f(p.oitRange, nearPlane, farPlane);
            for (const size_t entry : blendInstances) {
                drawInstance(eval.instances[entry], 1);
            }
            glUniform1i(p.oit, 0);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            resolveWeighted(surface, alphaOutput);
        } else {
            if (scene.translucency == TranslucentOrder::Weighted) {
                report_.used = TranslucentOrder::Stable;
            }
            TranslucentView orderView;
            orderView.eye = eye;
            orderView.axis = forward;
            orderView.scale = report_.sceneScale;
            const std::vector<size_t> drawOrder = sortTranslucent(blendItems, orderView, scene.translucency == TranslucentOrder::Sorted ? TranslucentOrder::Sorted : TranslucentOrder::Stable);
            glEnable(GL_BLEND);
            if (alphaOutput) {
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            } else {
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
            }
            glDepthMask(GL_FALSE);
            for (const size_t entry : drawOrder) {
                drawInstance(eval.instances[blendInstances[entry]], 1);
            }
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }
    const float sceneOpacity = frame.solidBackground ? 1.0f : std::clamp(background.opacity, 0.0f, 1.0f);
    if (sceneOpacity < 0.999f) {
        scaleOutput(sceneOpacity);
    }

    glBindVertexArray(0);
    for (const GLenum unit : {GL_TEXTURE5, GL_TEXTURE4}) {
        glActiveTexture(unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    if (usePbr) {
        for (const GLenum unit : {GL_TEXTURE3, GL_TEXTURE2, GL_TEXTURE1}) {
            glActiveTexture(unit);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

}
