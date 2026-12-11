#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsF(std::vector<ClipDef>& clips) {
    clips.push_back({"Control Room Reactor 3D", R"glsl(
float field(vec3 p, out float mat) {
    float room = -sdBox(p, vec3(3.0, 1.6, 3.0));
    float core = length(p.xz) - 0.45 - 0.04 * sin(p.y * 10.0 - uTime * 5.0);
    float cage = 1e9;
    for (int i = 0; i < 8; ++i) {
        float a = float(i) * 0.7854 + uTime * 0.2;
        cage = min(cage, length(p.xz - vec2(cos(a), sin(a)) * 0.75) - 0.04);
    }
    vec3 q = p;
    q.y = mod(q.y + 0.4, 0.8) - 0.4;
    float rings = length(vec2(length(q.xz) - 0.75, q.y)) - 0.05;
    float consoles = sdBox(vec3(abs(p.x) - 2.6, p.y + 1.1, p.z), vec3(0.3, 0.5, 2.2));
    mat = 0.0;
    float d = room;
    if (consoles < d) {
        d = consoles;
        mat = 1.0;
    }
    if (min(cage, rings) < d) {
        d = min(cage, rings);
        mat = 2.0;
    }
    if (core < d) {
        d = core;
        mat = 3.0;
    }
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(2.6 * cos(uTime * 0.12), 0.5 + 0.3 * sin(uTime * 0.2), 2.6 * sin(uTime * 0.12));
    vec3 fw = normalize(vec3(0.0, 0.0, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.0 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float mat = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, mat);
        float core = length(q.xz) - 0.45;
        glow += 0.02 / (0.03 + core * core * 4.0);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 12.0) {
            break;
        }
    }
    vec3 hot = mix(vec3(1.0, 0.35, 0.05), pal(0.05), 0.35);
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        float m0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, m0) - field(q - e.xyy, m0), field(q + e.yxy, m0) - field(q - e.yxy, m0), field(q + e.yyx, m0) - field(q - e.yyx, m0)));
        field(q, mat);
        vec3 toCore = normalize(vec3(-q.x, 0.0, -q.z));
        float lit = clamp(dot(n, toCore), 0.0, 1.0) / (1.0 + dot(q.xz, q.xz) * 0.4);
        if (mat > 2.5) {
            col = hot * (1.2 + uKick * 1.5) + vec3(1.0, 0.9, 0.7) * ss(0.2, 0.0, abs(fract(q.y * 3.0 - uTime * 2.0) - 0.5) - 0.3) * 0.6;
        } else if (mat > 1.5) {
            col = vec3(0.08) + hot * lit * 1.2 + pal(0.55) * pow(1.0 - abs(dot(n, rd)), 3.0) * 0.6;
        } else if (mat > 0.5) {
            vec2 sc = floor(vec2(q.z, q.y) * vec2(10.0, 14.0));
            float screen = step(0.5, hash21(sc + floor(uTime * 4.0))) * step(-0.65, q.y);
            col = vec3(0.03) + pal(hash21(sc)) * screen * 0.8 + hot * lit * 0.5;
        } else {
            vec2 pan = abs(n.y) > 0.5 ? q.xz : (abs(n.x) > 0.5 ? q.zy : q.xy);
            vec2 g = abs(fract(pan * 1.5) - 0.5);
            float seam = ss(0.47, 0.5, max(g.x, g.y));
            float strip = ss(0.03, 0.0, abs(q.y - 1.3)) * step(abs(n.y), 0.5);
            col = vec3(0.03, 0.032, 0.04) * (0.5 + lit * 3.0) + hot * lit * 0.4 + pal(0.55) * (seam * 0.08 + strip * 1.2);
        }
        col *= exp(-d * 0.08);
    }
    col += hot * glow * 0.04;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Orbital Mechanics 3D", R"glsl(
float sdTorus(vec3 p, vec2 t) {
    return length(vec2(length(p.xz) - t.x, p.y)) - t.y;
}

float field(vec3 p, out float mat) {
    float sun = length(p) - 0.35;
    mat = 0.0;
    float d = sun;
    for (int i = 0; i < 4; ++i) {
        float fi = float(i);
        vec3 q = p;
        q.xy *= rot(0.3 + fi * 0.45);
        q.yz *= rot(fi * 0.7);
        float rr = 0.75 + fi * 0.38;
        float ring = sdTorus(q, vec2(rr, 0.012));
        float teeth = max(sdTorus(q, vec2(rr, 0.035)), abs(fract(atan(q.z, q.x) * (6.0 + fi * 4.0) / 6.28318 + uTime * 0.1) - 0.5) - 0.2);
        float a = uTime * (0.9 / (1.0 + fi)) + fi * 2.0;
        vec3 pp = q - vec3(cos(a), 0.0, sin(a)) * rr;
        float planet = length(pp) - (0.07 + 0.03 * fi);
        float moonA = uTime * 2.0 + fi;
        float moon = length(pp - vec3(cos(moonA), sin(moonA) * 0.3, sin(moonA)) * 0.16) - 0.025;
        float part = min(min(ring, teeth), min(planet, moon));
        if (part < d) {
            d = part;
            mat = 1.0 + fi + (planet < min(ring, teeth) ? 10.0 : 0.0);
        }
    }
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 1.0, -2.7);
    ro.xz *= rot(uTime * 0.07);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float mat = 0.0;
    vec3 glow = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, mat);
        glow += pal(0.1) * 0.01 / (0.02 + dot(q, q) * 3.0);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.9;
        if (d > 9.0) {
            break;
        }
    }
    vec3 col = vec3(0.004, 0.004, 0.012);
    vec2 sc = floor(uv * 110.0);
    col += vec3(step(0.993, hash21(sc))) * 0.5;
    if (hit) {
        vec3 q = ro + rd * d;
        float m0;
        vec2 e = vec2(0.0015, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, m0) - field(q - e.xyy, m0), field(q + e.yxy, m0) - field(q - e.yxy, m0), field(q + e.yyx, m0) - field(q - e.yyx, m0)));
        vec3 l = normalize(-q);
        float dif = clamp(dot(n, l), 0.0, 1.0);
        if (mat < 0.5) {
            col = mix(vec3(1.0, 0.7, 0.3), pal(0.1), 0.4) * (2.0 + uKick * 1.5);
        } else if (mat > 10.0) {
            col = pal((mat - 11.0) * 0.25) * (0.05 + dif * 1.3);
        } else {
            vec3 c = pal((mat - 1.0) * 0.25 + 0.5);
            col = vec3(0.6, 0.55, 0.5) * (0.05 + dif * 0.8) + c * pow(1.0 - abs(dot(n, rd)), 2.0) * 1.5;
        }
    }
    col += glow * 1.2;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Riot Glitch Storm", R"glsl(
void main() {
    vec2 uv = vUv;
    float t = uTime;
    float beatStep = floor(uBeat * 2.0);
    vec2 block = floor(uv * vec2(8.0 + 8.0 * hash21(vec2(beatStep, 1.0)), 24.0));
    float shift = (hash21(block + beatStep) - 0.5) * step(0.6, hash21(block * 1.7 + beatStep)) * (0.2 + uKick * 0.5);
    vec2 p = uv + vec2(shift, 0.0);
    vec2 c = (p - 0.5) * vec2(uRes.x / uRes.y, 1.0) * 2.0;
    float shapes = 0.0;
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        vec2 o = vec2(sin(t * (0.7 + fi * 0.3) + fi), cos(t * (0.5 + fi * 0.2) + fi * 2.0)) * 0.6;
        vec2 q = (c - o) * rot(t * (0.5 + fi * 0.2));
        float tri = max(abs(q.x) * 0.866 + q.y * 0.5, -q.y) - 0.18 - 0.08 * uKick;
        shapes += ss(0.02, 0.0, abs(tri) - 0.012);
    }
    float scan = step(0.5, fract(uv.y * uRes.y * 0.25));
    float bars = step(0.94, hash21(vec2(floor(uv.y * 60.0), floor(t * 15.0))));
    vec3 col = vec3(0.0);
    vec3 c1 = pal(0.0 + beatStep * 0.13);
    vec3 c2 = pal(0.5 + beatStep * 0.13);
    col += c1 * shapes;
    col.r += ss(0.02, 0.0, abs(length(c + vec2(0.03 * uKick, 0.0)) - 0.5) - 0.01) * 0.9;
    col.b += ss(0.02, 0.0, abs(length(c - vec2(0.03 * uKick, 0.0)) - 0.5) - 0.01) * 0.9;
    col += c2 * bars * 0.8;
    float noise = hash21(uv * uRes + t);
    col += vec3(noise) * 0.06 * (0.5 + uKick);
    float inv = step(0.85, hash21(vec2(beatStep, 9.0))) * step(0.5, fract(uBeat * 4.0));
    col = mix(col, vec3(1.0) - col, inv * 0.8);
    col *= 0.85 + 0.15 * scan;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Neon Keys 3D", R"glsl(
float keyPress(float k) {
    float band = spec(fract(k * 0.083) * 0.8 + 0.02);
    float seq = step(0.8, hash21(vec2(k, floor(uBeat * 2.0))));
    return clamp(band * 0.6 + seq, 0.0, 1.0);
}

float field(vec3 p, out float key, out float black) {
    float k = floor(p.x / 0.24);
    float local = mod(p.x, 0.24) - 0.12;
    float press = keyPress(k) * 0.06;
    float white = sdBox(vec3(local, p.y + press, p.z), vec3(0.108, 0.06, 0.9)) - 0.008;
    float n = mod(k, 7.0);
    float hasBlack = (n == 0.0 || n == 1.0 || n == 3.0 || n == 4.0 || n == 5.0) ? 1.0 : 0.0;
    float bl = mod(p.x - 0.12, 0.24) - 0.12;
    float kb = floor((p.x - 0.12) / 0.24);
    float pressB = keyPress(kb + 50.0) * 0.05;
    float blackKey = hasBlack > 0.5 ? sdBox(vec3(bl, p.y - 0.1 + pressB, p.z + 0.35), vec3(0.06, 0.06, 0.55)) - 0.006 : 1e9;
    key = k;
    black = 0.0;
    if (blackKey < white) {
        key = kb + 50.0;
        black = 1.0;
        return blackKey;
    }
    return white;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(uTime * 0.6, 2.0, -2.4);
    vec3 ta = vec3(uTime * 0.6 + 0.8, 0.0, 0.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float key = 0.0;
    float black = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        float s = field(ro + rd * d, key, black);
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
    if (hit) {
        vec3 q = ro + rd * d;
        float k0;
        float b0;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy, k0, b0) - field(q - e.xyy, k0, b0), field(q + e.yxy, k0, b0) - field(q - e.yxy, k0, b0), field(q + e.yyx, k0, b0) - field(q - e.yyx, k0, b0)));
        field(q, key, black);
        float press = keyPress(key);
        vec3 c = pal(fract(key * 0.07) + uTime * 0.02);
        vec3 base = black > 0.5 ? vec3(0.02) : vec3(0.06, 0.06, 0.07);
        float rim = pow(1.0 - abs(dot(n, rd)), 3.0);
        col = base * (0.3 + clamp(n.y, 0.0, 1.0)) + c * press * (1.5 + uKick) + c * rim * 0.4;
        col *= exp(-d * 0.1);
    }
    col += pal(0.6) * 0.02;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Neon Garage 3D", R"glsl(
float field(vec3 p, out float mat) {
    float floorD = p.y + 1.0;
    float ceil = 1.4 - p.y;
    vec2 cell = vec2(mod(p.x, 3.0) - 1.5, mod(p.z, 3.0) - 1.5);
    float pillar = sdBox(vec3(cell.x, p.y, cell.y), vec3(0.22, 3.0, 0.22));
    pillar = max(pillar, -abs(p.x) + 1.0);
    vec3 tp = vec3(p.x, p.y - 1.32, mod(p.z, 1.5) - 0.75);
    float tubes = sdBox(tp - vec3(-0.6, 0.0, 0.0), vec3(0.03, 0.03, 0.55));
    tubes = min(tubes, sdBox(tp - vec3(0.6, 0.0, 0.0), vec3(0.03, 0.03, 0.55)));
    float d = min(floorD, ceil);
    mat = floorD < ceil ? 0.0 : 1.0;
    if (pillar < d) {
        d = pillar;
        mat = 2.0;
    }
    if (tubes < d) {
        d = tubes;
        mat = 3.0;
    }
    return d;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 1.6;
    vec3 ro = vec3(0.0, -0.2, t);
    vec3 rd = normalize(vec3(uv, 1.3));
    rd.xz *= rot(0.15 * sin(uTime * 0.2));
    vec3 col = vec3(0.0);
    float att = 1.0;
    vec3 p = ro;
    vec3 dir = rd;
    for (int bounce = 0; bounce < 2; ++bounce) {
        float d = 0.0;
        float mat = 0.0;
        bool hit = false;
        float glow = 0.0;
        for (int i = 0; i < 90; ++i) {
            vec3 q = p + dir * d;
            float s = field(q, mat);
            vec3 tp = vec3(abs(q.x) - 0.6, q.y - 1.32, mod(q.z, 1.5) - 0.75);
            float td = sdBox(tp, vec3(0.03, 0.03, 0.55));
            glow += 0.002 / (0.002 + td * td * 6.0);
            if (s < 0.002) {
                hit = true;
                break;
            }
            d += s * 0.8;
            if (d > 30.0) {
                break;
            }
        }
        vec3 q = p + dir * d;
        float flick = step(0.08, hash21(vec2(floor(q.z / 1.5), floor(uTime * 12.0)))) * (0.8 + 0.2 * uKick);
        vec3 neon = pal(floor(q.z / 9.0) * 0.17 + 0.55);
        col += att * neon * glow * 0.045 * flick;
        if (!hit) {
            break;
        }
        vec3 local = vec3(0.0);
        if (mat > 2.5) {
            col += att * neon * 3.0 * flick;
            break;
        } else if (mat > 1.5) {
            float stripe = ss(0.04, 0.0, abs(q.y + 0.6) - 0.08);
            float near = exp(-abs(q.y - 1.3) * 1.5);
            local = vec3(0.07) + vec3(1.0, 0.8, 0.1) * stripe * 0.5 + neon * (0.15 + near * 0.6) * flick;
            col += att * local * exp(-d * 0.06);
            break;
        } else if (mat > 0.5) {
            col += att * (vec3(0.03) + neon * 0.08 * flick) * exp(-d * 0.06);
            break;
        } else {
            float lane = ss(0.05, 0.0, abs(abs(q.x) - 1.7)) + ss(0.04, 0.0, abs(q.x)) * step(0.5, fract(q.z * 0.5));
            col += att * (vec3(0.015) + vec3(0.9) * lane * 0.15) * exp(-d * 0.06);
            att *= 0.5 * (0.6 + 0.4 * vnoise(q.xz * 3.0));
            p = q + vec3(0.0, 0.004, 0.0);
            dir = reflect(dir, vec3(0.0, 1.0, 0.0));
        }
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Anti Gravity Race 3D", R"glsl(
vec2 trackAt(float z) {
    return vec2(sin(z * 0.08) * 3.0 + sin(z * 0.21) * 0.8, sin(z * 0.11) * 0.6);
}

float field(vec3 p, out float mat) {
    vec2 c = trackAt(p.z);
    vec2 q = p.xy - c;
    float tube = 2.0 - length(q);
    float slab = max(abs(q.y + 0.6) - 0.04, abs(q.x) - 1.1);
    float d = tube;
    mat = 0.0;
    if (slab < d) {
        d = slab;
        mat = 1.0;
    }
    float zr = mod(p.z, 6.0) - 3.0;
    float arch = max(abs(length(q) - 1.9) - 0.08, abs(zr) - 0.15);
    if (arch < d) {
        d = arch;
        mat = 2.0;
    }
    return d;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 14.0;
    vec3 ro = vec3(trackAt(t) + vec2(0.0, -0.25), t);
    vec3 ta = vec3(trackAt(t + 4.0) + vec2(0.0, -0.3), t + 4.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.1 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float mat = 0.0;
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        float s = field(ro + rd * d, mat);
        if (s < 0.003) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 60.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 c = trackAt(q.z);
        vec2 lq = q.xy - c;
        if (mat > 1.5) {
            col = pal(floor(q.z / 6.0) * 0.13) * 2.5;
        } else if (mat > 0.5) {
            float edge = ss(0.06, 0.0, abs(abs(lq.x) - 1.05));
            float chev = step(0.5, fract(q.z * 0.25 + abs(lq.x) * 0.5 - uTime * 2.0)) * ss(0.4, 0.0, abs(lq.x));
            col = vec3(0.02) + pal(0.55) * edge * 1.5 + pal(0.1) * chev * 0.15;
        } else {
            float a = atan(lq.y, lq.x);
            float panels = ss(0.45, 0.5, abs(fract(a * 4.0) - 0.5)) + ss(0.45, 0.5, abs(fract(q.z * 0.5) - 0.5));
            col = vec3(0.01, 0.01, 0.02) + pal(0.75) * panels * 0.1;
        }
        col *= exp(-d * 0.03);
    }
    for (int i = 0; i < 4; ++i) {
        float fi = float(i);
        float shipZ = t + 6.0 + fi * 5.0 + 3.0 * sin(uTime * 0.7 + fi * 2.0);
        vec3 sp = vec3(trackAt(shipZ) + vec2((fi - 1.5) * 0.45, -0.45), shipZ);
        vec3 rel = sp - ro;
        float z = dot(rel, fw);
        if (z > 0.1) {
            vec2 sxy = vec2(dot(rel, rt), dot(rel, up)) / z * 1.1;
            vec2 dd = uv - sxy;
            float body = 0.0006 / (dot(dd * vec2(1.0, 3.0), dd * vec2(1.0, 3.0)) + 0.0002);
            float trail = exp(-abs(dd.x) * 200.0 * z) * ss(0.0, -0.4 / z, dd.y) * step(dd.y, 0.0) * 0.0;
            vec3 c = pal(fi * 0.25);
            col += c * body * 3.0 / z + c * trail;
            float streak = exp(-abs(dd.y + 0.004) * 400.0) * ss(0.25 / z, 0.0, abs(dd.x)) * 0.0;
            col += c * streak;
        }
    }
    float speedLines = step(0.97, hash21(vec2(floor(atan(uv.y, uv.x) * 60.0), floor(uTime * 20.0)))) * ss(0.3, 1.2, length(uv));
    col += pal(0.6) * speedLines * 0.4;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Hyper Lines 3D", R"glsl(
vec3 linePos(float z, float k) {
    float a = k * 0.4 + z * 0.3 + uTime * 0.4;
    float r = 0.6 + 0.4 * sin(k * 1.7 + z * 0.2 + uTime * 0.3);
    return vec3(cos(a) * r, sin(a * 1.3) * r * 0.7, z);
}

void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    float t = uTime * 1.5;
    for (int k = 0; k < 24; ++k) {
        float fk = float(k);
        float best = 1e3;
        float bestZ = 0.0;
        for (int i = 0; i < 18; ++i) {
            float z = 0.4 + float(i) * 0.35;
            vec3 p = linePos(z + t, fk);
            vec2 proj = p.xy / z;
            vec3 p2 = linePos(z + 0.35 + t, fk);
            vec2 proj2 = p2.xy / (z + 0.35);
            vec2 pa = uv - proj;
            vec2 ba = proj2 - proj;
            float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
            float dist = length(pa - ba * h) * (z + 0.35 * h);
            if (dist < best) {
                best = dist;
                bestZ = z;
            }
        }
        float w = 0.004;
        float line = w / (best + w * 0.5);
        float pulse = exp(-fract(bestZ * 0.3 - uBeat * 0.5 + fk * 0.13) * 5.0);
        col += pal(fk * 0.04 + uTime * 0.03) * line * exp(-bestZ * 0.35) * (0.25 + pulse * (0.8 + uKick));
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Into The Glow", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime;
    vec3 col = vec3(0.0);
    for (int i = 0; i < 9; ++i) {
        float fi = float(i);
        float z = fract(fi / 9.0 - t * 0.12);
        float scale = mix(4.0, 0.05, z);
        vec2 p = uv * scale;
        p *= rot(fi * 0.7 + t * 0.2 * (mod(fi, 2.0) * 2.0 - 1.0));
        float r = length(p);
        float a = atan(p.y, p.x);
        float lobes = 6.0 + mod(fi, 3.0) * 2.0;
        float shape = r - (0.6 + 0.08 * cos(a * lobes + t));
        float ring = 0.01 / (abs(shape) + 0.01);
        float fade = ss(0.0, 0.15, z) * ss(1.0, 0.7, z);
        col += pal(fi * 0.11 + t * 0.02) * ring * fade * 0.35;
    }
    float r = length(uv);
    col += pal(0.1) * 0.25 / (r * 4.0 + 0.2) * (0.8 + uKick * 0.8);
    col += vec3(1.0, 0.95, 0.9) * exp(-r * 14.0) * (1.0 + uKick);
    float rays = pow(0.5 + 0.5 * cos(atan(uv.y, uv.x) * 12.0 + t * 0.5), 12.0) * exp(-r * 1.5);
    col += pal(0.3) * rays * 0.4;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});
}

}
