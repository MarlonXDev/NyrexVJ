#include "render/scene_shaders.hpp"

namespace nvj {

namespace {

const char* const kVertex = R"glsl(#version 330 core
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

const char* const kClassicHead = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
#ifdef NVJ_LOOK
layout(location = 2) out vec4 fragGlow;
uniform int uHdr;
#endif
uniform int uOit;
uniform vec2 uOitRange;
void writeOutput(vec3 color, float alpha) {
    if (uOit != 0) {
        float depth = clamp((1.0 / gl_FragCoord.w - uOitRange.x) / max(uOitRange.y - uOitRange.x, 1e-6), 0.0, 1.0);
        float weight = alpha * clamp(0.03 / (1e-5 + depth * depth * depth * depth), 1e-2, 1e3);
#ifdef NVJ_LOOK
        if (uHdr != 0) {
            weight *= 0.05;
            color = min(color, vec3(32.0));
        }
#endif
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
)glsl";

const char* const kClassicMain = R"glsl(void main() {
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
#ifdef NVJ_LOOK
    float glowWeight = 1.0;
    col = nyrexLookOutput(col, vWorld, glowWeight);
    fragGlow = vec4(glowWeight, 0.0, 0.0, uBlend != 0 ? albedo.a : 1.0);
#endif
    writeOutput(col, uBlend != 0 ? albedo.a : 1.0);
}
)glsl";

const char* const kPbrHead = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
#ifdef NVJ_LOOK
layout(location = 2) out vec4 fragGlow;
uniform int uHdr;
#endif
uniform int uOit;
uniform vec2 uOitRange;
void writeOutput(vec3 color, float alpha) {
    if (uOit != 0) {
        float depth = clamp((1.0 / gl_FragCoord.w - uOitRange.x) / max(uOitRange.y - uOitRange.x, 1e-6), 0.0, 1.0);
        float weight = alpha * clamp(0.03 / (1e-5 + depth * depth * depth * depth), 1e-2, 1e3);
#ifdef NVJ_LOOK
        if (uHdr != 0) {
            weight *= 0.05;
            color = min(color, vec3(32.0));
        }
#endif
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
#ifdef NVJ_LOOK
#define LIGHT_SLOTS 8
#else
#define LIGHT_SLOTS 4
#endif
uniform int uLightCount;
uniform vec4 uLightPos[LIGHT_SLOTS];
uniform vec3 uLightColor[LIGHT_SLOTS];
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

)glsl";

const char* const kPbrMain = R"glsl(void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
#ifdef NVJ_LOOK
    vec3 face = n;
#endif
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
#ifdef NVJ_LOOK
    float edge = 1.0;
    if ((uFlags & 16) != 0) {
        edge = (uFlags & 128) != 0 ? clamp((albedo.a - uCutoff) / max(fwidth(albedo.a), 1e-4) + 0.5, 0.0, 1.0) : (albedo.a < uCutoff ? 0.0 : 1.0);
        if (edge <= 0.0) {
            discard;
        }
    }
    vec4 picture = vec4(0.0);
    if (uPictureUse != 0) {
        picture = nyrexPicture(vWorld, uv);
        albedo.rgb *= (uPictureUse & 1) != 0 ? toLinear(picture.rgb) : vec3(0.0);
    }
    float mirror = (uPictureUse & 3) == 2 ? 0.04 : 1.0;
#else
    if ((uFlags & 16) != 0 && albedo.a < uCutoff) {
        discard;
    }
#endif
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
    for (int i = 0; i < LIGHT_SLOTS; ++i) {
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
#ifdef NVJ_LOOK
        if (uLightPos[i].w > 1.5) {
            float spot = clamp((dot(-l, uLightAim[i].xyz) - uLightAim[i].w) * uLightCone[i].x, 0.0, 1.0);
            atten *= spot * spot * (3.0 - 2.0 * spot);
            if (atten <= 0.0) {
                continue;
            }
        }
#endif
        float nol = max(dot(n, l), 0.0);
        if (nol <= 0.0) {
            continue;
        }
#ifdef NVJ_LOOK
        if (uLightCone[i].y >= 0.0) {
            atten *= shadowLight(int(uLightCone[i].y), face, max(dot(face, l), 0.0));
            if (atten <= 0.0) {
                continue;
            }
        }
#endif
        vec3 h = normalize(l + v);
        float noh = max(dot(n, h), 0.0);
        float voh = max(dot(v, h), 0.0);
        float dd = noh * noh * (a2 - 1.0) + 1.0;
        float D = a2 / (PI * dd * dd);
        float vis = 0.5 / (nol * sqrt(nov * nov * (1.0 - a2) + a2) + nov * sqrt(nol * nol * (1.0 - a2) + a2));
        vec3 F = f0 + (1.0 - f0) * pow(1.0 - voh, 5.0);
        vec3 spec = D * vis * F;
#ifdef NVJ_LOOK
        spec *= mirror;
#endif
        vec3 diff = (1.0 - F) * diffuseColor / PI;
        color += (diff + spec) * uLightColor[i] * atten * nol;
    }
    vec3 r = reflect(-v, n);
    vec3 specEnv = mix(skyEnv(r), diffuseEnv(r), clamp(rough * 1.15, 0.0, 1.0));
#ifdef NVJ_LOOK
    specEnv *= mirror;
#endif
    color += diffuseColor * diffuseEnv(n) + specEnv * envBrdf(f0, rough, nov);
    color += emissive;
    color *= uExposure * (1.0 + 0.12 * uKick);
#ifdef NVJ_LOOK
    color = nyrexBounded(color);
    float glowWeight = 1.0;
    if ((uPictureUse & 2) != 0) {
        float shine = uPictureLight * (1.0 + uBoost);
        vec3 shown = nyrexFromDisplay(picture.rgb) * shine;
        vec3 glows = color + toLinear(picture.rgb) * shine;
        color += shown;
        glowWeight = clamp(max(max(glows.r, glows.g), glows.b) / max(max(max(color.r, color.g), color.b), 1e-4), 0.0, 1.0);
    }
    color = nyrexLookLight(color, vWorld);
    if (uHdr == 0) {
        color = nyrexDither(nyrexToDisplay(color));
    }
    float cover = (uFlags & 32) != 0 ? albedo.a : edge;
    fragGlow = vec4(glowWeight, 0.0, 0.0, cover);
    writeOutput(color, cover);
#else
    color = aces(color);
    color = pow(color, vec3(1.0 / 2.2));
    writeOutput(color, (uFlags & 32) != 0 ? albedo.a : 1.0);
#endif
}
)glsl";

const char* const kLook = R"glsl(
uniform vec4 uFogColor;
uniform vec4 uFogShape;
uniform int uDither;
vec3 nyrexBounded(vec3 light) {
    return any(isnan(light)) ? vec3(0.0) : clamp(light, 0.0, 4096.0);
}
vec3 nyrexToDisplay(vec3 light) {
    vec3 x = max(light, vec3(0.0));
    return pow(clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0), vec3(1.0 / 2.2));
}
vec3 nyrexFromDisplay(vec3 shown) {
    vec3 y = pow(clamp(shown, 0.0, 1.0), vec3(2.2));
    vec3 a = 2.51 - 2.43 * y;
    vec3 b = 0.03 - 0.59 * y;
    return (sqrt(b * b + 0.56 * a * y) - b) / (2.0 * a);
}
float nyrexFogDepth(float y) {
    return y < 0.0 ? y : 1.0 - exp(-y);
}
float nyrexFogAmount(vec3 from, vec3 to) {
    vec3 ray = to - from;
    float reach = length(ray);
    float begin = min(uFogShape.x, reach);
    float travel = reach - begin;
    if (uFogShape.y <= 0.0 || travel <= 0.0) {
        return 0.0;
    }
    float mean = 1.0;
    if (uFogShape.w > 0.0) {
        float a = (from.y + ray.y * (begin / max(reach, 1e-6)) - uFogShape.z) / uFogShape.w;
        float b = (to.y - uFogShape.z) / uFogShape.w;
        float middle = 0.5 * (a + b);
        mean = abs(b - a) > 1e-3 ? (nyrexFogDepth(b) - nyrexFogDepth(a)) / (b - a) : (middle < 0.0 ? 1.0 : exp(-middle));
    }
    return 1.0 - exp(-uFogShape.y * travel * max(mean, 0.0));
}
float nyrexFogBehind(vec3 from, vec3 direction, float height) {
    if (uFogShape.y <= 0.0) {
        return 0.0;
    }
    if (height <= 0.0 || direction.y <= 1e-4) {
        return 1.0;
    }
    float a = (from.y + direction.y * uFogShape.x - uFogShape.z) / height;
    return 1.0 - exp(-uFogShape.y * height * max(1.0 - nyrexFogDepth(a), 0.0) / direction.y);
}
vec3 nyrexDither(vec3 shown) {
    if (uDither == 0) {
        return shown;
    }
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    return shown + (noise - 0.5) / 255.0;
}
)glsl";

const char* const kLookOutput = R"glsl(
vec3 nyrexLookLight(vec3 light, vec3 world) {
    return uFogShape.y > 0.0 ? mix(light, uFogColor.rgb, nyrexFogAmount(uCamera, world)) : light;
}
vec3 nyrexLookOutput(vec3 shown, vec3 world, out float glowWeight) {
    glowWeight = 1.0 / 7.24166;
    if (uHdr == 0 && uFogShape.y <= 0.0) {
        return shown;
    }
    vec3 light = nyrexBounded(nyrexFromDisplay(shown) * pow(max(shown, vec3(1.0)), vec3(2.2)));
    light = nyrexLookLight(light, world);
    return uHdr != 0 ? light : nyrexDither(nyrexToDisplay(light));
}
)glsl";

const char* const kPicture = R"glsl(
uniform sampler2D uPictureTex;
uniform int uPictureUse;
uniform vec4 uPictureShape;
uniform float uPictureLight;
vec4 nyrexPicture(vec3 world, vec2 uv) {
    int turned = int(uPictureShape.z + 0.5);
    vec2 at = vec2((turned & 2) != 0 ? 1.0 - uv.x : uv.x, (turned & 1) != 0 ? 1.0 - uv.y : uv.y);
    vec2 scale = vec2(1.0);
    bool whole = uPictureShape.w > 0.5 && uPictureShape.w < 1.5;
    if (uPictureShape.w > 0.5) {
        float surface = uPictureShape.y;
        if (surface <= 0.0) {
            vec3 px = dFdx(world);
            vec3 py = dFdy(world);
            vec2 ux = dFdx(uv);
            vec2 uy = dFdy(uv);
            vec3 alongU = px * uy.y - py * ux.y;
            vec3 alongV = py * ux.x - px * uy.x;
            surface = sqrt(dot(alongU, alongU) / max(dot(alongV, alongV), 1e-20));
        }
        float share = clamp(surface / max(uPictureShape.x, 1e-4), 1e-3, 1e3);
        scale = (share > 1.0) == whole ? vec2(share, 1.0) : vec2(1.0, 1.0 / share);
    }
    vec2 stepX = dFdx(at) * scale;
    vec2 stepY = dFdy(at) * scale;
    at = (vec2((turned & 4) != 0 ? fract(at.x) : at.x, (turned & 8) != 0 ? fract(at.y) : at.y) - 0.5) * scale + 0.5;
    bool outside = whole && (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0))));
    vec3 shown = textureGrad(uPictureTex, at, stepX, stepY).rgb;
    return vec4((uPictureUse & 4) != 0 || outside ? vec3(0.0) : clamp(shown, 0.0, 1.0), 1.0);
}
)glsl";

const char* const kLights = R"glsl(
uniform vec4 uLightAim[LIGHT_SLOTS];
uniform vec2 uLightCone[LIGHT_SLOTS];
uniform sampler2DArrayShadow uShadowMap;
uniform mat4 uShadowMatrix[3];
uniform vec3 uShadowTexel;
uniform vec4 uShadowShape;
uniform int uShadowReach;
float shadowLight(int map, vec3 n, float nol) {
    float width = uShadowTexel[map] * max((uShadowMatrix[map] * vec4(vWorld, 1.0)).w, 0.0);
    float reach = uShadowShape.z * float(uShadowReach) * 1.2 + 1.0;
    vec4 clip = uShadowMatrix[map] * vec4(vWorld + n * (width * (0.5 + reach * sqrt(max(1.0 - nol * nol, 0.0)))), 1.0);
    if (clip.w <= 0.0) {
        return 1.0;
    }
    vec3 at = clip.xyz / clip.w * 0.5 + 0.5;
    if (any(lessThan(at.xy, vec2(0.0))) || any(greaterThan(at.xy, vec2(1.0)))) {
        return 1.0;
    }
    float depth = min(at.z, 0.99999);
    vec2 middle = at.xy * uShadowShape.x;
    float lit = 0.0;
    float total = 0.0;
    for (int y = -uShadowReach; y <= uShadowReach; ++y) {
        for (int x = -uShadowReach; x <= uShadowReach; ++x) {
            float share = (float(uShadowReach) + 1.0 - abs(float(x))) * (float(uShadowReach) + 1.0 - abs(float(y)));
            lit += share * texture(uShadowMap, vec4(middle + vec2(float(x), float(y)) * uShadowShape.y, float(map), depth));
            total += share;
        }
    }
    return mix(1.0, lit / total, uShadowShape.w);
}
)glsl";

const char* const kResolve = R"glsl(#version 330 core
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

const char* const kFullscreenVertex = R"glsl(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

const char* const kEmptyFragment = R"glsl(#version 330 core
out vec4 fragColor;
void main() {
    fragColor = vec4(0.0);
}
)glsl";

const char* const kMaterialCommon = R"glsl(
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

const char* const kMaterialVertexHead = R"glsl(#version 330 core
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

const char* const kMaterialVertexMainA = R"glsl(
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

const char* const kMaterialVertexMainB = R"glsl(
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

const char* const kMaterialFragmentHead = R"glsl(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec2 vUv;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragReveal;
#ifdef NVJ_LOOK
layout(location = 2) out vec4 nyrexGlowOut;
uniform int uHdr;
#endif
uniform float uTime;
uniform mat4 uViewProj;
uniform float uRipple;
)glsl";

const char* const kMaterialFragmentHelpers = R"glsl(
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
#ifdef NVJ_LOOK
    if ((uPictureUse & 1) != 0) {
        c.rgb *= nyrexPicture(vWorld, uv).rgb;
    }
#endif
    return c;
}
vec3 nyrexEmissive(vec2 uv) {
    vec3 e = uEmissiveColor;
    if (uHasEmissiveTex != 0) {
        e *= texture(uTexEmissive, uv).rgb;
    }
#ifdef NVJ_LOOK
    if ((uPictureUse & 2) != 0) {
        e += nyrexPicture(vWorld, uv).rgb * uPictureLight;
    }
#endif
    return e;
}
)glsl";

const char* const kMaterialFragmentMain = R"glsl(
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
#ifdef NVJ_LOOK
    float nyrexGlowWeight = 1.0;
    c.rgb = nyrexLookOutput(c.rgb, vWorld, nyrexGlowWeight);
    nyrexGlowOut = vec4(uBlendMode == 0 ? nyrexGlowWeight : nyrexGlowWeight * c.a, 0.0, 0.0, uBlendMode == 0 ? 1.0 : c.a);
#endif
    fragColor = uBlendMode == 0 ? vec4(c.rgb, 1.0) : vec4(c.rgb * c.a, c.a);
    fragReveal = vec4(0.0);
}
)glsl";

const char* const kSkyHead = R"glsl(#version 330 core
uniform vec3 uCamera;
uniform vec3 uRayForward;
uniform vec3 uRayRight;
uniform vec3 uRayUp;
uniform vec2 uPixelSize;
uniform vec3 uSkyTop;
uniform vec3 uSkyHorizon;
uniform vec3 uSkyGround;
uniform float uSkyIntensity;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uExposure;
uniform float uSkyShown;
uniform vec3 uPlain;
uniform int uHdr;
layout(location = 0) out vec4 fragColor;
layout(location = 2) out vec4 fragGlow;
)glsl";

const char* const kSkyMain = R"glsl(
void main() {
    vec2 at = gl_FragCoord.xy * uPixelSize * 2.0 - 1.0;
    vec3 d = normalize(uRayForward + uRayRight * at.x + uRayUp * at.y);
    vec3 light = mix(uPlain, uFogColor.rgb, nyrexFogBehind(uCamera, d, uFogShape.w));
    if (uSkyShown > 0.0) {
        float h = d.y;
        vec3 c = h >= 0.0 ? mix(uSkyHorizon, uSkyTop, pow(h, 0.45)) : mix(uSkyHorizon, uSkyGround, pow(-h, 0.45));
        c += uSunColor * pow(max(dot(d, uSunDir), 0.0), 96.0) * 5.0;
        float haze = nyrexFogBehind(uCamera, d, uFogShape.w > 0.0 ? uFogShape.w : uFogColor.w);
        light = mix(light, mix(c * uSkyIntensity * uExposure, uFogColor.rgb, haze), uSkyShown);
    }
    fragGlow = vec4(mix(1.0 / 7.24166, 1.0, uSkyShown), 0.0, 0.0, 1.0);
    fragColor = vec4(uHdr != 0 ? light : nyrexDither(nyrexToDisplay(light)), 1.0);
}
)glsl";

const char* const kShadowFragment = R"glsl(#version 330 core
in vec2 vUv;
in vec4 vColor;
uniform sampler2D uTex;
uniform vec4 uBase;
uniform vec2 uUvShift;
uniform float uCutoff;
void main() {
    if (uCutoff >= 0.0 && uBase.a * vColor.a * texture(uTex, vUv + uUvShift).a < uCutoff) {
        discard;
    }
}
)glsl";

const char* const kResolveSamples = R"glsl(#version 330 core
#ifdef NVJ_SAMPLES
uniform sampler2DMS uAccum;
uniform sampler2DMS uReveal;
#else
uniform sampler2D uAccum;
uniform sampler2D uReveal;
#endif
uniform int uSamples;
layout(location = 0) out vec4 fragColor;
layout(location = 2) out vec4 fragGlow;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 accum = vec4(0.0);
    float coverage = 0.0;
    for (int s = 0; s < uSamples; ++s) {
#ifdef NVJ_SAMPLES
        accum += texelFetch(uAccum, pixel, s);
        coverage += 1.0 - exp(texelFetch(uReveal, pixel, s).r);
#else
        accum += texelFetch(uAccum, pixel, 0);
        coverage += 1.0 - exp(texelFetch(uReveal, pixel, 0).r);
#endif
    }
    if (accum.a <= 0.0) {
        discard;
    }
    coverage /= float(uSamples);
    fragColor = vec4(accum.rgb / accum.a, coverage);
    fragGlow = vec4(1.0, 0.0, 0.0, coverage);
}
)glsl";

const char* const kComposeHead = R"glsl(#version 330 core
#ifdef NVJ_SAMPLES
uniform sampler2DMS uScene;
#else
uniform sampler2D uScene;
#endif
uniform int uSamples;
uniform vec2 uPixelSize;
uniform int uAlphaOut;
uniform int uCoveredOnly;
uniform sampler2D uGlow;
uniform float uGlowStrength;
uniform sampler2D uBeams;
uniform sampler2D uDepth;
uniform vec4 uBeamGrid;
uniform vec2 uLens;
out vec4 fragColor;
)glsl";

const char* const kComposeMain = R"glsl(
vec4 sceneSample(ivec2 pixel, int s) {
#ifdef NVJ_SAMPLES
    return texelFetch(uScene, pixel, s);
#else
    return texelFetch(uScene, pixel, 0);
#endif
}
vec3 beamLight(vec2 uv, ivec2 pixel) {
    if (uBeamGrid.x <= 0.0) {
        return vec3(0.0);
    }
    float stored = texelFetch(uDepth, pixel, 0).r * 2.0 - 1.0;
    float eye = 2.0 * uLens.x * uLens.y / (uLens.y + uLens.x - stored * (uLens.y - uLens.x));
    vec2 at = uv * uBeamGrid.xy - 0.5;
    ivec2 corner = ivec2(floor(at));
    vec2 share = at - floor(at);
    vec3 light = vec3(0.0);
    float total = 0.0;
    for (int k = 0; k < 4; ++k) {
        ivec2 cell = ivec2(k & 1, k >> 1);
        vec4 c = texelFetch(uBeams, clamp(corner + cell, ivec2(0), ivec2(uBeamGrid.xy) - 1), 0);
        vec2 part = mix(1.0 - share, share, vec2(cell));
        float weight = (part.x * part.y + 1e-4) / (1e-3 + abs(c.a * uLens.y - eye) / max(eye, 1e-4));
        light += c.rgb * weight;
        total += weight;
    }
    return light / total;
}
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec2 uv = gl_FragCoord.xy * uPixelSize;
    vec3 glow = uGlowStrength > 0.0 ? texture(uGlow, uv).rgb * uGlowStrength : vec3(0.0);
    vec3 beams = beamLight(uv, pixel);
    vec4 sum = vec4(0.0);
    for (int s = 0; s < uSamples; ++s) {
        vec4 c = sceneSample(pixel, s);
        if (uAlphaOut == 0) {
            sum += vec4(nyrexToDisplay(c.rgb + glow + beams), 1.0);
        } else {
            float a = clamp(c.a, 0.0, 1.0);
            vec3 base = a > 1e-4 ? c.rgb / a : vec3(0.0);
            vec3 free = uCoveredOnly != 0 ? glow : glow + beams;
            sum += vec4(nyrexToDisplay(base + glow + beams) * a + nyrexToDisplay(free) * (1.0 - a), a);
        }
    }
    sum /= float(uSamples);
    if (uAlphaOut != 0) {
        sum.a = clamp(max(sum.a, max(max(sum.r, sum.g), sum.b)), 0.0, 1.0);
    }
    fragColor = vec4(uAlphaOut != 0 && sum.a <= 0.0 ? vec3(0.0) : nyrexDither(sum.rgb), sum.a);
}
)glsl";

const char* const kGlowFirst = R"glsl(#version 330 core
#ifdef NVJ_SAMPLES
uniform sampler2DMS uScene;
uniform sampler2DMS uWeights;
#else
uniform sampler2D uScene;
uniform sampler2D uWeights;
#endif
uniform int uSamples;
uniform int uWeighted;
uniform float uThreshold;
out vec4 fragColor;
#ifdef NVJ_SAMPLES
#define SAMPLE(s) s
#else
#define SAMPLE(s) 0
#endif
void main() {
    ivec2 corner = ivec2(gl_FragCoord.xy) * 2;
#ifdef NVJ_SAMPLES
    ivec2 last = textureSize(uScene) - 1;
#else
    ivec2 last = textureSize(uScene, 0) - 1;
#endif
    vec3 sum = vec3(0.0);
    float total = 0.0;
    int each = min(uSamples, 4);
    for (int k = 0; k < 4; ++k) {
        ivec2 pixel = min(corner + ivec2(k & 1, k >> 1), last);
        for (int s = 0; s < each; ++s) {
            vec3 c = max(texelFetch(uScene, pixel, SAMPLE(s)).rgb, vec3(0.0));
            if (uWeighted != 0) {
                c *= texelFetch(uWeights, pixel, SAMPLE(s)).r;
            }
            float peak = max(max(c.r, c.g), c.b);
            float knee = 0.25 * uThreshold + 1e-4;
            float soft = clamp(peak - uThreshold + knee, 0.0, 2.0 * knee);
            float kept = max(peak - uThreshold, soft * soft / (4.0 * knee)) / max(peak, 1e-4);
            c = min(c * kept, vec3(64.0));
            float share = 1.0 / (1.0 + max(max(c.r, c.g), c.b));
            sum += c * share;
            total += share;
        }
    }
    fragColor = vec4(sum / total, 1.0);
}
)glsl";

const char* const kGlowDown = R"glsl(#version 330 core
uniform sampler2D uSource;
uniform vec2 uTexel;
uniform vec2 uPixelSize;
out vec4 fragColor;
void main() {
    vec2 uv = gl_FragCoord.xy * uPixelSize;
    vec3 a = texture(uSource, uv + uTexel * vec2(-2.0, 2.0)).rgb;
    vec3 b = texture(uSource, uv + uTexel * vec2(0.0, 2.0)).rgb;
    vec3 c = texture(uSource, uv + uTexel * vec2(2.0, 2.0)).rgb;
    vec3 d = texture(uSource, uv + uTexel * vec2(-2.0, 0.0)).rgb;
    vec3 e = texture(uSource, uv).rgb;
    vec3 f = texture(uSource, uv + uTexel * vec2(2.0, 0.0)).rgb;
    vec3 g = texture(uSource, uv + uTexel * vec2(-2.0, -2.0)).rgb;
    vec3 h = texture(uSource, uv + uTexel * vec2(0.0, -2.0)).rgb;
    vec3 i = texture(uSource, uv + uTexel * vec2(2.0, -2.0)).rgb;
    vec3 j = texture(uSource, uv + uTexel * vec2(-1.0, 1.0)).rgb;
    vec3 k = texture(uSource, uv + uTexel * vec2(1.0, 1.0)).rgb;
    vec3 l = texture(uSource, uv + uTexel * vec2(-1.0, -1.0)).rgb;
    vec3 m = texture(uSource, uv + uTexel * vec2(1.0, -1.0)).rgb;
    fragColor = vec4(e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625 + (j + k + l + m) * 0.125, 1.0);
}
)glsl";

const char* const kGlowUp = R"glsl(#version 330 core
uniform sampler2D uSource;
uniform sampler2D uSmaller;
uniform vec2 uTexel;
uniform vec2 uPixelSize;
uniform float uSpread;
out vec4 fragColor;
void main() {
    vec2 uv = gl_FragCoord.xy * uPixelSize;
    vec3 wide = texture(uSmaller, uv).rgb * 4.0;
    wide += (texture(uSmaller, uv + uTexel * vec2(-1.0, 0.0)).rgb + texture(uSmaller, uv + uTexel * vec2(1.0, 0.0)).rgb + texture(uSmaller, uv + uTexel * vec2(0.0, -1.0)).rgb + texture(uSmaller, uv + uTexel * vec2(0.0, 1.0)).rgb) * 2.0;
    wide += texture(uSmaller, uv + uTexel * vec2(-1.0, -1.0)).rgb + texture(uSmaller, uv + uTexel * vec2(1.0, -1.0)).rgb + texture(uSmaller, uv + uTexel * vec2(-1.0, 1.0)).rgb + texture(uSmaller, uv + uTexel * vec2(1.0, 1.0)).rgb;
    fragColor = vec4(mix(texture(uSource, uv).rgb, wide / 16.0, uSpread), 1.0);
}
)glsl";

const char* const kBeamsHead = R"glsl(#version 330 core
uniform sampler2D uDepth;
uniform vec2 uLens;
uniform vec3 uCamera;
uniform vec3 uRayForward;
uniform vec3 uRayRight;
uniform vec3 uRayUp;
uniform vec2 uPixelSize;
uniform int uBeamCount;
uniform vec4 uBeamPlace[4];
uniform vec4 uBeamAim[4];
uniform vec4 uBeamColor[4];
uniform vec2 uBeamCone[4];
uniform int uSteps;
uniform sampler2DArrayShadow uShadowMap;
uniform mat4 uShadowMatrix[3];
uniform vec4 uShadowShape;
out vec4 fragColor;
)glsl";

const char* const kBeamsMain = R"glsl(
vec2 coneSpan(vec3 offset, vec3 d, vec3 axis, float cosine, float range, float reach) {
    float da = dot(d, axis);
    float oa = dot(offset, axis);
    float limit = cosine * cosine;
    float a = da * da - limit;
    float b = da * oa - dot(d, offset) * limit;
    float c = oa * oa - dot(offset, offset) * limit;
    float from = 0.0;
    float to = reach;
    if (abs(a) < 1e-6) {
        a = a < 0.0 ? -1e-6 : 1e-6;
    }
    float root = b * b - a * c;
    if (root < 0.0) {
        return vec2(0.0);
    }
    float s = sqrt(root);
    float low = min((-b - s) / a, (-b + s) / a);
    float high = max((-b - s) / a, (-b + s) / a);
    if (a < 0.0) {
        if (oa + da * 0.5 * (low + high) < 0.0) {
            return vec2(0.0);
        }
        from = max(from, low);
        to = min(to, high);
    } else if (da > 0.0) {
        from = max(from, high);
    } else {
        to = min(to, low);
    }
    if (abs(da) > 1e-6) {
        float cap = (range - oa) / da;
        if (da > 0.0) {
            to = min(to, cap);
        } else {
            from = max(from, cap);
        }
    } else if (oa > range) {
        return vec2(0.0);
    }
    return to > from ? vec2(from, to) : vec2(0.0);
}
void main() {
    vec2 at = gl_FragCoord.xy * uPixelSize * 2.0 - 1.0;
    vec3 ray = uRayForward + uRayRight * at.x + uRayUp * at.y;
    vec3 d = normalize(ray);
    ivec2 pixel = min(ivec2(gl_FragCoord.xy) * 2 + 1, textureSize(uDepth, 0) - 1);
    float stored = texelFetch(uDepth, pixel, 0).r * 2.0 - 1.0;
    float eye = 2.0 * uLens.x * uLens.y / (uLens.y + uLens.x - stored * (uLens.y - uLens.x));
    float reach = eye / max(dot(d, uRayForward), 1e-3);
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 4; ++i) {
        if (i >= uBeamCount) {
            break;
        }
        vec3 offset = uCamera - uBeamPlace[i].xyz;
        vec2 span = coneSpan(offset, d, uBeamAim[i].xyz, uBeamAim[i].w, uBeamPlace[i].w, reach);
        float width = span.y - span.x;
        if (width <= 0.0) {
            continue;
        }
        float stride = width / float(uSteps);
        float held = 0.0;
        for (int s = 0; s < uSteps; ++s) {
            vec3 q = offset + d * (span.x + stride * (float(s) + noise));
            float away = dot(q, q);
            vec3 toSample = q * inversesqrt(max(away, 1e-8));
            float spot = clamp((dot(toSample, uBeamAim[i].xyz) - uBeamAim[i].w) * uBeamCone[i].x, 0.0, 1.0);
            float light = spot * spot * (3.0 - 2.0 * spot) / (1.0 + away);
            if (light > 0.0 && uBeamCone[i].y >= 0.0) {
                int map = int(uBeamCone[i].y);
                vec4 clip = uShadowMatrix[map] * vec4(q + uBeamPlace[i].xyz, 1.0);
                vec3 p = clip.xyz / max(clip.w, 1e-5) * 0.5 + 0.5;
                if (clip.w > 0.0 && all(greaterThanEqual(p.xy, vec2(0.0))) && all(lessThanEqual(p.xy, vec2(1.0)))) {
                    light *= texture(uShadowMap, vec4(p.xy * uShadowShape.x, float(map), min(p.z, 0.99999) - 0.0005));
                }
            }
            if (uFogShape.w > 0.0) {
                float height = (q.y + uBeamPlace[i].y - uFogShape.z) / uFogShape.w;
                light *= height < 0.0 ? 1.0 : exp(-height);
            }
            float toward = dot(toSample, d);
            light *= 0.84 / pow(max(1.16 + 0.8 * toward, 0.05), 1.5);
            held += light;
        }
        vec3 middle = uCamera + d * (0.5 * (span.x + span.y));
        sum += uBeamColor[i].rgb * held * stride * (1.0 - nyrexFogAmount(uCamera, middle));
    }
    fragColor = vec4(min(sum, vec3(64.0)), eye / uLens.y);
}
)glsl";

const char* const kNearness = R"glsl(#version 330 core
uniform sampler2D uDepth;
uniform vec2 uLens;
uniform vec2 uSpan;
uniform vec2 uPixelSize;
out vec4 fragColor;
void main() {
    float stored = texture(uDepth, gl_FragCoord.xy * uPixelSize).r;
    float distance = 2.0 * uLens.x * uLens.y / (uLens.y + uLens.x - (stored * 2.0 - 1.0) * (uLens.y - uLens.x));
    float back = clamp((distance - uSpan.x) / max(uSpan.y - uSpan.x, 1e-6), 0.0, 1.0);
    fragColor = vec4(stored >= 1.0 ? 0.0 : mix(1.0, 0.1, back), 0.0, 0.0, 1.0);
}
)glsl";

const char* const kBeamBlur = R"glsl(#version 330 core
uniform sampler2D uSource;
uniform ivec2 uAlong;
out vec4 fragColor;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(uSource, 0) - 1;
    vec4 middle = texelFetch(uSource, pixel, 0);
    vec3 sum = middle.rgb * 4.0;
    float total = 4.0;
    for (int i = 1; i <= 3; ++i) {
        for (int side = -1; side <= 1; side += 2) {
            vec4 c = texelFetch(uSource, clamp(pixel + uAlong * i * side, ivec2(0), last), 0);
            float weight = float(4 - i) * max(0.0, 1.0 - 12.0 * abs(c.a - middle.a) / max(middle.a, 1e-4));
            sum += c.rgb * weight;
            total += weight;
        }
    }
    fragColor = vec4(sum / total, middle.a);
}
)glsl";

std::string defined(const char* text, const char* name, bool on) {
    std::string source = text;
    if (on) {
        const size_t line = source.find('\n');
        source.insert(line + 1, std::string("#define ") + name + " 1\n");
    }
    return source;
}

constexpr const char* kLookName = "NVJ_LOOK";
constexpr const char* kSamplesName = "NVJ_SAMPLES";

}

std::string sceneVertexSource() {
    return kVertex;
}

std::string sceneClassicSource(bool look) {
    std::string source = defined(kClassicHead, kLookName, look);
    if (look) {
        source += kLook;
        source += kLookOutput;
    }
    return source + kClassicMain;
}

std::string scenePbrSource(bool look) {
    std::string source = defined(kPbrHead, kLookName, look);
    if (look) {
        source += kLook;
        source += kLookOutput;
        source += kPicture;
        source += kLights;
    }
    return source + kPbrMain;
}

std::string sceneMaterialVertexSource(const MaterialShaderInfo& info) {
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

std::string sceneMaterialFragmentSource(const MaterialShaderInfo& info, bool look) {
    std::string source = defined(kMaterialFragmentHead, kLookName, look);
    source += kMaterialCommon;
    if (look) {
        source += kLook;
        source += kLookOutput;
        source += kPicture;
    }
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

std::string sceneFullscreenVertexSource() {
    return kFullscreenVertex;
}

std::string sceneFarVertexSource() {
    std::string source = kFullscreenVertex;
    const std::string flat = "0.0, 1.0);";
    source.replace(source.rfind(flat), flat.size(), "1.0, 1.0);");
    return source;
}

std::string sceneEmptyFragmentSource() {
    return kEmptyFragment;
}

std::string sceneWeightedResolveSource() {
    return kResolve;
}

std::string sceneWeightedResolveLookSource(bool samples) {
    return defined(kResolveSamples, kSamplesName, samples);
}

std::string sceneSkySource() {
    return std::string(kSkyHead) + kLook + kSkyMain;
}

std::string sceneShadowSource() {
    return kShadowFragment;
}

std::string sceneComposeSource(bool samples) {
    return defined(kComposeHead, kSamplesName, samples) + kLook + kComposeMain;
}

std::string sceneGlowFirstSource(bool samples) {
    return defined(kGlowFirst, kSamplesName, samples);
}

std::string sceneGlowDownSource() {
    return kGlowDown;
}

std::string sceneGlowUpSource() {
    return kGlowUp;
}

std::string sceneBeamsSource() {
    return std::string(kBeamsHead) + kLook + kBeamsMain;
}

std::string sceneBeamBlurSource() {
    return kBeamBlur;
}

std::string sceneNearnessSource() {
    return kNearness;
}

}
