#include "render/clip_library_extra.hpp"

namespace nvj {

void appendFootageClips(std::vector<ClipDef>& clips) {
    clips.push_back({"Reactor Core 3D", R"glsl(
float ringField(vec3 p, float t) {
    float r = length(p.xz);
    float core = r - 0.32 - 0.03 * sin(p.y * 9.0 - t * 6.0);
    float rings = 1e9;
    for (int i = 0; i < 4; ++i) {
        float fi = float(i);
        float y = -0.9 + fi * 0.6;
        vec3 q = p - vec3(0.0, y, 0.0);
        q.xz *= rot(t * (0.6 + fi * 0.25) * (mod(fi, 2.0) * 2.0 - 1.0));
        vec2 tor = vec2(length(q.xz) - 0.62 - fi * 0.05, q.y);
        float ring = length(tor) - 0.045;
        float teeth = sdBox(vec3(abs(fract(atan(q.z, q.x) * 1.909) - 0.5) * 0.2, q.y, length(q.xz) - 0.62 - fi * 0.05), vec3(0.03, 0.07, 0.07));
        rings = min(rings, min(ring, teeth));
    }
    float pipes = 1e9;
    for (int i = 0; i < 6; ++i) {
        float a = float(i) * 1.0472 + 0.5;
        vec2 c = vec2(cos(a), sin(a)) * 1.05;
        pipes = min(pipes, length(p.xz - c) - 0.07);
    }
    return min(min(core, rings), pipes);
}

void main() {
    vec2 p = centered();
    float t = uTime * 0.7 + uBeat * 0.15;
    vec3 ro = vec3(0.0, 0.25 + 0.2 * sin(uTime * 0.2), -2.6);
    ro.xz *= rot(uTime * 0.15);
    vec3 ta = vec3(0.0);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * p.x + up * p.y);
    float d = 0.0;
    float glow = 0.0;
    float hit = 0.0;
    for (int i = 0; i < 72; ++i) {
        vec3 q = ro + rd * d;
        float s = ringField(q, t);
        float core = length(q.xz) - 0.32;
        glow += 0.012 / (0.02 + core * core * 6.0);
        if (s < 0.002) {
            hit = 1.0;
            break;
        }
        d += s * 0.9;
        if (d > 7.0) {
            break;
        }
    }
    vec3 orange = vec3(1.0, 0.42, 0.08);
    vec3 blue = vec3(0.12, 0.45, 1.0);
    vec3 col = vec3(0.01, 0.015, 0.03) + blue * 0.05 * (1.0 - p.y);
    if (hit > 0.5) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(ringField(q + e.xyy, t) - ringField(q - e.xyy, t), ringField(q + e.yxy, t) - ringField(q - e.yxy, t), ringField(q + e.yyx, t) - ringField(q - e.yyx, t)));
        float coreLight = 1.0 / (1.0 + 4.0 * dot(q.xz, q.xz));
        float diff = max(dot(n, normalize(-q * vec3(1.0, 0.2, 1.0))), 0.0);
        float rim = pow(1.0 - max(dot(n, -rd), 0.0), 3.0);
        col = vec3(0.04) + orange * diff * coreLight * 1.6 + blue * rim * 0.9;
        float stripes = ss(0.45, 0.5, abs(fract(q.y * 12.0 - t * 2.0) - 0.5));
        col += orange * stripes * step(length(q.xz), 0.4) * (0.6 + uKick);
    }
    col += mix(orange, vec3(1.0, 0.85, 0.5), 0.3) * glow * 0.06 * (0.7 + uAudio.x * 1.2 + uKick * 0.8);
    col = col / (1.0 + col * 0.35);
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Reactor Monitors", R"glsl(
void main() {
    vec2 uv = vUv;
    vec2 grid = vec2(6.0, 4.0);
    vec2 cell = floor(uv * grid);
    vec2 f = fract(uv * grid);
    float id = hash21(cell);
    float frame = ss(0.0, 0.03, f.x) * ss(1.0, 0.97, f.x) * ss(0.0, 0.04, f.y) * ss(1.0, 0.96, f.y);
    vec3 orange = vec3(1.0, 0.5, 0.12);
    vec3 cyan = vec3(0.15, 0.8, 1.0);
    vec3 tint = id > 0.55 ? orange : cyan;
    float kind = floor(id * 4.0);
    float content = 0.0;
    if (kind < 1.0) {
        float x = f.x * 2.0 - 1.0;
        float y = 0.5 + 0.35 * sin(x * 9.0 + uTime * (2.0 + id * 3.0)) * (0.3 + spec(id) * 2.0);
        content = ss(0.025, 0.0, abs(f.y - y));
    } else if (kind < 2.0) {
        float bars = 12.0;
        float b = floor(f.x * bars);
        float h = 0.1 + 0.85 * spec((b + 0.5) / bars);
        content = step(f.y, h) * ss(0.0, 0.1, fract(f.x * bars)) * ss(1.0, 0.85, fract(f.x * bars));
    } else if (kind < 3.0) {
        vec2 c = f - 0.5;
        float a = atan(c.y, c.x);
        float r = length(c);
        float sweep = fract(a / 6.2831 - uTime * (0.3 + id));
        content = ss(0.42, 0.4, r) * (ss(0.1, 0.0, sweep) + 0.25 * ss(0.012, 0.0, abs(fract(r * 6.0) - 0.5) * 0.15));
        content += step(hash21(floor(c * 14.0) + floor(uTime * 2.0)), 0.04) * ss(0.4, 0.3, r);
    } else {
        float rows = 10.0;
        float row = floor(f.y * rows);
        float len = hash21(vec2(row, floor(uTime * 1.5 + id * 10.0)));
        content = step(f.x, len) * step(0.3, fract(f.y * rows)) * step(fract(f.x * 30.0), 0.7) * 0.8;
    }
    float alarm = step(0.93, hash21(cell + floor(uBeat))) * (0.5 + 0.5 * sin(uTime * 20.0));
    vec3 col = tint * content * frame;
    col += tint * 0.06 * frame;
    col = mix(col, vec3(1.0, 0.15, 0.05) * frame, alarm * 0.5);
    col *= 0.85 + 0.15 * sin(uv.y * uRes.y * 1.5);
    col += (1.0 - frame) * vec3(0.03, 0.035, 0.04);
    col *= 0.8 + uKick * 0.4;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Riot Glitch", R"glsl(
void main() {
    vec2 uv = vUv;
    float beat = floor(uBeat * 2.0);
    float burst = exp(-fract(uBeat) * 5.0) * (0.4 + uKick);
    float row = floor(uv.y * (8.0 + 24.0 * hash21(vec2(beat, 3.0))));
    float shift = (hash21(vec2(row, beat)) - 0.5) * 0.4 * burst;
    vec2 q = uv + vec2(shift, 0.0);
    vec2 block = floor(q * vec2(16.0, 9.0));
    float h = hash21(block + beat * 7.0);
    float stripes = step(0.5, fract(q.x * 40.0 + q.y * 3.0 + uTime * 2.0));
    float shapes = step(0.6, fbm(q * 6.0 + vec2(beat * 1.3, uTime * 0.3)));
    vec3 red = vec3(1.0, 0.08, 0.2);
    vec3 cyan = vec3(0.0, 0.95, 1.0);
    vec3 yellow = vec3(1.0, 0.9, 0.1);
    vec3 base = h > 0.66 ? red : (h > 0.33 ? cyan : yellow);
    vec3 col = base * shapes;
    col = mix(col, vec3(1.0) - col, step(0.92, h) * burst);
    col += base * stripes * step(0.85, hash21(block + 11.0)) * 0.6;
    float sep = 0.01 + burst * 0.03;
    float rC = step(0.6, fbm((q + vec2(sep, 0.0)) * 6.0 + vec2(beat * 1.3, uTime * 0.3)));
    float bC = step(0.6, fbm((q - vec2(sep, 0.0)) * 6.0 + vec2(beat * 1.3, uTime * 0.3)));
    col += vec3(rC, 0.0, bC) * 0.35;
    float scan = step(0.97, fract(uv.y * 3.0 - uTime * 1.7));
    col += scan * 0.25;
    col *= 0.9 + 0.1 * hash21(uv * uRes + uTime);
    col *= step(0.04, hash21(vec2(beat, 9.0))) + 0.3;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Brick Voxel Wall 3D", R"glsl(
float brickHeight(vec2 cell) {
    float wave = sin(cell.x * 0.45 + uTime * 1.3) * cos(cell.y * 0.37 - uTime * 0.9);
    float hit = exp(-fract(uBeat) * 4.0) * step(0.7, hash21(cell + floor(uBeat)));
    return 0.12 + 0.12 * wave + 0.25 * hit + 0.18 * spec(fract(cell.x * 0.071)) * uAudio.w;
}

void main() {
    vec2 p = centered();
    vec3 ro = vec3(0.6 * sin(uTime * 0.17), 0.3 * cos(uTime * 0.13), -3.2);
    vec3 rd = normalize(vec3(p, 1.7));
    rd.xz *= rot(0.18 * sin(uTime * 0.21));
    vec3 col = vec3(0.01, 0.01, 0.015);
    float travelled = 0.0;
    travelled = max(0.0, (-0.8 - ro.z) / rd.z);
    for (int i = 0; i < 64; ++i) {
        vec3 q = ro + rd * travelled;
        vec2 size = vec2(0.42, 0.2);
        vec2 off = vec2(mod(floor(q.y / size.y), 2.0) * 0.5 * size.x, 0.0);
        vec2 cell = floor((q.xy + off) / size);
        vec2 local = (q.xy + off) - (cell + 0.5) * size;
        float h = brickHeight(cell);
        float box = sdBox(vec3(local, q.z + h * 0.5), vec3(size * 0.46, h * 0.5 + 0.02));
        float wall = -q.z;
        float s = min(box, wall);
        if (s < 0.002) {
            float id = hash21(cell);
            vec3 brick = mix(vec3(0.85, 0.32, 0.18), vec3(0.95, 0.55, 0.3), id);
            brick = mix(brick, pal(id + uTime * 0.05), 0.35);
            float front = step(q.z, -h + 0.01);
            float light = 0.35 + 0.65 * front;
            float sweep = exp(-abs(q.x - 2.5 * sin(uTime * 0.6)) * 3.0);
            col = brick * light * (0.25 + sweep * 0.9 + uKick * 0.3);
            col += vec3(0.4, 0.8, 1.0) * sweep * front * h;
            if (wall < box) {
                col = vec3(0.02, 0.02, 0.03) + vec3(1.0, 0.5, 0.2) * sweep * 0.08;
            }
            break;
        }
        travelled += clamp(s, 0.004, 0.08);
        if (travelled > 8.0) {
            break;
        }
    }
    col *= 1.0 - 0.25 * dot(p, p);
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Brick Light Scan", R"glsl(
void main() {
    vec2 uv = centered() * 3.0;
    vec2 size = vec2(1.0, 0.45);
    float rowId = floor(uv.y / size.y);
    vec2 q = uv + vec2(mod(rowId, 2.0) * 0.5, 0.0);
    vec2 cell = floor(q / size);
    vec2 f = fract(q / size);
    float mortar = ss(0.0, 0.05, f.x) * ss(1.0, 0.95, f.x) * ss(0.0, 0.1, f.y) * ss(1.0, 0.9, f.y);
    float id = hash21(cell);
    float scanA = exp(-abs(uv.x - 4.0 * sin(uTime * 0.7)) * 1.5);
    float scanB = exp(-abs(uv.y - 2.0 * cos(uTime * 0.53)) * 2.0);
    float pop = step(0.88, hash21(cell + floor(uBeat * 2.0))) * exp(-fract(uBeat * 2.0) * 3.0);
    vec3 warm = vec3(1.0, 0.45, 0.15);
    vec3 cold = vec3(0.2, 0.55, 1.0);
    vec3 brick = mix(vec3(0.12, 0.05, 0.04), vec3(0.3, 0.12, 0.08), id);
    vec3 col = brick * (0.3 + 0.7 * (scanA + scanB));
    col += warm * scanA * 0.5 + cold * scanB * 0.5;
    col += pal(id) * pop * 1.5;
    col *= mortar;
    col += (1.0 - mortar) * (warm * scanA + cold * scanB) * 0.15;
    fragColor = vec4(col * (0.8 + uAudio.w * 0.6), 1.0);
}
)glsl", false});

    clips.push_back({"Neon Square Tunnel 3D", R"glsl(
void main() {
    vec2 p = centered();
    p *= rot(0.25 * sin(uTime * 0.3) + 0.15 * sin(uBeat * 0.25));
    float speed = uTime * 1.6 + uBeat * 0.25;
    vec3 col = vec3(0.0);
    for (int i = 0; i < 18; ++i) {
        float fi = float(i);
        float z = fract(-speed * 0.12 + fi / 18.0);
        float scale = mix(0.04, 3.0, z * z);
        vec2 q = p / scale;
        q *= rot(fi * 0.12 + uTime * 0.1);
        float frame = abs(max(abs(q.x), abs(q.y)) - 1.0);
        float line = 0.012 / (frame * scale + 0.004);
        float hue = fi / 18.0 + floor(speed * 0.12) * 0.137;
        vec3 neon = 0.5 + 0.5 * cos(6.2831 * (hue + vec3(0.0, 0.33, 0.67)));
        neon = mix(neon, vec3(1.0, 0.1, 0.8), 0.25);
        float fade = ss(0.0, 0.25, z) * ss(1.0, 0.8, z);
        col += neon * line * fade * (0.5 + uKick * 0.7 * step(mod(fi, 3.0), 0.5));
    }
    col += vec3(0.2, 0.0, 0.35) * exp(-length(p) * 3.0) * (0.5 + uAudio.x);
    col = 1.0 - exp(-col * 0.9);
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Neon Glyphs", R"glsl(
float glyph(vec2 f, float id) {
    vec2 g = floor(f * vec2(3.0, 5.0));
    float on = step(0.45, hash21(g + id * 13.0));
    vec2 c = fract(f * vec2(3.0, 5.0));
    float seg = ss(0.25, 0.2, abs(c.x - 0.5)) + ss(0.25, 0.2, abs(c.y - 0.5));
    return on * clamp(seg, 0.0, 1.0);
}

void main() {
    vec2 uv = vUv * vec2(12.0, 5.0);
    uv.y += uTime * 0.1;
    vec2 cell = floor(uv);
    vec2 f = fract(uv);
    float id = hash21(cell + floor(uTime * 0.25));
    vec2 inner = (f - 0.15) / 0.7;
    float g = 0.0;
    if (inner.x > 0.0 && inner.x < 1.0 && inner.y > 0.0 && inner.y < 1.0) {
        g = glyph(inner, id);
    }
    float flicker = step(0.08, hash21(cell + floor(uTime * 12.0))) * (0.7 + 0.3 * sin(uTime * 50.0 + id * 10.0));
    float lit = step(0.35, hash21(cell + 4.0));
    vec3 neon = id > 0.66 ? vec3(1.0, 0.15, 0.6) : (id > 0.33 ? vec3(0.1, 0.9, 1.0) : vec3(0.7, 1.0, 0.2));
    float beatPop = exp(-fract(uBeat) * 6.0) * step(0.8, hash21(cell + floor(uBeat)));
    vec3 col = neon * g * lit * flicker * (1.0 + beatPop * 2.0);
    vec2 d = f - 0.5;
    col += neon * lit * 0.04 / (0.05 + dot(d, d)) * 0.08;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Primal Cave 3D", R"glsl(
float caveMap(vec3 p) {
    float tube = 1.6 - length(p.xy + vec2(0.35 * sin(p.z * 0.35), 0.25 * cos(p.z * 0.28)));
    float rock = fbm(p.xz * 0.9 + p.y * 0.4) * 0.6 + vnoise(p.yz * 2.3) * 0.25;
    return tube - rock;
}

void main() {
    vec2 p = centered();
    float z = uTime * 1.2;
    vec3 ro = vec3(-0.35 * sin(z * 0.35), -0.25 * cos(z * 0.28), z);
    vec3 ahead = vec3(-0.35 * sin((z + 1.0) * 0.35), -0.25 * cos((z + 1.0) * 0.28), z + 1.0);
    vec3 fw = normalize(ahead - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.3 + rt * p.x + up * p.y);
    float d = 0.0;
    float hit = 0.0;
    for (int i = 0; i < 70; ++i) {
        float s = caveMap(ro + rd * d);
        if (s < 0.003) {
            hit = 1.0;
            break;
        }
        d += s * 0.7;
        if (d > 14.0) {
            break;
        }
    }
    vec3 fog = vec3(0.02, 0.06, 0.05);
    vec3 col = fog;
    if (hit > 0.5) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.01, 0.0);
        vec3 n = normalize(vec3(caveMap(q + e.xyy) - caveMap(q - e.xyy), caveMap(q + e.yxy) - caveMap(q - e.yxy), caveMap(q + e.yyx) - caveMap(q - e.yyx)));
        vec3 torch = normalize(ro + vec3(0.2, 0.3, 0.5) - q);
        float diff = max(dot(n, torch), 0.0);
        float moss = ss(0.2, 0.6, n.y);
        vec3 rockCol = mix(vec3(0.25, 0.2, 0.16), vec3(0.1, 0.45, 0.25), moss);
        float crystals = step(0.86, vnoise(q.xz * 6.0 + q.y)) * (0.6 + uKick);
        col = rockCol * diff * 1.4 + vec3(0.2, 0.9, 1.0) * crystals;
        col = mix(col, fog, 1.0 - exp(-d * 0.16));
    }
    col += vec3(0.4, 1.0, 0.8) * 0.03 * (uAudio.x + 0.3) / (0.2 + dot(p, p));
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Primal Skies", R"glsl(
void main() {
    vec2 uv = vUv;
    vec2 p = centered();
    float horizon = -0.15;
    vec3 sky = mix(vec3(1.0, 0.55, 0.25), vec3(0.15, 0.25, 0.6), ss(horizon, 0.9, p.y));
    sky = mix(sky, vec3(0.04, 0.05, 0.15), ss(0.5, 1.2, p.y));
    vec2 sun = vec2(0.35 * sin(uTime * 0.05), 0.05);
    float sd = length(p - sun);
    sky += vec3(1.0, 0.7, 0.35) * (exp(-sd * 9.0) * 1.2 + exp(-sd * 2.5) * 0.25) * (0.9 + uAudio.x * 0.5);
    float rays = pow(max(0.0, sin(atan(p.y - sun.y, p.x - sun.x) * 18.0 + uTime * 0.2)), 8.0) * exp(-sd * 1.5);
    sky += vec3(1.0, 0.8, 0.5) * rays * 0.12;
    vec2 cq = vec2(p.x * 1.2 + uTime * 0.03, (p.y - horizon) * 3.0);
    float clouds = fbm(cq * 2.0 + vec2(uTime * 0.05, 0.0)) * ss(horizon, horizon + 0.6, p.y);
    clouds = ss(0.45, 0.85, clouds);
    vec3 cloudCol = mix(vec3(0.3, 0.2, 0.3), vec3(1.0, 0.75, 0.6), exp(-sd * 1.6));
    vec3 col = mix(sky, cloudCol, clouds * 0.85);
    float ridge = horizon + 0.12 * fbm(vec2(p.x * 2.0 + uTime * 0.01, 1.0)) + 0.05 * sin(p.x * 7.0);
    float mountains = step(p.y, ridge);
    col = mix(col, vec3(0.03, 0.03, 0.06) + vec3(0.25, 0.1, 0.05) * exp(-(ridge - p.y) * 8.0), mountains);
    float birds = 0.0;
    for (int i = 0; i < 5; ++i) {
        float fi = float(i);
        vec2 b = vec2(fract(uTime * 0.03 + fi * 0.23) * 3.0 - 1.5, 0.3 + 0.1 * sin(fi * 2.0 + uTime * 0.4));
        vec2 d = p - b;
        float wing = abs(d.y - 0.02 * sin(uTime * 8.0 + fi) * abs(d.x) * 20.0 - abs(d.x) * 0.4);
        birds += ss(0.006, 0.0, wing) * step(abs(d.x), 0.03);
    }
    col = mix(col, vec3(0.02), clamp(birds, 0.0, 1.0));
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Sci-Fi Hangar 3D", R"glsl(
float hangar(vec3 p) {
    vec3 q = p;
    q.z = mod(q.z, 2.0) - 1.0;
    float shell = -(length(vec2(q.x * 0.8, q.y)) - 1.6);
    float rib = sdBox(q, vec3(2.0, 2.0, 0.08));
    rib = max(rib, -(length(vec2(q.x * 0.8, q.y)) - 1.35));
    float floorPlane = p.y + 0.9;
    float panels = sdBox(vec3(abs(q.x) - 1.05, q.y - 0.2, q.z), vec3(0.05, 0.4, 0.6));
    return min(min(min(shell, rib), floorPlane), panels);
}

void main() {
    vec2 p = centered();
    float z = uTime * 2.0;
    vec3 ro = vec3(0.15 * sin(uTime * 0.4), -0.2, z);
    vec3 rd = normalize(vec3(p, 1.4));
    rd.xy *= rot(0.05 * sin(uTime * 0.3));
    float d = 0.0;
    float hit = 0.0;
    for (int i = 0; i < 80; ++i) {
        float s = hangar(ro + rd * d);
        if (s < 0.002) {
            hit = 1.0;
            break;
        }
        d += s;
        if (d > 20.0) {
            break;
        }
    }
    vec3 col = vec3(0.0);
    if (hit > 0.5) {
        vec3 q = ro + rd * d;
        vec2 e = vec2(0.002, 0.0);
        vec3 n = normalize(vec3(hangar(q + e.xyy) - hangar(q - e.xyy), hangar(q + e.yxy) - hangar(q - e.yxy), hangar(q + e.yyx) - hangar(q - e.yyx)));
        float section = floor(q.z / 2.0);
        float lightBand = ss(0.06, 0.0, abs(mod(q.z, 2.0) - 1.0)) * step(0.3, q.y);
        float floorLines = ss(0.46, 0.5, abs(fract(q.x * 2.0) - 0.5)) * step(q.y, -0.89);
        vec3 accent = mix(vec3(0.1, 0.8, 1.0), vec3(1.0, 0.3, 0.6), step(0.5, hash21(vec2(section, floor(uBeat)))));
        float diff = 0.3 + 0.7 * max(dot(n, normalize(vec3(0.0, 1.0, -0.4))), 0.0);
        col = vec3(0.08, 0.09, 0.11) * diff;
        col += accent * (lightBand * (1.2 + uKick * 1.5) + floorLines * 0.6);
        float panelGlow = step(abs(abs(q.x) - 1.0), 0.06) * step(abs(q.y - 0.2), 0.4) * (0.5 + 0.5 * sin(q.y * 30.0 - uTime * 6.0));
        col += accent * panelGlow * 0.5 * spec(fract(section * 0.13));
        col *= exp(-d * 0.09);
    }
    col += vec3(0.6, 0.9, 1.0) * exp(-length(p) * 5.0) * 0.15;
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Hologram Globe 3D", R"glsl(
void main() {
    vec2 p = centered();
    vec3 ro = vec3(0.0, 0.0, -2.4);
    vec3 rd = normalize(vec3(p, 1.5));
    float b = dot(ro, rd);
    float c = dot(ro, ro) - 1.0;
    float h = b * b - c;
    vec3 col = vec3(0.0);
    vec3 cyan = vec3(0.2, 0.9, 1.0);
    if (h > 0.0) {
        h = sqrt(h);
        for (int side = 0; side < 2; ++side) {
            float t = side == 0 ? -b - h : -b + h;
            vec3 q = ro + rd * t;
            q.xz *= rot(uTime * 0.4);
            q.xy *= rot(0.3);
            float lat = asin(clamp(q.y, -1.0, 1.0));
            float lon = atan(q.z, q.x);
            float grid = ss(0.46, 0.5, abs(fract(lat * 3.8) - 0.5)) + ss(0.46, 0.5, abs(fract(lon * 3.0) - 0.5));
            float land = step(0.55, fbm(vec2(lon * 1.5, lat * 2.0) + 3.0));
            float pings = step(0.985, hash21(floor(vec2(lon, lat) * 12.0) + floor(uBeat))) * exp(-fract(uBeat) * 3.0);
            float fresnel = pow(1.0 - abs(dot(normalize(ro + rd * t), rd)), 2.0);
            float weight = side == 0 ? 1.0 : 0.35;
            float landEdge = ss(0.04, 0.0, abs(fbm(vec2(lon * 1.5, lat * 2.0) + 3.0) - 0.55));
            col += cyan * (grid * 0.55 + land * 0.06 + landEdge * 0.5 + fresnel * 0.35) * weight;
            col += vec3(1.0, 0.4, 0.2) * pings * 3.0 * weight;
        }
    }
    float ring = abs(length(p * vec2(1.0, 3.0) + vec2(0.0, 1.9)) - 1.1);
    col += cyan * 0.01 / (ring + 0.01) * 0.2;
    col *= 0.85 + 0.15 * sin(vUv.y * uRes.y * 0.8 + uTime * 10.0);
    col *= 0.8 + uAudio.w * 0.6;
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Hex Columns 3D", R"glsl(
float hexCell(vec2 p, out vec2 id) {
    vec2 r = vec2(1.0, 1.7320508);
    vec2 h = r * 0.5;
    vec2 a = mod(p, r) - h;
    vec2 b = mod(p - h, r) - h;
    vec2 g = dot(a, a) < dot(b, b) ? a : b;
    id = p - g;
    vec2 q = abs(g);
    return max(dot(q, vec2(0.5, 0.8660254)), q.x);
}

void main() {
    vec2 p = centered();
    vec3 ro = vec3(0.0, 4.0, -4.5);
    ro.xz *= rot(uTime * 0.1);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.7 + rt * p.x + up * p.y);
    vec3 col = vec3(0.01, 0.0, 0.03);
    float t = 0.0;
    for (int i = 0; i < 90; ++i) {
        vec3 q = ro + rd * t;
        vec2 id;
        float hd = hexCell(q.xz * 2.0, id);
        float dist = length(id) * 0.35;
        float height = 0.3 + 0.8 * spec(fract(dist * 0.2)) + 0.4 * sin(dist * 2.0 - uTime * 2.0) * 0.5 + exp(-fract(uBeat) * 4.0) * step(0.85, hash21(id + floor(uBeat))) * 0.8;
        float side = (hd - 0.44) * 0.5;
        float top = q.y - height;
        float s = max(side, top);
        s = min(s, q.y + 0.01);
        if (s < 0.002) {
            float edge = ss(0.02, 0.0, abs(hd - 0.43)) + ss(0.02, 0.0, abs(top));
            vec3 neon = 0.5 + 0.5 * cos(6.2831 * (dist * 0.08 + uTime * 0.05 + vec3(0.0, 0.33, 0.67)));
            neon = mix(neon, vec3(1.0, 0.2, 0.9), 0.3);
            col = neon * (0.12 + edge * 1.3) * (0.6 + 0.4 * height);
            col *= exp(-t * 0.06);
            break;
        }
        t += max(s * 0.6, 0.01);
        if (t > 20.0) {
            break;
        }
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Circuit Pulse", R"glsl(
void main() {
    vec2 uv = centered() * 5.0;
    vec2 cell = floor(uv);
    vec2 f = fract(uv);
    float horizontal = step(0.35, hash21(vec2(cell.y, 1.0) + floor(cell.x / 3.0)));
    float vertical = step(0.55, hash21(vec2(cell.x, 2.0) + floor(cell.y / 3.0)));
    float lineH = ss(0.05, 0.02, abs(f.y - 0.5)) * horizontal;
    float lineV = ss(0.05, 0.02, abs(f.x - 0.5)) * vertical;
    float line = max(lineH, lineV);
    float pad = ss(0.16, 0.12, length(f - 0.5)) * horizontal * vertical;
    float rowSpeed = 0.4 + hash21(vec2(cell.y, 5.0)) * 0.8;
    float colSpeed = 0.4 + hash21(vec2(cell.x, 6.0)) * 0.8;
    float pulseH = exp(-abs(fract(uv.x * 0.15 - uTime * rowSpeed + hash21(vec2(cell.y, 9.0))) - 0.5) * 40.0) * lineH;
    float pulseV = exp(-abs(fract(uv.y * 0.15 - uTime * colSpeed + hash21(vec2(cell.x, 8.0))) - 0.5) * 40.0) * lineV;
    vec3 green = vec3(0.1, 1.0, 0.5);
    vec3 gold = vec3(1.0, 0.75, 0.25);
    vec3 col = vec3(0.0, 0.04, 0.035) + green * line * 0.16 + gold * pad * 0.45;
    col += mix(green, vec3(0.7, 1.0, 1.0), 0.5) * (pulseH + pulseV) * (1.4 + uKick * 2.0);
    col += gold * pad * exp(-fract(uBeat) * 5.0) * step(0.75, hash21(cell + floor(uBeat))) * 2.0;
    fragColor = vec4(col, 1.0);
}
)glsl", false});

    clips.push_back({"Warp Gate 3D", R"glsl(
void main() {
    vec2 p = centered();
    float r = length(p);
    float a = atan(p.y, p.x);
    vec3 col = vec3(0.0);
    float gate = abs(r - 0.62);
    float segments = step(0.3, fract(a * 12.0 / 6.2831 + uTime * 0.2));
    col += vec3(0.4, 0.7, 1.0) * ss(0.05, 0.0, gate) * (0.5 + 0.5 * segments);
    col += vec3(0.2, 0.5, 1.0) * 0.015 / (gate + 0.01);
    float inner = ss(0.62, 0.0, r);
    float swirl = fbm(vec2(a * 3.0 + uTime * 0.8 - r * 4.0, r * 6.0 - uTime * 2.0));
    vec3 energy = mix(vec3(0.1, 0.0, 0.4), vec3(0.3, 0.9, 1.0), swirl);
    energy += vec3(1.0, 0.9, 1.0) * pow(swirl, 6.0) * 2.0;
    col += energy * inner * (0.6 + uAudio.x * 0.8 + uKick * 0.5);
    float lightning = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float ang = floor(uBeat * 2.0 + fi * 7.0) * 2.4 + fi;
        vec2 d = vec2(cos(ang), sin(ang));
        float along = dot(p, d);
        float off = abs(dot(p, vec2(-d.y, d.x)) - 0.06 * (vnoise(vec2(along * 12.0, uTime * 6.0 + fi)) - 0.5));
        lightning += ss(0.008, 0.0, off) * step(0.62, along) * step(along, 1.2) * exp(-fract(uBeat * 2.0) * 3.0);
    }
    col += vec3(0.7, 0.85, 1.0) * lightning;
    float stars = step(0.997, hash21(floor(p * 160.0))) * step(0.66, r);
    col += vec3(stars);
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Orbit Rings 3D", R"glsl(
void main() {
    vec2 p = centered();
    vec3 col = vec3(0.0);
    for (int i = 0; i < 9; ++i) {
        float fi = float(i);
        float tilt = 0.4 + fi * 0.21;
        float spin = uTime * (0.2 + fi * 0.05) + fi;
        vec2 q = p * rot(spin * 0.3);
        q.y /= cos(tilt + 0.3 * sin(uTime * 0.2 + fi));
        float rr = 0.25 + fi * 0.09 + 0.03 * spec(fi / 9.0);
        float ring = abs(length(q) - rr);
        float dash = step(0.5, fract(atan(q.y, q.x) * (3.0 + fi) / 6.2831 - uTime * 0.3 * (mod(fi, 2.0) - 0.5)));
        vec3 c = 0.5 + 0.5 * cos(6.2831 * (fi * 0.11 + uTime * 0.03 + vec3(0.0, 0.33, 0.67)));
        col += c * (0.0025 / (ring + 0.003)) * (0.4 + 0.6 * dash);
    }
    float core = exp(-length(p) * 9.0);
    col += vec3(1.0, 0.8, 0.5) * core * (1.0 + uKick * 2.0);
    col = 1.0 - exp(-col);
    fragColor = vec4(col, 1.0);
}
)glsl", true});

    clips.push_back({"Data Monolith 3D", R"glsl(
void main() {
    vec2 p = centered();
    vec3 ro = vec3(0.0, 0.2, -3.0);
    ro.xz *= rot(uTime * 0.25);
    vec3 fw = normalize(vec3(0.0, 0.1, 0.0) - ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * p.x + up * p.y);
    float t = 0.0;
    float hit = 0.0;
    vec3 size = vec3(0.35, 1.1, 0.12);
    for (int i = 0; i < 64; ++i) {
        float s = sdBox(ro + rd * t, size);
        float ground = (ro + rd * t).y + 1.1;
        s = min(s, ground);
        if (s < 0.002) {
            hit = 1.0;
            break;
        }
        t += s;
        if (t > 12.0) {
            break;
        }
    }
    vec3 col = mix(vec3(0.02, 0.0, 0.05), vec3(0.0, 0.02, 0.04), vUv.y);
    if (hit > 0.5) {
        vec3 q = ro + rd * t;
        if (q.y < -1.09) {
            vec2 g = abs(fract(q.xz * 2.0) - 0.5);
            float line = ss(0.03, 0.0, min(g.x, g.y));
            col = vec3(0.6, 0.1, 1.0) * line * exp(-length(q.xz) * 0.4) * (0.5 + uAudio.w);
        } else {
            vec2 face = abs(q.z) > size.z - 0.003 ? q.xy : vec2(q.z * 3.0, q.y);
            vec2 grid = floor(face * vec2(20.0, 30.0));
            float bit = step(0.5, hash21(grid + floor(uTime * 8.0 + grid.x * 0.3)));
            float scroll = step(0.7, fract(face.y * 3.0 - uTime * 0.8 + hash21(vec2(grid.x, 0.0))));
            col = vec3(0.02, 0.02, 0.03) + vec3(0.1, 1.0, 0.8) * bit * scroll * 0.9;
            col += vec3(1.0, 0.2, 0.7) * exp(-fract(uBeat) * 4.0) * step(0.9, hash21(grid + floor(uBeat)));
        }
    }
    fragColor = vec4(col, 1.0);
}
)glsl", true});
}

}
