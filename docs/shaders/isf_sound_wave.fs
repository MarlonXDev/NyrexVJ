/*{
    "DESCRIPTION": "Draws the wave of the sound as a glowing line and mirrors it below",
    "CREDIT": "NyrexVJ example, MIT licence",
    "ISFVSN": "2.0",
    "CATEGORIES": ["Generator", "Audio"],
    "INPUTS": [
        { "NAME": "waveImage", "TYPE": "audio" },
        { "NAME": "height", "LABEL": "Height", "TYPE": "float", "MIN": 0.1, "MAX": 2.0, "DEFAULT": 1.0 },
        { "NAME": "lineWidth", "LABEL": "Line width", "TYPE": "float", "MIN": 0.001, "MAX": 0.03, "DEFAULT": 0.004 },
        { "NAME": "glow", "LABEL": "Glow", "TYPE": "float", "MIN": 0.0, "MAX": 1.0, "DEFAULT": 0.5 },
        { "NAME": "lineColor", "LABEL": "Colour", "TYPE": "color", "DEFAULT": [0.25, 0.8, 1.0, 1.0] }
    ]
}*/

float lineAt(vec2 uv, float side) {
    float wave = IMG_NORM_PIXEL(waveImage, vec2(uv.x, 0.0)).r - 0.5;
    float distanceToLine = abs(uv.y - 0.5 - wave * height * side);
    float core = 1.0 - smoothstep(lineWidth * 0.5, lineWidth * 1.5, distanceToLine);
    return core + glow * 0.012 / (distanceToLine + 0.02);
}

void main() {
    vec2 uv = isf_FragNormCoord;
    float edge = smoothstep(0.0, 0.12, uv.x) * smoothstep(1.0, 0.88, uv.x);
    float front = lineAt(uv, 1.0) * edge;
    float back = lineAt(uv, -1.0) * edge * 0.35;
    vec3 colour = lineColor.rgb * front + lineColor.brg * back;
    gl_FragColor = vec4(colour, clamp(front + back, 0.0, 1.0));
}
