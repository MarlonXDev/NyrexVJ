#include "render/effect_library_extra.hpp"

namespace nvj {

namespace {

EffectDef wide(const char* name, std::array<const char*, kParamCount> names, std::array<float, kParamCount> defaults, const char* body, bool is3d) {
    EffectDef def;
    def.name = name;
    def.paramNames = names;
    def.defaults = defaults;
    for (size_t i = 0; i < defaults.size(); ++i) {
        if (names[i] == nullptr) {
            def.defaults[i] = 0.5f;
        }
    }
    def.body = body;
    def.is3d = is3d;
    return def;
}

}

void appendCrazyEffectsB(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Crystal Prism 3D", {"Size", "Refraction", "Dispersion", "Spin", "Shine", "Beat Push"}, {0.5f, 0.5f, 0.5f, 0.4f, 0.5f, 0.3f}, R"glsl(
float prismD(vec3 p) {
    p.xz *= rot(uTime * mix(0.0, 1.2, paramAt(3)));
    p.xy *= rot(0.4);
    vec3 q = abs(p);
    float tri = max(q.z - 0.6, max(q.x * 0.866 + p.y * 0.5, -p.y) - 0.3);
    return tri;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float size = mix(0.6, 1.6, p.x) * (1.0 + paramAt(5) * 0.15 * exp(-fract(uBeat) * 5.0));
    vec3 ro = vec3(0.0, 0.0, -2.0);
    vec3 rd = normalize(vec3(sp, 1.4));
    float d = 0.0;
    bool hit = false;
    for (int i = 0; i < 48; ++i) {
        float s = prismD((ro + rd * d) / size) * size;
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s;
        if (d > 5.0) {
            break;
        }
    }
    vec3 base = texture(uTex, uv).rgb;
    if (!hit) {
        return vec4(base, 1.0);
    }
    vec3 q = ro + rd * d;
    vec2 e = vec2(0.002, 0.0);
    vec3 n = normalize(vec3(prismD((q + e.xyy) / size) - prismD((q - e.xyy) / size), prismD((q + e.yxy) / size) - prismD((q - e.yxy) / size), prismD((q + e.yyx) / size) - prismD((q - e.yyx) / size)));
    float k = mix(0.05, 0.35, p.y);
    float disp = mix(0.0, 0.06, p.z);
    vec3 col;
    col.r = texture(uTex, clamp(uv + n.xy * (k + disp), 0.0, 1.0)).r;
    col.g = texture(uTex, clamp(uv + n.xy * k, 0.0, 1.0)).g;
    col.b = texture(uTex, clamp(uv + n.xy * (k - disp), 0.0, 1.0)).b;
    float fres = pow(1.0 - abs(dot(n, rd)), 3.0);
    float edge = ss(0.6, 1.0, fres);
    col = col * (0.85 + 0.3 * n.y) + vec3(1.0) * pow(clamp(dot(reflect(rd, n), normalize(vec3(0.3, 0.8, -0.4))), 0.0, 1.0), 30.0) * paramAt(4) * 2.0 + hc(0.55 + n.x * 0.2) * edge * paramAt(4);
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Shard Burst 3D", {"Shards", "Explode", "Spin", "Depth", "Beat Kick", "Edge Glow"}, {0.4f, 0.4f, 0.5f, 0.5f, 0.6f, 0.4f}, R"glsl(
vec2 shardCenter(vec2 cell) {
    return cell + 0.5 + (vec2(hash21(cell), hash21(cell + 7.1)) - 0.5) * 0.8;
}

vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(4.0, 14.0, p.x));
    vec2 grid = vec2(n * uAspect, n);
    float kick = paramAt(4) * exp(-fract(uBeat) * 3.0);
    float amount = p.y * 0.6 + kick * 0.6;
    vec2 g = uv * grid;
    vec3 col = vec3(0.0);
    float best = 1e3;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            vec2 cell = floor(g) + vec2(float(x), float(y));
            vec2 c = shardCenter(cell);
            float h = hash21(cell + 3.3);
            float z = amount * (0.4 + h) * p.w;
            float scale = 1.0 + z;
            vec2 dir = (c / grid - 0.5);
            vec2 moved = c + dir * grid * amount * (0.3 + h * 0.5);
            float ang = (h - 0.5) * amount * 6.0 * p.z;
            vec2 local = (g - moved) * rot(ang) / scale;
            vec2 src = c + local;
            vec2 srcCell = floor(src);
            float md = 9.0;
            vec2 owner = srcCell;
            for (int yy = -1; yy <= 1; ++yy) {
                for (int xx = -1; xx <= 1; ++xx) {
                    vec2 oc = srcCell + vec2(float(xx), float(yy));
                    float dd = length(src - shardCenter(oc));
                    if (dd < md) {
                        md = dd;
                        owner = oc;
                    }
                }
            }
            if (owner == cell && z < best + 1e-4) {
                float edgeDist = 9.0;
                for (int yy = -1; yy <= 1; ++yy) {
                    for (int xx = -1; xx <= 1; ++xx) {
                        vec2 oc = srcCell + vec2(float(xx), float(yy));
                        if (oc != cell) {
                            vec2 a = shardCenter(cell);
                            vec2 b = shardCenter(oc);
                            edgeDist = min(edgeDist, dot(src - (a + b) * 0.5, normalize(b - a)));
                        }
                    }
                }
                vec3 img = texture(uTex, clamp(src / grid, 0.0, 1.0)).rgb;
                float edge = ss(0.06, 0.0, abs(edgeDist));
                col = img * (0.75 + 0.25 * cos(ang)) + hc(0.55 + h * 0.3) * edge * paramAt(5) * 1.5;
                best = z;
            }
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Ribbon Twist 3D", {"Twist", "Speed", "Width", "Shine", "Backdrop", "Beat Push"}, {0.5f, 0.4f, 0.7f, 0.5f, 0.15f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float twist = mix(0.0, 6.0, p.x) * (1.0 + paramAt(5) * exp(-fract(uBeat) * 4.0) * 0.5);
    float ang = sp.y * twist + uTime * mix(0.0, 2.0, p.y);
    float c = cos(ang);
    float w = mix(0.2, 0.9, p.z) * uAspect * 0.5;
    float x = sp.x / max(abs(c), 0.02);
    vec3 col = texture(uTex, uv).rgb * paramAt(4);
    if (abs(x) < w) {
        vec2 suv = vec2((c > 0.0 ? x : -x) / (2.0 * w) + 0.5, uv.y);
        vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
        float shade = 0.3 + 0.7 * abs(c);
        float back = step(c, 0.0);
        img = mix(img, img.bgr * 0.8, back);
        float spec = pow(abs(c), 40.0) * paramAt(3) * 1.5;
        col = img * shade + vec3(spec);
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Glass Orbs 3D", {"Count", "Size", "Refraction", "Speed", "Shine", "Beat Push"}, {0.4f, 0.5f, 0.5f, 0.4f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    vec2 offs = vec2(0.0);
    float shine = 0.0;
    float rim = 0.0;
    int count = int(mix(2.0, 9.0, p.x));
    float push = paramAt(5) * exp(-fract(uBeat) * 4.0);
    for (int i = 0; i < 9; ++i) {
        if (i >= count) {
            break;
        }
        float fi = float(i);
        float sp0 = uTime * mix(0.05, 0.8, p.w);
        vec2 c = vec2(sin(sp0 * (0.7 + fi * 0.13) + fi * 2.3) * uAspect * 0.4, cos(sp0 * (0.6 + fi * 0.17) + fi * 1.7) * 0.35);
        float R = mix(0.06, 0.22, p.y) * (0.7 + 0.5 * hash21(vec2(fi, 1.0))) * (1.0 + push * 0.2);
        vec2 d = sp - c;
        float d2 = dot(d, d) / (R * R);
        if (d2 < 1.0) {
            vec3 n = vec3(d / R, sqrt(1.0 - d2));
            offs -= n.xy * R * mix(0.3, 1.5, p.z);
            shine += pow(clamp(dot(n, normalize(vec3(-0.4, 0.5, 0.8))), 0.0, 1.0), 40.0);
            rim += pow(1.0 - n.z, 3.0);
        }
    }
    vec2 suv = uv + offs / vec2(uAspect, 1.0);
    vec3 col = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
    col += vec3(1.0) * shine * paramAt(4) * 1.5 + hc(0.55) * rim * paramAt(4) * 0.5;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Pixel Explode 3D", {"Blocks", "Explode", "Depth", "Spin", "Beat Kick", "Gap"}, {0.4f, 0.3f, 0.5f, 0.3f, 0.6f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(8.0, 48.0, p.x));
    vec2 grid = vec2(n * uAspect, n);
    float kick = paramAt(4) * exp(-fract(uBeat) * 3.0);
    float amount = p.y + kick;
    vec2 sp = uv - 0.5;
    vec3 col = vec3(0.0);
    float bestZ = -1e3;
    for (int layer = 0; layer < 6; ++layer) {
        float fl = float(layer);
        float zTest = fl / 5.0;
        float scale = 1.0 + zTest * amount * p.z * 1.5;
        vec2 base = sp / scale;
        vec2 rotated = base * rot(-zTest * amount * p.w * 1.5);
        vec2 suv = rotated + 0.5;
        vec2 cell = floor(suv * grid);
        float h = hash21(cell);
        float lum = luma(texture(uTex, (cell + 0.5) / grid).rgb);
        float z = clamp((h * 0.5 + lum * 0.5), 0.0, 1.0);
        if (abs(z - zTest) < 0.1 && z > bestZ) {
            vec2 local = fract(suv * grid);
            float gap = mix(0.0, 0.3, paramAt(5));
            if (local.x > gap && local.y > gap && local.x < 1.0 - gap && local.y < 1.0 - gap && suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0) {
                vec3 img = texture(uTex, (cell + 0.5) / grid).rgb;
                float shade = 0.6 + 0.4 * (1.0 - zTest * amount * 0.5);
                col = img * shade * (1.0 + zTest * amount * 0.5);
                bestZ = z;
            }
        }
    }
    if (bestZ < -100.0) {
        col = texture(uTex, uv).rgb * 0.1;
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Accordion Fold 3D", {"Folds", "Angle", "Speed", "Shadows", "Beat Push"}, {0.4f, 0.5f, 0.3f, 0.6f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float folds = floor(mix(2.0, 16.0, p.x));
    float push = paramAt(4) * exp(-fract(uBeat) * 4.0);
    float ang = (0.5 + 0.5 * sin(uTime * mix(0.0, 2.0, p.z))) * mix(0.0, 1.3, p.y) + push * 0.3;
    float c = cos(ang);
    float total = c;
    float x = (uv.x - 0.5) / total + 0.5;
    vec3 col = vec3(0.0);
    if (x > 0.0 && x < 1.0) {
        float panel = floor(x * folds);
        float local = fract(x * folds);
        float facing = mod(panel, 2.0) < 1.0 ? 1.0 : -1.0;
        float persp = 1.0 + facing * sin(ang) * (local - 0.5) * 0.4;
        float y = (uv.y - 0.5) / persp + 0.5;
        if (y > 0.0 && y < 1.0) {
            vec3 img = texture(uTex, vec2(x, y)).rgb;
            float light = facing > 0.0 ? 1.0 : mix(1.0, 0.35, p.w);
            float crease = ss(0.04, 0.0, min(local, 1.0 - local)) * p.w * 0.4;
            col = img * light * (1.0 - crease) + vec3(1.0) * crease * 0.2 * step(0.0, facing);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Mirror Floor 3D", {"Size", "Tilt", "Reflection", "Horizon", "Glow", "Spin"}, {0.55f, 0.4f, 0.5f, 0.45f, 0.5f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float horizon = mix(-0.4, 0.1, p.w);
    float size = mix(0.25, 0.6, p.x);
    float yaw = sin(uTime * mix(0.0, 1.0, paramAt(5))) * 0.6;
    float c = cos(yaw);
    float s = sin(yaw);
    vec3 col = vec3(0.0);
    float screenBottom = horizon;
    vec2 q = sp - vec2(0.0, screenBottom);
    float persp = 1.0 + q.x * s * mix(0.0, 1.5, p.y);
    vec2 local = vec2(q.x / max(c, 0.2) / persp, q.y / persp);
    vec2 suv = vec2(local.x / (size * uAspect) + 0.5, local.y / size);
    if (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0) {
        col = texture(uTex, suv).rgb;
        vec2 e = min(suv, 1.0 - suv);
        col += hc(0.6) * ss(0.02, 0.0, min(e.x, e.y)) * paramAt(4) * 1.5;
    } else if (q.y < 0.0) {
        vec2 ruv = vec2(suv.x, -suv.y);
        float fade = exp(suv.y * 4.0);
        if (ruv.x > 0.0 && ruv.x < 1.0 && ruv.y < 1.0) {
            vec3 refl = texture(uTex, ruv + vec2(0.003 * sin(ruv.y * 80.0 + uTime * 2.0), 0.0)).rgb;
            col = refl * p.z * fade;
        }
        vec2 g = abs(fract(vec2(sp.x / max(-q.y, 0.02) * 0.3, 0.2 / max(-q.y, 0.02) + uTime * 0.5)) - 0.5);
        col += hc(0.6) * ss(0.47, 0.5, max(g.x, g.y)) * 0.15 * paramAt(4) * ss(0.0, -0.3, q.y);
    }
    col += hc(0.6) * exp(-abs(q.y) * 40.0) * paramAt(4) * 0.3;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Fractal Kaleido", {"Folds", "Zoom", "Rotation", "Speed", "Offset", "Beat Push"}, {0.5f, 0.4f, 0.3f, 0.3f, 0.5f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    float zoom = mix(0.6, 2.5, p.y) * (1.0 + paramAt(5) * 0.3 * exp(-fract(uBeat) * 4.0));
    q *= zoom;
    int folds = int(mix(2.0, 7.0, p.x));
    float t = uTime * mix(0.0, 0.6, p.w);
    float trap = 0.0;
    for (int i = 0; i < 7; ++i) {
        if (i >= folds) {
            break;
        }
        q = abs(q) - vec2(mix(0.1, 0.6, paramAt(4)), 0.3);
        q *= rot(p.z * 2.0 + t + float(i) * 0.3);
        q *= 1.12;
        trap += exp(-length(q) * 4.0);
    }
    vec2 suv = fract(q * 0.5 + 0.5);
    suv = abs(suv * 2.0 - 1.0);
    vec3 col = texture(uTex, suv).rgb;
    col *= 1.0 + trap * 0.08;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Slice Depth 3D", {"Slices", "Depth", "Speed", "Tilt", "Beat Kick", "Colour Split"}, {0.4f, 0.5f, 0.4f, 0.4f, 0.5f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(4.0, 40.0, p.x));
    float kick = paramAt(4) * exp(-fract(uBeat) * 4.0);
    vec2 sp = uv - 0.5;
    vec3 col = vec3(0.0);
    for (int k = 0; k < 3; ++k) {
        float fk = float(k);
        float row = floor(uv.y * n + fk - 1.0);
        float z = sin(row * 1.7 + uTime * mix(0.2, 3.0, p.z)) * p.y + kick * (hash21(vec2(row, floor(uBeat))) - 0.5) * 2.0;
        float scale = 1.0 + z * 0.4;
        float tilt = (p.w - 0.5) * z * 0.5;
        vec2 q = vec2(sp.x / scale + tilt * sp.y, sp.y / scale) + 0.5;
        if (floor(q.y * n) == row && q.x > 0.0 && q.x < 1.0) {
            float split = paramAt(5) * 0.02 * z;
            vec3 img;
            img.r = texture(uTex, clamp(q + vec2(split, 0.0), 0.0, 1.0)).r;
            img.g = texture(uTex, q).g;
            img.b = texture(uTex, clamp(q - vec2(split, 0.0), 0.0, 1.0)).b;
            col = img * (0.8 + z * 0.4);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));
}

}
