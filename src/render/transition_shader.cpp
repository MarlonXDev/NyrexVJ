#include "render/transition_shader.hpp"

namespace nvj {

namespace {

const char* kTransitionBody = R"glsl(
uniform sampler2D uA;
uniform sampler2D uB;
uniform float uP;
uniform int uType;
uniform float uAspect;
uniform float uTime;
uniform float uOpaque;
const float PI = 3.14159265;

float h21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vn(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2(1.0, 0.0)), f.x), mix(h21(i + vec2(0.0, 1.0)), h21(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        s += vn(p) * a;
        p = p * 2.03 + 11.7;
        a *= 0.5;
    }
    return s / 0.9375;
}

mat2 rot(float a) {
    float c = cos(a);
    float s = sin(a);
    return mat2(c, -s, s, c);
}

vec2 mrep(vec2 q) {
    return 1.0 - abs(mod(q, 2.0) - 1.0);
}

float reveal(float x, float p, float w) {
    float thr = p * (1.0 + 2.0 * w) - w;
    return smoothstep(x - w, x + w, thr);
}

vec4 colA(vec2 uv) {
    return texture(uA, clamp(uv, 0.0, 1.0));
}

vec4 colB(vec2 uv) {
    return texture(uB, clamp(uv, 0.0, 1.0));
}

vec4 colAm(vec2 uv) {
    return texture(uA, mrep(uv));
}

vec4 colBm(vec2 uv) {
    return texture(uB, mrep(uv));
}

vec4 parted(vec4 red, vec4 green, vec4 blue) {
    return vec4(red.r, green.g, blue.b, max(red.a, max(green.a, blue.a)));
}

void main() {
    vec2 uv = vUv;
    float t = clamp(uP, 0.0, 1.0);
    float p = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    vec2 asp = vec2(uAspect, 1.0);
    vec4 c;
    if (uType == 1) {
        float n = fbm(uv * asp * 5.0 + vec2(0.0, uTime * 0.2));
        float m = reveal(n, p, 0.22);
        float edge = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m);
        c.rgb += vec3(1.0, 0.55, 0.18) * edge * edge * 0.55 * c.a;
    } else if (uType == 2) {
        float za = 1.0 + p * 1.6;
        float zb = mix(0.45, 1.0, p);
        vec2 q = uv - 0.5;
        vec4 a = colAm(q / za + 0.5);
        vec4 b = colBm(q * zb + 0.5);
        float m = smoothstep(0.15, 0.85, p);
        c = mix(a, b, m);
    } else if (uType == 3) {
        float x = dot(uv - 0.5, normalize(vec2(1.0, 0.45))) * 0.78 + 0.5;
        float m = reveal(x, p, 0.14);
        c = mix(colA(uv), colB(uv), m);
    } else if (uType == 4) {
        float r = length((uv - 0.5) * asp) / (0.5 * length(asp));
        float m = reveal(r, p, 0.16);
        float ring = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m);
        c.rgb += vec3(0.35, 0.55, 1.0) * ring * ring * 0.4 * c.a;
    } else if (uType == 5) {
        vec2 q = (uv - 0.5) * asp;
        float ang = 1.4;
        vec2 qa = rot(-p * ang) * q / (1.0 + p * 1.1);
        vec2 qb = rot((1.0 - p) * ang) * q * mix(0.55, 1.0, p);
        vec4 a = colAm(qa / asp + 0.5);
        vec4 b = colBm(qb / asp + 0.5);
        float m = smoothstep(0.2, 0.8, p);
        c = mix(a, b, m);
    } else if (uType == 6) {
        float edge = 1.0 - p;
        float soft = 0.02;
        float m = smoothstep(edge - soft, edge + soft, uv.x);
        vec4 a = colA(vec2(uv.x + p, uv.y));
        vec4 b = colB(vec2(uv.x - edge, uv.y));
        c = mix(a, b, m);
        c.rgb *= 1.0 - 0.35 * exp(-abs(uv.x - edge) * 14.0);
    } else if (uType == 7) {
        float k = sin(p * PI);
        float cells = mix(240.0, 14.0, k);
        vec2 g = vec2(cells * uAspect, cells);
        vec2 q = mix(uv, (floor(uv * g) + 0.5) / g, smoothstep(0.0, 0.15, k));
        c = mix(colA(q), colB(q), smoothstep(0.35, 0.65, p));
    } else if (uType == 8) {
        float k = sin(p * PI);
        float slot = floor(uTime * 20.0);
        float band = floor(uv.y * 28.0);
        float hit = step(1.0 - k * 0.9, h21(vec2(band, slot + 3.0)));
        float shift = (h21(vec2(band * 1.7, slot)) - 0.5) * 0.4 * k * hit;
        float d = 0.018 * k * (0.4 + hit);
        float useB = step(h21(vec2(band, 7.3)), p);
        vec2 q = uv + vec2(shift, 0.0);
        vec4 a = parted(colA(q + vec2(d, 0.0)), colA(q), colA(q - vec2(d, 0.0)));
        vec4 b = parted(colB(q + vec2(d, 0.0)), colB(q), colB(q - vec2(d, 0.0)));
        c = mix(a, b, useB);
    } else if (uType == 9) {
        float f = fract(uv.x * 12.0);
        float m = reveal(f, p, 0.04);
        float edge = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m);
        c.rgb *= 1.0 - 0.35 * edge;
    } else if (uType == 10) {
        vec2 d = (uv - 0.5) * asp;
        float r = length(d);
        float rr = r / (0.5 * length(asp));
        float m = reveal(rr, p, 0.25);
        float edge = 4.0 * m * (1.0 - m);
        vec2 dir = d / max(r, 0.001);
        vec2 q = uv + dir * sin(rr * 60.0 - p * 30.0) * 0.03 * edge / asp;
        c = mix(colAm(q), colBm(q), m);
    } else if (uType == 11) {
        float f = pow(sin(p * PI), 4.0);
        c = mix(colA(uv), colB(uv), smoothstep(0.42, 0.58, p));
        c.rgb = mix(c.rgb, vec3(1.0, 0.97, 0.9) * c.a, f);
    } else if (uType == 12) {
        float rad = sin(p * PI) * 0.04;
        vec4 a = vec4(0.0);
        vec4 b = vec4(0.0);
        for (int i = 0; i < 16; ++i) {
            float f = (float(i) + 0.5) / 16.0;
            float ang = float(i) * 2.39996;
            vec2 o = vec2(cos(ang), sin(ang)) * sqrt(f) * rad / asp;
            a += colAm(uv + o);
            b += colBm(uv + o);
        }
        c = mix(a, b, smoothstep(0.35, 0.65, p)) / 16.0;
    } else if (uType == 13) {
        float n = 10.0;
        vec2 g = uv * vec2(n * uAspect, n);
        vec2 id = floor(g);
        vec2 f = fract(g) - 0.5;
        float delay = (id.x / (n * uAspect) + id.y / n) * 0.24 + h21(id) * 0.18;
        float local = clamp((p - delay) / 0.3, 0.0, 1.0);
        float s = abs(local * 2.0 - 1.0);
        float visible = smoothstep(0.5 * s + 0.004, 0.5 * s - 0.004, abs(f.x));
        vec4 tile = local < 0.5 ? colA(uv) : colB(uv);
        c = tile * mix(1.0, visible, step(0.0001, local) * step(local, 0.9999));
    } else if (uType == 14) {
        float k = sin(p * PI);
        vec2 cell = floor(uv * asp * 160.0);
        vec2 jit = (vec2(h21(cell), h21(cell + 9.0)) - 0.5) * 0.05 * k;
        float rad = 0.035 * k;
        vec4 a = vec4(0.0);
        vec4 b = vec4(0.0);
        for (int i = 0; i < 16; ++i) {
            float f = (float(i) + 0.5) / 16.0;
            float ang = float(i) * 2.39996;
            vec2 o = vec2(cos(ang), sin(ang)) * sqrt(f) * rad / asp + jit;
            a += colAm(uv + o);
            b += colBm(uv + o);
        }
        float m = reveal(fbm(uv * asp * 3.0), p, 0.3);
        c = mix(a, b, m) / 16.0;
        c.rgb = mix(c.rgb, vec3(dot(c.rgb, vec3(0.299, 0.587, 0.114)) * 0.6 + 0.55 * c.a), k * 0.2) + vec3(0.1 * k * c.a);
    } else if (uType == 15) {
        float k = sin(p * PI);
        float d = 0.08 * k;
        float m = smoothstep(0.3, 0.7, p);
        vec4 a = parted(colA(uv + vec2(d, 0.0)), colA(uv + vec2(0.0, d * 0.5)), colA(uv - vec2(d, 0.0)));
        vec4 b = parted(colB(uv + vec2(d, 0.0)), colB(uv + vec2(0.0, d * 0.5)), colB(uv - vec2(d, 0.0)));
        c = mix(a, b, m);
    } else if (uType == 16) {
        c = p < 0.5 ? colA(uv) : colB(uv);
        c.rgb = mix(c.rgb, vec3(c.a), 1.0 - abs(p * 2.0 - 1.0));
    } else if (uType == 17) {
        float th = p * PI * 0.5;
        float cs = cos(th);
        float sn = sin(th);
        float span = cs + sn;
        float shrink = 1.0 + 0.3 * sin(2.0 * th);
        float X = (uv.x - 0.5) * span * shrink;
        float y = (uv.y - 0.5) * shrink + 0.5;
        float seam = 0.5 * cs - 0.5 * sn;
        if (abs(X) > 0.5 * span || y < 0.0 || y > 1.0) {
            c = vec4(0.0);
        } else if (X < seam) {
            c = colA(vec2((X + 0.5 * sn) / max(cs, 0.0001) + 0.5, y));
            c.rgb *= 0.45 + 0.55 * cs;
        } else {
            c = colB(vec2(0.5 - (0.5 * cs - X) / max(sn, 0.0001), y));
            c.rgb *= 0.45 + 0.55 * sn;
        }
    } else if (uType == 18) {
        float k = sin(p * PI);
        float slot = floor(uTime * 24.0);
        vec2 jit = (vec2(h21(vec2(slot, 1.3)), h21(vec2(slot, 7.1))) - 0.5) * 0.12 * k;
        float zoom = 1.0 + (h21(vec2(slot, 4.4)) - 0.3) * 0.25 * k;
        vec2 q = (uv - 0.5) / zoom + 0.5 + jit;
        float useB = step(h21(vec2(slot, 9.9)), smoothstep(0.1, 0.9, p));
        c = mix(colA(q), colB(q), useB);
        c.rgb *= 1.0 + 0.4 * k * step(0.8, h21(vec2(slot, 2.2)));
    } else if (uType == 19) {
        float e = p * p * (3.0 - 2.0 * p);
        float s = 1.0 - 0.3 * sin(p * PI);
        c = vec4(0.0);
        for (int i = 0; i < 2; ++i) {
            float cx = i == 0 ? 0.5 - e * 1.15 : 0.5 + (1.0 - e) * 1.15;
            float tilt = clamp((cx - 0.5) * 1.6, -0.7, 0.7);
            vec2 l = vec2((uv.x - cx) / s + 0.5, uv.y);
            float ys = 1.0 + tilt * (l.x - 0.5);
            l.y = (l.y - 0.5) * ys + 0.5;
            if (l.x >= 0.0 && l.x <= 1.0 && l.y >= 0.0 && l.y <= 1.0) {
                vec4 card = i == 0 ? colA(l) : colB(l);
                card.rgb *= 1.0 - abs(tilt) * 0.5;
                c = card + c * (1.0 - card.a);
            }
        }
    } else {
        c = mix(colA(uv), colB(uv), p);
    }
    fragColor = uOpaque > 0.5 ? vec4(c.rgb, 1.0) : clamp(c, 0.0, 1.0);
}
)glsl";

const char* kWipeBody = R"glsl(
uniform sampler2D uA;
uniform sampler2D uB;
uniform sampler2D uVideo;
uniform int uKind;
uniform float uP;
uniform float uShare;
uniform float uEdge;
uniform float uInvert;
uniform float uBlackClear;
uniform float uOpaque;

void main() {
    vec4 a = texture(uA, vUv);
    vec4 b = texture(uB, vUv);
    vec4 v = texture(uVideo, vUv);
    vec4 c;
    if (uKind == 0) {
        float cover = uBlackClear > 0.5 ? max(v.r, max(v.g, v.b)) : v.a;
        c = mix(a, b, uShare) * (1.0 - clamp(cover, 0.0, 1.0)) + vec4(v.rgb, cover);
    } else {
        float light = clamp(dot(v.rgb, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
        light = uInvert > 0.5 ? 1.0 - light : light;
        float m = light;
        if (uKind == 1) {
            float order = 1.0 - light;
            float edge = max(uEdge, 0.002);
            m = smoothstep(order - edge, order + edge, uP * (1.0 + 2.0 * edge) - edge);
        }
        m = uP <= 0.0 ? 0.0 : (uP >= 1.0 ? 1.0 : m);
        c = mix(a, b, m);
    }
    fragColor = uOpaque > 0.5 ? vec4(c.rgb, 1.0) : clamp(c, 0.0, 1.0);
}
)glsl";

const char* kSampleBody = R"glsl(
uniform float uSecond;

float inside(float distance, float soft) {
    return 1.0 - smoothstep(0.0, soft, distance);
}

float box(vec2 p, vec2 size) {
    vec2 d = abs(p) - size;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

void main() {
    vec2 p = (vUv - 0.5) * vec2(16.0 / 9.0, 1.0);
    vec3 c;
    if (uSecond < 0.5) {
        c = mix(vec3(0.05, 0.10, 0.22), vec3(0.10, 0.34, 0.55), vUv.y);
        float bars = inside(abs(fract((p.x + p.y) * 5.0) - 0.5) - 0.23, 0.02);
        c = mix(c, c * 1.35, bars);
        float ring = inside(abs(length(p) - 0.27) - 0.035, 0.008);
        c = mix(c, vec3(0.82, 0.92, 1.0), ring);
        c = mix(c, vec3(0.45, 0.78, 0.98), inside(length(p) - 0.12, 0.008));
    } else {
        c = mix(vec3(0.36, 0.10, 0.06), vec3(0.88, 0.47, 0.13), vUv.y);
        vec2 cell = fract(p * 6.0) - 0.5;
        c = mix(c, c * 0.72, inside(length(cell) - 0.2, 0.02));
        float r = 0.7853982;
        vec2 q = mat2(cos(r), -sin(r), sin(r), cos(r)) * p;
        float frame = inside(abs(box(q, vec2(0.22))) - 0.03, 0.008);
        c = mix(c, vec3(1.0, 0.95, 0.84), frame);
        c = mix(c, vec3(1.0, 0.80, 0.35), inside(box(q, vec2(0.09)), 0.008));
    }
    fragColor = vec4(c, 1.0);
}
)glsl";

}

const char* transitionBody() {
    return kTransitionBody;
}

const char* wipeBody() {
    return kWipeBody;
}

const char* samplePictureBody() {
    return kSampleBody;
}

}
