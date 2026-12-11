#include "render/clip_library_extra.hpp"

namespace nvj {

void appendCrazyClipsD(std::vector<ClipDef>& clips) {
    clips.push_back({"Neon Gate Run 3D", R"glsl(
vec2 pathAt(float z) {
    return vec2(sin(z * 0.25) * 1.2, cos(z * 0.18) * 0.7);
}

float field(vec3 p, out float gate) {
    vec2 c = pathAt(p.z);
    float zc = (floor(p.z / 2.2) + 0.5) * 2.2;
    gate = floor(p.z / 2.2);
    vec2 gc = pathAt(zc);
    vec3 q = vec3(p.xy - gc, p.z - zc);
    q.xy *= rot(gate * 0.5 + uTime * 0.3);
    float ringR = 1.0 + 0.1 * sin(gate);
    float shape = mod(gate, 2.0) < 1.0 ? length(q.xy) : max(abs(q.x), abs(q.y)) * 1.1;
    float ring = length(vec2(shape - ringR, q.z)) - 0.05;
    return ring;
}

void main() {
    vec2 uv = centered();
    float t = uTime * 4.0;
    vec3 ro = vec3(pathAt(t), t);
    vec3 ta = vec3(pathAt(t + 1.5), t + 1.5);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.2 + rt * uv.x + up * uv.y);
    rd.xy *= rot(sin(uTime * 0.4) * 0.15);
    float d = 0.0;
    float gate = 0.0;
    vec3 glow = vec3(0.0);
    bool hit = false;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * d;
        float s = field(q, gate);
        glow += pal(gate * 0.11) * 0.004 / (0.004 + s * s * 30.0);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 30.0) {
            break;
        }
    }
    vec3 col = glow * 0.12 * (1.0 + uKick);
    if (hit) {
        vec3 q = ro + rd * d;
        col += pal(gate * 0.11) * 2.0 * exp(-d * 0.05);
    }
    vec2 sc = floor(uv * 90.0);
    col += vec3(step(0.99, hash21(sc))) * 0.5 + pal(0.8) * 0.03;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Chrome Tunnel Rush 3D", R"glsl(
float field(vec3 p) {
    vec2 c = vec2(sin(p.z * 0.3) * 0.4, cos(p.z * 0.24) * 0.3);
    vec2 q = p.xy - c;
    float a = atan(q.y, q.x);
    float bumps = 0.08 * sin(a * 6.0 + p.z * 2.0) * sin(p.z * 1.3 + uTime) + 0.04 * sin(a * 13.0 - p.z * 3.0);
    return 1.0 + bumps - length(q);
}

vec3 env(vec3 r, float z) {
    float a = atan(r.y, r.x);
    float stripes = pow(0.5 + 0.5 * sin(a * 8.0 + z * 0.5 + uTime), 20.0);
    float rings = pow(0.5 + 0.5 * sin(z * 2.0 - uTime * 6.0), 30.0);
    return pal(a * 0.15 + z * 0.02) * stripes * 1.5 + pal(0.8) * rings * (1.0 + uKick * 2.0) + vec3(0.02);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 3.0;
    vec3 ro = vec3(sin(t * 0.3) * 0.4, cos(t * 0.24) * 0.3, t);
    vec3 ta = vec3(sin((t + 1.0) * 0.3) * 0.4, cos((t + 1.0) * 0.24) * 0.3, t + 1.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.1 + rt * uv.x + up * uv.y);
    float d = 0.0;
    for (int i = 0; i < 60; ++i) {
        float s = field(ro + rd * d);
        if (s < 0.002) {
            break;
        }
        d += s * 0.7;
        if (d > 20.0) {
            break;
        }
    }
    vec3 q = ro + rd * d;
    vec2 e = vec2(0.003, 0.0);
    vec3 n = normalize(vec3(field(q + e.xyy) - field(q - e.xyy), field(q + e.yxy) - field(q - e.yxy), field(q + e.yyx) - field(q - e.yyx)));
    vec3 r = reflect(rd, n);
    float fres = 0.5 + 0.5 * pow(1.0 - clamp(dot(n, -rd), 0.0, 1.0), 3.0);
    vec3 col = env(r, q.z) * fres;
    col *= exp(-d * 0.08);
    col += pal(0.9) * exp(-length(uv) * 5.0) * 0.3;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Lava Planet", R"glsl(
void main() {
    vec2 uv = centered();
    vec3 col = vec3(0.0);
    vec2 sc = floor(uv * 100.0);
    col += vec3(step(0.993, hash21(sc))) * 0.7;
    float R = 0.62;
    vec2 c = vec2(0.15, -0.05);
    vec2 p = (uv - c) / R;
    float d2 = dot(p, p);
    vec3 sunDir = normalize(vec3(-0.7, 0.4, 0.6));
    if (d2 < 1.0) {
        vec3 n = vec3(p, sqrt(1.0 - d2));
        vec3 rn = n;
        rn.xz *= rot(uTime * 0.12);
        vec2 suv = vec2(atan(rn.x, rn.z), asin(rn.y));
        vec3 sp = rn * 3.0;
        float crust = fbm(sp.xy + sp.z * 0.7) * 0.7 + fbm(sp.yz * 2.1 + 3.0) * 0.3;
        float cracks = ss(0.05, 0.0, abs(fbm(sp.xy * 1.3 + sp.zx * 0.9 + vec2(uTime * 0.03, 0.0)) - 0.5));
        float heat = cracks * (0.8 + 0.4 * sin(uTime * 2.0 + crust * 10.0)) * (1.0 + uKick * 0.6);
        float dif = clamp(dot(n, sunDir), 0.0, 1.0);
        vec3 rock = mix(vec3(0.05, 0.03, 0.03), vec3(0.25, 0.15, 0.12), crust) * (0.1 + dif);
        vec3 lava = mix(vec3(1.0, 0.25, 0.02), vec3(1.0, 0.8, 0.3), cracks * cracks);
        col = rock + lava * heat * 1.5;
        float rim = pow(1.0 - n.z, 3.0);
        col += pal(0.05) * rim * 0.8;
    }
    float atmo = exp(-max(sqrt(d2) - 1.0, 0.0) * 12.0) * step(1.0, d2);
    col += mix(vec3(1.0, 0.35, 0.1), pal(0.1), 0.4) * atmo * 0.7;
    vec2 mp = uv - (c + vec2(cos(uTime * 0.2), sin(uTime * 0.2) * 0.3) * 0.95);
    float md = length(mp) / 0.07;
    if (md < 1.0) {
        vec3 mn = vec3(mp / 0.07, sqrt(1.0 - md * md));
        col = vec3(0.4, 0.38, 0.4) * (0.1 + clamp(dot(mn, sunDir), 0.0, 1.0)) * (0.7 + 0.3 * vnoise(mp * 80.0));
    }
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Kaleido Mandala Machine", R"glsl(
void main() {
    vec2 uv = centered();
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    float seg = 12.0;
    a = mod(a + uTime * 0.05, 6.28318 / seg);
    a = abs(a - 3.14159 / seg);
    vec2 p = vec2(cos(a), sin(a)) * r;
    p *= 1.0 + 0.1 * uKick;
    vec2 q = p * 3.0;
    q += vec2(uTime * 0.2, -uTime * 0.13);
    vec2 w = vec2(fbm(q), fbm(q + 4.3));
    float f = fbm(q + w * 2.0 + uTime * 0.1);
    float bands = sin(f * 18.0 + r * 6.0 - uTime * 2.0);
    float edge = ss(0.15, 0.0, abs(bands));
    float petals = pow(0.5 + 0.5 * cos(r * 20.0 - uTime * 3.0 + f * 4.0), 6.0);
    vec3 col = pal(f + r * 0.4 + uTime * 0.03) * (0.15 + edge * 1.2);
    col += pal(f * 2.0 + 0.5) * petals * 0.5 * ss(1.2, 0.2, r);
    col += vec3(1.0) * pow(edge, 4.0) * 0.4;
    col *= ss(1.5, 0.3, r) * (0.8 + uKick * 0.5);
    col += pal(0.1) * exp(-r * 10.0) * 0.8;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", false});

    clips.push_back({"Moire Pulse", R"glsl(
void main() {
    vec2 uv = centered();
    float t = uTime;
    vec2 c1 = vec2(sin(t * 0.31), cos(t * 0.27)) * 0.5;
    vec2 c2 = vec2(sin(t * 0.23 + 2.0), cos(t * 0.37 + 1.0)) * 0.5;
    vec2 c3 = vec2(sin(t * 0.17 + 4.0), cos(t * 0.21 + 3.0)) * 0.4;
    float k = 40.0 + 10.0 * uKick;
    float w1 = sin(length(uv - c1) * k - t * 4.0);
    float w2 = sin(length(uv - c2) * k - t * 4.5);
    float w3 = sin(length(uv - c3) * k * 0.7 + t * 3.0);
    float m = w1 * w2;
    float lines = ss(0.6, 0.95, m);
    float lines2 = ss(0.7, 1.0, w2 * w3);
    vec3 col = pal(length(uv) * 0.4 + t * 0.05) * lines * 1.2;
    col += pal(0.5 + length(uv - c3) * 0.3) * lines2 * 0.8;
    col += pal(0.2) * pow(max(w1 * w2 * w3, 0.0), 6.0) * 1.5;
    col *= ss(1.6, 0.2, length(uv));
    fragColor = vec4(col / (1.0 + col * 0.35), 1.0);
}
)glsl", false});

    clips.push_back({"Torus Knot Flow 3D", R"glsl(
vec3 knotPoint(float a) {
    float p = 2.0;
    float q = 3.0;
    float r = 0.7 + 0.25 * cos(q * a);
    return vec3(r * cos(p * a), 0.25 * sin(q * a), r * sin(p * a));
}

float field(vec3 p, out float along) {
    float best = 1e9;
    along = 0.0;
    for (int i = 0; i < 90; ++i) {
        float a = float(i) / 90.0 * 6.28318;
        vec3 k = knotPoint(a);
        float d = dot(p - k, p - k);
        if (d < best) {
            best = d;
            along = a;
        }
    }
    float a0 = along;
    for (int j = 0; j < 3; ++j) {
        vec3 k = knotPoint(a0);
        vec3 tng = normalize(knotPoint(a0 + 0.01) - k);
        a0 += dot(p - k, tng) * 0.6;
    }
    along = a0;
    return length(p - knotPoint(a0)) - 0.12;
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 1.0, -2.0);
    ro.xz *= rot(uTime * 0.12);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.7 + rt * uv.x + up * uv.y);
    float tB = -dot(ro, rd);
    float closest = length(ro + rd * tB);
    vec3 col = pal(0.75) * 0.03;
    if (closest < 1.3) {
        float d = max(tB - 1.6, 0.0);
        float along = 0.0;
        bool hit = false;
        for (int i = 0; i < 40; ++i) {
            float s = field(ro + rd * d, along);
            if (s < 0.002) {
                hit = true;
                break;
            }
            d += s * 0.9;
            if (d > tB + 1.6) {
                break;
            }
        }
        if (hit) {
            vec3 q = ro + rd * d;
            vec3 n = normalize(q - knotPoint(along));
            vec3 l = normalize(vec3(0.4, 0.8, -0.4));
            float dif = clamp(dot(n, l), 0.0, 1.0);
            float sp = pow(clamp(dot(reflect(rd, n), l), 0.0, 1.0), 50.0);
            float flow = pow(0.5 + 0.5 * sin(along * 12.0 - uTime * 4.0), 8.0);
            vec3 c = pal(along / 6.28318 + uTime * 0.05);
            col = c * (0.1 + dif * 0.6) + sp * 1.2 + c * flow * (1.5 + uKick * 2.0) + c * pow(1.0 - abs(dot(n, rd)), 3.0);
        }
    }
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Pyramid Laser Temple 3D", R"glsl(
float pyramid(vec3 p, float h) {
    float m2 = h * h + 0.25;
    p.xz = abs(p.xz);
    p.xz = (p.z > p.x) ? p.zx : p.xz;
    p.xz -= 0.5;
    vec3 q = vec3(p.z, h * p.y - 0.5 * p.x, h * p.x + 0.5 * p.y);
    float s = max(-q.x, 0.0);
    float t = clamp((q.y - 0.5 * p.z) / (m2 + 0.25), 0.0, 1.0);
    float a = m2 * (q.x + s) * (q.x + s) + q.y * q.y;
    float b = m2 * (q.x + 0.5 * t) * (q.x + 0.5 * t) + (q.y - m2 * t) * (q.y - m2 * t);
    float d2 = min(q.y, -q.x * m2 - q.y * 0.5) > 0.0 ? 0.0 : min(a, b);
    return sqrt((d2 + q.z * q.z) / m2) * sign(max(q.z, -p.y));
}

void main() {
    vec2 uv = centered();
    vec3 ro = vec3(0.0, 0.6, -3.2);
    ro.xz *= rot(uTime * 0.08);
    vec3 ta = vec3(0.0, 0.5, 0.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * uv.x + up * uv.y);
    float d = 0.0;
    bool hit = false;
    for (int i = 0; i < 80; ++i) {
        vec3 q = ro + rd * d;
        float s = min(pyramid(q * 0.6, 1.0) / 0.6, q.y + 0.0);
        if (s < 0.002) {
            hit = true;
            break;
        }
        d += s * 0.8;
        if (d > 15.0) {
            break;
        }
    }
    vec3 apex = vec3(0.0, 1.0 / 0.6, 0.0);
    vec3 col = vec3(0.005, 0.004, 0.012);
    if (hit) {
        vec3 q = ro + rd * d;
        if (q.y < 0.01) {
            float glowFloor = exp(-length(q.xz) * 0.8) * 0.3;
            vec2 gp = q.xz * 1.5;
            vec2 gd = 0.5 - abs(fract(gp) - 0.5);
            float line = 1.0 - ss(0.0, 0.03, min(gd.x, gd.y));
            col = pal(0.3) * (glowFloor + line * 0.08);
        } else {
            float tiers = ss(0.03, 0.0, abs(fract(q.y * 6.0) - 0.5) - 0.44);
            col = vec3(0.04, 0.035, 0.05) + pal(q.y * 0.2 + uTime * 0.05) * tiers * (0.6 + uKick * 1.5);
        }
        col *= exp(-d * 0.05);
    }
    float tMax = hit ? d : 15.0;
    for (int i = 0; i < 10; ++i) {
        float fi = float(i);
        float a = fi / 10.0 * 6.28318 + uTime * 0.4;
        float tilt = 0.25 + 0.2 * sin(uTime * 0.7 + fi);
        vec3 bd = normalize(vec3(cos(a), tilt, sin(a)));
        vec3 w = ro - apex;
        float b = dot(rd, bd);
        float dd = dot(rd, w);
        float e = dot(bd, w);
        float den = 1.0 - b * b;
        float s = (b * e - dd) / max(den, 1e-4);
        float u = (e - b * dd) / max(den, 1e-4);
        if (s > 0.0 && s < tMax && u > 0.0) {
            vec3 pa = ro + rd * s;
            vec3 pb = apex + bd * u;
            float dist = length(pa - pb);
            col += pal(fi * 0.1 + 0.5) * 0.003 / (dist * dist + 0.0006) * 0.06 * exp(-u * 0.1);
        }
    }
    col += pal(0.1) * 0.02 / (length(uv - vec2(0.0, 0.28)) + 0.05) * (0.3 + uKick);
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});

    clips.push_back({"Nebula Flight", R"glsl(
float density(vec3 p) {
    vec3 q = p * 0.7;
    float n = fbm(q.xy + q.z * 0.6) * 0.6 + fbm(q.yz * 1.7 + 3.0) * 0.4;
    return clamp(n * 1.6 - 0.55, 0.0, 1.0);
}

void main() {
    vec2 uv = centered();
    float t = uTime * 0.6;
    vec3 ro = vec3(0.0, 0.0, t);
    vec3 rd = normalize(vec3(uv, 1.0));
    rd.xy *= rot(uTime * 0.03);
    vec3 col = vec3(0.0);
    float trans = 1.0;
    for (int i = 0; i < 40; ++i) {
        float s = 0.1 + float(i) * 0.12;
        vec3 p = ro + rd * s;
        float den = density(p);
        if (den > 0.001) {
            float light = clamp(den - density(p + vec3(0.2, 0.3, 0.0)), 0.0, 1.0);
            vec3 c = mix(pal(p.z * 0.04 + den * 0.5), vec3(1.0, 0.9, 0.8), light * 0.6);
            float a = den * 0.18;
            col += trans * a * c * (0.6 + light * 2.5);
            trans *= 1.0 - a;
            if (trans < 0.02) {
                break;
            }
        }
    }
    vec2 sc = floor(uv * 120.0);
    col += trans * vec3(step(0.992, hash21(sc + floor(t)))) * 0.8;
    float starFlash = 0.0;
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        vec2 sp = (h22(vec2(fi, floor(uBeat))) - 0.5) * 2.0;
        starFlash += 0.002 / (dot(uv - sp, uv - sp) + 0.001) * uKick;
    }
    col += pal(0.3) * starFlash;
    fragColor = vec4(col / (1.0 + col * 0.4), 1.0);
}
)glsl", true});
}

}
