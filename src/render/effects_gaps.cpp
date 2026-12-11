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
    fx.push_back({"Person Cutout", {"Softness", "Invert", "Mask", "Shrink"}, {0.4f, 0.0f, 0.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    if (uPersonOn < 0.5) {
        return s;
    }
    float w = mix(0.04, 0.45, p.x);
    float m = personMask(uv);
    float smoothing = paramAt(4);
    if (smoothing > 0.001) {
        vec2 o = smoothing * 6.0 / uRes;
        m = (m * 4.0 + personMask(uv + vec2(o.x, 0.0)) + personMask(uv - vec2(o.x, 0.0)) + personMask(uv + vec2(0.0, o.y)) + personMask(uv - vec2(0.0, o.y))) / 8.0;
    }
    float centre = 0.5 + (p.w - 0.5) * 0.6;
    float k = ss(centre - w, centre + w, m);
    k = p.y > 0.5 ? 1.0 - k : k;
    if (p.z > 0.5) {
        return vec4(vec3(k), 1.0);
    }
    return s * k;
}
)glsl", false, false});
    fx.back().paramNames[4] = "Smooth";
    fx.back().defaults[4] = 0.0f;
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

    fx.push_back({"Text", {"Size", "Position X", "Position Y", "Color"}, {0.35f, 0.5f, 0.5f, 0.0f}, R"glsl(
uniform sampler2D uTextImage;
uniform float uTextOn;
uniform float uTextAspect;
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    if (uTextOn < 0.5) {
        return src;
    }
    float h = mix(0.04, 0.9, p.x);
    float w = h * uTextAspect / uAspect;
    vec2 center = vec2(p.y, p.z);
    vec2 local = (uv - center) / vec2(max(w, 1e-4), max(h, 1e-4)) + 0.5;
    if (local.x < 0.0 || local.x > 1.0 || local.y < 0.0 || local.y > 1.0) {
        return src;
    }
    float a = texture(uTextImage, vec2(local.x, 1.0 - local.y)).r;
    vec3 tint = p.w < 0.02 ? vec3(1.0) : (p.w > 0.98 ? vec3(0.0) : hc(p.w));
    return vec4(mix(src.rgb, tint * max(a, 0.0), a), max(src.a, a));
}
)glsl", false, false});
    fx.back().writesAlpha = true;
    fx.push_back({"Audio Bloom", {"Amount", "Radius", "Threshold", "Tint"}, {0.6f, 0.5f, 0.55f, 0.15f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    float drive = 0.35 + uAudio.x * 1.2 + uAudio.y * 0.6 + uKick * 0.8;
    float radius = mix(0.004, 0.04, p.y) * (0.7 + 0.6 * uAudio.x);
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < 16; ++i) {
        float a = float(i) * 2.39996;
        float r = sqrt(float(i) + 0.5) / 4.0;
        vec2 o = vec2(cos(a), sin(a)) * r * radius * vec2(1.0 / uAspect, 1.0);
        vec3 c = texture(uTex, clamp(uv + o, 0.0, 1.0)).rgb;
        float w = 1.0 - r * 0.6;
        sum += max(c - vec3(p.z), 0.0) * w;
        total += w;
    }
    vec3 glow = sum / max(total, 0.001);
    vec3 tint = mix(vec3(1.0), hc(p.w + uAudio.z * 0.2), clamp(p.w * 2.0, 0.0, 1.0));
    return vec4(src.rgb + glow * tint * p.x * 3.0 * drive, src.a);
}
)glsl", false, false});

    fx.push_back({"Beat Drops", {"Amount", "Drops", "Size", "Speed"}, {0.5f, 0.4f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 asp = vec2(uAspect, 1.0);
    vec2 offset = vec2(0.0);
    float shine = 0.0;
    int count = int(mix(2.0, 12.0, p.y));
    for (int i = 0; i < 12; ++i) {
        if (i >= count) {
            break;
        }
        float fi = float(i);
        float beat = uBeat + fi * 0.37;
        float cycle = floor(beat);
        float age = fract(beat) * mix(0.5, 2.0, p.w);
        vec2 center = vec2(hash21(vec2(cycle, fi)), hash21(vec2(fi, cycle + 3.1)));
        vec2 d = (uv - center) * asp;
        float dist = length(d);
        float front = age * mix(0.15, 0.6, p.z);
        float ring = exp(-pow((dist - front) * 40.0, 2.0)) * exp(-age * 2.5);
        offset += normalize(d + 1e-5) * ring * 0.02;
        shine += ring;
    }
    vec4 c = texture(uTex, clamp(uv + offset * p.x * 2.0 / asp, 0.0, 1.0));
    return vec4(c.rgb + shine * p.x * 0.25 * (0.5 + uKick), c.a);
}
)glsl", false, false});

    fx.push_back({"Eclipse Ring", {"Size", "Glow", "Darkness", "Color"}, {0.45f, 0.6f, 0.8f, 0.08f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    vec2 d = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(d);
    float size = mix(0.08, 0.45, p.x) * (1.0 + uAudio.x * 0.15 + uKick * 0.08);
    float disc = 1.0 - ss(size - 0.004, size + 0.004, r);
    float ang = atan(d.y, d.x);
    float flare = 0.6 + 0.4 * spec(fract(ang / 6.28318 + 0.5));
    float corona = exp(-max(r - size, 0.0) * mix(40.0, 6.0, p.y)) * (1.0 - disc) * flare;
    vec3 tint = mix(vec3(1.0, 0.95, 0.85), hc(p.w), clamp(p.w * 3.0, 0.0, 1.0));
    vec3 col = mix(src.rgb, src.rgb * (1.0 - p.z), disc);
    col += tint * corona * (0.6 + uAudio.y) * p.y * 1.6;
    return vec4(col, src.a);
}
)glsl", false, false});

    fx.push_back({"Snake Slices", {"Slices", "Length", "Speed", "Gap"}, {0.4f, 0.5f, 0.4f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float rows = floor(mix(3.0, 24.0, p.x));
    float row = floor(uv.y * rows);
    float dir = mod(row, 2.0) < 0.5 ? 1.0 : -1.0;
    float travel = uTime * mix(0.05, 0.8, p.z);
    float pathPos = row + (dir > 0.0 ? uv.x : 1.0 - uv.x);
    float head = mod(travel * rows, rows + 1.0);
    float len = mix(0.5, rows, p.y);
    float tail = head - len;
    float inside = step(tail, pathPos) * step(pathPos, head);
    float cellY = fract(uv.y * rows);
    float gap = step(p.w * 0.5, cellY) * step(cellY, 1.0 - p.w * 0.5);
    vec2 q = vec2(uv.x + dir * (head - pathPos) * 0.02, uv.y);
    vec4 c = texture(uTex, clamp(q, 0.0, 1.0));
    return vec4(c.rgb * inside * gap, c.a);
}
)glsl", false, false});

    fx.push_back({"Frame Slices", {"Frames", "Shrink", "Spin", "Beat Push"}, {0.4f, 0.5f, 0.2f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = uv - 0.5;
    float frames = floor(mix(2.0, 10.0, p.x));
    float edge = max(abs(c.x), abs(c.y)) * 2.0;
    float level = floor(edge * frames);
    float push = exp(-fract(uBeat) * 3.0) * p.w;
    float k = pow(mix(0.6, 0.95, 1.0 - p.y), level) * (1.0 + push * 0.1 * level);
    float spin = (p.z - 0.5) * 0.6 * level * (1.0 + push);
    vec2 q = rot(spin) * (c / max(k, 0.05)) + 0.5;
    vec4 col = texture(uTex, mrep(q));
    float border = ss(0.02, 0.0, abs(fract(edge * frames) - 0.0));
    return vec4(col.rgb * (1.0 - border * 0.7), col.a);
}
)glsl", false, false});

    fx.push_back({"Melt", {"Amount", "Drip", "Speed", "Shine"}, {0.5f, 0.5f, 0.4f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float t = uTime * mix(0.1, 1.2, p.z);
    float n = vn(vec2(uv.x * mix(4.0, 22.0, p.y), t));
    float n2 = vn(vec2(uv.x * 9.0 + 4.0, uv.y * 3.0 - t));
    float drip = pow(n, 2.0) * p.x * 0.35 * (0.6 + uv.y);
    vec2 q = uv + vec2((n2 - 0.5) * 0.03 * p.x, drip);
    vec4 c = texture(uTex, clamp(q, 0.0, 1.0));
    float eps = 0.004;
    float h0 = vn(vec2(q.x * 12.0, q.y * 12.0 - t));
    float h1 = vn(vec2((q.x + eps) * 12.0, q.y * 12.0 - t));
    float shine = pow(clamp((h1 - h0) * 60.0, 0.0, 1.0), 3.0);
    return vec4(c.rgb + shine * p.w, c.a);
}
)glsl", false, false});

    fx.push_back({"Spike Sphere", {"Size", "Spikes", "Length", "Spin"}, {0.45f, 0.5f, 0.5f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 d = (uv - 0.5) * vec2(uAspect, 1.0);
    float ang = atan(d.y, d.x) + uTime * (p.w - 0.5) * 2.0;
    float r = length(d);
    float base = mix(0.1, 0.35, p.x);
    float spikes = floor(mix(5.0, 40.0, p.y));
    float s = pow(abs(cos(ang * spikes * 0.5)), 8.0);
    float bands = spec(fract(ang / 6.28318 + 0.5));
    float rim = base * (1.0 + s * mix(0.1, 1.2, p.z) * (0.4 + bands + uKick * 0.5));
    float inside = 1.0 - ss(rim - 0.006, rim + 0.006, r);
    float z = sqrt(max(1.0 - pow(min(r / base, 1.0), 2.0), 0.0));
    vec2 q = d / max(base, 0.01) * (0.5 + 0.5 * (1.0 - z)) * 0.5 + 0.5;
    q = rot(uTime * (p.w - 0.5)) * (q - 0.5) + 0.5;
    vec4 tex = texture(uTex, mrep(q));
    vec4 src = texture(uTex, uv);
    vec3 shade = tex.rgb * (0.35 + 0.65 * z);
    return vec4(mix(src.rgb * 0.25, shade, inside), src.a);
}
)glsl", false, false});

    fx.push_back({"Bit Crush", {"Resolution", "Colors", "Jitter", "Beat"}, {0.4f, 0.4f, 0.2f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float px = mix(2.0, 64.0, p.x * p.x) * (1.0 + exp(-fract(uBeat) * 3.0) * p.w * 2.0);
    vec2 cell = px / uRes;
    float jitter = (hash21(floor(uv / cell) + floor(uTime * 12.0)) - 0.5) * p.z;
    vec2 q = (floor(uv / cell) + 0.5) * cell + vec2(jitter * cell.x, 0.0);
    vec4 c = texture(uTex, clamp(q, 0.0, 1.0));
    float levels = floor(mix(2.0, 32.0, p.y * p.y));
    vec3 crushed = floor(c.rgb * levels + 0.5) / levels;
    return vec4(crushed, c.a);
}
)glsl", false, false});

    fx.push_back({"Meltdown", {"Chaos", "Blocks", "Color Burn", "Beat"}, {0.5f, 0.5f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float hit = exp(-fract(uBeat) * 4.0) * p.w + uKick * 0.5;
    float chaos = p.x * (0.4 + hit);
    float rows = mix(4.0, 60.0, p.y);
    float band = floor(uv.y * rows);
    float t = floor(uTime * 15.0);
    float shift = (hash21(vec2(band, t)) - 0.5) * chaos * 0.4 * step(0.5, hash21(vec2(t, band * 0.7)));
    vec2 q = vec2(fract(uv.x + shift), uv.y);
    vec2 blk = floor(q * vec2(rows * 0.5, rows * 0.3));
    if (hash21(blk + t) < chaos * 0.25) {
        q = (blk + vec2(hash21(blk + 1.0 + t), hash21(blk + 2.0 + t))) / vec2(rows * 0.5, rows * 0.3);
    }
    float split = chaos * 0.03;
    vec3 col;
    col.r = texture(uTex, clamp(q + vec2(split, 0.0), 0.0, 1.0)).r;
    col.g = texture(uTex, clamp(q, 0.0, 1.0)).g;
    col.b = texture(uTex, clamp(q - vec2(split, 0.0), 0.0, 1.0)).b;
    float a = texture(uTex, uv).a;
    col = mix(col, 1.0 - col, step(1.0 - p.z * 0.4 * hit, hash21(vec2(t, band))));
    col = mix(col, col * hc(t * 0.13) * 1.6, p.z * 0.5);
    return vec4(col, a);
}
)glsl", false, false});

    fx.push_back({"Block Blur", {"Block Size", "Blur", "Edges", "Beat"}, {0.4f, 0.6f, 0.2f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float size = mix(4.0, 96.0, p.x * p.x) * (1.0 + exp(-fract(uBeat) * 3.0) * p.w);
    vec2 cell = size / uRes;
    vec2 base = (floor(uv / cell) + 0.5) * cell;
    vec3 sum = vec3(0.0);
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            sum += texture(uTex, clamp(base + vec2(x, y) * cell * 0.2 * p.y * 2.0, 0.0, 1.0)).rgb;
        }
    }
    vec3 blurred = sum / 25.0;
    vec4 src = texture(uTex, uv);
    vec2 f = abs(fract(uv / cell) - 0.5);
    float line = ss(0.5 - 0.04, 0.5, max(f.x, f.y)) * p.z;
    return vec4(blurred * (1.0 - line * 0.6), src.a);
}
)glsl", false, false});
}

}
