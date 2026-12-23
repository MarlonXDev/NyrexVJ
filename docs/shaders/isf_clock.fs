/*{
    "DESCRIPTION": "A clock with hands that shows the time of the computer",
    "CREDIT": "NyrexVJ example, MIT licence",
    "ISFVSN": "2.0",
    "CATEGORIES": ["Generator"],
    "INPUTS": [
        { "NAME": "smoothSeconds", "LABEL": "Smooth second hand", "TYPE": "bool", "DEFAULT": true },
        { "NAME": "handColor", "LABEL": "Hands", "TYPE": "color", "DEFAULT": [0.95, 0.95, 1.0, 1.0] },
        { "NAME": "secondColor", "LABEL": "Second hand", "TYPE": "color", "DEFAULT": [1.0, 0.35, 0.2, 1.0] }
    ]
}*/

float hand(vec2 p, float turn, float reach, float width) {
    float a = turn * 6.2831853;
    vec2 along = vec2(sin(a), cos(a));
    float t = clamp(dot(p, along), -0.04, reach);
    return smoothstep(width, width - 0.003, length(p - along * t));
}

void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    float seconds = smoothSeconds ? DATE.w : floor(DATE.w);
    float around = atan(p.x, p.y) / 6.2831853;
    float minuteMark = abs(fract(around * 60.0 + 0.5) - 0.5) / 60.0 * 6.2831853 * length(p);
    float hourMark = abs(fract(around * 12.0 + 0.5) - 0.5) / 12.0 * 6.2831853 * length(p);
    float rim = smoothstep(0.40, 0.402, length(p)) * smoothstep(0.43, 0.428, length(p));
    float bigRim = smoothstep(0.37, 0.372, length(p)) * smoothstep(0.43, 0.428, length(p));
    float face = rim * smoothstep(0.003, 0.0015, minuteMark) * 0.5 + bigRim * smoothstep(0.007, 0.005, hourMark);
    float hands = max(hand(p, mod(seconds / 43200.0, 1.0), 0.22, 0.012), hand(p, mod(seconds / 3600.0, 1.0), 0.33, 0.008));
    float second = max(hand(p, mod(seconds / 60.0, 1.0), 0.36, 0.004), smoothstep(0.018, 0.015, length(p)));
    vec3 colour = handColor.rgb * max(face, hands);
    colour = mix(colour, secondColor.rgb, second);
    gl_FragColor = vec4(colour, 1.0);
}
