#include "render/effect_library_extra.hpp"

namespace nvj {

void appendGapEffects(std::vector<EffectDef>& fx) {
    fx.push_back({"Vibrance", {"Vibrance", "Protect Skin", "Mix", nullptr}, {0.75f, 0.0f, 1.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    vec3 c = src.a > 0.001 ? src.rgb / src.a : src.rgb;
    float v = (p.x - 0.5) * 2.0;
    float mx = max(c.r, max(c.g, c.b));
    float mn = min(c.r, min(c.g, c.b));
    float d = mx - mn;
    float sat = mx > 0.0001 ? d / mx : 0.0;
    float h = 0.0;
    if (d > 0.00001) {
        if (mx == c.r) {
            h = mod((c.g - c.b) / d, 6.0);
        } else if (mx == c.g) {
            h = (c.b - c.r) / d + 2.0;
        } else {
            h = (c.r - c.g) / d + 4.0;
        }
        h /= 6.0;
    }
    float dh = abs(h - 0.08);
    dh = min(dh, 1.0 - dh);
    float skin = (1.0 - ss(0.05, 0.12, dh)) * ss(0.08, 0.2, sat) * (1.0 - ss(0.65, 0.9, sat));
    float k = v * (1.0 - p.y * skin);
    float factor = 1.0 + k * (k >= 0.0 ? 1.0 - sat : sat);
    float l = luma(c);
    vec3 graded = clamp(vec3(l) + (c - vec3(l)) * factor, 0.0, 1.0);
    return vec4(mix(c, graded, p.z) * src.a, src.a);
}
)glsl", false, false});

    fx.push_back({"Channel Mask", {"Channel", "Threshold", "Softness", "Invert"}, {0.0f, 0.5f, 0.15f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    vec3 c = s.a > 0.001 ? s.rgb / s.a : s.rgb;
    float ch = floor(p.x * 4.999);
    float v = ch < 0.5 ? luma(c) : (ch < 1.5 ? c.r : (ch < 2.5 ? c.g : (ch < 3.5 ? c.b : s.a)));
    float w = p.z * 0.5;
    float m = ss(p.y - w, p.y + w, v);
    m = p.w > 0.5 ? 1.0 - m : m;
    return s * m;
}
)glsl", false, false});
    fx.back().writesAlpha = true;

    fx.push_back({"Slit Scan", {"Slit", "Speed", "Direction", nullptr}, {0.5f, 0.5f, 0.0f, 0.5f}, R"glsl(
uniform float uClock;
vec4 effect(vec2 uv, vec4 p) {
    vec4 live = texture(uTex, uv);
    if (textureSize(uPrev, 0).x <= 1) {
        return live;
    }
    float dir = floor(p.z * 3.999);
    bool vertical = dir > 1.5;
    float sgn = (dir < 0.5 || dir > 2.5) ? 1.0 : -1.0;
    float extent = vertical ? uRes.y : uRes.x;
    float speed = mix(0.02, 2.0, p.y * p.y) * extent;
    float steps = clamp(floor(uClock * speed) - floor((uClock - uDelta) * speed), 0.0, extent);
    vec2 shift = (vertical ? vec2(0.0, steps / uRes.y) : vec2(steps / uRes.x, 0.0)) * sgn;
    vec2 q = uv + shift;
    vec2 inside = step(vec2(0.0), q) * step(q, vec2(1.0));
    if (inside.x * inside.y > 0.5) {
        return texture(uPrev, q);
    }
    return texture(uTex, vertical ? vec2(uv.x, p.x) : vec2(p.x, uv.y));
}
)glsl", false, true});
    fx.back().writesAlpha = true;
}

void appendPersonCutoutEffect(std::vector<EffectDef>& fx) {
    fx.push_back({"Person Cutout", {"Softness", "Invert", nullptr, nullptr}, {0.4f, 0.0f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    if (uPersonOn < 0.5) {
        return s;
    }
    float w = mix(0.04, 0.45, p.x);
    float k = ss(0.5 - w, 0.5 + w, personMask(uv));
    k = p.y > 0.5 ? 1.0 - k : k;
    return s * k;
}
)glsl", false, false});
    fx.back().writesAlpha = true;
}

void appendKeyEffects(std::vector<EffectDef>& fx) {
    fx.push_back({"Chroma Key", {"Hue", "Tolerance", "Softness", "Invert"}, {0.33f, 0.4f, 0.2f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    vec3 c = s.a > 0.001 ? s.rgb / s.a : s.rgb;
    vec3 key = clamp(abs(mod(p.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    float ly = luma(key);
    float lc = luma(c);
    vec2 away = vec2((c.b - lc) * 0.564, (c.r - lc) * 0.713) - vec2((key.b - ly) * 0.564, (key.r - ly) * 0.713);
    float t = p.y * 0.8;
    float w = p.z * 0.25;
    float m = ss(t - w, t + w, length(away));
    m = p.w > 0.5 ? 1.0 - m : m;
    return s * m;
}
)glsl", false, false});
    fx.back().writesAlpha = true;

    fx.push_back({"Edge Mask", {"Threshold", "Softness", "Width", "Invert"}, {0.25f, 0.3f, 0.3f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    vec2 d = mix(1.0, 6.0, p.z) * (uRes.y / 1080.0) / uRes;
    float a = luma(texture(uTex, uv + vec2(-d.x, -d.y)).rgb);
    float b = luma(texture(uTex, uv + vec2(0.0, -d.y)).rgb);
    float c = luma(texture(uTex, uv + vec2(d.x, -d.y)).rgb);
    float l = luma(texture(uTex, uv + vec2(-d.x, 0.0)).rgb);
    float r = luma(texture(uTex, uv + vec2(d.x, 0.0)).rgb);
    float e = luma(texture(uTex, uv + vec2(-d.x, d.y)).rgb);
    float f = luma(texture(uTex, uv + vec2(0.0, d.y)).rgb);
    float g = luma(texture(uTex, uv + vec2(d.x, d.y)).rgb);
    float gx = (c + 2.0 * r + g) - (a + 2.0 * l + e);
    float gy = (e + 2.0 * f + g) - (a + 2.0 * b + c);
    float edge = length(vec2(gx, gy)) * 0.25;
    float t = p.x * 0.8;
    float w = p.y * 0.25;
    float m = ss(t - w, t + w, edge);
    m = p.w > 0.5 ? 1.0 - m : m;
    return s * m;
}
)glsl", false, false});
    fx.back().writesAlpha = true;
    fx.push_back({"LUT", {"Amount", nullptr, nullptr, nullptr}, {1.0f, 0.5f, 0.5f, 0.5f}, R"glsl(
uniform sampler3D uLut;
uniform float uLutOn;
uniform vec3 uLutScale;
uniform vec3 uLutOffset;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 coord = clamp(c.rgb * uLutScale + uLutOffset, 0.0, 1.0);
    vec3 graded = texture(uLut, coord).rgb;
    return vec4(mix(c.rgb, graded, clamp(p.x, 0.0, 1.0) * uLutOn), c.a);
}
)glsl", false, false});
    fx.push_back({"Strokes", {"Brush Size", "Stroke Length", "Direction", "Detail"}, {0.4f, 0.5f, 0.5f, 0.5f}, R"glsl(
uniform sampler2D uMaskImage;
uniform float uMaskOn;
float strokeHash(vec2 q) {
    return fract(sin(dot(q, vec2(127.1, 311.7))) * 43758.5453);
}
float strokeLuma(vec3 c) {
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = 1.0 / uRes;
    float size = mix(3.0, 26.0, p.x);
    vec2 cellSize = vec2(size) * px;
    vec2 cell = floor(uv / cellSize);
    vec4 sum = vec4(0.0);
    float weight = 0.0;
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            vec2 id = cell + vec2(float(ox), float(oy));
            vec2 center = (id + vec2(strokeHash(id), strokeHash(id + 7.3))) * cellSize;
            float gx = strokeLuma(texture(uTex, center + vec2(px.x * 2.0, 0.0)).rgb) - strokeLuma(texture(uTex, center - vec2(px.x * 2.0, 0.0)).rgb);
            float gy = strokeLuma(texture(uTex, center + vec2(0.0, px.y * 2.0)).rgb) - strokeLuma(texture(uTex, center - vec2(0.0, px.y * 2.0)).rgb);
            float angle = atan(gy, gx) + 1.5707963 + (p.z - 0.5) * 3.14159265 + (strokeHash(id + 3.1) - 0.5) * 0.6;
            vec2 dir = vec2(cos(angle), sin(angle));
            vec2 d = (uv - center) / cellSize;
            d.x *= uAspect;
            float along = dot(d, dir);
            float across = dot(d, vec2(-dir.y, dir.x));
            float len = mix(0.6, 2.2, p.y);
            float mask = smoothstep(len, len * 0.6, abs(along)) * smoothstep(0.42, 0.18, abs(across));
            float bristle = 0.75 + 0.25 * sin(across * mix(12.0, 40.0, p.w) + strokeHash(id) * 6.28);
            if (uMaskOn > 0.5) {
                vec2 bq = vec2(along / len, across / 0.42) * 0.5 + 0.5;
                float inside = step(0.0, bq.x) * step(0.0, bq.y) * step(bq.x, 1.0) * step(bq.y, 1.0);
                mask = textureLod(uMaskImage, vec2(bq.x, 1.0 - bq.y), 0.0).r * inside;
                bristle = 1.0;
            }
            vec4 colour = texture(uTex, center);
            float w = mask * bristle * (0.6 + 0.4 * strokeHash(id + 1.7));
            sum += colour * w;
            weight += w;
        }
    }
    vec4 base = texture(uTex, uv);
    vec4 painted = weight > 0.001 ? sum / weight : base;
    float cover = clamp(weight, 0.0, 1.0);
    return mix(base * 0.85, painted, cover);
}
)glsl", false, false});
    fx.push_back({"Mask Blend", {"Amount", "Invert", "Softness", "Scale"}, {1.0f, 0.0f, 0.0f, 0.5f}, R"glsl(
uniform sampler2D uMaskImage;
uniform float uMaskOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float scale = pow(4.0, p.w * 2.0 - 1.0);
    vec2 q = (uv - 0.5) / scale + 0.5;
    float inside = step(0.0, q.x) * step(0.0, q.y) * step(q.x, 1.0) * step(q.y, 1.0);
    float m = textureLod(uMaskImage, vec2(q.x, 1.0 - q.y), clamp(p.z, 0.0, 1.0) * 6.0).r * inside;
    m = p.y > 0.5 ? 1.0 - m : m;
    return c * mix(1.0, m, clamp(p.x, 0.0, 1.0) * uMaskOn);
}
)glsl", false, false});
    fx.back().writesAlpha = true;
    fx.push_back({"Depth Blur", {"Focus", "Range", "Amount", "Quality"}, {0.6f, 0.15f, 0.5f, 0.5f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uDepthOn < 0.5) {
        return c;
    }
    float d = texture(uDepth, uv).r;
    float away = max(abs(d - p.x) - p.y * 0.5, 0.0);
    float radius = clamp(away * 2.0, 0.0, 1.0) * p.z * 24.0;
    if (radius < 0.5) {
        return c;
    }
    vec2 px = 1.0 / uRes;
    int rings = 2 + int(p.w * 4.0);
    vec4 sum = c;
    float weight = 1.0;
    for (int r = 1; r <= 6; ++r) {
        if (r > rings) {
            break;
        }
        float rr = radius * float(r) / float(rings);
        for (int k = 0; k < 8; ++k) {
            float a = (float(k) + 0.5 * float(r)) * 0.7853982;
            vec2 o = vec2(cos(a), sin(a)) * rr * px;
            sum += texture(uTex, uv + o);
            weight += 1.0;
        }
    }
    return sum / weight;
}
)glsl", false, false});
    fx.push_back({"Depth Fog", {"Distance", "Density", "Hue", "Brightness"}, {0.4f, 0.6f, 0.6f, 0.7f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uDepthOn < 0.5) {
        return c;
    }
    float d = texture(uDepth, uv).r;
    float far = clamp((p.x - d) / max(p.x, 0.001), 0.0, 1.0);
    float fog = clamp(far * p.y * 1.5, 0.0, 1.0);
    vec3 tint = clamp(abs(mod(p.z * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    vec3 fogColor = mix(vec3(1.0), tint, 0.35) * p.w;
    return vec4(mix(c.rgb, fogColor * c.a, fog), c.a);
}
)glsl", false, false});
    fx.push_back({"Depth Displace", {"Amount", "Direction", "Center", "Smooth"}, {0.3f, 0.25f, 0.5f, 0.3f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    if (uDepthOn < 0.5) {
        return texture(uTex, uv);
    }
    float d = textureLod(uDepth, uv, p.w * 4.0).r;
    float a = p.y * 6.2831853;
    vec2 dir = vec2(cos(a), sin(a));
    vec2 shift = dir * (d - p.z) * p.x * 0.08;
    return texture(uTex, clamp(uv + shift, 0.0, 1.0));
}
)glsl", false, false});
    fx.push_back({"Depth Mask", {"Near", "Far", "Softness", "Invert"}, {1.0f, 0.5f, 0.1f, 0.0f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uDepthOn < 0.5) {
        return c;
    }
    float d = texture(uDepth, uv).r;
    float lo = min(p.x, p.y);
    float hi = max(p.x, p.y);
    float s = max(p.z * 0.5, 0.001);
    float m = smoothstep(lo - s, lo, d) * (1.0 - smoothstep(hi, hi + s, d));
    m = p.w > 0.5 ? 1.0 - m : m;
    return c * m;
}
)glsl", false, false});
    fx.back().writesAlpha = true;
    fx.push_back({"Depth View", {"Contrast", "Colors", "Mix", nullptr}, {0.5f, 0.0f, 1.0f, 0.5f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uDepthOn < 0.5) {
        return c;
    }
    float d = clamp((texture(uDepth, uv).r - 0.5) * (0.5 + p.x * 2.0) + 0.5, 0.0, 1.0);
    vec3 gray = vec3(d);
    vec3 heat = clamp(vec3(1.5 - abs(4.0 * d - 3.0), 1.5 - abs(4.0 * d - 2.0), 1.5 - abs(4.0 * d - 1.0)), 0.0, 1.0);
    vec3 shown = mix(gray, heat, step(0.5, p.y));
    return vec4(mix(c.rgb, shown * max(c.a, 0.0001), clamp(p.z, 0.0, 1.0)), c.a);
}
)glsl", false, false});
}

void appendLateEffects(std::vector<EffectDef>& fx) {
    fx.push_back({"Auto Mask", {"Threshold", "Softness", "Invert", "Keep Colour"}, {0.1f, 0.3f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    vec3 c = s.a > 0.001 ? s.rgb / s.a : s.rgb;
    float l = max(max(c.r, c.g), c.b);
    float w = max(p.y * 0.5, 0.002);
    float m = smoothstep(p.x - w, p.x + w, l);
    m = p.z > 0.5 ? 1.0 - m : m;
    vec3 shown = mix(vec3(1.0), c, clamp(p.w, 0.0, 1.0));
    float a = s.a * m;
    return vec4(shown * a, a);
}
)glsl", false, false});
    fx.back().writesAlpha = true;
    fx.push_back({"Depth Pixelation", {"Cells Near", "Cells Far", "Center", "Smooth"}, {0.15f, 0.8f, 0.5f, 0.3f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    if (uDepthOn < 0.5) {
        return texture(uTex, uv);
    }
    float d = textureLod(uDepth, uv, p.w * 4.0).r;
    float k = smoothstep(p.z - 0.25, p.z + 0.25, d);
    float near = mix(4.0, 120.0, p.x);
    float far = mix(4.0, 120.0, p.y);
    float cells = mix(far, near, k);
    vec2 grid = vec2(cells * uAspect, cells);
    vec2 q = (floor(uv * grid) + 0.5) / grid;
    return texture(uTex, q);
}
)glsl", false, false});
    fx.push_back({"Depth Shift", {"Amount", "Direction", "Split", "Colour Split"}, {0.3f, 0.0f, 0.5f, 0.0f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    if (uDepthOn < 0.5) {
        return texture(uTex, uv);
    }
    float d = textureLod(uDepth, uv, 2.0).r;
    float a = p.y * 6.2831853;
    vec2 dir = vec2(cos(a), sin(a));
    vec2 shift = dir * (d - p.z) * p.x * 0.06;
    vec4 c = texture(uTex, clamp(uv + shift, 0.0, 1.0));
    if (p.w > 0.001) {
        vec2 extra = shift * p.w * 1.5;
        c.r = texture(uTex, clamp(uv + shift + extra, 0.0, 1.0)).r;
        c.b = texture(uTex, clamp(uv + shift - extra, 0.0, 1.0)).b;
    }
    return c;
}
)glsl", false, false});
}

}
