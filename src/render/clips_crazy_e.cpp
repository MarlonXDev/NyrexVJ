#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsE(std::vector<ClipDef>& clips) {
    clips.push_back({"Solar Surface", R"glsl(
void main() {
    vec2 uv = centered();
    vec2 p = uv * 2.5 + vec2(uTime * 0.05, 0.0);
    vec2 cell = floor(p * 3.0);
    vec2 f = fract(p * 3.0);
    float md = 9.0;
    float md2 = 9.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 o = vec2(float(x), float(y));
            vec2 h = h22(cell + o);
            h = 0.5 + 0.4 * sin(uTime * 0.6 + h * 6.28);
            float d = length(o + h - f);
            if (d < md) {
                md2 = md;
                md = d;
            } else if (d < md2) {
                md2 = d;
            }
        }
    }
    float gran = ss(0.0, 0.25, md2 - md);
    float big = fbm(p * 0.6 + uTime * 0.02);
    float heat = gran * 0.7 + big * 0.6;
    vec3 col = mix(vec3(0.5, 0.08, 0.0), vec3(1.0, 0.55, 0.1), heat);
    col = mix(col, vec3(1.0, 0.95, 0.7), ss(0.75, 1.1, heat));
    float limb = uv.y + 0.05 + 0.05 * fbm(vec2(uv.x * 3.0, uTime * 0.1)) - 0.08 * uv.x * uv.x;
    float flare = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float cx = -0.9 + fi * 0.9 + 0.2 * sin(uTime * 0.1 + fi);
        float height = 0.4 + 0.25 * sin(uTime * 0.3 + fi * 2.0) + uKick * 0.15;
        float x = (uv.x - cx) / 0.35;
        float arch = sqrt(max(1.0 - x * x, 0.0)) * height;
        float dist = abs((uv.y + 0.05 - 0.08 * uv.x * uv.x) - arch);
        float plasma = fbm(vec2(x * 3.0, uTime * 0.5 + fi));
        flare += 0.012 / (dist + 0.01) * step(abs(x), 1.0) * plasma;
    }
    vec3 space = vec3(0.0);
    vec3 outCol = space + vec3(1.0, 0.4, 0.1) * flare * 0.6 + vec3(1.0, 0.5, 0.15) * exp(-max(limb, 0.0) * 6.0) * 0.6;
    col = limb < 0.0 ? col * (0.6 + 0.4 * ss(-0.6, 0.0, limb)) : outCol;
    col = mix(col, col * pal(0.1) * 2.0, uRainbow > 0.5 ? 0.5 : 0.0);
    fragColor = vec4(col / (1.0 + col * 0.3), 1.0);
}
)glsl", false});

    clips.push_back({"Hyperbolic Neon Tiling", R"glsl(
vec2 cmul(vec2 a, vec2 b) {
    return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

vec2 cdiv(vec2 a, vec2 b) {
    return cmul(a, vec2(b.x, -b.y)) / dot(b, b);
}

void main() {
    vec2 uv = centered() * 1.05;
    float r = length(uv);
    vec3 col = vec3(0.0);
    if (r < 1.0) {
        vec2 z = uv;
        vec2 shift = 0.35 * vec2(cos(uTime * 0.2), sin(uTime * 0.27));
        z = cdiv(z - shift, vec2(1.0, 0.0) - cmul(vec2(shift.x, -shift.y), z));
        float a = uTime * 0.1;
        z = cmul(z, vec2(cos(a), sin(a)));
        const int P = 7;
        float angle = 3.14159 / float(P);
        float cr = 0.0;
        float folds = 0.0;
        vec2 center = vec2(1.0 / cos(angle) * 0.0, 0.0);
        float q = 3.0;
        float d0 = sqrt(cos(3.14159 / q + angle) * cos(3.14159 / q - angle) / 1.0);
        float rc = sin(3.14159 / q) / max(d0, 1e-3) * 0.0;
        float s = sin(3.14159 / q);
        float cphi = cos(angle);
        float cpsi = cos(3.14159 / q);
        float dist = sqrt(max(1.0 / (1.0 - (s * s) / (cphi * cphi)) - 0.0, 0.0));
        float circR = sqrt(max(dist * dist - 1.0, 0.0));
        for (int i = 0; i < 30; ++i) {
            float ang = atan(z.y, z.x);
            float sector = 6.28318 / float(P);
            float k = floor(ang / sector + 0.5);
            z = cmul(z, vec2(cos(-k * sector), sin(-k * sector)));
            if (z.y < 0.0) {
                z.y = -z.y;
                folds += 1.0;
            }
            vec2 cc = vec2(dist, 0.0);
            vec2 dz = z - cc;
            float dl = dot(dz, dz);
            if (dl < circR * circR) {
                z = cc + dz * (circR * circR) / dl;
                folds += 1.0;
            } else {
                break;
            }
        }
        float edge = abs(length(z - vec2(dist, 0.0)) - circR);
        float spoke = abs(z.y);
        float line = min(edge, spoke);
        float scale = 1.0 - r * r;
        float glow = 0.004 * scale / (line + 0.004 * scale);
        vec3 c = pal(folds * 0.07 + uTime * 0.05);
        col = c * glow * 1.2 + pal(folds * 0.07 + 0.5) * 0.08 * scale * (0.5 + 0.5 * sin(folds + uBeat * 3.14159));
        col *= 1.0 + uKick * 0.5;
    }
    col += pal(0.6) * exp(-abs(r - 1.0) * 30.0) * 0.6;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Shockwave Floor 3D", R"glsl(
float rings(vec2 p) {
    float r = length(p);
    float acc = 0.0;
    for (int i = 0; i < 4; ++i) {
        float fi = float(i);
        float age = fract(uBeat * 0.5 - fi * 0.25);
        float rad = age * 9.0;
        acc += exp(-abs(r - rad) * 5.0) * (1.0 - age);
    }
    return acc;
}

float height(vec2 p) {
    return rings(p) * 0.25 + 0.03 * sin(p.x * 3.0 + uTime) * sin(p.y * 3.0 - uTime);
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 1.4, -5.0);
    ro.xz *= rot(uTime * 0.07);
    vec3 fw = normalize(vec3(0.0, 0.0, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.4 + rt * uv.x + up * uv.y);
    vec3 col = mix(pal(0.85) * 0.06, vec3(0.0), clamp(rd.y * 4.0, 0.0, 1.0));
    if (rd.y < 0.0) {
        float d = 0.0;
        for (int i = 0; i < 60; ++i) {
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
        vec2 e = vec2(0.02, 0.0);
        vec3 n = normalize(vec3(height(q.xz - e.xy) - height(q.xz + e.xy), 2.0 * e.x, height(q.xz - e.yx) - height(q.xz + e.yx)));
        vec2 gp = q.xz * 2.0;
        vec2 gd = 0.5 - abs(fract(gp) - 0.5);
        vec2 gw = fwidth(gp) * 1.2 + 0.01;
        float line = max(1.0 - ss(0.0, gw.x, gd.x), 1.0 - ss(0.0, gw.y, gd.y));
        float ring = rings(q.xz);
        vec3 c = pal(length(q.xz) * 0.06 + uTime * 0.03);
        col = c * line * (0.15 + ring * 1.6) + c * ring * 0.5 + pal(0.85) * pow(clamp(reflect(rd, n).y, 0.0, 1.0), 4.0) * 0.08;
        col *= exp(-d * 0.06);
    }
    col += pal(0.1) * 0.08 / (length(uv - vec2(0.0, -0.08)) + 0.1) * uKick;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Glow Mushroom Forest 3D", R"glsl(
float mushroom(vec3 p, vec2 id, out float cap) {
    float h = 0.6 + hash21(id) * 1.3;
    float rr = 0.25 + hash21(id + 3.0) * 0.35;
    vec3 q = p;
    q.xz += (h22(id) - 0.5) * 0.5;
    float bend = sin(uTime * 0.6 + hash21(id) * 6.0) * 0.05;
    q.x += bend * q.y;
    float stem = max(length(q.xz) - 0.06 - 0.02 * (1.0 - q.y / h), max(q.y - h, -q.y));
    vec3 c = q - vec3(0.0, h, 0.0);
    float capD = max(length(c * vec3(1.0, 1.8, 1.0)) / 1.8 - rr * 0.6, -c.y);
    cap = capD < stem ? 1.0 : 0.0;
    return min(stem, capD);
}

float field(vec3 p, out vec2 id, out float cap) {
    id = floor(p.xz / 1.6);
    vec3 local = vec3(mod(p.x, 1.6) - 0.8, p.y, mod(p.z, 1.6) - 0.8);
    float m = mushroom(local, id, cap);
    float ground = p.y + 0.05 * fbm(p.xz * 2.0);
    if (ground < m) {
        cap = -1.0;
        return ground;
    }
    return m;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.6;
    vec3 ro = vec3(0.0, 0.7, t);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.1, 1.2));
    float d = 0.0;
    vec2 id = vec2(0.0);
    float cap = 0.0;
    vec3 spores = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, id, cap);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.6;
        if (d > 18.0) {
            break;
        }
    }
    vec3 col = vec3(0.0, 0.005, 0.015);
    if (hit) {
        vec3 q = ro + rd * d;
        field(q, id, cap);
        vec3 c = pal(hash21(id) * 0.6 + 0.2);
        float pulse = 0.6 + 0.4 * sin(uTime * 2.0 + hash21(id) * 20.0) + uKick * 0.6;
        if (cap > 0.5) {
            float spots = step(0.75, vnoise(q.xz * 18.0 + q.y * 10.0));
            col = c * (0.8 + spots * 1.2) * pulse;
        } else if (cap > -0.5) {
            col = c * 0.25 * pulse;
        } else {
            vec2 nearest = (floor(q.xz / 1.6) + 0.5) * 1.6;
            float pool = exp(-length(q.xz - nearest) * 2.0);
            col = vec3(0.01, 0.015, 0.02) + c * pool * 0.35 * pulse;
        }
        col *= exp(-d * 0.14);
    }
    for (int i = 0; i < 25; ++i) {
        float fi = float(i);
        vec2 sp = vec2(hash21(vec2(fi, 1.0)) * 2.0 - 1.0, fract(hash21(vec2(fi, 2.0)) + uTime * 0.05 * (0.5 + hash21(vec2(fi, 3.0)))) * 2.0 - 1.0);
        sp.x += 0.1 * sin(uTime + fi);
        col += pal(0.3 + fi * 0.02) * 0.0004 / (dot(uv - sp, uv - sp) + 0.0003);
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Quantum Foam 3D", R"glsl(
vec2 cells(vec3 p) {
    vec3 b = floor(p);
    vec3 f = fract(p);
    float d1 = 9.0;
    float d2 = 9.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 o = vec3(float(x), float(y), float(z));
                vec3 h = vec3(hash21(b.xy + o.xy + (b.z + o.z) * 1.7), hash21(b.yz + o.yz + 2.3), hash21(b.zx + o.zx + 4.1));
                h = 0.5 + 0.35 * sin(uTime * 0.7 + h * 6.28);
                float d = length(o + h - f);
                if (d < d1) {
                    d2 = d1;
                    d1 = d;
                } else if (d < d2) {
                    d2 = d;
                }
            }
        }
    }
    return vec2(d1, d2);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.4;
    vec3 ro = vec3(0.0, 0.0, t);
    vec3 rd = normalize(vec3(uv, 1.0));
    rd.xy *= rot(uTime * 0.05);
    vec3 col = vec3(0.0);
    float trans = 1.0;
    for (int i = 0; i < 36; ++i) {
        float s = 0.2 + float(i) * 0.09;
        vec3 p = ro + rd * s;
        vec2 c = cells(p * 1.3);
        float wall = ss(0.08, 0.0, c.y - c.x);
        if (wall > 0.01) {
            vec3 tint = pal(p.z * 0.1 + c.x * 0.5);
            float a = wall * 0.12;
            col += trans * a * tint * (1.5 + uKick * 2.0) * exp(-s * 0.3);
            trans *= 1.0 - a;
        }
    }
    col += pal(0.7) * 0.02;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Warp Drive", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime;
    float speed = 1.0 + uKick * 2.0;
    vec3 col = vec3(0.0);
    for (int layer = 0; layer < 4; ++layer) {
        float fl = float(layer);
        float depthSpeed = 0.4 + fl * 0.25;
        for (int i = 0; i < 40; ++i) {
            float fi = float(i) + fl * 40.0;
            vec2 dir = normalize(h22(vec2(fi, 1.0)) - 0.5);
            float z = fract(hash21(vec2(fi, 2.0)) - t * depthSpeed * 0.35 * speed);
            float r0 = 0.05 / max(z, 0.02);
            float r1 = 0.05 / max(z + 0.04 * speed, 0.02);
            vec2 a = dir * r1;
            vec2 b = dir * r0;
            vec2 pa = uv - a;
            vec2 ba = b - a;
            float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
            float dist = length(pa - ba * h);
            float bright = (1.0 - z) * 0.0025 / (dist + 0.0025);
            col += mix(vec3(0.8, 0.9, 1.0), pal(hash21(vec2(fi, 3.0)) * 0.5 + fl * 0.1), 0.6) * bright * 0.5;
        }
    }
    float tunnel = exp(-length(uv) * 2.0);
    col += pal(0.6 + t * 0.03) * tunnel * 0.25 * (1.0 + sin(length(uv) * 30.0 - t * 20.0) * 0.3);
    col += vec3(1.0) * exp(-length(uv) * 25.0) * 0.8;
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

}

}
