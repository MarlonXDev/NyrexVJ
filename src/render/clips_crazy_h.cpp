#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsH(std::vector<ClipDef>& clips) {
    clips.push_back({"Hidden Sun", R"glsl(
void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    vec3 col = vec3(0.0);
    float sunR = 0.42;
    float occl = 0.0;
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        vec2 p = uv * rot(uTime * (0.1 + fi * 0.05) * (mod(fi, 2.0) * 2.0 - 1.0));
        float sides = 3.0 + fi;
        float an = atan(p.y, p.x);
        float poly = cos(3.14159 / sides) / cos(mod(an, 6.28318 / sides) - 3.14159 / sides) * (0.2 + fi * 0.07);
        float ring = step(abs(length(p) - poly), 0.012 + fi * 0.002);
        occl = max(occl, ring);
    }
    float corona = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        corona += pow(0.5 + 0.5 * cos(a * (12.0 + fi * 7.0) + uTime * (0.3 + fi * 0.2) + fbm(vec2(a * 3.0, uTime * 0.2)) * 3.0), 8.0) * exp(-(r - sunR) * (3.0 + fi * 2.0));
    }
    vec3 warm = mix(vec3(1.0, 0.75, 0.4), pal(0.1), 0.5);
    float disk = ss(sunR, sunR - 0.01, r);
    col += warm * corona * step(sunR, r) * (0.8 + uKick * 0.8);
    col += warm * 0.08 / (abs(r - sunR) + 0.02) * 0.4;
    col += vec3(1.0, 0.97, 0.9) * disk * (1.0 + 0.2 * fbm(uv * 8.0 + uTime));
    col = mix(col, pal(0.6) * 0.05, occl * 0.97);
    col += pal(0.6) * occl * 0.15 * (1.0 + uKick);
    float rays = 0.0;
    for (int i = 0; i < 24; ++i) {
        float t = float(i) / 24.0;
        vec2 p = uv * (1.0 - t * 0.5);
        float o = 0.0;
        for (int k = 0; k < 5; ++k) {
            float fk = float(k);
            vec2 q = p * rot(uTime * (0.1 + fk * 0.05) * (mod(fk, 2.0) * 2.0 - 1.0));
            float sides = 3.0 + fk;
            float an = atan(q.y, q.x);
            float poly = cos(3.14159 / sides) / cos(mod(an, 6.28318 / sides) - 3.14159 / sides) * (0.2 + fk * 0.07);
            o = max(o, step(abs(length(q) - poly), 0.012));
        }
        rays += (1.0 - o) * ss(sunR + 0.05, sunR - 0.05, length(p));
    }
    col += warm * rays / 24.0 * 0.6 * step(sunR, r);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Neon Structures 3D", R"glsl(
float beams(vec3 p) {
    vec3 q = mod(p, 1.2) - 0.6;
    float x = length(q.yz) - 0.035;
    float y = length(q.xz) - 0.035;
    float z = length(q.xy) - 0.035;
    vec3 r = abs(q);
    float diag = length(vec2(q.x - q.y, q.z) * 0.7071) - 0.02;
    return min(min(x, y), min(z, diag));
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.5;
    vec3 ro = vec3(0.6 + sin(t * 0.3) * 0.2, 0.6, t);
    vec3 rd = normalize(vec3(uv, 1.1));
    rd.xy *= rot(t * 0.2);
    rd.xz *= rot(sin(t * 0.25) * 0.5);
    float d = 0.0;
    vec3 glow = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = beams(q);
        vec3 cell = floor(q / 1.2);
        float lit = step(0.65, hash21(cell.xy + cell.z * 3.0 + floor(uBeat)));
        vec3 c = pal(hash21(cell.xz) * 0.5 + q.z * 0.02);
        glow += c * (0.3 + lit * 1.5) * 0.002 / (0.002 + s * s * 20.0) * exp(-d * 0.15);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 16.0) {
            break;
        }
    }
    vec3 col = glow * 0.15 * (1.0 + uKick * 0.6);
    if (hit) {
        vec3 q = ro + rd * d;
        vec3 cell = floor(q / 1.2);
        col += pal(hash21(cell.xz) * 0.5 + q.z * 0.02) * 1.2 * exp(-d * 0.15);
    }
    col += pal(0.8) * 0.02;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Tesla Arcs", R"glsl(
float arcDist(vec2 p, vec2 a, vec2 b, float seed) {
    vec2 ba = b - a;
    float len = length(ba);
    vec2 dir = ba / len;
    vec2 nrm = vec2(-dir.y, dir.x);
    vec2 pa = p - a;
    float along = clamp(dot(pa, dir) / len, 0.0, 1.0);
    float off = 0.0;
    float amp = 0.18;
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        off += (vnoise(vec2(along * (4.0 + fi * 6.0), seed + fi * 3.0 + floor(uTime * 15.0) * 0.37)) - 0.5) * amp;
        amp *= 0.55;
    }
    off *= sin(along * 3.14159);
    vec2 pt = a + ba * along + nrm * off * len;
    return length(p - pt);
}

void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    vec2 left = vec2(-1.0, -0.15);
    vec2 right = vec2(1.0, -0.15);
    for (int k = 0; k < 2; ++k) {
        vec2 c = k == 0 ? left : right;
        float coil = ss(0.02, 0.0, abs(uv.x - c.x) - 0.06) * ss(-0.9, -0.88, uv.y) * step(uv.y, c.y - 0.1);
        float windings = 0.5 + 0.5 * step(0.5, fract(uv.y * 40.0));
        col += vec3(0.15, 0.1, 0.05) * coil * windings;
        float torus = ss(0.03, 0.0, abs(length((uv - c) * vec2(1.0, 2.2)) - 0.12) - 0.03);
        col += vec3(0.25) * torus;
    }
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        float seed = fi * 7.0;
        vec2 a = left + vec2(0.05, 0.0);
        vec2 b = i < 2 ? right - vec2(0.05, 0.0) : left + vec2(cos(fi + uTime), sin(fi * 1.3 + uTime * 0.7)) * (0.5 + 0.2 * hash21(vec2(fi, floor(uTime * 8.0))));
        if (i >= 4) {
            a = right - vec2(0.05, 0.0);
            b = right + vec2(cos(fi * 2.0 + uTime), sin(fi + uTime * 0.9)) * 0.55;
        }
        float on = i < 2 ? (0.4 + uKick) : step(0.3, hash21(vec2(fi, floor(uTime * 10.0))));
        float dist = arcDist(uv, a, b, seed);
        vec3 c = mix(vec3(0.8, 0.85, 1.0), pal(0.55 + fi * 0.05), 0.4);
        col += c * 0.0025 / (dist + 0.0015) * on;
        col += c * 0.02 / (dist + 0.04) * on * 0.25;
    }
    col += pal(0.6) * 0.02 * (1.0 + uKick * 3.0);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Hologram Interface 3D", R"glsl(
float panelGraphics(vec2 p, float kind) {
    float g = 0.0;
    vec2 a = abs(p);
    g += ss(0.01, 0.0, abs(max(a.x - 0.5, a.y - 0.32)));
    if (kind < 1.0) {
        float bars = step(fract(p.x * 10.0), 0.6) * step(p.y + 0.3, 0.5 * spec(fract(p.x * 0.5 + 0.5)) + 0.15 * sin(p.x * 20.0 + uTime * 3.0) + 0.2);
        g += bars * step(a.x, 0.45) * step(-0.3, p.y) * 0.6;
    } else if (kind < 2.0) {
        float r = length(p);
        g += ss(0.01, 0.0, abs(r - 0.25)) + ss(0.01, 0.0, abs(r - 0.15)) * 0.6;
        float sweep = ss(0.5, 0.0, mod(atan(p.y, p.x) - uTime * 2.0, 6.28318)) * step(r, 0.25);
        g += sweep * 0.5;
    } else {
        float line = ss(0.012, 0.0, abs(p.y - 0.15 * sin(p.x * 8.0 + uTime * 2.0) * cos(p.x * 3.0 - uTime)));
        g += line * step(a.x, 0.45);
        g += step(0.5, fract(p.y * 30.0)) * step(0.48, a.x) * 0.0;
    }
    return g;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.0, -0.2);
    vec3 rd = normalize(vec3(uv, 1.1));
    rd.xz *= rot(sin(uTime * 0.2) * 0.25);
    vec3 col = vec3(0.0);
    for (int i = 0; i < 7; ++i) {
        float fi = float(i);
        float ang = (fi - 3.0) * 0.45 + sin(uTime * 0.3) * 0.1;
        vec3 center = vec3(sin(ang) * 2.0, (mod(fi, 2.0) - 0.5) * 0.7 + 0.1 * sin(uTime + fi), cos(ang) * 2.0 - 2.0 + 2.0);
        vec3 nrm = normalize(vec3(-sin(ang), 0.0, -cos(ang)));
        float denom = dot(rd, nrm);
        if (abs(denom) > 0.001) {
            float t = dot(center - ro, nrm) / denom;
            if (t > 0.0) {
                vec3 hp = ro + rd * t - center;
                vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), nrm));
                vec2 p = vec2(dot(hp, right), hp.y);
                if (abs(p.x) < 0.55 && abs(p.y) < 0.36) {
                    float g = panelGraphics(p, mod(fi, 3.0));
                    float scan = 0.7 + 0.3 * sin(p.y * 200.0 + uTime * 10.0);
                    float flick = 0.85 + 0.15 * step(0.5, hash21(vec2(fi, floor(uTime * 20.0))));
                    vec3 c = pal(0.5 + fi * 0.03);
                    col += c * (g * 2.2 + 0.1) * scan * flick * exp(-t * 0.1) * (1.0 + uKick * 0.5);
                }
            }
        }
    }
    col += pal(0.5) * exp(-abs(uv.y + 0.75) * 8.0) * 0.15;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Subatomic Fields", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    float t = uTime;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        vec2 c = vec2(cos(t * 0.2 + fi * 2.1), sin(t * 0.25 + fi * 2.1)) * 0.55;
        vec2 p = uv - c;
        float r = length(p);
        float a = atan(p.y, p.x);
        float l = 2.0 + fi;
        float m = mod(fi, 2.0) + 1.0;
        float orbital = pow(abs(cos(a * m + t * 0.5)), 2.0) * pow(r * 4.0, l) * exp(-r * 4.0 * l * 0.5) * 20.0;
        float cloud = fbm(p * 8.0 + vec2(t * 0.3, fi)) * orbital;
        col += pal(fi * 0.3 + r) * cloud * 0.22;
        col += vec3(1.0) * exp(-r * 40.0) * 0.8;
        for (int e = 0; e < 3; ++e) {
            float fe = float(e);
            float ang = t * (1.5 + fe * 0.5) + fe * 2.1 + fi;
            vec2 ep = vec2(cos(ang), sin(ang) * (0.3 + fe * 0.3)) * (0.2 + fe * 0.06);
            ep *= rot(fe * 1.05 + fi);
            col += pal(0.6 + fe * 0.1) * 0.0004 / (dot(p - ep, p - ep) + 0.0002) * (1.0 + uKick);
        }
    }
    float field = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        vec2 c = vec2(cos(t * 0.2 + fi * 2.1), sin(t * 0.25 + fi * 2.1)) * 0.55;
        field += 0.12 / length(uv - c);
    }
    col += pal(0.8) * ss(0.02, 0.0, abs(fract(field * 2.0) - 0.5) - 0.46) * 0.25;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Monumental Arches 3D", R"glsl(
float field(vec3 p) {
    vec3 q = p;
    q.z = mod(q.z, 4.0) - 2.0;
    float pillarL = sdBox(q - vec3(-2.2, 1.5, 0.0), vec3(0.4, 3.0, 0.4));
    float pillarR = sdBox(q - vec3(2.2, 1.5, 0.0), vec3(0.4, 3.0, 0.4));
    vec2 archP = vec2(length(vec2(q.x, q.y - 3.0)) - 2.2, q.z);
    float arch = max(sdBox(vec3(archP.x, 0.0, archP.y), vec3(0.4, 1.0, 0.4)), -(q.y - 3.0));
    float floorD = p.y + 1.5;
    return min(min(min(pillarL, pillarR), arch), floorD);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 1.0;
    vec3 ro = vec3(0.0, 0.2, t);
    vec3 rd = normalize(vec3(uv.x, uv.y + 0.15, 1.3));
    float d = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        float s = field(ro + rd * d);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 40.0) {
            break;
        }
    }
    vec3 sun = normalize(vec3(0.0, 0.25, 1.0));
    vec3 sky = mix(pal(0.8) * 0.3, vec3(0.01, 0.0, 0.03), clamp(rd.y * 2.0, 0.0, 1.0));
    sky += mix(vec3(1.0, 0.7, 0.4), pal(0.1), 0.4) * pow(clamp(dot(rd, sun), 0.0, 1.0), 20.0) * 1.5;
    vec3 col = sky;
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
        float dif = clamp(dot(n, sun), 0.0, 1.0);
        float shadow = 1.0;
        float st = 0.05;
        for (int k = 0; k < 24; ++k) {
            float h = field(q + sun * st);
            shadow = min(shadow, 10.0 * h / st);
            st += clamp(h, 0.05, 0.5);
            if (h < 0.001 || st > 10.0) {
                break;
            }
        }
        shadow = clamp(shadow, 0.0, 1.0);
        vec3 stone = vec3(0.12, 0.11, 0.13);
        float seam = ss(0.03, 0.0, abs(fract(q.y * 2.0) - 0.5) - 0.46);
        float glyph = step(0.5, fract(q.y * 6.0 + floor(q.z * 2.0) * 0.37)) * ss(0.05, 0.0, abs(abs(q.x) - 1.8)) * step(q.y, 2.5);
        col = stone * (0.15 + dif * shadow * 1.6) + mix(vec3(1.0, 0.7, 0.4), pal(0.1), 0.4) * dif * shadow * 0.2 + pal(0.55) * (seam * 0.05 + glyph * 0.6 * (0.6 + uKick));
        col = mix(col, sky, 1.0 - exp(-d * 0.04));
    }
    float rays = 0.0;
    for (int i = 0; i < 16; ++i) {
        float s = 1.0 + float(i) * 2.0;
        vec3 p = ro + rd * s;
        float occ = step(0.01, field(p + sun * 3.0));
        rays += occ;
    }
    col += mix(vec3(1.0, 0.7, 0.4), pal(0.1), 0.4) * rays / 16.0 * 0.15 * pow(clamp(dot(rd, sun), 0.0, 1.0), 4.0);
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Techno Trip Grid", R"glsl(
void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    float sides = 4.0;
    float poly = cos(3.14159 / sides) / cos(mod(a + uTime * 0.1, 6.28318 / sides) - 3.14159 / sides);
    float depth = 0.4 / max(r / poly, 0.01) + uTime * 2.0;
    float u = (a / 6.28318 + 0.5) * 16.0;
    vec2 g = vec2(fract(u), fract(depth));
    float line = ss(0.06, 0.0, min(min(g.x, 1.0 - g.x), min(g.y, 1.0 - g.y)));
    float cellOn = step(0.7, hash21(vec2(floor(u), floor(depth) + floor(uBeat))));
    float beatRow = exp(-fract(depth * 0.25 - uBeat) * 5.0);
    vec3 c = pal(floor(depth) * 0.05 + floor(u) * 0.02);
    vec3 col = c * line * (0.4 + beatRow * 1.5) + c * cellOn * 0.35 * (0.5 + uKick);
    col *= ss(0.0, 0.25, r);
    float strobe = step(0.92, fract(uBeat * 2.0)) * step(0.6, hash21(vec2(floor(uBeat), 5.0)));
    col += vec3(1.0) * strobe * 0.3 * ss(0.0, 0.5, r);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Tunnelled Frames 3D", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime * 2.0;
    vec3 col = vec3(0.0);
    for (int i = 0; i < 30; ++i) {
        float fi = float(i);
        float z = fi * 0.5 - fract(t / 0.5) * 0.5 + 0.3;
        float seg = floor(t / 0.5) + fi;
        vec2 bend = vec2(sin(seg * 0.15) * 0.6, cos(seg * 0.11) * 0.3) - vec2(sin(floor(t / 0.5) * 0.15) * 0.6, cos(floor(t / 0.5) * 0.11) * 0.3);
        vec2 p = uv * z - bend;
        p *= rot(seg * 0.06);
        vec2 a = abs(p) - vec2(1.4, 0.8);
        float frame = abs(max(a.x, a.y));
        float w = 0.02 * z;
        float lit = step(0.5, hash21(vec2(seg, 3.0))) + exp(-fract((seg - floor(uBeat * 2.0)) * 0.125) * 6.0) * 0.5;
        vec3 c = pal(seg * 0.04);
        float fog = exp(-z * 0.18);
        col += c * w / (frame + w * 0.5) * 0.25 * fog * (0.3 + lit * (1.0 + uKick));
        float lamps = step(0.8, fract((p.x + p.y) * 3.0)) * ss(w * 2.0, 0.0, frame);
        col += c * lamps * 0.5 * fog;
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Liquid Grid 3D", R"glsl(
float height(vec2 p) {
    float h = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        vec2 c = vec2(sin(uTime * (0.3 + fi * 0.1) + fi * 2.0), cos(uTime * (0.25 + fi * 0.12) + fi)) * 2.5;
        float r = length(p - c);
        h += sin(r * 3.0 - uTime * 3.0) * exp(-r * 0.5) * 0.25;
    }
    h += sin(length(p) * 2.0 - uBeat * 3.14159) * uKick * 0.15;
    return h;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 2.2, -4.5);
    ro.xz *= rot(uTime * 0.06);
    vec3 fw = normalize(vec3(0.0, -0.3, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.4 + rt * uv.x + up * uv.y);
    vec3 col = vec3(0.0);
    if (rd.y < 0.0) {
        float d = 0.0;
        for (int i = 0; i < 70; ++i) {
            vec3 q = ro + rd * d;
            float h = q.y - height(q.xz);
            if (h < 0.003) {
                break;
            }
            d += h * 0.6;
            if (d > 40.0) {
                break;
            }
        }
        vec3 q = ro + rd * d;
        float hq = height(q.xz);
        vec2 gp = q.xz * 2.5;
        vec2 gd = 0.5 - abs(fract(gp) - 0.5);
        vec2 gw = fwidth(gp) * 1.3 + 0.01;
        float line = max(1.0 - ss(0.0, gw.x, gd.x), 1.0 - ss(0.0, gw.y, gd.y));
        vec3 c = pal(hq * 1.5 + 0.5);
        col = c * line * (0.5 + hq * 3.0 + 0.4) * exp(-d * 0.07);
        col += c * max(hq, 0.0) * 0.4 * exp(-d * 0.07);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Fiber Glitch", R"glsl(
void main() {
    vec2 uv = vUv;
    vec2 c = centered();
    vec3 col = vec3(0.0);
    float beatStep = floor(uBeat * 2.0);
    for (int i = 0; i < 40; ++i) {
        float fi = float(i);
        float baseX = (hash21(vec2(fi, 1.0)) - 0.5) * 3.2;
        float sway = sin(c.y * (1.5 + hash21(vec2(fi, 2.0)) * 2.0) + uTime * (0.5 + hash21(vec2(fi, 3.0))) + fi) * 0.15;
        float x = baseX + sway;
        float glitch = step(0.9, hash21(vec2(floor(c.y * 12.0), beatStep + fi))) * (hash21(vec2(fi, beatStep)) - 0.5) * 0.3;
        float dist = abs(c.x - x - glitch);
        float pulse = exp(-fract(c.y * 0.5 + uTime * (0.4 + hash21(vec2(fi, 4.0))) + hash21(vec2(fi, 5.0))) * 6.0);
        vec3 tint = pal(hash21(vec2(fi, 6.0)) * 0.5 + beatStep * 0.05);
        col += tint * 0.0015 / (dist + 0.0015) * (0.2 + pulse * (1.0 + uKick));
    }
    float rgb = step(0.85, hash21(vec2(floor(uv.y * 30.0), floor(uTime * 12.0)))) * 0.01;
    col = vec3(col.r, mix(col.g, col.b, 0.3), col.b) + vec3(rgb);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});
}

}
