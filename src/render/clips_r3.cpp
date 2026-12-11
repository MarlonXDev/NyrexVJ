#include "render/clip_library_extra.hpp"

namespace nvj {

namespace {

const char* kShapeTail = R"glsl(
void main() {
    vec2 uv = centered();
    float pulse = 1.0 + uKick * 0.15;
    uv = rot(uTime * 0.15) * uv / pulse;
    float d = shapeDist(uv);
    float px = 2.5 / uRes.y * 2.0 / max(uScale, 0.05);
    float fill = 1.0 - smoothstep(-px, px, d);
    float rim = 1.0 - smoothstep(0.0, px * 2.0, abs(d + 0.04));
    vec3 col = mix(uColorA, uColorB, clamp(uv.y * 0.5 + 0.5, 0.0, 1.0));
    if (uRainbow > 0.5) {
        col = rainbow(uTime * 0.1 + uv.y * 0.3);
    }
    vec3 o = col * fill + (vec3(1.0) - col * 0.3) * rim * 0.35;
    fragColor = vec4(o, max(fill, rim * 0.35));
}
)glsl";

std::string shapeClip(const char* dist) {
    return std::string(dist) + kShapeTail;
}

}

void appendRound3Clips(std::vector<ClipDef>& clips) {
    clips.push_back({"Shape Circle", shapeClip(R"glsl(
float shapeDist(vec2 p) {
    return length(p) - 0.6;
}
)glsl"), false});

    clips.push_back({"Shape Rectangle", shapeClip(R"glsl(
float shapeDist(vec2 p) {
    vec2 q = abs(p) - vec2(0.8, 0.5);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
}
)glsl"), false});

    clips.push_back({"Shape Polygon", shapeClip(R"glsl(
float shapeDist(vec2 p) {
    float n = 6.0;
    float a = atan(p.x, p.y) + 3.14159265;
    float seg = 6.28318 / n;
    float r = length(p);
    return cos(floor(0.5 + a / seg) * seg - a) * r - 0.6;
}
)glsl"), false});

    clips.push_back({"Shape Star", shapeClip(R"glsl(
float shapeDist(vec2 p) {
    float n = 5.0;
    float m = 2.4;
    float r = 0.7;
    float an = 3.14159265 / n;
    float en = 3.14159265 / m;
    vec2 acs = vec2(cos(an), sin(an));
    vec2 ecs = vec2(cos(en), sin(en));
    float bn = mod(atan(p.x, p.y), 2.0 * an) - an;
    p = length(p) * vec2(cos(bn), abs(sin(bn)));
    p -= r * acs;
    p += ecs * clamp(-dot(p, ecs), 0.0, r * acs.y / ecs.y);
    return length(p) * sign(p.x);
}
)glsl"), false});

    clips.push_back({"Spectral Shape", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    for (int i = 0; i < 24; ++i) {
        float fi = float(i);
        float band = spec((fi + 0.5) / 24.0);
        float a = fi / 24.0 * 6.28318 + uTime * 0.12;
        float ring = 0.55 + 0.25 * sin(uTime * 0.3 + fi * 0.7);
        vec2 centre = vec2(cos(a), sin(a)) * ring;
        float r = 0.04 + band * 0.32;
        float d = length(uv - centre);
        float fill = 1.0 - smoothstep(r - 0.01, r, d);
        float edge = 1.0 - smoothstep(0.0, 0.012, abs(d - r));
        vec3 c = pal(fi / 24.0 + uTime * 0.03);
        col = max(col, c * (fill * 0.35 + edge) * (0.4 + band));
    }
    float core = length(uv);
    float pulse = 0.18 + uKick * 0.12 + uAudio.x * 0.1;
    col += pal(uTime * 0.05) * (1.0 - smoothstep(pulse - 0.01, pulse, core)) * 0.6;
    col += vec3(1.0) * (1.0 - smoothstep(0.0, 0.01, abs(core - pulse))) * 0.8;
    fragColor = vec4(col, max(max(col.r, col.g), col.b));
}
)glsl", false});

    clips.push_back({"Test Card", R"glsl(
void main() {
    vec2 uv = vUv;
    vec2 a = vec2(uRes.x / uRes.y, 1.0);
    vec3 col = vec3(0.12);
    vec2 g = uv * a * 12.0;
    vec2 gf = abs(fract(g) - 0.5);
    float px = 12.0 / uRes.y;
    float grid = 1.0 - smoothstep(0.5 - px * 1.5, 0.5 - px * 0.5, max(gf.x, gf.y));
    col = mix(col, vec3(0.75), 1.0 - grid);
    if (uv.y > 0.3 && uv.y < 0.7 && uv.x > 0.12 && uv.x < 0.88) {
        float k = floor((uv.x - 0.12) / 0.76 * 7.0);
        vec3 bars[7] = vec3[7](vec3(0.75), vec3(0.75, 0.75, 0.0), vec3(0.0, 0.75, 0.75), vec3(0.0, 0.75, 0.0), vec3(0.75, 0.0, 0.75), vec3(0.75, 0.0, 0.0), vec3(0.0, 0.0, 0.75));
        col = bars[int(clamp(k, 0.0, 6.0))];
        if (uv.y < 0.38) {
            col = vec3((uv.x - 0.12) / 0.76);
        }
    }
    float q = 1.0 / uRes.y;
    vec2 c = (uv - 0.5) * a;
    float r = length(c);
    float ring = 1.0 - smoothstep(q * 0.5, q * 1.5, abs(r - 0.45));
    float crossL = (1.0 - smoothstep(q * 0.5, q * 1.5, abs(c.x))) + (1.0 - smoothstep(q * 0.5, q * 1.5, abs(c.y)));
    float diag = (1.0 - smoothstep(q * 0.5, q * 1.5, abs(c.x / a.x - c.y))) + (1.0 - smoothstep(q * 0.5, q * 1.5, abs(c.x / a.x + c.y)));
    col = mix(col, vec3(1.0), clamp(ring + crossL + diag * 0.6, 0.0, 1.0));
    float edge = min(min(uv.x, 1.0 - uv.x) * a.x, min(uv.y, 1.0 - uv.y));
    col = mix(col, vec3(1.0, 0.2, 0.2), 1.0 - smoothstep(q, q * 3.0, edge));
    float tick = step(0.5, fract(uTime));
    col = mix(col, vec3(1.0), (1.0 - smoothstep(0.03, 0.033, length(c - vec2(0.0, 0.32)))) * tick);
    fragColor = vec4(col, 1.0);
}
)glsl", false});
}

}
