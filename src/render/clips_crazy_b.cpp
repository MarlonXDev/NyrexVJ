#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsB(std::vector<ClipDef>& clips) {
    clips.push_back({"Neon Rain City 3D", R"glsl(
float building(vec3 p, out vec2 cell) {
    cell = floor(p.xz / 2.0);
    vec2 local = mod(p.xz, 2.0) - 1.0;
    float h = 1.5 + hash21(cell) * 6.0;
    float street = step(abs(cell.x + 0.5), 0.6);
    h *= 1.0 - street;
    return sdBox(vec3(local.x, p.y - h * 0.5, local.y), vec3(0.62, h * 0.5, 0.62));
}

void main() {
    vec2 uv = centered();
    float t = uTime * 1.6;
    vec3 ro = vec3(0.0, 1.3 + 0.3 * sin(uTime * 0.3), t);
    vec3 rd = normalize(vec3(uv.x, uv.y + 0.05, 1.8));
    rd.xz *= rot(0.12 * sin(uTime * 0.17));
    float d = 0.0;
    vec2 cell = vec2(0.0);
    bool hit = false;
    for (int i = 0; i < 100; ++i) {
        vec3 q = ro + rd * d;
        float s = min(building(q, cell), q.y);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 40.0) {
            break;
        }
    }
    vec3 sky = mix(pal(0.8) * 0.3, vec3(0.01, 0.01, 0.03), clamp(rd.y * 3.0, 0.0, 1.0));
    vec3 col = sky;
    if (hit) {
        vec3 q = ro + rd * d;
        building(q, cell);
        vec2 e = vec2(0.002, 0.0);
        vec2 c0;
        vec3 n = normalize(vec3(min(building(q + e.xyy, c0), q.y) - min(building(q - e.xyy, c0), q.y), min(building(q + e.yxy, c0), q.y + e.x) - min(building(q - e.yxy, c0), q.y - e.x), min(building(q + e.yyx, c0), q.y) - min(building(q - e.yyx, c0), q.y)));
        if (q.y < 0.01) {
            vec3 r = reflect(rd, vec3(0.0, 1.0, 0.0));
            float lane = ss(0.06, 0.0, abs(abs(q.x) - 0.5));
            float wet = 0.4 + 0.6 * vnoise(q.xz * 3.0);
            col = sky * 0.6 + pal(0.6 + 0.1 * sin(q.z * 0.2)) * lane * 0.6 + pal(0.1) * pow(clamp(r.y, 0.0, 1.0), 2.0) * 0.1 * wet;
            float glowLine = exp(-abs(q.x) * 1.4) * (0.3 + 0.7 * vnoise(vec2(q.z * 0.3, uTime)));
            col += pal(0.95) * glowLine * 0.25 * wet;
        } else {
            vec2 wuv = abs(n.x) > 0.5 ? q.zy : q.xy;
            vec2 win = fract(wuv * vec2(3.0, 4.0));
            vec2 wid = floor(wuv * vec2(3.0, 4.0));
            float lit = step(0.55, hash21(wid + cell * 7.0)) * step(0.15, win.x) * step(0.2, win.y) * step(win.x, 0.8) * step(win.y, 0.75);
            float flick = 0.7 + 0.3 * sin(uTime * 3.0 + hash21(wid) * 20.0);
            vec3 wc = pal(hash21(cell) * 0.4 + hash21(wid) * 0.2);
            float shade = 0.5 + 0.5 * abs(n.x);
            col = vec3(0.03, 0.025, 0.05) * shade + wc * lit * flick * 1.3;
            float sign = step(0.85, hash21(cell + 2.0)) * ss(0.12, 0.0, abs(fract(q.y * 0.25 + hash21(cell)) - 0.5)) * step(abs(n.y), 0.5);
            col += pal(hash21(cell + 9.0)) * sign * 2.0 * (0.6 + 0.4 * uKick);
        }
        col = mix(col, sky, 1.0 - exp(-d * 0.045));
    }
    float rain = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        vec2 ruv = uv * vec2(40.0 + fi * 25.0, 2.0) + vec2(fi * 7.0, uTime * (8.0 + fi * 3.0));
        vec2 rid = floor(ruv);
        float r = step(0.93, hash21(vec2(rid.x, floor(ruv.y + hash21(vec2(rid.x, fi)) * 10.0))));
        rain += r * ss(0.5, 0.0, abs(fract(ruv.x) - 0.5)) * 0.25;
    }
    col += pal(0.55) * rain * 0.35;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Plasma Orb Storm", R"glsl(
float bolt(vec2 p, float seed, float t) {
    float a = seed * 6.28318 + t * 0.4;
    vec2 dir = vec2(cos(a), sin(a));
    float along = dot(p, dir);
    vec2 perp = vec2(-dir.y, dir.x);
    float wobble = (fbm(vec2(along * 4.0, seed * 13.0 + floor(t * 12.0))) - 0.5) * 0.25 * along;
    float off = abs(dot(p, perp) - wobble);
    float inRange = ss(0.33, 0.38, along) * ss(1.5, 0.9, along);
    return inRange * 0.004 / (off + 0.003);
}

void main() {
    vec2 uv = centered();
    float r = length(uv);
    float t = uTime;
    vec3 col = vec3(0.0);
    vec2 sp = uv / 0.36;
    float z = sqrt(max(0.0, 1.0 - dot(sp, sp)));
    if (z > 0.0) {
        vec3 n = vec3(sp, z);
        vec2 suv = vec2(atan(n.x, n.z) + t * 0.3, n.y * 1.5);
        float plasma = fbm(suv * 3.0 + vec2(t * 0.4, 0.0)) + 0.5 * fbm(suv * 7.0 - t * 0.6);
        col = pal(plasma * 0.6 + 0.2) * (0.4 + plasma * 1.4) * (0.6 + 0.6 * z);
        col += vec3(1.0) * pow(plasma, 4.0) * 0.8;
    }
    float corona = 0.04 / (abs(r - 0.36) + 0.02);
    col += pal(0.3) * corona * 0.25 * (1.0 + uKick * 1.5);
    for (int i = 0; i < 7; ++i) {
        float fi = float(i);
        float lit = step(0.35, hash21(vec2(fi, floor(t * 3.0 + fi * 0.37))));
        col += pal(0.55 + fi * 0.04) * bolt(uv, hash21(vec2(fi, 3.0)) + fi * 0.13, t) * lit * (0.5 + uKick);
    }
    float sparks = 0.0;
    for (int i = 0; i < 40; ++i) {
        float fi = float(i);
        float life = fract(t * 0.4 + hash21(vec2(fi, 1.0)));
        float a = hash21(vec2(fi, 2.0)) * 6.28318;
        vec2 pos = vec2(cos(a), sin(a)) * (0.38 + life * 1.1);
        sparks += 0.0006 / (dot(uv - pos, uv - pos) + 0.0004) * (1.0 - life);
    }
    col += pal(0.15) * sparks;
    col += pal(0.7) * 0.04 * exp(-r * 1.5);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Infinite Mirror Room 3D", R"glsl(
float shapes(vec3 p) {
    vec3 q = p;
    q.xz *= rot(uTime * 0.5);
    q.xy *= rot(uTime * 0.3);
    float knot = length(vec2(length(q.xz) - 0.45, q.y)) - 0.12;
    float cube = sdBox(q, vec3(0.22)) - 0.02;
    return min(knot, cube + 0.15 * sin(uTime));
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.0, -1.6);
    ro.xz *= rot(sin(uTime * 0.2) * 0.6);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.3 + rt * uv.x + up * uv.y);
    vec3 col = vec3(0.0);
    float att = 1.0;
    vec3 p = ro;
    vec3 dir = rd;
    for (int bounce = 0; bounce < 7; ++bounce) {
        vec3 tb = (sign(dir) * 2.0 - p) / dir;
        float tw = min(min(tb.x, tb.y), tb.z);
        float d = 0.0;
        bool hitShape = false;
        for (int i = 0; i < 48; ++i) {
            float s = shapes(p + dir * d);
            if (s < 0.002) {
                hitShape = true;
                break;
            }
            d += s;
            if (d > tw) {
                break;
            }
        }
        if (hitShape) {
            vec3 q = p + dir * d;
            vec2 e = vec2(0.002, 0.0);
            vec3 n = normalize(vec3(shapes(q + e.xyy) - shapes(q - e.xyy), shapes(q + e.yxy) - shapes(q - e.yxy), shapes(q + e.yyx) - shapes(q - e.yyx)));
            float fres = pow(1.0 - clamp(dot(n, -dir), 0.0, 1.0), 2.0);
            col += att * (pal(float(bounce) * 0.12 + uTime * 0.05) * (0.3 + fres * 1.6));
            break;
        }
        vec3 hp = p + dir * tw;
        vec3 n = vec3(0.0);
        vec3 a = abs(hp);
        if (a.x >= a.y && a.x >= a.z) {
            n = vec3(-sign(hp.x), 0.0, 0.0);
        } else if (a.y >= a.z) {
            n = vec3(0.0, -sign(hp.y), 0.0);
        } else {
            n = vec3(0.0, 0.0, -sign(hp.z));
        }
        vec2 fuv = abs(n.x) > 0.5 ? hp.yz : (abs(n.y) > 0.5 ? hp.xz : hp.xy);
        vec2 fd = 1.98 - abs(fuv);
        float frame = 1.0 - ss(0.0, 0.05, min(fd.x, fd.y));
        col += att * pal(0.6 + float(bounce) * 0.1) * frame * (1.2 + uKick * 1.5);
        att *= 0.72;
        p = hp + n * 0.001;
        dir = reflect(dir, n);
    }
    fragColor = vec4(col / (1.0 + col * 0.45), 1.0);
}
)glsl", true});

    clips.push_back({"DNA Helix Flight 3D", R"glsl(
float helix(vec3 p, out float part) {
    float a = p.z * 1.4 + uTime * 0.6;
    vec2 s1 = vec2(cos(a), sin(a)) * 0.55;
    vec2 s2 = -s1;
    float d1 = length(p.xy - s1) - 0.09;
    float d2 = length(p.xy - s2) - 0.09;
    float rungZ = (floor(p.z * 3.0) + 0.5) / 3.0;
    float ra = rungZ * 1.4 + uTime * 0.6;
    vec2 rd = vec2(cos(ra), sin(ra));
    vec2 local = p.xy;
    float along = clamp(dot(local, rd), -0.55, 0.55);
    float rung = length(vec3(local - rd * along, p.z - rungZ)) - 0.035;
    part = rung < min(d1, d2) ? along : 2.0;
    return min(min(d1, d2), rung);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.8;
    vec3 ro = vec3(1.4 * cos(t * 0.3), 0.6 * sin(t * 0.21), t - 2.2);
    vec3 ta = vec3(0.0, 0.0, t);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.4 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float part = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = helix(q, part);
        glow += 0.004 / (0.01 + s * s * 40.0);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 12.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    float bg = fbm(uv * 2.0 + vec2(0.0, uTime * 0.05));
    col += pal(0.7) * pow(bg, 3.0) * 0.25;
    if (hit) {
        vec3 q = ro + rd * d;
        float pp;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(helix(q + e.xyy, pp) - helix(q - e.xyy, pp), helix(q + e.yxy, pp) - helix(q - e.yxy, pp), helix(q + e.yyx, pp) - helix(q - e.yyx, pp)));
        float fres = pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 2.5);
        vec3 c = part < 1.5 ? pal(part > 0.0 ? 0.15 : 0.6) : pal(0.4 + q.z * 0.05);
        float pulse = exp(-fract(q.z * 0.25 - uBeat * 0.5) * 5.0);
        col = c * (0.25 + 0.6 * clamp(dot(n, normalize(vec3(0.3, 0.6, -0.5))), 0.0, 1.0)) + c * fres * 1.2 + c * pulse * uKick * 1.5;
        col *= exp(-d * 0.12);
    }
    col += pal(0.5) * glow * 0.08;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Hex Pillar Field 3D", R"glsl(
vec4 hexCell(vec2 p) {
    vec2 s = vec2(1.0, 1.7320508);
    vec2 h = s * 0.5;
    vec2 a = mod(p, s) - h;
    vec2 b = mod(p - h, s) - h;
    vec2 g = dot(a, a) < dot(b, b) ? a : b;
    return vec4(g, p - g);
}

float pillarHeight(vec2 id) {
    float r = length(id);
    float band = spec(clamp(r * 0.05, 0.0, 1.0));
    float wave = sin(r * 0.8 - uTime * 2.0) * 0.5 + 0.5;
    return 0.2 + wave * 1.1 + band * 2.0 * (0.6 + uKick * 0.6) + hash21(id) * 0.3;
}

float field(vec3 p, out vec2 id) {
    vec4 h = hexCell(p.xz * 1.5);
    id = h.zw;
    float height = pillarHeight(id);
    vec2 q = abs(h.xy);
    float hex = max(q.x * 0.866 + q.y * 0.5, q.y) - 0.45;
    vec2 w = vec2(hex / 1.5, p.y - height);
    return min(max(w.x, w.y), 0.0) + length(max(w, 0.0));
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(6.0 * cos(uTime * 0.1), 5.5, 6.0 * sin(uTime * 0.1));
    vec3 fw = normalize(vec3(0.0, 0.5, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * uv.x + up * uv.y);
    float d = 0.0;
    vec2 id = vec2(0.0);
    bool hit = false;
    for (int i = 0; i < 120; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, id);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.6;
        if (d > 30.0) {
            break;
        }
    }
    vec3 col = vec3(0.01, 0.01, 0.02);
    if (hit) {
        vec3 q = ro + rd * d;
        field(q, id);
        float height = pillarHeight(id);
        bool top = q.y > height - 0.01;
        vec3 c = pal(length(id) * 0.04 + uTime * 0.03);
        if (top) {
            col = c * (1.2 + uKick);
        } else {
            float band = ss(0.06, 0.0, abs(fract(q.y * 2.0 - uTime) - 0.5) - 0.42);
            col = c * 0.08 + c * band * 0.4 + c * exp(-(height - q.y) * 3.0) * 0.6;
        }
        col *= exp(-d * 0.04);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Aurora Peaks", R"glsl(
float mountains(float x) {
    return 0.3 * fbm(vec2(x * 1.3, 1.0)) + 0.1 * fbm(vec2(x * 4.0, 7.0)) - 0.12;
}

vec3 aurora(vec2 p) {
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        float y = 0.08 + fi * 0.05;
        float curtain = fbm(vec2(p.x * 1.5 + fi * 0.3 + uTime * 0.05, uTime * 0.08 + fi));
        float band = exp(-abs(p.y - y - curtain * 0.35) * 18.0);
        float streak = 0.5 + 0.5 * sin(p.x * 60.0 + fbm(vec2(p.x * 5.0, uTime * 0.2)) * 20.0);
        acc += mix(vec3(0.1, 1.0, 0.55), pal(0.35 + fi * 0.07), 0.55) * band * (0.75 + streak * 0.25) * (0.7 - fi * 0.08);
    }
    return acc;
}

void main() {
    vec2 uv = centered();
    vec2 p = uv * 0.6;
    float horizon = -0.2;
    vec3 col = vec3(0.005, 0.01, 0.03) + vec3(0.02, 0.03, 0.08) * (1.0 - p.y);
    vec2 sc = floor(uv * 90.0);
    float star = step(0.985, hash21(sc)) * (0.5 + 0.5 * sin(uTime * 3.0 + hash21(sc + 1.0) * 20.0));
    bool water = p.y < horizon;
    vec2 q = water ? vec2(p.x + 0.004 * sin(p.y * 160.0 + uTime * 2.0), 2.0 * horizon - p.y) : p;
    col += vec3(star) * step(horizon, q.y) * 0.8;
    col += aurora(q) * (1.0 + uKick * 0.4);
    float m = mountains(q.x) + horizon + 0.02;
    float m2 = mountains(q.x * 0.6 + 3.0) * 1.3 + horizon + 0.06;
    if (q.y < m2) {
        col = col * 0.12 + vec3(0.006, 0.01, 0.02);
    }
    if (q.y < m) {
        float snow = ss(m - 0.02, m, q.y) * 0.4;
        col = vec3(0.004, 0.006, 0.012) + pal(0.4) * snow * 0.3;
    }
    if (water) {
        col *= 0.55;
        col += pal(0.4) * 0.02;
    }
    fragColor = vec4(col / (1.0 + col * 0.3), 1.0);
}
)glsl", false});

    clips.push_back({"Fire Vortex", R"glsl(
void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    float t = uTime;
    float twist = a + 2.5 / (r + 0.25) - t * 1.4;
    vec2 polar = vec2(cos(twist), sin(twist)) * 1.3 + vec2(0.0, log(r + 0.02) * 2.0 - t * 1.2);
    vec2 warp = vec2(fbm(polar * 1.5 + t * 0.3), fbm(polar * 1.5 - t * 0.2 + 5.0));
    float f = fbm(polar * 2.0 + warp * 2.5);
    float core = exp(-r * 3.0);
    float heat = clamp(f * 1.8 - 0.35 + core * 1.2 + uKick * 0.25, 0.0, 1.5);
    vec3 fire = mix(vec3(0.02, 0.0, 0.0), vec3(0.9, 0.18, 0.02), ss(0.1, 0.6, heat));
    fire = mix(fire, vec3(1.0, 0.65, 0.15), ss(0.55, 0.95, heat));
    fire = mix(fire, vec3(1.0, 0.97, 0.85), ss(0.95, 1.4, heat));
    vec3 tint = mix(fire, pal(heat * 0.5 + 0.1) * heat * 1.5, uRainbow > 0.5 ? 0.6 : 0.25);
    float embers = 0.0;
    for (int i = 0; i < 30; ++i) {
        float fi = float(i);
        float life = fract(t * 0.3 + hash21(vec2(fi, 4.0)));
        float ang = hash21(vec2(fi, 5.0)) * 6.28318 + life * 3.0;
        vec2 pos = vec2(cos(ang), sin(ang)) * life * 1.4;
        embers += 0.0004 / (dot(uv - pos, uv - pos) + 0.0002) * (1.0 - life);
    }
    vec3 col = tint + vec3(1.0, 0.5, 0.1) * embers;
    col *= ss(1.8, 0.4, r);
    fragColor = vec4(col / (1.0 + col * 0.3), 1.0);
}
)glsl", false});

    clips.push_back({"Torus Swarm 3D", R"glsl(
float sdTorus(vec3 p, vec2 t) {
    return length(vec2(length(p.xz) - t.x, p.y)) - t.y;
}

float field(vec3 p, out float idx) {
    float d = 1e9;
    idx = 0.0;
    for (int i = 0; i < 12; ++i) {
        float fi = float(i);
        float a = fi / 12.0 * 6.28318 + uTime * 0.35;
        vec3 c = vec3(cos(a) * 1.6, sin(a * 2.0 + uTime) * 0.35, sin(a) * 1.6);
        vec3 q = p - c;
        q.xy *= rot(uTime * (0.8 + fi * 0.1) + fi);
        q.yz *= rot(uTime * 0.6 + fi * 0.7);
        float s = sdTorus(q, vec2(0.32 + 0.06 * uKick, 0.05));
        if (s < d) {
            d = s;
            idx = fi;
        }
    }
    vec3 q = p;
    q.xy *= rot(uTime * 0.2);
    float big = sdTorus(q, vec2(0.75, 0.08));
    if (big < d) {
        d = big;
        idx = 20.0;
    }
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 1.4, -3.6);
    ro.xz *= rot(uTime * 0.1);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float idx = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        float s = field(ro + rd * d, idx);
        glow += 0.003 / (0.004 + s * s * 20.0);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s;
        if (d > 10.0) {
            break;
        }
    }
    vec3 col = vec3(0.004, 0.004, 0.01);
    if (hit) {
        vec3 q = ro + rd * d;
        float i0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, i0) - field(q - e.xyy, i0), field(q + e.yxy, i0) - field(q - e.yxy, i0), field(q + e.yyx, i0) - field(q - e.yyx, i0)));
        vec3 c = idx > 15.0 ? vec3(1.0) : pal(idx / 12.0 + uTime * 0.04);
        float dif = clamp(dot(n, normalize(vec3(0.5, 0.8, -0.3))), 0.0, 1.0);
        float sp = pow(clamp(dot(reflect(rd, n), normalize(vec3(0.5, 0.8, -0.3))), 0.0, 1.0), 40.0);
        col = c * (0.15 + dif * 0.9) + sp + c * pow(1.0 - abs(dot(n, rd)), 3.0) * 1.2;
    }
    col += pal(0.6) * glow * 0.05 * (1.0 + uKick);
    fragColor = vec4(col / (1.0 + col * 0.45), 1.0);
}
)glsl", true});

    clips.push_back({"Wormhole Flight 3D", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime * 1.2;
    vec2 bend = vec2(sin(t * 0.3), cos(t * 0.23)) * 0.25;
    vec2 p = uv - bend * length(uv);
    float r = length(p);
    float a = atan(p.y, p.x);
    float depth = 0.6 / max(r, 0.02);
    vec2 tuv = vec2(a / 6.28318 * 3.0 + depth * 0.1 + t * 0.05, depth + t);
    float streak = fbm(vec2(cos(a), sin(a)) * 3.0 + vec2(tuv.y * 0.6, 0.0));
    float rings = pow(0.5 + 0.5 * sin(tuv.y * 6.0 - uBeat * 3.14159), 8.0);
    float flow = fbm(vec2(cos(a), sin(a)) * 2.0 + vec2(0.0, tuv.y - t * 0.5));
    vec3 c1 = pal(tuv.y * 0.03 + flow * 0.4);
    vec3 col = c1 * (0.2 + pow(streak, 2.0) * 2.5) * ss(0.0, 0.8, r * 3.0);
    col += pal(0.1 + tuv.y * 0.02) * rings * 0.6 * ss(0.0, 0.5, r) * (0.6 + uKick);
    col *= ss(0.02, 0.25, r);
    vec2 sc = floor((uv + bend) * 70.0);
    col += vec3(step(0.992, hash21(sc))) * ss(0.2, 0.0, r) * 2.0;
    col += vec3(1.0) * exp(-r * 18.0) * 1.5;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Liquid Metal Ocean 3D", R"glsl(
float waves(vec2 p) {
    float h = 0.0;
    float a = 0.28;
    vec2 dir = vec2(1.0, 0.3);
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        dir = rot(1.1) * dir;
        float k = 0.8 + fi * 0.9;
        h += a * sin(dot(p, dir) * k + uTime * (0.8 + fi * 0.3));
        a *= 0.6;
    }
    return h * (0.8 + uKick * 0.4);
}

vec3 sky(vec3 r) {
    vec3 c = mix(pal(0.85) * 0.5, vec3(0.01, 0.0, 0.03), clamp(r.y * 2.5, 0.0, 1.0));
    float bands = exp(-abs(r.y - 0.12 - 0.03 * sin(r.x * 6.0 + uTime)) * 60.0) + exp(-abs(r.y - 0.25) * 90.0) * 0.6;
    vec2 sp = r.xy / max(r.z, 0.05) - vec2(0.0, 0.18);
    float sun = ss(0.22, 0.2, length(sp));
    return c + pal(0.15) * bands * 0.8 + vec3(1.0, 0.6, 0.35) * sun * 1.5;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 1.2, uTime * 1.5);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.15, 1.3));
    vec3 col = sky(rd);
    if (rd.y < 0.0) {
        float d = 0.0;
        for (int i = 0; i < 70; ++i) {
            vec3 q = ro + rd * d;
            float h = q.y - waves(q.xz);
            if (h < 0.005) {
                break;
            }
            d += h * 0.6;
            if (d > 40.0) {
                break;
            }
        }
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.03, 0.0);
        vec3 n = normalize(vec3(waves(q.xz - e.xy) - waves(q.xz + e.xy), 2.0 * e.x, waves(q.xz - e.yx) - waves(q.xz + e.yx)));
        vec3 r = reflect(rd, n);
        float fres = 0.5 + 0.5 * pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 4.0);
        vec3 metal = sky(r) * fres * 1.2;
        col = mix(metal, sky(rd), 1.0 - exp(-d * 0.04));
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});
}

}
