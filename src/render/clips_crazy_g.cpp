#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsG(std::vector<ClipDef>& clips) {
    clips.push_back({"Particle Party 3D", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    float t = uTime;
    mat2 spin = rot(t * 0.2);
    for (int i = 0; i < 160; ++i) {
        float fi = float(i);
        float a = hash21(vec2(fi, 1.0)) * 6.28318;
        float b = hash21(vec2(fi, 2.0)) * 6.28318;
        float speed = 0.3 + hash21(vec2(fi, 3.0)) * 0.7;
        float r = 0.9 + 0.35 * sin(t * speed + fi) + uKick * 0.25 * hash21(vec2(fi, 4.0));
        vec3 p = vec3(sin(a + t * speed * 0.5) * cos(b), sin(b + t * 0.3) * 0.8, cos(a + t * speed * 0.5) * cos(b)) * r;
        float knot = mod(fi, 3.0);
        if (knot < 1.0) {
            float k = fi * 0.05 + t * 0.6;
            p = vec3(sin(k) + 2.0 * sin(2.0 * k), cos(k) - 2.0 * cos(2.0 * k), -sin(3.0 * k)) * 0.33;
        }
        p.xz *= spin;
        float z = p.z + 2.6;
        vec2 sp = p.xy / z * 2.0;
        float size = 0.03 / z;
        float dist = length(uv - sp);
        float glow = size * size / (dist * dist + size * size * 0.2);
        col += pal(hash21(vec2(fi, 5.0)) * 0.6 + knot * 0.15 + t * 0.03) * glow * 0.5 * (1.0 + uKick);
    }
    col += pal(0.7) * 0.03 / (length(uv) + 0.3);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Neon Tube Flow 3D", R"glsl(
vec3 tubePath(float s, float k) {
    return vec3(sin(s * 1.3 + k * 2.0 + uTime * 0.5) * 0.9, cos(s * 0.9 + k * 1.3 + uTime * 0.4) * 0.6, s);
}

float field(vec3 p, out float which) {
    float d = 1e9;
    which = 0.0;
    for (int k = 0; k < 6; ++k) {
        float fk = float(k);
        vec3 c = tubePath(p.z, fk);
        float r = 0.06 + 0.02 * sin(p.z * 3.0 + fk);
        float dk = length(p.xy - c.xy) * 0.8 - r;
        if (dk < d) {
            d = dk;
            which = fk;
        }
    }
    return d;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 1.2;
    vec3 ro = vec3(0.0, 0.0, t - 2.5);
    vec3 rd = normalize(vec3(uv, 1.4));
    float d = 0.0;
    float which = 0.0;
    vec3 glow = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, which);
        glow += pal(which / 6.0 + q.z * 0.02) * 0.003 / (0.002 + s * s * 10.0);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 12.0) {
            break;
        }
    }
    vec3 col = glow * 0.08;
    if (hit) {
        vec3 q = ro + rd * d;
        float flow = pow(0.5 + 0.5 * sin(q.z * 6.0 - uTime * 8.0 + which), 6.0);
        col += pal(which / 6.0 + q.z * 0.02) * (1.4 + flow * (1.5 + uKick * 2.0)) * exp(-d * 0.15);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Square Pulse Tunnel", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime;
    vec3 col = vec3(0.0);
    vec2 sway = vec2(sin(t * 0.4), cos(t * 0.3)) * 0.15;
    for (int i = 0; i < 24; ++i) {
        float fi = float(i);
        float z = fract(fi / 24.0 - t * 0.15);
        float scale = 0.08 / max(z, 0.01);
        vec2 p = (uv - sway * (1.0 - z)) / scale;
        p *= rot(fi * 0.12 + t * 0.15 + floor(uBeat) * 0.25 * step(0.5, fract(fi * 0.5)));
        float sq = max(abs(p.x), abs(p.y));
        float w = 0.012 / scale + 0.004;
        float edge = ss(w, 0.0, abs(sq - 1.0));
        float corner = ss(0.15, 0.0, length(abs(p) - 1.0)) * 0.6;
        float fade = ss(0.0, 0.1, z) * ss(1.0, 0.6, z);
        float beatHit = exp(-fract(uBeat - fi / 6.0) * 6.0);
        col += pal(fi * 0.07 + t * 0.03) * (edge + corner) * fade * (0.6 + beatHit * (1.0 + uKick));
    }
    col += pal(0.6) * exp(-length(uv) * 4.0) * 0.15;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Sci-Fi Neon Frames 3D", R"glsl(
float frameShape(vec3 p, float kind) {
    if (kind < 1.0) {
        return max(abs(max(abs(p.x), abs(p.y)) - 0.5) - 0.02, abs(p.z) - 0.02);
    } else if (kind < 2.0) {
        return length(vec2(length(p.xy) - 0.45, p.z)) - 0.02;
    }
    float tri = max(abs(p.x) * 0.866 + p.y * 0.5, -p.y) - 0.3;
    return max(abs(tri) - 0.02, abs(p.z) - 0.02);
}

float field(vec3 p, out float id) {
    vec3 cell = floor(p / vec3(2.0, 2.0, 2.5));
    vec3 q = mod(p, vec3(2.0, 2.0, 2.5)) - vec3(1.0, 1.0, 1.25);
    id = hash21(cell.xy + cell.z * 3.1);
    q.xy *= rot(uTime * (id - 0.5) * 1.5 + id * 6.0);
    q.xz *= rot(sin(uTime * 0.4 + id * 6.0) * 0.4);
    return frameShape(q, floor(id * 3.0));
}

void main() {
    vec2 uv = centered();
    float t = uTime * 1.3;
    vec3 ro = vec3(1.0, 1.0, t);
    vec3 rd = normalize(vec3(uv, 1.2));
    rd.xy *= rot(uTime * 0.05);
    float d = 0.0;
    float id = 0.0;
    vec3 glow = vec3(0.0);
    for (int i = 0; i < 80; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, id);
        glow += pal(id + q.z * 0.02) * 0.003 / (0.001 + s * s * 20.0) * exp(-d * 0.15);
        if (s < 0.001) {
            glow += pal(id + q.z * 0.02) * 2.0 * exp(-d * 0.15);
            break;
        }
        d += s * 0.8;
        if (d > 18.0) {
            break;
        }
    }
    vec3 col = glow * 0.12 * (1.0 + uKick * 0.8) + pal(0.75) * 0.015;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Flicker Strobe Bars 3D", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    vec3 rd = normalize(vec3(uv, 1.3));
    rd.xz *= rot(sin(uTime * 0.2) * 0.4);
    float beatStep = floor(uBeat * 2.0);
    for (int side = 0; side < 2; ++side) {
        float sx = side == 0 ? -1.0 : 1.0;
        if (rd.x * sx > 0.0) {
            float t = 1.5 / abs(rd.x);
            vec3 p = rd * t;
            float bar = floor(p.z * 2.0 + uTime * 3.0);
            float on = step(0.45, hash21(vec2(bar, beatStep + float(side) * 7.0)));
            float shape = ss(0.08, 0.0, abs(fract(p.z * 2.0 + uTime * 3.0) - 0.5) - 0.12) * step(abs(p.y), 1.2);
            col += pal(bar * 0.05 + float(side) * 0.3) * shape * on * exp(-t * 0.12) * 2.0;
        }
    }
    if (rd.y < 0.0) {
        float t = 1.2 / -rd.y;
        vec3 p = rd * t;
        float bar = floor(p.z * 2.0 + uTime * 3.0);
        float refl = ss(0.08, 0.0, abs(fract(p.z * 2.0 + uTime * 3.0) - 0.5) - 0.12) * ss(1.7, 1.3, abs(p.x));
        col += pal(bar * 0.05) * refl * 0.15 * exp(-t * 0.12);
    }
    float strobe = step(0.9, fract(uBeat * 4.0)) * step(0.5, hash21(vec2(beatStep, 3.0)));
    col += vec3(1.0) * strobe * 0.25;
    col *= 1.0 + uKick * 0.6;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Storm Light", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime;
    vec3 col = vec3(0.0);
    float flashT = fract(uBeat * 0.5);
    float seed = floor(uBeat * 0.5);
    vec2 src = vec2((hash21(vec2(seed, 1.0)) - 0.5) * 2.0, 0.2 + hash21(vec2(seed, 2.0)) * 0.5);
    float flash = exp(-flashT * 8.0) * (0.6 + uKick) + exp(-abs(flashT - 0.12) * 40.0) * 0.6;
    float trans = 1.0;
    for (int i = 0; i < 14; ++i) {
        float fi = float(i);
        float layer = fi / 14.0;
        vec2 p = uv * (1.0 + layer * 1.5) + vec2(t * 0.05 * (1.0 + layer), layer * 3.0);
        float den = ss(0.45, 0.75, fbm(p * 1.5 + fbm(p * 0.8 + t * 0.05) * 1.2));
        float dist = length(uv - src * (1.0 - layer * 0.3));
        float lit = flash * exp(-dist * (2.0 + layer * 2.0)) * 3.0;
        float ambient = 0.12 + 0.1 * (1.0 - layer) + 0.1 * fbm(p * 0.5 + t * 0.1);
        vec3 c = mix(pal(0.6) * 0.3, vec3(1.0, 0.95, 1.0), clamp(lit, 0.0, 1.0)) * (ambient + lit);
        col += trans * c * den * 0.35;
        trans *= 1.0 - den * 0.25;
    }
    float x = src.x;
    float y = uv.y;
    float bx = x;
    float amp = 0.15;
    for (int i = 0; i < 4; ++i) {
        bx += (vnoise(vec2(y * (6.0 + float(i) * 6.0), seed + float(i))) - 0.5) * amp;
        amp *= 0.5;
    }
    float bolt = 0.003 / (abs(uv.x - bx) + 0.002) * step(uv.y, src.y) * ss(-1.0, -0.6, uv.y) * step(flashT, 0.15);
    col += mix(vec3(0.9, 0.95, 1.0), pal(0.6), 0.3) * bolt;
    col += trans * vec3(0.005, 0.006, 0.015);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Lights Up Rig 3D", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    float seq = floor(uBeat);
    for (int row = 0; row < 3; ++row) {
        float fr = float(row);
        float y = 0.55 - fr * 0.45;
        float trussD = abs(uv.y - y - 0.11);
        col += vec3(0.08) * ss(0.012, 0.0, trussD) + vec3(0.05) * ss(0.005, 0.0, abs(trussD - 0.03));
        for (int i = 0; i < 8; ++i) {
            float fi = float(i);
            vec2 c = vec2(-1.4 + fi * 0.4, y);
            float mode = mod(seq, 4.0);
            float on = 0.0;
            if (mode < 1.0) {
                on = step(abs(fi - mod(uBeat * 4.0, 8.0)), 0.5);
            } else if (mode < 2.0) {
                on = step(0.5, fract((fi + fr) * 0.5 + uBeat * 2.0));
            } else if (mode < 3.0) {
                on = exp(-fract(uBeat) * 4.0);
            } else {
                on = step(0.6, hash21(vec2(fi + fr * 8.0, floor(uBeat * 4.0))));
            }
            vec2 d = uv - c;
            float lens = ss(0.07, 0.055, length(d));
            float housing = ss(0.085, 0.08, length(d)) - lens;
            vec3 lc = mix(vec3(1.0, 0.8, 0.55), pal(fi * 0.1 + fr * 0.3), 0.5);
            float cells = 0.5 + 0.5 * step(0.5, fract((d.x + d.y) * 40.0));
            col += vec3(0.04) * housing;
            col += lc * lens * (0.05 + on * 2.0 * cells);
            col += lc * on * 0.012 / (dot(d, d) + 0.004) * (0.6 + uKick);
            float beam = on * ss(0.08 + max(-d.y, 0.0) * 0.4, 0.0, abs(d.x)) * step(d.y, 0.0) * exp(d.y * 1.2);
            col += lc * beam * 0.08;
        }
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Splines And Cubes 3D", R"glsl(
vec3 spline(float s, float k) {
    return vec3(sin(s * 2.0 + k) * 1.2, sin(s * 3.0 + k * 1.7) * 0.6, cos(s * 2.0 + k * 0.6) * 1.2);
}

float field(vec3 p, out float id) {
    float d = 1e9;
    id = 0.0;
    for (int k = 0; k < 3; ++k) {
        float fk = float(k);
        for (int i = 0; i < 10; ++i) {
            float fi = float(i);
            float s = fi * 0.628 + uTime * (0.3 + fk * 0.1);
            vec3 c = spline(s, fk * 2.1);
            vec3 q = p - c;
            q.xy *= rot(s * 2.0 + uTime);
            q.yz *= rot(s * 1.3);
            float size = 0.08 + 0.04 * sin(s * 3.0 + uTime) + uKick * 0.03;
            float b = sdBox(q, vec3(size)) - 0.01;
            if (b < d) {
                d = b;
                id = fk + fi * 0.1;
            }
        }
    }
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.6, -2.2);
    ro.xz *= rot(uTime * 0.1);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float id = 0.0;
    bool hit = false;
    for (int i = 0; i < 70; ++i) {
        float s = field(ro + rd * d, id);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s;
        if (d > 8.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    for (int k = 0; k < 3; ++k) {
        float fk = float(k);
        float best = 1e3;
        for (int i = 0; i < 48; ++i) {
            float s = float(i) / 48.0 * 6.28318;
            vec3 c = spline(s, fk * 2.1);
            vec3 rel = c - ro;
            float z = dot(rel, fw);
            vec2 sp = vec2(dot(rel, rt), dot(rel, up)) / max(z, 0.1) * 1.5;
            best = min(best, length(uv - sp));
        }
        col += pal(fk * 0.33 + 0.1) * 0.004 / (best + 0.003) * 0.8;
    }
    if (hit) {
        vec3 q = ro + rd * d;
        float i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, i0) - field(q - e.xyy, i0), field(q + e.yxy, i0) - field(q - e.yxy, i0), field(q + e.yyx, i0) - field(q - e.yyx, i0)));
        vec3 c = pal(floor(id) * 0.33 + 0.1);
        float dif = clamp(dot(n, normalize(vec3(0.4, 0.9, -0.3))), 0.0, 1.0);
        float edge = pow(1.0 - abs(dot(n, rd)), 3.0);
        col = c * (0.2 + dif) + c * edge * 2.0 + vec3(1.0) * pow(dif, 30.0) * 0.5;
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Floating Polygons 3D", R"glsl(
float tetra(vec3 p, float s) {
    return (max(abs(p.x + p.y) - p.z, abs(p.x - p.y) + p.z) - s) / 1.7320508;
}

float field(vec3 p, out float id) {
    vec3 cell = floor(p / 1.6);
    vec3 q = mod(p, 1.6) - 0.8;
    id = hash21(cell.xy + cell.z * 5.3);
    q += (vec3(hash21(cell.xy + 1.0), hash21(cell.yz + 2.0), hash21(cell.zx + 3.0)) - 0.5) * 0.6;
    q.xy *= rot(uTime * (0.4 + id) + id * 9.0);
    q.yz *= rot(uTime * (0.3 + id * 0.5));
    float kind = floor(id * 3.0);
    float s = 0.18 + 0.1 * id;
    if (kind < 1.0) {
        return tetra(q, s);
    } else if (kind < 2.0) {
        return sdBox(q, vec3(s * 0.7));
    }
    vec3 a = abs(q);
    return (a.x + a.y + a.z - s * 1.4) * 0.57735;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.6;
    vec3 ro = vec3(0.8, 0.8, t);
    vec3 rd = normalize(vec3(uv, 1.3));
    rd.xz *= rot(sin(uTime * 0.15) * 0.4);
    float d = 0.0;
    float id = 0.0;
    bool hit = false;
    vec3 glow = vec3(0.0);
    for (int i = 0; i < 80; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, id);
        glow += pal(id) * 0.0015 / (0.002 + s * s * 30.0) * exp(-d * 0.2);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 14.0) {
            break;
        }
    }
    vec3 col = glow * 0.1;
    if (hit) {
        vec3 q = ro + rd * d;
        float i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, i0) - field(q - e.xyy, i0), field(q + e.yxy, i0) - field(q - e.yxy, i0), field(q + e.yyx, i0) - field(q - e.yyx, i0)));
        float edge = 1.0 - ss(0.0, 0.25, abs(dot(n, rd)));
        float facet = 0.5 + 0.5 * dot(n, normalize(vec3(0.3, 0.8, -0.5)));
        vec3 c = pal(id + uTime * 0.03);
        col += (vec3(0.03) + c * facet * 0.3 + c * edge * 2.0 * (1.0 + uKick)) * exp(-d * 0.15);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Creature Feature 3D", R"glsl(
float smin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}

float field(vec3 p, out float glowMask) {
    float body = length(p * vec3(1.0, 1.2, 1.0)) - 0.45 - 0.03 * sin(uTime * 3.0) - uKick * 0.04;
    float d = body;
    glowMask = 0.0;
    for (int i = 0; i < 8; ++i) {
        float fi = float(i);
        float a = fi / 8.0 * 6.28318;
        vec3 q = p;
        q.xz *= rot(a);
        float s = clamp(q.x, 0.0, 1.6);
        float wig = sin(s * 4.0 - uTime * 2.5 + fi) * 0.25 * s;
        vec3 c = vec3(s, -s * 0.5 + wig, sin(s * 3.0 + uTime + fi) * 0.15 * s);
        float r = 0.12 * (1.0 - s / 1.7) + 0.01;
        float arm = length(q - c) - r;
        if (arm < d + 0.05) {
            glowMask = fract(s * 6.0 - uTime);
        }
        d = smin(d, arm, 0.12);
    }
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.6, -2.6);
    ro.xz *= rot(uTime * 0.15);
    vec3 fw = normalize(vec3(0.0, -0.2, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float gm = 0.0;
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        float s = field(ro + rd * d, gm);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 7.0) {
            break;
        }
    }
    vec3 col = vec3(0.0, 0.01, 0.02) + pal(0.6) * 0.03 * (1.0 - uv.y);
    if (hit) {
        vec3 q = ro + rd * d;
        float g0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, g0) - field(q - e.xyy, g0), field(q + e.yxy, g0) - field(q - e.yxy, g0), field(q + e.yyx, g0) - field(q - e.yyx, g0)));
        field(q, gm);
        float sss = pow(1.0 - abs(dot(n, rd)), 2.0);
        float spots = ss(0.6, 0.8, vnoise(q.xz * 14.0 + q.y * 9.0));
        vec3 skin = vec3(0.04, 0.02, 0.06);
        vec3 c = pal(0.45 + q.y * 0.3);
        float pulse = ss(0.2, 0.0, abs(gm - 0.5) - 0.3);
        col = skin + c * sss * 1.2 + c * spots * (0.6 + uKick) + c * pulse * 0.8;
        col += vec3(1.0) * pow(clamp(dot(reflect(rd, n), normalize(vec3(0.3, 1.0, -0.2))), 0.0, 1.0), 40.0) * 0.6;
    }
    for (int i = 0; i < 20; ++i) {
        float fi = float(i);
        vec2 bp = vec2(hash21(vec2(fi, 1.0)) * 2.4 - 1.2, fract(hash21(vec2(fi, 2.0)) + uTime * 0.04) * 2.0 - 1.0);
        col += pal(0.5) * 0.0003 / (dot(uv - bp, uv - bp) + 0.0002);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Ultra Bursts", R"glsl(
void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    vec3 col = vec3(0.0);
    for (int i = 0; i < 4; ++i) {
        float fi = float(i);
        float age = fract(uBeat * 0.5 - fi * 0.25);
        float seed = floor(uBeat * 0.5 - fi * 0.25);
        float spikes = 8.0 + floor(hash21(vec2(seed, 1.0)) * 4.0) * 4.0;
        float rot0 = hash21(vec2(seed, 2.0)) * 6.28;
        float ray = pow(0.5 + 0.5 * cos((a + rot0) * spikes), 20.0 + age * 40.0);
        float front = age * 2.2;
        float shell = exp(-abs(r - front) * (8.0 + age * 10.0));
        float inside = ss(front, front * 0.3, r);
        vec3 c = pal(hash21(vec2(seed, 3.0)) + r * 0.2);
        col += c * (ray * inside * 1.4 + shell * 0.9) * (1.0 - age) * (1.0 - age);
    }
    float core = exp(-r * 8.0) * (1.0 + uKick * 3.0);
    col += vec3(1.0, 0.95, 0.9) * core;
    col += pal(0.6) * 0.02 / (r + 0.2);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});
}

}
