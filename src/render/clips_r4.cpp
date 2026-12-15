#include "render/clip_library_extra.hpp"
#include "render/shader_source.hpp"

#include <string>

namespace nvj {

namespace {

const char* kSevenSegment = R"glsl(
float segLine(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a;
    vec2 ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h);
}

float segDigit(vec2 p, int d) {
    int bits = 0;
    if (d == 0) bits = 63;
    else if (d == 1) bits = 6;
    else if (d == 2) bits = 91;
    else if (d == 3) bits = 79;
    else if (d == 4) bits = 102;
    else if (d == 5) bits = 109;
    else if (d == 6) bits = 125;
    else if (d == 7) bits = 7;
    else if (d == 8) bits = 127;
    else if (d == 9) bits = 111;
    else if (d == 10) bits = 64;
    float m = 1e5;
    if ((bits & 1) != 0) m = min(m, segLine(p, vec2(0.1, 2.0), vec2(0.9, 2.0)));
    if ((bits & 2) != 0) m = min(m, segLine(p, vec2(1.0, 1.9), vec2(1.0, 1.1)));
    if ((bits & 4) != 0) m = min(m, segLine(p, vec2(1.0, 0.9), vec2(1.0, 0.1)));
    if ((bits & 8) != 0) m = min(m, segLine(p, vec2(0.1, 0.0), vec2(0.9, 0.0)));
    if ((bits & 16) != 0) m = min(m, segLine(p, vec2(0.0, 0.1), vec2(0.0, 0.9)));
    if ((bits & 32) != 0) m = min(m, segLine(p, vec2(0.0, 1.1), vec2(0.0, 1.9)));
    if ((bits & 64) != 0) m = min(m, segLine(p, vec2(0.1, 1.0), vec2(0.9, 1.0)));
    return m;
}

float segColon(vec2 p) {
    return min(length(p - vec2(0.0, 0.6)), length(p - vec2(0.0, 1.4))) - 0.05;
}

float segNumber(vec2 p, float value, int digits) {
    float m = 1e5;
    float v = floor(max(value, 0.0) + 0.5);
    for (int i = 0; i < 6; ++i) {
        if (i >= digits) {
            break;
        }
        float place = pow(10.0, float(digits - 1 - i));
        int d = int(mod(floor(v / place), 10.0));
        m = min(m, segDigit(p - vec2(float(i) * 1.6, 0.0), d));
    }
    return m;
}

float segTime(vec2 p, float a, float b, float c, bool third) {
    float m = segNumber(p, a, 2);
    m = min(m, segColon(p - vec2(3.15, 0.0)));
    m = min(m, segNumber(p - vec2(3.7, 0.0), b, 2));
    if (third) {
        m = min(m, segColon(p - vec2(6.85, 0.0)));
        m = min(m, segNumber(p - vec2(7.4, 0.0), c, 2));
    }
    return m;
}

vec3 segColour(float d, float width, float px) {
    float core = 1.0 - smoothstep(width - px, width + px, d);
    float glow = exp(-max(d - width, 0.0) * 8.0) * 0.25;
    vec3 c = uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA;
    return c * core + c * glow;
}
)glsl";

ClipDef advanced(const char* name, const std::string& text) {
    ClipDef def;
    def.name = name;
    const ShaderSource prepared = prepareShaderSource(text);
    if (!prepared.ok) {
        def.error = prepared.error;
        return def;
    }
    def.body = prepared.body;
    def.shadertoy = prepared.shadertoy;
    def.plan = prepared.plan;
    return def;
}

}

void appendRound4Clips(std::vector<ClipDef>& clips) {
    clips.push_back(advanced("Ridgelines", R"glsl(
#pragma nyrexvj param lines int "Lines" 8 60 32
#pragma nyrexvj param height float "Height" 0 2 1
#pragma nyrexvj param audio float "Audio" 0 2 1
#pragma nyrexvj param speed float "Speed" 0 2 0.4
void main() {
    vec2 uv = vUv;
    float n = float(lines);
    vec3 col = vec3(0.0);
    float covered = 0.0;
    for (int i = 0; i < 60; ++i) {
        if (i >= lines) {
            break;
        }
        float fi = float(i);
        float base = 0.85 - fi / n * 0.75;
        float env = exp(-pow((uv.x - 0.5) * 3.2, 2.0));
        float bump = vnoise(vec2(uv.x * 14.0 + fi * 3.7, fi * 1.3 + uTime * speed)) * 0.7 + vnoise(vec2(uv.x * 40.0, fi + uTime * speed * 2.0)) * 0.3;
        float a = spec(abs(uv.x - 0.5) * 1.2) * audio;
        float y = base + (bump * 0.05 + a * 0.08) * env * height * 1.5 + env * 0.01;
        float px = 1.5 / uRes.y;
        float line = 1.0 - smoothstep(px * 0.5, px * 1.5, abs(uv.y - y));
        float below = step(uv.y, y) * step(base - 0.02, uv.y);
        col = mix(col, vec3(0.0), below);
        col = mix(col, pal(fi / n * 0.3 + uTime * 0.02) * 0.4 + 0.6, line);
    }
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Clock", std::string(R"glsl(
#pragma nyrexvj param face list "Face" 0 "Digital" 0 "Analog" 1
#pragma nyrexvj param showSeconds bool "Seconds" on
#pragma nyrexvj param twelve bool "12 hours" off
#pragma nyrexvj param size float "Size" 0.2 2 1
uniform vec4 uWallClock;
)glsl") + kSevenSegment + R"glsl(
#pragma nyrexvj image
void main() {
    vec2 p = centered() / size;
    float hours = uWallClock.x;
    if (twelve) {
        hours = mod(hours, 12.0);
        hours = hours < 0.5 ? 12.0 : hours;
    }
    float px = 2.0 / uRes.y / size * 2.0;
    vec3 col = vec3(0.0);
    if (face == 0) {
        float width = showSeconds ? 10.5 : 6.8;
        float fit = width / 2.8;
        vec2 q = p * fit + vec2(width * 0.5, 1.0);
        float d = segTime(q, hours, uWallClock.y, floor(uWallClock.z), showSeconds);
        col = segColour(d, 0.13, px * fit);
    } else {
        float r = length(p);
        float ring = 1.0 - smoothstep(0.015 - px, 0.015 + px, abs(r - 0.9));
        float a = atan(p.x, p.y);
        float ticks = (1.0 - smoothstep(0.0, 0.02, abs(fract(a / 6.28318 * 12.0 + 0.5) - 0.5) * r * 0.52)) * step(0.78, r) * step(r, 0.86);
        float hourAngle = (mod(uWallClock.x, 12.0) + uWallClock.y / 60.0) / 12.0 * 6.28318;
        float minuteAngle = (uWallClock.y + uWallClock.z / 60.0) / 60.0 * 6.28318;
        float secondAngle = floor(uWallClock.z) / 60.0 * 6.28318;
        float hand = 1e5;
        hand = min(hand, segLine(p, vec2(0.0), vec2(sin(hourAngle), cos(hourAngle)) * 0.45) - 0.03);
        hand = min(hand, segLine(p, vec2(0.0), vec2(sin(minuteAngle), cos(minuteAngle)) * 0.7) - 0.02);
        float second = showSeconds ? segLine(p, vec2(0.0), vec2(sin(secondAngle), cos(secondAngle)) * 0.8) - 0.006 : 1e5;
        vec3 c = uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA;
        col = c * max(ring, ticks);
        col += c * (1.0 - smoothstep(-px, px, hand));
        col += uColorB * (1.0 - smoothstep(-px, px, second));
    }
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Countdown", std::string(R"glsl(
#pragma nyrexvj param target list "Count to" 0 "A time of day" 0 "A duration" 1
#pragma nyrexvj param hour int "Hour" 0 23 22
#pragma nyrexvj param minute int "Minute" 0 59 0
#pragma nyrexvj param minutes float "Duration (minutes)" 0.1 600 10
#pragma nyrexvj param size float "Size" 0.2 2 1
#pragma nyrexvj param blink bool "Blink at zero" on
uniform vec4 uWallClock;
)glsl") + kSevenSegment + R"glsl(
#pragma nyrexvj image
void main() {
    vec2 p = centered() / size;
    float left = 0.0;
    if (target == 0) {
        float goal = float(hour) * 3600.0 + float(minute) * 60.0;
        left = goal - uWallClock.w;
        if (left < -43200.0) {
            left += 86400.0;
        }
    } else {
        left = minutes * 60.0 - uTime;
    }
    float shown = max(ceil(left), 0.0);
    float h = floor(shown / 3600.0);
    float m = floor(mod(shown, 3600.0) / 60.0);
    float s = mod(shown, 60.0);
    bool long_ = h > 0.5;
    float px = 2.0 / uRes.y / size * 2.0;
    float width = long_ ? 10.5 : 6.8;
    float fit = width / 2.8;
    vec2 q = p * fit + vec2(width * 0.5, 1.0);
    float d = long_ ? segTime(q, h, m, s, true) : segTime(q, m, s, 0.0, false);
    vec3 col = segColour(d, 0.13, px * fit);
    if (left <= 0.0 && blink) {
        col *= step(0.5, fract(uTime));
    }
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("BPM Counter", std::string(R"glsl(
#pragma nyrexvj param beats int "Beats per bar" 2 8 4
#pragma nyrexvj param size float "Size" 0.2 2 1
)glsl") + kSevenSegment + R"glsl(
#pragma nyrexvj image
void main() {
    vec2 p = centered() / size;
    float px = 2.0 / uRes.y / size * 2.0;
    vec2 q = p * 3.0 + vec2(3.9, -0.2);
    float bpm10 = floor(uBpm * 10.0 + 0.5);
    float d = segNumber(q, floor(bpm10 / 10.0), 3);
    d = min(d, length(q - vec2(4.55, 0.0)) - 0.08);
    d = min(d, segDigit(q - vec2(4.9, 0.0), int(mod(bpm10, 10.0))));
    vec3 col = segColour(d, 0.13, px * 3.0);
    float beat = mod(floor(uBeat), float(beats));
    for (int i = 0; i < 8; ++i) {
        if (i >= beats) {
            break;
        }
        vec2 c = vec2((float(i) - float(beats - 1) * 0.5) * 0.28, -0.55);
        float on = abs(float(i) - beat) < 0.5 ? 1.0 : 0.18;
        float flash = abs(float(i) - beat) < 0.5 ? exp(-fract(uBeat) * 3.0) * 0.6 : 0.0;
        float dot_ = 1.0 - smoothstep(0.07 - px, 0.07 + px, length(p - c));
        vec3 c2 = i == 0 ? uColorB : (uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA);
        col += c2 * dot_ * (on + flash);
    }
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Gradient", R"glsl(
#pragma nyrexvj param shape list "Shape" 0 "Linear" 0 "Radial" 1 "Conic" 2 "Diamond" 3
#pragma nyrexvj param angle float "Angle" 0 360 90
#pragma nyrexvj param speed float "Speed" -2 2 0
#pragma nyrexvj param repeats float "Repeats" 1 8 1
#pragma nyrexvj param mirror bool "Mirror" on
void main() {
    vec2 p = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0);
    float t = 0.0;
    if (shape == 0) {
        float a = radians(angle);
        t = dot(p, vec2(sin(a), cos(a))) + 0.5;
    } else if (shape == 1) {
        t = length(p) * 1.2;
    } else if (shape == 2) {
        t = atan(p.x, p.y) / 6.28318 + 0.5 + angle / 360.0;
    } else {
        t = (abs(p.x) + abs(p.y)) * 1.1;
    }
    t = t * repeats + uTime * speed * 0.2;
    t = mirror ? 1.0 - abs(fract(t * 0.5) * 2.0 - 1.0) : fract(t);
    vec3 col = uRainbow > 0.5 ? rainbow(t) : mix(uColorA, uColorB, smoothstep(0.0, 1.0, t));
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Solid Colour", R"glsl(
#pragma nyrexvj param colour color "Colour" 1 1 1 1
#pragma nyrexvj param useLayer bool "Use layer colour" off
void main() {
    vec3 col = useLayer ? (uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA) : colour.rgb;
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Stripes And Checks", R"glsl(
#pragma nyrexvj param pattern list "Pattern" 0 "Stripes" 0 "Checks" 1 "Diamonds" 2 "Rings" 3
#pragma nyrexvj param count float "Count" 1 64 8
#pragma nyrexvj param angle float "Angle" 0 360 0
#pragma nyrexvj param speed float "Speed" -4 4 0.5
#pragma nyrexvj param softness float "Softness" 0 1 0.05
#pragma nyrexvj param beatFlip bool "Swap on beat" off
void main() {
    vec2 p = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0);
    float a = radians(angle);
    p = mat2(cos(a), -sin(a), sin(a), cos(a)) * p;
    float s = 0.0;
    float edge = max(softness * 0.5, 0.002);
    if (pattern == 0) {
        float f = fract(p.x * count + uTime * speed * 0.25);
        s = smoothstep(0.5 - edge, 0.5 + edge, f) - smoothstep(1.0 - edge, 1.0, f);
    } else if (pattern == 1) {
        vec2 g = fract(p * count + vec2(uTime * speed * 0.25, 0.0));
        float sx = smoothstep(0.5 - edge, 0.5 + edge, g.x);
        float sy = smoothstep(0.5 - edge, 0.5 + edge, g.y);
        s = abs(sx - sy);
    } else if (pattern == 2) {
        vec2 g = abs(fract(p * count + vec2(uTime * speed * 0.25, 0.0)) - 0.5);
        s = smoothstep(0.5 - edge, 0.5 + edge, g.x + g.y);
    } else {
        float f = fract(length(p) * count - uTime * speed * 0.25);
        s = smoothstep(0.5 - edge, 0.5 + edge, f);
    }
    if (beatFlip && mod(floor(uBeat), 2.0) > 0.5) {
        s = 1.0 - s;
    }
    vec3 c1 = uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA;
    fragColor = vec4(mix(uColorB * 0.1, c1, s), 1.0);
}
)glsl"));

    clips.push_back(advanced("Lissajous", R"glsl(
#pragma nyrexvj param ratioA int "Ratio X" 1 9 3
#pragma nyrexvj param ratioB int "Ratio Y" 1 9 2
#pragma nyrexvj param drift float "Phase speed" 0 2 0.3
#pragma nyrexvj param width float "Line width" 0.5 8 2
#pragma nyrexvj param audio float "Audio wobble" 0 1 0.3
void main() {
    vec2 p = centered() * 0.6;
    float best = 1e5;
    float bestT = 0.0;
    float phase = uTime * drift;
    for (int i = 0; i < 360; ++i) {
        float t = float(i) / 360.0 * 6.28318;
        float wob = 1.0 + wave(float(i) / 360.0) * audio * 0.3;
        vec2 q = vec2(sin(float(ratioA) * t + phase), sin(float(ratioB) * t)) * 0.5 * wob;
        float d = length(p - q);
        if (d < best) {
            best = d;
            bestT = float(i) / 360.0;
        }
    }
    float px = width / uRes.y * 1.2;
    float line = 1.0 - smoothstep(px * 0.5, px * 1.5, best);
    float glow = exp(-best * 60.0) * 0.4;
    fragColor = vec4(pal(bestT + uTime * 0.05) * (line + glow), 1.0);
}
)glsl"));

    clips.push_back(advanced("Game Of Life", R"glsl(
#pragma nyrexvj param density float "Start density" 0.05 0.8 0.3
#pragma nyrexvj param beatSeed bool "New cells on the beat" on
#pragma nyrexvj param fade float "Trail" 0 0.98 0.8
#pragma nyrexvj buffer a scale 0.25
#pragma nyrexvj channel 0 buffer a nearest repeat
void main() {
    vec2 px = 1.0 / uRes;
    vec4 prev = texture(uChannel0, vUv);
    if (uFrame < 2) {
        float alive = step(1.0 - density, hash21(floor(vUv * uRes) + 3.7));
        fragColor = vec4(alive, alive, 0.0, 1.0);
        return;
    }
    float n = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            if (x == 0 && y == 0) {
                continue;
            }
            n += step(0.5, texture(uChannel0, vUv + vec2(float(x), float(y)) * px).r);
        }
    }
    float alive = step(0.5, prev.r);
    float next = alive > 0.5 ? ((n > 1.5 && n < 3.5) ? 1.0 : 0.0) : (abs(n - 3.0) < 0.5 ? 1.0 : 0.0);
    float window = uDelta * max(uBpm, 1.0) / 60.0;
    if (beatSeed && fract(uBeat) < window) {
        vec2 cell = floor(vUv * uRes);
        vec2 centre = floor(vec2(hash21(vec2(floor(uBeat), 1.0)), hash21(vec2(floor(uBeat), 2.0))) * uRes);
        if (length(cell - centre) < 6.0 && hash21(cell + floor(uBeat)) > 0.5) {
            next = 1.0;
        }
    }
    float trail = max(next, prev.g * fade);
    fragColor = vec4(next, trail, 0.0, 1.0);
}
#pragma nyrexvj image
#pragma nyrexvj channel 0 buffer a nearest
void main() {
    vec4 s = texture(uChannel0, vUv);
    vec3 c1 = uRainbow > 0.5 ? rainbow(vUv.x * 0.5 + uTime * 0.05) : uColorA;
    vec3 col = c1 * s.r + uColorB * s.g * 0.35 * (1.0 - s.r);
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Reaction Diffusion", R"glsl(
#pragma nyrexvj param preset list "Pattern" 0 "Coral" 0 "Spots" 1 "Mazes" 2 "Waves" 3
#pragma nyrexvj param beatDrop bool "Drop on the beat" on
vec2 rdStep(sampler2D tex, vec2 uv, vec2 px, float feed, float kill) {
    vec2 c = texture(tex, uv).xy;
    vec2 lap = -c;
    lap += 0.2 * (texture(tex, uv + vec2(px.x, 0.0)).xy + texture(tex, uv - vec2(px.x, 0.0)).xy + texture(tex, uv + vec2(0.0, px.y)).xy + texture(tex, uv - vec2(0.0, px.y)).xy);
    lap += 0.05 * (texture(tex, uv + px).xy + texture(tex, uv - px).xy + texture(tex, uv + vec2(px.x, -px.y)).xy + texture(tex, uv + vec2(-px.x, px.y)).xy);
    float abb = c.x * c.y * c.y;
    vec2 next = c + vec2(1.0 * lap.x - abb + feed * (1.0 - c.x), 0.5 * lap.y + abb - (kill + feed) * c.y);
    return clamp(next, 0.0, 1.0);
}
vec2 rdParams(int preset) {
    if (preset == 1) return vec2(0.035, 0.065);
    if (preset == 2) return vec2(0.029, 0.057);
    if (preset == 3) return vec2(0.014, 0.045);
    return vec2(0.0545, 0.062);
}
vec2 rdSeed(vec2 uv, vec2 res, float salt) {
    float b = step(0.985, hash21(floor(uv * res / 4.0) + salt));
    return vec2(1.0, b);
}
#pragma nyrexvj buffer a scale 0.5
#pragma nyrexvj channel 0 buffer b nearest repeat
void main() {
    if (uFrame < 2) {
        fragColor = vec4(rdSeed(vUv, uRes, 1.0), 0.0, 1.0);
        return;
    }
    vec2 fk = rdParams(preset);
    fragColor = vec4(rdStep(uChannel0, vUv, 1.0 / uRes, fk.x, fk.y), 0.0, 1.0);
}
#pragma nyrexvj buffer b scale 0.5
#pragma nyrexvj channel 0 buffer a nearest repeat
void main() {
    if (uFrame < 2) {
        fragColor = vec4(rdSeed(vUv, uRes, 1.0), 0.0, 1.0);
        return;
    }
    vec2 fk = rdParams(preset);
    vec2 next = rdStep(uChannel0, vUv, 1.0 / uRes, fk.x, fk.y);
    float window = uDelta * max(uBpm, 1.0) / 60.0;
    if (beatDrop && fract(uBeat) < window) {
        vec2 centre = vec2(hash21(vec2(floor(uBeat), 5.0)), hash21(vec2(floor(uBeat), 9.0)));
        if (length((vUv - centre) * vec2(uRes.x / uRes.y, 1.0)) < 0.03) {
            next.y = 1.0;
        }
    }
    fragColor = vec4(next, 0.0, 1.0);
}
#pragma nyrexvj image
#pragma nyrexvj channel 0 buffer b linear
void main() {
    vec2 s = texture(uChannel0, vUv).xy;
    float v = smoothstep(0.1, 0.45, s.y);
    vec3 col = uRainbow > 0.5 ? rainbow(v * 0.6 + uTime * 0.03) * v : mix(uColorB * 0.08, uColorA, v);
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Caustics", R"glsl(
#pragma nyrexvj param scale_ float "Size" 0.2 4 1
#pragma nyrexvj param speed float "Speed" 0 3 0.6
#pragma nyrexvj param depth float "Water colour" 0 1 0.5
void main() {
    vec2 p = mod(vUv * vec2(uRes.x / uRes.y, 1.0) * 6.28318 / scale_, 6.28318) - 250.0;
    float t = uTime * speed * 0.5 + 23.0;
    vec2 i = p;
    float c = 1.0;
    float inten = 0.005;
    for (int n = 0; n < 5; ++n) {
        float tt = t * (1.0 - (3.5 / float(n + 1)));
        i = p + vec2(cos(tt - i.x) + sin(tt + i.y), sin(tt - i.y) + cos(tt + i.x));
        c += 1.0 / length(vec2(p.x / (sin(i.x + tt) / inten), p.y / (cos(i.y + tt) / inten)));
    }
    c /= 5.0;
    c = 1.17 - pow(c, 1.4);
    float light = pow(abs(c), 8.0);
    vec3 water = mix(vec3(0.0, 0.25, 0.4), uColorA * 0.5, uRainbow > 0.5 ? 0.0 : 0.3) * depth;
    vec3 col = water + vec3(light) * mix(vec3(0.8, 1.0, 1.0), uColorB, 0.2);
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)glsl"));

    clips.push_back(advanced("Fireworks", R"glsl(
#pragma nyrexvj param bursts int "Bursts" 1 6 4
#pragma nyrexvj param sparks int "Sparks" 10 60 36
#pragma nyrexvj param onBeat bool "Launch on the beat" on
#pragma nyrexvj param gravity float "Gravity" 0 2 1
void main() {
    vec2 p = (vUv - vec2(0.5, 0.0)) * vec2(uRes.x / uRes.y, 1.0);
    vec3 col = vec3(0.0);
    for (int b = 0; b < 6; ++b) {
        if (b >= bursts) {
            break;
        }
        float fb = float(b);
        float clock = onBeat ? (uBeat + fb * 0.37 * 4.0) / 4.0 : uTime * 0.35 + fb * 0.43;
        float id = floor(clock);
        float age = fract(clock) * 2.2;
        vec2 centre = vec2((hash21(vec2(id, fb)) - 0.5) * 1.2, 0.45 + hash21(vec2(fb, id)) * 0.4);
        vec3 tint = uRainbow > 0.5 ? rainbow(hash21(vec2(id, fb * 7.0))) : mix(uColorA, uColorB, hash21(vec2(id + 3.0, fb)));
        float fade = exp(-age * 1.8);
        for (int s = 0; s < 60; ++s) {
            if (s >= sparks) {
                break;
            }
            float fs = float(s);
            float ang = fs / float(sparks) * 6.28318 + hash21(vec2(fs, id)) * 0.3;
            float sp = 0.25 + hash21(vec2(id, fs)) * 0.15;
            vec2 pos = centre + vec2(cos(ang), sin(ang)) * sp * (1.0 - exp(-age * 2.5)) - vec2(0.0, 0.06 * gravity * age * age);
            float d = length(p - pos);
            col += tint * fade * (0.0006 / (d * d + 0.00015));
        }
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)glsl"));

    clips.push_back(advanced("Radar", R"glsl(
#pragma nyrexvj param speed float "Turns per bar" 0.25 4 1
#pragma nyrexvj param rings int "Rings" 1 8 4
#pragma nyrexvj param blips float "Blips" 0 1 0.5
void main() {
    vec2 p = centered();
    float r = length(p);
    float a = atan(p.y, p.x);
    float sweep = fract(uBeat / 4.0 * speed) * 6.28318;
    float diff = mod(sweep - a, 6.28318);
    float trail = exp(-diff * 2.5) * step(r, 0.95);
    float px = 2.0 / uRes.y;
    float ringLines = 0.0;
    for (int i = 1; i <= 8; ++i) {
        if (i > rings) {
            break;
        }
        ringLines = max(ringLines, 1.0 - smoothstep(px, px * 2.0, abs(r - 0.95 * float(i) / float(rings))));
    }
    float cross = (1.0 - smoothstep(px, px * 2.0, abs(p.x))) + (1.0 - smoothstep(px, px * 2.0, abs(p.y)));
    cross *= step(r, 0.95);
    vec2 cell = floor(p * 6.0);
    vec2 bp = (cell + vec2(hash21(cell), hash21(cell + 4.0))) / 6.0;
    float has = step(1.0 - blips * 0.25, hash21(cell + 9.0)) * step(length(bp), 0.9);
    float ba = atan(bp.y, bp.x);
    float bd = mod(sweep - ba, 6.28318);
    float blip = has * exp(-length(p - bp) * 120.0) * exp(-bd * 1.2) * 2.0;
    vec3 c = uRainbow > 0.5 ? rainbow(uTime * 0.05) : uColorA;
    vec3 col = c * (trail * 0.6 + ringLines * 0.35 + cross * 0.25 + blip);
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)glsl"));

    clips.push_back(advanced("Spirograph", R"glsl(
#pragma nyrexvj param outer float "Outer" 2 12 5
#pragma nyrexvj param inner float "Inner" 1 9 3
#pragma nyrexvj param pen float "Pen" 0.1 6 4
#pragma nyrexvj param speed float "Speed" 0 2 0.3
#pragma nyrexvj param width float "Line width" 0.5 6 1.5
void main() {
    vec2 p = centered();
    float R = outer;
    float r = min(inner, outer - 0.5);
    float k = R - r;
    float norm = 0.9 / (k + pen);
    float best = 1e5;
    float bestT = 0.0;
    float span = 6.28318 * r / max(1.0, 1.0) * 2.0 + uTime * speed;
    for (int i = 0; i < 400; ++i) {
        float t = float(i) / 400.0 * span;
        vec2 q = vec2(k * cos(t) + pen * cos(k / r * t), k * sin(t) - pen * sin(k / r * t)) * norm;
        q = rot(uTime * speed * 0.1) * q;
        float d = length(p - q);
        if (d < best) {
            best = d;
            bestT = float(i) / 400.0;
        }
    }
    float px = width / uRes.y * 2.0;
    float line = 1.0 - smoothstep(px * 0.5, px * 1.5, best);
    fragColor = vec4(pal(bestT + uTime * 0.03) * line, 1.0);
}
)glsl"));

    clips.push_back(advanced("Truchet", R"glsl(
#pragma nyrexvj param count float "Tiles" 4 40 12
#pragma nyrexvj param width float "Line width" 0.02 0.4 0.12
#pragma nyrexvj param flip float "Flips per beat" 0 1 0.15
void main() {
    vec2 p = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0) * count;
    vec2 cell = floor(p);
    vec2 f = fract(p) - 0.5;
    float r = hash21(cell + floor(uBeat) * step(hash21(cell + 0.3), flip) * 0.37);
    if (r > 0.5) {
        f.x = -f.x;
    }
    vec2 c1 = f - vec2(0.5, 0.5);
    vec2 c2 = f + vec2(0.5, 0.5);
    float d = min(abs(length(c1) - 0.5), abs(length(c2) - 0.5));
    float px = count / uRes.y * 1.5;
    float line = 1.0 - smoothstep(width * 0.5 - px, width * 0.5 + px, d);
    vec3 col = pal(hash21(cell) * 0.3 + uTime * 0.03);
    fragColor = vec4(col * line, 1.0);
}
)glsl"));

    clips.push_back(advanced("Clouds", R"glsl(
#pragma nyrexvj param cover float "Cover" 0 1 0.5
#pragma nyrexvj param speed float "Speed" 0 2 0.3
#pragma nyrexvj param night bool "Night" off
void main() {
    vec2 p = vUv * vec2(uRes.x / uRes.y, 1.0) * 2.5;
    float t = uTime * speed * 0.1;
    vec2 q = vec2(fbm(p + vec2(t, 0.0)), fbm(p + vec2(1.7, 9.2) - vec2(t * 0.5, 0.0)));
    float n = fbm(p + q * 1.5 + vec2(t * 0.7, 0.0));
    float cloud = smoothstep(1.0 - cover, 1.0 - cover + 0.35, n);
    vec3 sky = night ? mix(vec3(0.01, 0.02, 0.06), vec3(0.05, 0.08, 0.2), vUv.y) : mix(vec3(0.55, 0.75, 0.95), vec3(0.2, 0.45, 0.85), vUv.y);
    vec3 cl = night ? vec3(0.18, 0.2, 0.28) : vec3(1.0);
    float shade = 0.75 + 0.25 * fbm(p * 2.0 + q);
    fragColor = vec4(mix(sky, cl * shade, cloud), 1.0);
}
)glsl"));

    clips.push_back(advanced("Pendulum Wave", R"glsl(
#pragma nyrexvj param count int "Pendulums" 5 30 16
#pragma nyrexvj param cycle float "Cycle (seconds)" 10 120 40
#pragma nyrexvj param swing float "Swing" 0.1 1 0.6
void main() {
    vec2 p = (vUv - vec2(0.5, 1.0)) * vec2(uRes.x / uRes.y, 1.0);
    vec3 col = vec3(0.0);
    float px = 2.0 / uRes.y;
    for (int i = 0; i < 30; ++i) {
        if (i >= count) {
            break;
        }
        float fi = float(i);
        float freq = (20.0 + fi) / cycle;
        float len = 0.35 + fi / float(count) * 0.5;
        float ang = sin(uTime * freq * 6.28318) * swing * 0.6;
        float x0 = (fi / float(count - 1) - 0.5) * 1.4 * (uRes.x / uRes.y) / 1.8;
        vec2 top = vec2(x0, 0.0);
        vec2 bob = top + vec2(sin(ang), -cos(ang)) * len * 0.9;
        vec2 pa = p - top;
        vec2 ba = bob - top;
        float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
        float string = 1.0 - smoothstep(px * 0.3, px, length(pa - ba * h));
        float ball = 1.0 - smoothstep(0.018 - px, 0.018 + px, length(p - bob));
        col += vec3(0.25) * string + pal(fi / float(count)) * ball;
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)glsl"));

    clips.push_back(advanced("Fractal Tree", R"glsl(
#pragma nyrexvj param depth int "Depth" 4 12 9
#pragma nyrexvj param spread float "Spread" 10 60 28
#pragma nyrexvj param sway float "Sway" 0 1 0.4
#pragma nyrexvj param audio float "Audio" 0 1 0.5
void main() {
    vec2 p = (vUv - vec2(0.5, 0.05)) * vec2(uRes.x / uRes.y, 1.0) * 2.2;
    float len = 0.55;
    float width = 0.03;
    float d = 1e5;
    float level = 0.0;
    float s = 1.0;
    float bend = sin(uTime * 0.8) * sway * 0.15 + uAudio.x * audio * 0.2;
    for (int i = 0; i < 12; ++i) {
        if (i >= depth) {
            break;
        }
        vec2 pa = p;
        float h = clamp(pa.y / len, 0.0, 1.0);
        float seg = length(pa - vec2(0.0, len * h)) - width * (1.0 - h * 0.3);
        if (seg * s < d) {
            d = seg * s;
            level = float(i);
        }
        p.y -= len;
        p.x = abs(p.x);
        float a = radians(spread) + bend;
        p = mat2(cos(a), sin(a), -sin(a), cos(a)) * p;
        p /= 0.72;
        s *= 0.72;
    }
    float px = 2.0 / uRes.y * 2.2;
    float shape = 1.0 - smoothstep(-px, px, d);
    vec3 col = pal(level / float(depth) * 0.6 + uTime * 0.02);
    fragColor = vec4(col * shape, 1.0);
}
)glsl"));

    clips.push_back(advanced("Spectrogram", R"glsl(
#pragma nyrexvj param gain float "Gain" 0.5 4 1.5
#pragma nyrexvj param vertical bool "Upwards" off
#pragma nyrexvj buffer a
#pragma nyrexvj channel 0 buffer a nearest
void main() {
    vec2 px = 1.0 / uRes;
    if (vertical) {
        if (vUv.y < px.y) {
            fragColor = vec4(vec3(spec(vUv.x) * gain), 1.0);
        } else {
            fragColor = texture(uChannel0, vUv - vec2(0.0, px.y));
        }
    } else {
        if (vUv.x > 1.0 - px.x) {
            fragColor = vec4(vec3(spec(vUv.y) * gain), 1.0);
        } else {
            fragColor = texture(uChannel0, vUv + vec2(px.x, 0.0));
        }
    }
}
#pragma nyrexvj image
#pragma nyrexvj channel 0 buffer a nearest
void main() {
    float v = clamp(texture(uChannel0, vUv).r, 0.0, 1.0);
    vec3 col = uRainbow > 0.5 ? rainbow(0.7 - v * 0.7) * smoothstep(0.0, 0.3, v) : mix(uColorB * 0.05, uColorA, v) + vec3(smoothstep(0.85, 1.0, v));
    fragColor = vec4(col, 1.0);
}
)glsl"));

    clips.push_back(advanced("Plexus", R"glsl(
#pragma nyrexvj param density float "Points" 3 20 8
#pragma nyrexvj param reach float "Line reach" 0.5 2 1.2
#pragma nyrexvj param speed float "Speed" 0 2 0.4
#pragma nyrexvj param kick float "Kick push" 0 1 0.3
vec2 plexPoint(vec2 cell) {
    vec2 h = vec2(hash21(cell), hash21(cell + 5.3));
    return cell + 0.5 + 0.4 * sin(h * 6.28318 + uTime * speed * (0.5 + h)) * (1.0 + uKick * kick * 0.3);
}
void main() {
    vec2 p = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0) * density;
    vec2 base = floor(p);
    vec2 pts[9];
    int k = 0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            pts[k] = plexPoint(base + vec2(float(x), float(y)));
            ++k;
        }
    }
    float px = density / uRes.y;
    float lines = 0.0;
    float dots = 0.0;
    for (int i = 0; i < 9; ++i) {
        dots = max(dots, 1.0 - smoothstep(0.03, 0.03 + px * 2.0, length(p - pts[i])));
        for (int j = i + 1; j < 9; ++j) {
            vec2 a = pts[i];
            vec2 b = pts[j];
            float len = length(b - a);
            if (len > reach) {
                continue;
            }
            vec2 pa = p - a;
            vec2 ba = b - a;
            float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
            float d = length(pa - ba * h);
            lines = max(lines, (1.0 - smoothstep(px * 0.5, px * 1.5, d)) * (1.0 - len / reach));
        }
    }
    vec3 c = pal(dot(base, vec2(0.05, 0.08)) + uTime * 0.03);
    fragColor = vec4(c * max(lines * 0.8, dots), 1.0);
}
)glsl"));

    clips.push_back(advanced("Hypno Spiral", R"glsl(
#pragma nyrexvj param arms int "Arms" 1 12 2
#pragma nyrexvj param twist float "Twist" 0 20 6
#pragma nyrexvj param speed float "Speed" -4 4 1
#pragma nyrexvj param colourful bool "Colour" off
void main() {
    vec2 p = centered();
    float r = length(p);
    float a = atan(p.y, p.x);
    float v = fract(a / 6.28318 * float(arms) + log(r + 0.001) * twist * 0.25 - uTime * speed * 0.25);
    float px = fwidth(v) * 1.5;
    float s = smoothstep(0.5 - px, 0.5 + px, v);
    vec3 c1 = colourful ? pal(r * 0.5 - uTime * 0.05) : vec3(1.0);
    fragColor = vec4(c1 * s * smoothstep(0.0, 0.05, r), 1.0);
}
)glsl"));

    clips.push_back(advanced("Cellular Automaton", R"glsl(
#pragma nyrexvj param rule int "Rule" 0 255 30
#pragma nyrexvj param randomStart bool "Random start" off
#pragma nyrexvj buffer a scale 0.25
#pragma nyrexvj channel 0 buffer a nearest repeat
void main() {
    vec2 px = 1.0 / uRes;
    float row = floor(vUv.y * uRes.y);
    if (uFrame < 2) {
        float x = floor(vUv.x * uRes.x);
        float on = randomStart ? step(0.5, hash21(vec2(x, 7.0))) : (abs(x - floor(uRes.x * 0.5)) < 0.5 ? 1.0 : 0.0);
        fragColor = vec4(row > uRes.y - 1.5 ? on : 0.0, 0.0, 0.0, 1.0);
        return;
    }
    if (row > uRes.y - 1.5) {
        float l = step(0.5, texture(uChannel0, vUv + vec2(-px.x, 0.0)).r);
        float c = step(0.5, texture(uChannel0, vUv).r);
        float r = step(0.5, texture(uChannel0, vUv + vec2(px.x, 0.0)).r);
        int idx = int(l * 4.0 + c * 2.0 + r);
        float on = float((rule >> idx) & 1);
        fragColor = vec4(on, 0.0, 0.0, 1.0);
    } else {
        fragColor = texture(uChannel0, vUv + vec2(0.0, px.y));
    }
}
#pragma nyrexvj image
#pragma nyrexvj channel 0 buffer a nearest
void main() {
    float v = texture(uChannel0, vUv).r;
    fragColor = vec4(pal(vUv.y * 0.5 + uTime * 0.02) * v, 1.0);
}
)glsl"));

    clips.push_back(advanced("Ground Fog", R"glsl(
#pragma nyrexvj alpha
#pragma nyrexvj param height float "Height" 0.05 1 0.35
#pragma nyrexvj param thickness float "Thickness" 0 1 0.7
#pragma nyrexvj param speed float "Speed" 0 2 0.3
#pragma nyrexvj param colour color "Colour" 0.8 0.85 0.95 1
void main() {
    vec2 p = vUv * vec2(uRes.x / uRes.y, 1.0) * 3.0;
    float t = uTime * speed * 0.2;
    float n = fbm(p * vec2(1.0, 2.0) + vec2(t, 0.0)) * 0.6 + fbm(p * 2.0 - vec2(t * 1.7, 0.0)) * 0.4;
    float fall = 1.0 - smoothstep(0.0, height, vUv.y - (n - 0.5) * height * 0.6);
    float a = clamp(fall * (0.4 + n * 0.9) * thickness, 0.0, 1.0);
    fragColor = vec4(colour.rgb, a);
}
)glsl"));

    clips.push_back(advanced("Swarm", R"glsl(
#pragma nyrexvj param count int "Birds" 20 160 90
#pragma nyrexvj param speed float "Speed" 0 2 0.5
#pragma nyrexvj param spread float "Spread" 0.1 1 0.5
#pragma nyrexvj param size float "Size" 0.2 3 1
vec2 swarmLeader(float t) {
    return vec2(sin(t * 0.37) * 0.9 + sin(t * 0.91) * 0.3, sin(t * 0.53 + 1.3) * 0.5 + cos(t * 1.27) * 0.15);
}
void main() {
    vec2 p = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0) * 2.0;
    float t = uTime * speed;
    vec3 col = vec3(0.0);
    float px = 2.0 / uRes.y;
    for (int i = 0; i < 160; ++i) {
        if (i >= count) {
            break;
        }
        float fi = float(i);
        float lag = hash21(vec2(fi, 1.7)) * 1.6;
        vec2 home = swarmLeader(t - lag);
        vec2 jitter = vec2(vnoise(vec2(fi * 3.1, t * 1.3)), vnoise(vec2(fi * 5.7 + 9.0, t * 1.3))) - 0.5;
        vec2 pos = home + jitter * spread * (0.6 + 0.4 * sin(t * 0.7 + fi)) + (vec2(hash21(vec2(fi, 3.0)), hash21(vec2(fi, 7.0))) - 0.5) * spread * 0.5;
        vec2 dir = normalize(swarmLeader(t - lag + 0.05) - home + vec2(0.0001));
        vec2 d = p - pos;
        vec2 local = vec2(dot(d, dir), dot(d, vec2(-dir.y, dir.x)));
        float flap = 0.5 + 0.5 * sin(t * 18.0 + fi);
        float body = length(local / vec2(0.012, 0.004 + 0.006 * flap) / size);
        float bird = 1.0 - smoothstep(0.8, 1.2, body);
        col += pal(fi / float(count) * 0.3 + t * 0.02) * bird;
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)glsl"));
}

}
