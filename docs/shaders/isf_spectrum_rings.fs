/*{
    "DESCRIPTION": "The spectrum as bars around a circle, 48 bands of the sound",
    "CREDIT": "NyrexVJ example, MIT licence",
    "ISFVSN": "2.0",
    "CATEGORIES": ["Generator", "Audio"],
    "INPUTS": [
        { "NAME": "fftImage", "TYPE": "audioFFT", "MAX": 48 },
        { "NAME": "gain", "LABEL": "Gain", "TYPE": "float", "MIN": 0.2, "MAX": 4.0, "DEFAULT": 1.4 },
        { "NAME": "radius", "LABEL": "Radius", "TYPE": "float", "MIN": 0.05, "MAX": 0.4, "DEFAULT": 0.18 },
        { "NAME": "spin", "LABEL": "Spin", "TYPE": "float", "MIN": -1.0, "MAX": 1.0, "DEFAULT": 0.08 },
        { "NAME": "lowColor", "LABEL": "Inner colour", "TYPE": "color", "DEFAULT": [1.0, 0.2, 0.45, 1.0] },
        { "NAME": "highColor", "LABEL": "Outer colour", "TYPE": "color", "DEFAULT": [1.0, 0.8, 0.25, 1.0] }
    ]
}*/

void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    float bands = IMG_SIZE(fftImage).x;
    float turn = fract(atan(p.x, p.y) / 6.2831853 + 0.5 + TIME * spin);
    float mirrored = abs(turn * 2.0 - 1.0) * bands;
    float band = floor(mirrored);
    float level = IMG_NORM_PIXEL(fftImage, vec2((band + 0.5) / bands, 0.5)).r * gain;
    float reach = length(p) - radius;
    float height = 0.015 + level * 0.3;
    float inside = smoothstep(-0.003, 0.0, reach) * smoothstep(height, height - 0.004, reach);
    float gap = smoothstep(0.0, 0.12, fract(mirrored)) * smoothstep(1.0, 0.88, fract(mirrored));
    vec3 colour = mix(lowColor.rgb, highColor.rgb, clamp(reach / 0.32, 0.0, 1.0));
    float ring = smoothstep(0.004, 0.0, abs(reach + 0.012));
    float shown = inside * gap + ring;
    gl_FragColor = vec4(colour, shown);
}
