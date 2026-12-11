#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsA(std::vector<ClipDef>& clips) {
    clips.push_back({"Mandelbulb Pulse 3D", R"glsl(
float bulb(vec3 p, float power, out float trap) {
    vec3 z = p;
    float dr = 1.0;
    float r = 0.0;
    trap = 1e9;
    for (int i = 0; i < 7; ++i) {
        r = length(z);
        if (r > 2.0) {
            break;
        }
        float theta = acos(clamp(z.z / r, -1.0, 1.0)) * power;
        float phi = atan(z.y, z.x) * power;
        dr = pow(r, power - 1.0) * power * dr + 1.0;
        float zr = pow(r, power);
        z = zr * vec3(sin(theta) * cos(phi), sin(phi) * sin(theta), cos(theta)) + p;
        trap = min(trap, length(z.xy));
    }
    return 0.5 * log(max(r, 1e-6)) * r / dr;
}

void main() {
    vec2 uv = centered();
    float power = 7.0 + 1.2 * sin(uTime * 0.21) + uKick * 0.6;
    vec3 ro = vec3(0.0, 0.0, -2.05);
    ro.xz *= rot(uTime * 0.17);
    ro.yz *= rot(0.35 * sin(uTime * 0.11));
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.7 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float trap = 0.0;
    float steps = 0.0;
    bool hit = false;
    for (int i = 0; i < 96; ++i) {
        vec3 q = ro + rd * d;
        float s = bulb(q, power, trap);
        if (s < 0.0012 * d) {
            hit = true;
            break;
        }
        d += s;
        steps += 1.0;
        if (d > 5.0) {
            break;
        }
    }
    vec3 col = vec3(0.01, 0.0, 0.03) + 0.06 * pal(uv.y * 0.3 + 0.5) * (1.0 - length(uv) * 0.5);
    if (hit) {
        vec3 q = ro + rd * d;
        float t0;
        vec2 e = vec2(0.0015, 0.0);
        vec3 n = normalize(vec3(bulb(q + e.xyy, power, t0) - bulb(q - e.xyy, power, t0), bulb(q + e.yxy, power, t0) - bulb(q - e.yxy, power, t0), bulb(q + e.yyx, power, t0) - bulb(q - e.yyx, power, t0)));
        vec3 l = normalize(vec3(0.6, 0.7, -0.5));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float rim = pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 3.0);
        float ao = clamp(1.0 - steps / 96.0, 0.0, 1.0);
        vec3 base = pal(trap * 1.3 + uTime * 0.05);
        col = base * (0.15 + 0.85 * dif) * ao + rim * pal(trap + 0.5) * 1.4;
        col += pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 24.0) * 0.8;
    }
    col += pal(0.7) * steps * 0.0035 * (1.0 + uKick * 2.0);
    col = col / (1.0 + col * 0.6);
    fragColor = vec4(pow(col, vec3(0.9)), 1.0);
}
)glsl", true});

    clips.push_back({"Menger Flight 3D", R"glsl(
float menger(vec3 p) {
    float d = sdBox(p, vec3(1.0));
    float s = 1.0;
    for (int m = 0; m < 4; ++m) {
        vec3 a = mod(p * s, 2.0) - 1.0;
        s *= 3.0;
        vec3 r = abs(1.0 - 3.0 * abs(a));
        float da = max(r.x, r.y);
        float db = max(r.y, r.z);
        float dc = max(r.z, r.x);
        float c = (min(da, min(db, dc)) - 1.0) / s;
        d = max(d, c);
    }
    return d;
}

float field(vec3 p) {
    vec3 q = mod(p + 1.0, 2.0) - 1.0;
    return menger(q);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.35;
    vec3 ro = vec3(0.0, 0.0, t);
    vec3 rd = normalize(vec3(uv, 1.3));
    rd.xy *= rot(t * 0.4 + 0.2 * sin(uTime * 0.3));
    rd.xz *= rot(0.2 * sin(uTime * 0.17));
    float d = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q);
        glow += exp(-s * 40.0) * 0.02;
        if (s < 0.0008) {
            hit = true;
            break;
        }
        d += s * 0.9;
        if (d > 12.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.001, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
        vec3 cell = floor(q * 9.0);
        float edge = 1.0 - ss(0.0, 0.08, min(min(abs(fract(q.x * 9.0) - 0.5), abs(fract(q.y * 9.0) - 0.5)), abs(fract(q.z * 9.0) - 0.5)));
        float pulse = 0.5 + 0.5 * sin(hash21(cell.xy + cell.z) * 6.28 + uBeat * 3.14159);
        vec3 tint = pal(hash21(cell.xz) * 0.3 + q.z * 0.05);
        float dif = 0.4 + 0.6 * abs(n.y);
        col = tint * dif * 0.35 * exp(-d * 0.18);
        col += tint * (1.0 - edge) * 0.0 + pal(q.z * 0.1 + 0.4) * pow(1.0 - edge, 4.0) * 0.0;
        float lines = ss(0.46, 0.5, max(abs(fract(q.x * 3.0) - 0.5), abs(fract(q.y * 3.0) - 0.5)));
        col += pal(q.z * 0.07) * lines * (0.6 + 1.4 * pulse * uKick) * exp(-d * 0.12);
    }
    col += pal(0.6 + d * 0.02) * glow * 0.5;
    col = mix(col, pal(0.8) * 0.05, 1.0 - exp(-d * 0.08));
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Gyroid Cathedral 3D", R"glsl(
float gyroid(vec3 p, float s) {
    p *= s;
    return abs(dot(sin(p), cos(p.yzx))) / s - 0.03;
}

float field(vec3 p) {
    float g = gyroid(p, 1.6);
    float g2 = gyroid(p + 1.3, 5.2) * 0.35;
    return max(g, -length(p.xy - vec2(sin(p.z * 0.3), cos(p.z * 0.25)) * 0.6) + 0.55) + g2 * 0.4;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.6;
    vec3 ro = vec3(sin(t * 0.3) * 0.6, cos(t * 0.25) * 0.6, t);
    vec3 ta = vec3(sin((t + 1.0) * 0.3) * 0.6, cos((t + 1.0) * 0.25) * 0.6, t + 1.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.2 + rt * uv.x + up * uv.y);
    rd.xy *= rot(0.1 * sin(uTime * 0.2));
    float d = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 100; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q);
        float vein = abs(gyroid(q + 0.7, 3.1));
        glow += 0.006 / (0.01 + vein * vein * 30.0);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s * 0.7;
        if (d > 14.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
        vec3 l = normalize(ro + vec3(0.0, 0.0, 2.0) - q);
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float sp = pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 32.0);
        vec3 stone = mix(vec3(0.05, 0.04, 0.06), pal(q.z * 0.03 + 0.2) * 0.5, 0.5 + 0.5 * n.y);
        col = stone * (0.2 + dif * 1.2) + sp * 0.7;
        col *= exp(-d * 0.16);
    }
    col += pal(uTime * 0.03 + d * 0.04) * glow * 0.12 * (0.8 + uKick * 1.5);
    col = mix(col, vec3(0.02, 0.01, 0.04), 1.0 - exp(-d * 0.09));
    fragColor = vec4(col / (1.0 + col * 0.5), 1.0);
}
)glsl", true});

    clips.push_back({"Volumetric Stage Beams", R"glsl(
vec3 beamOrigin(int i) {
    float fi = float(i);
    return vec3(-2.8 + fi * 0.8, 2.2, 3.0);
}

vec3 beamDir(int i, float t) {
    float fi = float(i);
    float swing = sin(t * (0.6 + 0.07 * fi) + fi * 1.7);
    float tilt = sin(t * 0.43 + fi * 0.9) * 0.35;
    vec3 d = normalize(vec3(swing * 0.7, -1.0, tilt - 0.15));
    return d;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.2, -3.2);
    vec3 rd = normalize(vec3(uv * 0.9, 1.4));
    float t = uTime;
    float strobe = step(0.75, fract(uBeat * 0.5)) * uKick;
    vec3 col = vec3(0.0);
    float floorT = (ro.y + 1.2) / max(-rd.y, 1e-4);
    float maxT = rd.y < 0.0 ? min(floorT, 10.0) : 10.0;
    for (int i = 0; i < 8; ++i) {
        vec3 o = beamOrigin(i);
        vec3 bd = beamDir(i, t);
        vec3 c = pal(float(i) * 0.125 + uTime * 0.02);
        float acc = 0.0;
        for (int k = 0; k < 40; ++k) {
            float s = (float(k) + 0.5 + 0.35 * (hash21(uv * 91.0 + float(k)) - 0.5)) / 40.0 * maxT;
            vec3 p = ro + rd * s;
            vec3 v = p - o;
            float along = dot(v, bd);
            if (along > 0.0) {
                float radius = 0.08 + along * 0.22;
                float off = length(v - bd * along);
                float cone = ss(radius, radius * 0.35, off);
                float haze = 0.55 + 0.45 * vnoise(p.xz * 2.0 + vec2(t * 0.4, p.y));
                acc += cone * haze / (1.0 + along * 0.6);
            }
        }
        col += c * acc / 40.0 * maxT * 1.6;
        vec3 lens = o;
        vec3 rel = lens - ro;
        float zt = dot(rel, rd);
        float dl = length(rel - rd * zt);
        col += c * 0.02 / (dl * dl + 0.0006) * 0.06;
    }
    if (rd.y < 0.0) {
        vec3 fp = ro + rd * floorT;
        float spot = 0.0;
        for (int i = 0; i < 8; ++i) {
            vec3 o = beamOrigin(i);
            vec3 bd = beamDir(i, t);
            float h = (o.y + 1.2) / max(-bd.y, 1e-3);
            vec3 hitp = o + bd * h;
            spot += exp(-length(fp.xz - hitp.xz) * 2.2) * 1.2;
        }
        float grid = ss(0.48, 0.5, max(abs(fract(fp.x * 1.0) - 0.5), abs(fract(fp.z * 1.0) - 0.5)));
        col += pal(0.5) * (spot * 0.8 + grid * 0.03) * exp(-floorT * 0.15);
    }
    col *= 1.0 + strobe * 2.5;
    col += vec3(0.008, 0.006, 0.012);
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Chrome Blob Club 3D", R"glsl(
float smin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}

float field(vec3 p) {
    float d = 1e9;
    for (int i = 0; i < 7; ++i) {
        float fi = float(i);
        vec3 c = vec3(sin(uTime * (0.5 + fi * 0.13) + fi * 2.1), cos(uTime * (0.4 + fi * 0.11) + fi * 1.3), sin(uTime * (0.33 + fi * 0.07) + fi)) * vec3(1.1, 0.7, 0.6);
        float r = 0.42 + 0.1 * sin(fi * 3.0 + uTime) + uKick * 0.06;
        d = smin(d, length(p - c) - r, 0.45);
    }
    return d;
}

vec3 env(vec3 r) {
    float a = atan(r.z, r.x);
    float bands = ss(0.9, 1.0, sin(a * 6.0 + uTime * 0.7) * 0.5 + 0.5) * ss(-0.3, 0.3, r.y);
    float horizon = exp(-abs(r.y) * 8.0);
    float grid = ss(0.46, 0.5, abs(fract(r.x / max(-r.y, 0.05) * 1.5 + uTime * 0.2) - 0.5)) * step(r.y, 0.0);
    vec3 c = pal(a * 0.16 + 0.3) * bands * 1.6 + pal(0.7) * horizon * 0.6 + pal(0.2) * grid * 0.5;
    return c + vec3(0.02, 0.015, 0.04);
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.0, -2.6);
    ro.xz *= rot(uTime * 0.13);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * uv.x + up * uv.y);
    float d = 0.0;
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        float s = field(ro + rd * d);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s;
        if (d > 9.0) {
            break;
        }
    }
    vec3 col = env(rd) * 0.35;
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
        vec3 r = reflect(rd, n);
        float fres = 0.65 + 0.35 * pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 3.0);
        col = env(r) * fres * 1.3;
        col += pow(clamp(dot(r, normalize(vec3(0.5, 0.8, -0.4))), 0.0, 1.0), 60.0) * 2.0;
    }
    fragColor = vec4(col / (1.0 + col * 0.45), 1.0);
}
)glsl", true});

    clips.push_back({"Black Hole Lens", R"glsl(
vec3 stars(vec3 d) {
    vec2 uv = vec2(atan(d.z, d.x), asin(clamp(d.y, -1.0, 1.0))) * 40.0;
    vec2 cell = floor(uv);
    vec2 f = fract(uv) - 0.5;
    vec2 jitter = h22(cell) - 0.5;
    float star = exp(-length(f - jitter * 0.7) * 30.0) * step(0.82, hash21(cell + 3.1));
    float neb = fbm(uv * 0.06 + 3.0);
    return vec3(star) * (0.6 + 0.4 * hash21(cell)) + pal(neb + 0.3) * pow(neb, 3.0) * 0.5;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.55 + 0.2 * sin(uTime * 0.1), -9.0);
    ro.xz *= rot(uTime * 0.05);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    vec3 p = ro;
    vec3 v = rd;
    vec3 col = vec3(0.0);
    float trans = 1.0;
    bool captured = false;
    float dt = 0.08;
    for (int i = 0; i < 140; ++i) {
        float r = length(p);
        vec3 acc = -p / (r * r * r) * 1.1;
        v = normalize(v + acc * dt * 1.6);
        vec3 np = p + v * dt * max(r * 0.5, 0.2);
        if (p.y * np.y < 0.0) {
            float tcross = p.y / (p.y - np.y);
            vec3 c = mix(p, np, tcross);
            float rr = length(c.xz);
            if (rr > 1.3 && rr < 4.2) {
                float ang = atan(c.z, c.x);
                float swirl = fbm(vec2(rr * 3.0, ang * 3.0 - uTime * 1.5 / rr));
                float heat = ss(4.2, 1.3, rr);
                float dop = 1.0 + 0.6 * sin(ang + uTime * 0.0) * 0.0 + 0.5 * dot(normalize(vec3(-c.z, 0.0, c.x)), -v);
                vec3 disk = mix(pal(0.05), vec3(1.0, 0.85, 0.6), heat) * swirl * heat * 2.2 * dop * (1.0 + uKick * 0.6);
                col += disk * trans;
                trans *= 1.0 - clamp(swirl * heat * 0.9, 0.0, 0.95);
            }
        }
        p = np;
        if (length(p) < 1.0) {
            captured = true;
            break;
        }
        if (length(p) > 18.0) {
            break;
        }
    }
    if (!captured) {
        col += stars(v) * trans;
    }
    float ring = exp(-abs(length(uv) - 0.42) * 30.0) * 0.0;
    col += ring;
    fragColor = vec4(col / (1.0 + col * 0.5), 1.0);
}
)glsl", true});

    clips.push_back({"Crystal Kaleido Tunnel 3D", R"glsl(
float field(vec3 p) {
    p.xy *= rot(p.z * 0.15 + uTime * 0.1);
    vec3 q = p;
    q.z = mod(q.z, 2.0) - 1.0;
    float s = 1.0;
    for (int i = 0; i < 5; ++i) {
        q = abs(q) - vec3(0.55, 0.42, 0.33);
        q.xy *= rot(0.7 + 0.05 * sin(uTime * 0.3));
        q.yz *= rot(0.4);
        q *= 1.35;
        s *= 1.35;
    }
    float crystal = max(sdBox(q, vec3(0.32, 0.08, 0.5)) / s, 0.45 - length(p.xy));
    float tube = 1.6 - length(p.xy);
    return min(crystal, tube);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.9;
    vec3 ro = vec3(0.0, 0.0, t);
    vec3 rd = normalize(vec3(uv, 1.1));
    float d = 0.0;
    float glow = 0.0;
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q);
        glow += 0.01 / (0.02 + abs(s) * 25.0);
        if (s < 0.0015) {
            hit = true;
            break;
        }
        d += s * 0.75;
        if (d > 10.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
        float fres = pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 2.0);
        vec3 c = pal(q.z * 0.08 + dot(n, vec3(0.3, 0.5, 0.2)));
        col = c * (0.25 + 0.75 * fres) * exp(-d * 0.15) * 1.5;
        col += pow(clamp(dot(reflect(rd, n), normalize(vec3(0.0, 0.0, 1.0))), 0.0, 1.0), 20.0) * 0.6;
    }
    col += pal(t * 0.05 + 0.5) * glow * 0.035 * (1.0 + uKick * 2.0);
    fragColor = vec4(col / (1.0 + col * 0.5), 1.0);
}
)glsl", true});

    clips.push_back({"Laser Cathedral", R"glsl(
float beam(vec2 p, vec2 o, float a, float w) {
    vec2 d = vec2(cos(a), sin(a));
    vec2 v = p - o;
    float along = dot(v, d);
    float off = abs(v.x * d.y - v.y * d.x);
    return along > 0.0 ? exp(-off / (w * (1.0 + along * 0.4))) * exp(-along * 0.25) : 0.0;
}

void main() {
    vec2 uv = centered();
    vec2 o = vec2(0.0, -0.95);
    float t = uTime;
    float bar = floor(uBeat / 4.0);
    float fan = 0.9 + 0.5 * sin(t * 0.7) ;
    vec3 col = vec3(0.0);
    float haze = 0.6 + 0.4 * fbm(uv * 2.5 + vec2(t * 0.15, 0.0));
    for (int i = 0; i < 18; ++i) {
        float fi = float(i) / 17.0;
        float a = PI * 0.5 + (fi - 0.5) * fan * 2.2 + sin(t * 1.3 + fi * 6.28 + bar) * 0.12;
        float b = beam(uv, o, a, 0.006);
        vec3 c = pal(fi * 0.5 + bar * 0.17);
        col += c * b * haze * 1.4;
    }
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        vec2 so = vec2(-1.8 + fi * 0.72, 1.05);
        float a = -PI * 0.5 + sin(t * 0.9 + fi * 1.4) * 0.7;
        col += pal(0.5 + fi * 0.08) * beam(uv, so, a, 0.01) * haze * 0.8;
    }
    float sheet = exp(-abs(uv.y - (-0.3 + 0.6 * fract(t * 0.25))) * 60.0) * step(0.5, fract(uBeat * 0.25));
    col += pal(0.9) * sheet * 0.5;
    col += pal(0.1) * exp(-length(uv - o) * 6.0) * 1.2;
    col *= 0.8 + uKick * 0.9;
    fragColor = vec4(col / (1.0 + col * 0.3), 1.0);
}
)glsl", false});

    clips.push_back({"Synth Canyon Flight 3D", R"glsl(
float terrain(vec2 p) {
    float valley = ss(0.2, 2.6, abs(p.x));
    float h = fbm(p * 0.45) * 2.6 * valley + valley * valley * 2.2;
    return h - 1.0;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 2.0;
    vec3 ro = vec3(sin(t * 0.05) * 0.4, 0.15, t);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.12, 1.3));
    rd.xy *= rot(sin(uTime * 0.2) * 0.08);
    float d = 0.05;
    bool hit = false;
    for (int i = 0; i < 110; ++i) {
        vec3 q = ro + rd * d;
        float h = q.y - terrain(q.xz);
        if (h < 0.002 * d) {
            hit = true;
            break;
        }
        d += h * 0.45;
        if (d > 30.0) {
            break;
        }
    }
    vec3 sunDir = normalize(vec3(0.0, 0.18, 1.0));
    float sunD = length(rd.xy - sunDir.xy * vec2(1.0, 1.0) / sunDir.z * rd.z);
    vec3 sky = mix(pal(0.85) * 0.25, pal(0.05) * 0.9, ss(0.4, -0.05, rd.y));
    vec2 sp = rd.xy / rd.z - vec2(0.0, 0.2);
    float sun = ss(0.3, 0.29, length(sp));
    float stripes = step(0.5, fract((sp.y + 0.3) * 14.0 + uTime * 0.2)) + step(0.12, sp.y);
    vec3 col = sky + vec3(1.0, 0.5, 0.25) * sun * clamp(stripes, 0.0, 1.0) * 1.3;
    if (hit) {
        vec3 q = ro + rd * d;
        vec2 gp = q.xz * vec2(2.0, 1.0);
        vec2 gd = 0.5 - abs(fract(gp) - 0.5);
        vec2 gw = fwidth(gp) * 1.2 + 0.01;
        float line = max(1.0 - ss(0.0, gw.x, gd.x), 1.0 - ss(0.0, gw.y, gd.y));
        float pulse = exp(-fract(q.z * 0.1 - uBeat * 0.25) * 6.0);
        vec3 ground = vec3(0.01, 0.0, 0.03);
        col = ground + pal(0.55 + q.y * 0.1) * line * (0.7 + pulse * 1.5 * uKick + 0.5);
        col = mix(col, sky, 1.0 - exp(-d * 0.07));
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", true});

    clips.push_back({"Apollonian Dream 3D", R"glsl(
float apollo(vec3 p, out float trap) {
    float scale = 1.0;
    trap = 1e9;
    for (int i = 0; i < 8; ++i) {
        p = -1.0 + 2.0 * fract(0.5 * p + 0.5);
        float r2 = dot(p, p);
        trap = min(trap, r2);
        float k = 1.18 / r2;
        p *= k;
        scale *= k;
    }
    return 0.25 * abs(p.y) / scale;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.08;
    vec3 ro = vec3(1.2 * cos(t), 0.8 + 0.3 * sin(t * 1.3), 1.2 * sin(t));
    vec3 ta = vec3(0.0, 0.6, 0.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    float d = 0.0;
    float trap = 0.0;
    bool hit = false;
    float steps = 0.0;
    for (int i = 0; i < 110; ++i) {
        float s = apollo(ro + rd * d, trap);
        if (s < 0.0004 * d) {
            hit = true;
            break;
        }
        d += s;
        steps += 1.0;
        if (d > 6.0) {
            break;
        }
    }
    vec3 col = pal(0.75) * 0.04;
    if (hit) {
        vec3 q = ro + rd * d;
        float t0;
        vec2 e = vec2(0.0005, 0.0);
        vec3 n = normalize(vec3(apollo(q + e.xyy, t0) - apollo(q - e.xyy, t0), apollo(q + e.yxy, t0) - apollo(q - e.yxy, t0), apollo(q + e.yyx, t0) - apollo(q - e.yyx, t0)));
        vec3 l = normalize(vec3(0.4, 0.9, 0.2));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float ao = clamp(1.0 - steps / 110.0, 0.0, 1.0);
        vec3 base = mix(vec3(0.9, 0.85, 0.8), pal(sqrt(trap) * 0.9 + 0.1 + uTime * 0.02), 0.65);
        float sp = pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 30.0);
        col = base * (0.25 + 1.2 * dif) * ao + sp * 0.8;
        col += pal(0.6) * pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 3.0) * 0.9 * (1.0 + uKick);
        col += pal(trap * 3.0) * exp(-trap * 40.0) * 2.0;
        col = mix(col, pal(0.75) * 0.06, 1.0 - exp(-d * 0.35));
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});
}

}
