/*{
    "DESCRIPTION": "Every press of Burst sends one ring outwards. The rings live in a buffer",
    "CREDIT": "NyrexVJ example, MIT licence",
    "ISFVSN": "2.0",
    "CATEGORIES": ["Generator"],
    "INPUTS": [
        { "NAME": "burst", "LABEL": "Burst", "TYPE": "event" },
        { "NAME": "speed", "LABEL": "Speed", "TYPE": "float", "MIN": 0.1, "MAX": 2.0, "DEFAULT": 0.6 },
        { "NAME": "tint", "LABEL": "Colour", "TYPE": "color", "DEFAULT": [0.4, 1.0, 0.7, 1.0] }
    ],
    "PASSES": [
        { "TARGET": "ages", "PERSISTENT": true, "FLOAT": true, "WIDTH": "$WIDTH/4", "HEIGHT": "$HEIGHT/4" },
        { }
    ]
}*/

const float SLOTS = 8.0;

vec4 slotAt(float index) {
    return IMG_NORM_PIXEL(ages, vec2((index + 0.5) / SLOTS, 0.5));
}

void main() {
    if (PASSINDEX == 0) {
        float slot = floor(isf_FragNormCoord.x * SLOTS);
        vec4 mine = slotAt(slot);
        if (burst) {
            mine = slot < 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : slotAt(slot - 1.0);
        } else {
            mine.g += TIMEDELTA * speed;
        }
        gl_FragColor = mine;
        return;
    }
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    float light = 0.0;
    for (int i = 0; i < 8; ++i) {
        vec4 ring = slotAt(float(i));
        float width = 0.006 + ring.g * 0.03;
        light += ring.r * smoothstep(width, 0.0, abs(length(p) - ring.g)) * smoothstep(1.2, 0.0, ring.g);
    }
    gl_FragColor = vec4(tint.rgb * light + 0.02 * tint.rgb, 1.0);
}
