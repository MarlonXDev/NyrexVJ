#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsC(std::vector<ClipDef>& clips) {
    clips.push_back({"Sacred Geometry Bloom", R"glsl(
float circleLine(vec2 p, vec2 c, float r, float w) {
    return w / (abs(length(p - c) - r) + w * 0.6);
}

float segLine(vec2 p, vec2 a, vec2 b, float w) {
    vec2 pa = p - a;
    vec2 ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return w / (length(pa - ba * h) + w * 0.6);
}

void main() {
    vec2 uv = centered();
    float t = uTime;
    vec2 p = uv * (0.78 - 0.06 * uKick);
    p *= rot(t * 0.08);
    float r = 0.22;
    float lines = 0.0;
    lines += circleLine(p, vec2(0.0), r, 0.004);
    for (int i = 0; i < 6; ++i) {
        float a = float(i) * 1.0472;
        vec2 c = vec2(cos(a), sin(a)) * r;
        lines += circleLine(p, c, r, 0.004);
        vec2 c2 = vec2(cos(a), sin(a)) * r * 2.0;
        lines += circleLine(p, c2, r, 0.003) * 0.7;
        vec2 c3 = vec2(cos(a + 0.5236), sin(a + 0.5236)) * r * 1.732;
        lines += circleLine(p, c3, r, 0.003) * 0.7;
    }
    vec2 pts[12];
    for (int i = 0; i < 6; ++i) {
        float a = float(i) * 1.0472 + t * 0.12;
        pts[i] = vec2(cos(a), sin(a)) * r * 2.0;
        pts[i + 6] = vec2(cos(a), sin(a)) * r;
    }
    float meta = 0.0;
    for (int i = 0; i < 12; ++i) {
        for (int j = i + 1; j < 12; ++j) {
            meta += segLine(p, pts[i], pts[j], 0.0015);
        }
    }
    float outer = circleLine(p, vec2(0.0), r * 3.0, 0.006) + circleLine(p, vec2(0.0), r * 3.15, 0.003);
    float ang = atan(p.y, p.x);
    float ticks = step(0.92, fract(ang / 6.28318 * 72.0)) * ss(0.012, 0.0, abs(length(p) - r * 3.3));
    vec3 col = pal(0.15 + length(p) * 0.6 + t * 0.03) * lines * 0.3;
    col += pal(0.6) * meta * 0.12 * (0.6 + 0.8 * uKick);
    col += pal(0.85) * (outer * 0.4 + ticks * 1.2);
    col += pal(0.3) * exp(-length(p) * 5.0) * 0.3;
    float halo = exp(-abs(length(p) - (0.2 + fract(uBeat * 0.5) * 0.9)) * 30.0) * (1.0 - fract(uBeat * 0.5));
    col += pal(0.5) * halo * 0.6;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Neon Polyhedra 3D", R"glsl(
float capsule(vec3 p, vec3 a, vec3 b, float r) {
    vec3 pa = p - a;
    vec3 ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h) - r;
}

float icosa(vec3 p, float s) {
    float g = 1.618034;
    vec3 v[12];
    v[0] = vec3(-1.0, g, 0.0);
    v[1] = vec3(1.0, g, 0.0);
    v[2] = vec3(-1.0, -g, 0.0);
    v[3] = vec3(1.0, -g, 0.0);
    v[4] = vec3(0.0, -1.0, g);
    v[5] = vec3(0.0, 1.0, g);
    v[6] = vec3(0.0, -1.0, -g);
    v[7] = vec3(0.0, 1.0, -g);
    v[8] = vec3(g, 0.0, -1.0);
    v[9] = vec3(g, 0.0, 1.0);
    v[10] = vec3(-g, 0.0, -1.0);
    v[11] = vec3(-g, 0.0, 1.0);
    float d = 1e9;
    for (int i = 0; i < 12; ++i) {
        for (int j = i + 1; j < 12; ++j) {
            if (abs(length(v[i] - v[j]) - 2.0) < 0.01) {
                d = min(d, capsule(p, v[i] * s, v[j] * s, 0.012));
            }
        }
    }
    return d;
}

float octa(vec3 p, float s) {
    vec3 v[6];
    v[0] = vec3(s, 0.0, 0.0);
    v[1] = vec3(-s, 0.0, 0.0);
    v[2] = vec3(0.0, s, 0.0);
    v[3] = vec3(0.0, -s, 0.0);
    v[4] = vec3(0.0, 0.0, s);
    v[5] = vec3(0.0, 0.0, -s);
    float d = 1e9;
    for (int i = 0; i < 6; ++i) {
        for (int j = i + 1; j < 6; ++j) {
            if (dot(v[i], v[j]) > -0.5 * s * s) {
                d = min(d, capsule(p, v[i], v[j], 0.01));
            }
        }
    }
    return d;
}

float field(vec3 p, out float which) {
    vec3 a = p;
    a.xz *= rot(uTime * 0.4);
    a.xy *= rot(uTime * 0.27);
    float d1 = icosa(a, 0.42 + 0.04 * uKick);
    vec3 b = p;
    b.yz *= rot(-uTime * 0.6);
    b.xz *= rot(uTime * 0.35);
    float d2 = octa(b, 1.05);
    vec3 c = p;
    c.xy *= rot(uTime * 0.9);
    float d3 = abs(sdBox(c, vec3(0.28))) - 0.008;
    d3 = max(d3, -sdBox(c, vec3(0.3, 0.26, 0.26)));
    d3 = max(d3, -sdBox(c, vec3(0.26, 0.3, 0.26)));
    d3 = max(d3, -sdBox(c, vec3(0.26, 0.26, 0.3)));
    which = d1 < d2 ? (d1 < d3 ? 0.0 : 2.0) : (d2 < d3 ? 1.0 : 2.0);
    return min(d1, min(d2, d3));
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.0, -2.3);
    vec3 rd = normalize(vec3(uv, 1.7));
    float d = 0.0;
    float which = 0.0;
    vec3 glow = vec3(0.0);
    for (int i = 0; i < 70; ++i) {
        float s = field(ro + rd * d, which);
        glow += pal(which * 0.3 + uTime * 0.03) * 0.0025 / (0.0015 + s * s * 4.0);
        if (s < 0.001) {
            glow += pal(which * 0.3 + uTime * 0.03) * 2.0;
            break;
        }
        d += s * 0.9;
        if (d > 7.0) {
            break;
        }
    }
    vec3 col = glow * 0.08 * (1.0 + uKick * 0.8);
    vec2 g = abs(fract(uv * 6.0) - 0.5);
    col += pal(0.7) * ss(0.48, 0.5, max(g.x, g.y)) * 0.03;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Code Rain Tunnel 3D", R"glsl(
float glyph(vec2 p, float seed) {
    vec2 g = floor(p * vec2(3.0, 5.0));
    if (g.x < 0.0 || g.x > 2.0 || g.y < 0.0 || g.y > 4.0) {
        return 0.0;
    }
    return step(0.45, hash21(g + seed * 13.1));
}

void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    float depth = 0.5 / max(r, 0.03) + uTime * 1.2;
    float cols = 48.0;
    float colId = floor((a / 6.28318 + 0.5) * cols);
    float speed = 1.5 + hash21(vec2(colId, 1.0)) * 3.0;
    float y = depth * 4.0 + uTime * speed;
    float row = floor(y);
    vec2 cellUv = vec2(fract((a / 6.28318 + 0.5) * cols), fract(y));
    float seed = hash21(vec2(colId, row)) + floor(uTime * 6.0 * hash21(vec2(row, colId))) * 0.1;
    float ch = glyph(cellUv * vec2(1.3, 1.1) - vec2(0.15, 0.05), seed);
    float headPos = fract(uTime * speed * 0.15 + hash21(vec2(colId, 7.0)));
    float trail = fract(depth * 0.25 - headPos);
    float bright = pow(1.0 - trail, 3.0);
    float head = ss(0.03, 0.0, trail);
    vec3 green = mix(vec3(0.1, 1.0, 0.4), pal(0.4), 0.35);
    vec3 col = green * ch * bright * 1.4 + vec3(0.8, 1.0, 0.9) * ch * head * 2.0;
    col *= ss(0.03, 0.3, r) * (0.8 + uKick * 0.6);
    col += green * exp(-r * 8.0) * 0.4;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Spectrum Skyline 3D", R"glsl(
float field(vec3 p, out float band) {
    float cellX = floor(p.x / 0.5);
    float cellZ = floor(p.z / 0.5);
    band = clamp((cellX + 16.0) / 32.0, 0.0, 1.0);
    float level = spec(band * 0.9 + 0.02);
    float rowFade = exp(-max(cellZ, 0.0) * 0.12);
    float h = 0.15 + (level * 5.0 + 0.8 * hash21(vec2(cellX, cellZ))) * rowFade * (0.7 + 0.3 * sin(uTime * 2.0 + cellZ * 0.7 + cellX * 0.3));
    vec2 local = vec2(mod(p.x, 0.5) - 0.25, mod(p.z, 0.5) - 0.25);
    float box = sdBox(vec3(local.x, p.y - h * 0.5, local.y), vec3(0.2, h * 0.5, 0.2));
    return min(box, p.y);
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 3.6, -3.5);
    ro.x = sin(uTime * 0.15) * 2.5;
    vec3 ta = vec3(0.0, 0.2, 4.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    vec3 col = vec3(0.0);
    float att = 1.0;
    vec3 p = ro;
    vec3 dir = rd;
    for (int bounce = 0; bounce < 2; ++bounce) {
        float d = 0.0;
        float band = 0.0;
        bool hit = false;
        for (int i = 0; i < 90; ++i) {
            float s = field(p + dir * d, band);
            if (s < 0.002) {
                hit = true;
                break;
            }
            d += s * 0.7;
            if (d > 25.0) {
                break;
            }
        }
        vec3 sky = mix(pal(0.85) * 0.15, vec3(0.0), clamp(dir.y * 3.0, 0.0, 1.0));
        if (!hit) {
            col += att * sky;
            break;
        }
        vec3 q = p + dir * d;
        field(q, band);
        if (q.y < 0.003) {
            att *= 0.45;
            p = q + vec3(0.0, 0.005, 0.0);
            dir = reflect(dir, vec3(0.0, 1.0, 0.0));
            continue;
        }
        vec3 c = pal(band + uTime * 0.02);
        float h0 = 0.0;
        vec2 local = abs(vec2(mod(q.x, 0.5) - 0.25, mod(q.z, 0.5) - 0.25));
        float rim = ss(0.17, 0.2, max(local.x, local.y));
        float seg = ss(0.06, 0.0, abs(fract(q.y * 5.0) - 0.5) - 0.4);
        col += att * (c * 0.25 + c * seg * 0.5 + c * rim * 1.2) * exp(-d * 0.04) * (1.0 + uKick * 0.5);
        break;
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Truchet Tube Maze 3D", R"glsl(
float tube(vec3 p, out float id) {
    vec3 cell = floor(p);
    vec3 f = fract(p) - 0.5;
    float h = hash21(cell.xy + cell.z * 7.31);
    id = h;
    if (h > 0.5) {
        f.x = -f.x;
    }
    if (fract(h * 7.0) > 0.5) {
        f.y = -f.y;
    }
    vec3 a = f - vec3(0.5, 0.5, 0.0);
    vec3 b = f - vec3(-0.5, 0.0, 0.5);
    vec3 c = f - vec3(0.0, -0.5, -0.5);
    float t1 = length(vec2(length(a.xy) - 0.5, a.z)) - 0.07;
    float t2 = length(vec2(length(b.xz) - 0.5, b.y)) - 0.07;
    float t3 = length(vec2(length(c.yz) - 0.5, c.x)) - 0.07;
    float d = min(t1, min(t2, t3));
    return max(d, 0.22 - length(p.xy - vec2(0.5)));
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.5;
    vec3 ro = vec3(0.5, 0.5, t);
    vec3 rd = normalize(vec3(uv, 1.0));
    rd.xy *= rot(t * 0.3);
    rd.xz *= rot(0.3 * sin(t * 0.4));
    float d = 0.0;
    float id = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        float s = tube(ro + rd * d, id);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 9.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        float i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(tube(q + e.xyy, i0) - tube(q - e.xyy, i0), tube(q + e.yxy, i0) - tube(q - e.yxy, i0), tube(q + e.yyx, i0) - tube(q - e.yyx, i0)));
        vec3 l = normalize(ro - q + vec3(0.0, 0.5, 0.0));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float rim = pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 3.0);
        float flow = ss(0.08, 0.0, abs(fract(dot(q, vec3(1.0)) * 1.5 - uTime * 0.8) - 0.5) - 0.38);
        vec3 c = pal(id * 0.5 + q.z * 0.04);
        col = c * (0.1 + dif * 0.6) + c * rim * 1.2 + pal(id + 0.5) * flow * (1.0 + uKick * 1.5);
        col *= exp(-d * 0.25);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Spiral Galaxy", R"glsl(
void main() {
    vec2 uv = centered();
    float tilt = 0.55 + 0.1 * sin(uTime * 0.07);
    vec2 p = uv * 0.8;
    p.y /= tilt;
    p *= rot(uTime * 0.05);
    float r = length(p);
    float a = atan(p.y, p.x);
    float arms = 2.0;
    float spiral = a * arms - log(r + 0.001) * 4.5 + uTime * 0.15;
    float armMask = pow(0.5 + 0.5 * cos(spiral), 3.0);
    vec2 dustP = vec2(cos(spiral), sin(spiral)) * (0.5 + r * 2.0) + r * 3.0;
    float dust = fbm(dustP * 2.5);
    float disk = exp(-r * 2.4);
    float bulge = exp(-r * 9.0) * 1.6;
    vec3 young = mix(pal(0.55), vec3(0.6, 0.8, 1.0), 0.5);
    vec3 old = vec3(1.0, 0.85, 0.6);
    vec3 col = young * armMask * disk * (0.6 + dust) * 1.6;
    col += old * bulge;
    col *= 1.0 - ss(0.45, 0.75, dust) * armMask * 0.8 * ss(0.05, 0.3, r);
    vec2 sc = floor(p * 160.0);
    float stars = step(0.985 - armMask * disk * 0.03, hash21(sc)) * disk * 2.5;
    col += mix(young, old, hash21(sc + 3.0)) * stars;
    vec2 bc = floor(uv * 110.0);
    col += vec3(step(0.995, hash21(bc + 11.0))) * 0.5;
    col += pal(0.85) * exp(-abs(spiral - floor(spiral / 6.28318) * 6.28318 - 3.14) * 2.0) * 0.0;
    col *= 1.0 + uKick * 0.3;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", false});

    clips.push_back({"Electric Grid Storm", R"glsl(
float boltPath(vec2 p, float x0, float seed) {
    float y = p.y;
    float x = x0;
    float amp = 0.25;
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        x += (vnoise(vec2(y * (3.0 + fi * 4.0), seed + fi * 7.0)) - 0.5) * amp;
        amp *= 0.55;
    }
    return abs(p.x - x);
}

void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.25, 1.3));
    if (rd.y < 0.0) {
        float tFloor = 0.8 / -rd.y;
        vec2 fp = rd.xz * tFloor + vec2(0.0, uTime * 2.0);
        vec2 gp = fp * 1.2;
        vec2 gd = 0.5 - abs(fract(gp) - 0.5);
        vec2 gw = fwidth(gp) * 1.2 + 0.005;
        float line = max(1.0 - ss(0.0, gw.x, gd.x), 1.0 - ss(0.0, gw.y, gd.y));
        float pulse = exp(-fract(fp.y * 0.1 - uBeat * 0.25) * 4.0);
        col += pal(0.55) * line * (0.4 + pulse) * exp(-tFloor * 0.08);
    }
    float flashSeed = floor(uBeat);
    float flash = 0.35 + uKick * 1.2;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float x0 = (hash21(vec2(flashSeed, fi)) - 0.5) * 2.4;
        float on = step(0.3, hash21(vec2(flashSeed, fi + 5.0)));
        float dist = boltPath(uv, x0, flashSeed * 3.0 + fi);
        float above = ss(-0.25, -0.1, uv.y);
        float flick = step(0.3, fract(uTime * 7.0 + fi * 0.37));
        col += mix(vec3(0.9, 0.95, 1.0), pal(0.6 + fi * 0.1), 0.4) * 0.006 / (dist + 0.002) * above * on * flash * flick;
        col += pal(0.6) * 0.03 / (dist + 0.05) * above * on * flash * 0.3;
    }
    float cloud = fbm(uv * vec2(2.0, 4.0) + vec2(uTime * 0.1, 0.0));
    col += pal(0.8) * cloud * ss(-0.1, 1.0, uv.y) * (0.1 + flash * 0.3);
    col += pal(0.55) * exp(-abs(uv.y + 0.12) * 14.0) * 0.25;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Crystal Cave 3D", R"glsl(
vec3 voronoi3(vec3 p) {
    vec3 b = floor(p);
    vec3 f = fract(p);
    float d1 = 9.0;
    float d2 = 9.0;
    float id = 0.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 o = vec3(float(x), float(y), float(z));
                vec3 h = vec3(hash21(b.xy + o.xy + (b.z + o.z) * 3.7), hash21(b.yz + o.yz + 5.1), hash21(b.zx + o.zx + 9.3));
                vec3 r = o + h - f;
                float d = dot(r, r);
                if (d < d1) {
                    d2 = d1;
                    d1 = d;
                    id = h.x;
                } else if (d < d2) {
                    d2 = d;
                }
            }
        }
    }
    return vec3(sqrt(d1), sqrt(d2), id);
}

float field(vec3 p, out vec3 v) {
    v = voronoi3(p * 1.4);
    float cave = 1.3 - length(p.xy - vec2(sin(p.z * 0.4) * 0.5, cos(p.z * 0.3) * 0.3));
    float crystals = (v.y - v.x) * 0.35;
    return min(cave + crystals * 1.4 - 0.1, 9.0);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.5;
    vec3 ro = vec3(sin(t * 0.4) * 0.5, cos(t * 0.3) * 0.3, t);
    vec3 rd = normalize(vec3(uv, 1.2));
    float d = 0.0;
    vec3 v = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        float s = field(ro + rd * d, v);
        if (s < 0.003) {
            hit = true;
            break;
        }
        d += s * 0.6;
        if (d > 10.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        vec3 v0;
        vec2 e = vec2(0.01, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, v0) - field(q - e.xyy, v0), field(q + e.yxy, v0) - field(q - e.yxy, v0), field(q + e.yyx, v0) - field(q - e.yyx, v0)));
        field(q, v);
        vec3 c = pal(v.z * 0.5 + 0.2);
        float edge = ss(0.06, 0.0, v.y - v.x);
        float fres = pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 2.0);
        vec3 l = normalize(ro + vec3(0.0, 0.3, 0.8) - q);
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float inner = 0.5 + 0.5 * sin(v.z * 30.0 + uTime * 2.0);
        col = c * (0.12 + dif * 0.5) + c * fres * 0.9 + c * edge * (1.2 + uKick * 1.5) + c * inner * 0.15;
        col *= exp(-d * 0.22);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Speaker Wall 3D", R"glsl(
float field(vec3 p, out vec2 id) {
    id = floor(p.xy / 0.6);
    vec2 local = mod(p.xy, 0.6) - 0.3;
    float band = clamp(hash21(id) * 0.6 + (id.y + 3.0) * 0.06, 0.0, 1.0);
    float level = spec(band * 0.4);
    float push = level * 0.08 * (0.5 + uKick) + uKick * 0.03;
    float r = length(local);
    float cone = p.z - (0.12 - ss(0.25, 0.02, r) * 0.1 - push * ss(0.24, 0.0, r));
    float cab = sdBox(vec3(local, p.z - 0.25), vec3(0.29, 0.29, 0.25));
    return max(cab, -max(r - 0.25, -cone));
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(1.2 * sin(uTime * 0.12), 0.4 * sin(uTime * 0.09), -2.4);
    vec3 ta = vec3(0.0, 0.0, 0.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * uv.x + up * uv.y);
    float d = 0.0;
    vec2 id = vec2(0.0);
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        float s = field(ro + rd * d, id);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 12.0) {
            break;
        }
    }
    vec3 col = vec3(0.005);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, i0) - field(q - e.xyy, i0), field(q + e.yxy, i0) - field(q - e.yxy, i0), field(q + e.yyx, i0) - field(q - e.yyx, i0)));
        field(q, id);
        vec2 local = mod(q.xy, 0.6) - 0.3;
        float r = length(local);
        vec3 l = normalize(vec3(0.3, 0.6, -1.0));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float sp = pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 30.0);
        vec3 base = vec3(0.13, 0.12, 0.14);
        float ring = ss(0.015, 0.0, abs(r - 0.255));
        float dust = ss(0.05, 0.0, r);
        vec3 c = pal(hash21(id) * 0.3 + uTime * 0.03);
        col = base * (0.3 + dif) + sp * 0.5 + c * ring * (1.2 + uKick * 2.0) + c * dust * 1.2 + c * ss(0.25, 0.1, r) * 0.08;
        col *= exp(-d * 0.08);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Domino Cube Wave 3D", R"glsl(
float field(vec3 p, out vec2 id) {
    id = floor(p.xz / 0.7 + 0.5);
    vec2 c = id * 0.7;
    vec3 q = p - vec3(c.x, 0.0, c.y);
    float wave = sin(length(id) * 0.6 - uTime * 2.2) * 0.5 + 0.5;
    float lift = wave * 0.6 + uKick * 0.2 * hash21(id);
    q.y -= lift;
    q.xz *= rot(wave * 1.57);
    q.xy *= rot(wave * 0.8);
    return sdBox(q, vec3(0.24)) - 0.02;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(5.0 * cos(uTime * 0.08), 4.5, 5.0 * sin(uTime * 0.08));
    vec3 fw = normalize(vec3(0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.7 + rt * uv.x + up * uv.y);
    float d = 0.0;
    vec2 id = vec2(0.0);
    bool hit = false;
    for (int i = 0; i < 100; ++i) {
        float s = field(ro + rd * d, id);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.5;
        if (d > 20.0) {
            break;
        }
    }
    vec3 col = vec3(0.01, 0.008, 0.02);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, i0) - field(q - e.xyy, i0), field(q + e.yxy, i0) - field(q - e.yxy, i0), field(q + e.yyx, i0) - field(q - e.yyx, i0)));
        field(q, id);
        vec3 l = normalize(vec3(0.4, 1.0, 0.3));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float sp = pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 24.0);
        float wave = sin(length(id) * 0.6 - uTime * 2.2) * 0.5 + 0.5;
        vec3 c = pal(length(id) * 0.05 + wave * 0.2);
        col = c * (0.1 + dif * 0.8) + sp * 0.6 + c * pow(wave, 6.0) * 1.2 * (1.0 + uKick);
        col *= exp(-d * 0.05);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});
}

}
