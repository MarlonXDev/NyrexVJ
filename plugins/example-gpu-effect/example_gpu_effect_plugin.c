#include "nyrexvj_plugin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PARAM_SHIFT 0
#define PARAM_ECHO 1
#define PARAM_COUNT 2

typedef struct EffectInstance {
    double shift;
    double echo;
    uint8_t* previous;
    size_t previous_bytes;
} EffectInstance;

static const char* const kPass =
    "vec4 pass(vec2 uv) {\n"
    "    float shift = uParam.x * 0.02;\n"
    "    vec4 c = texture(uPrevious, uv);\n"
    "    float r = texture(uPrevious, uv + vec2(shift, 0.0)).r;\n"
    "    float b = texture(uPrevious, uv - vec2(shift, 0.0)).b;\n"
    "    vec4 now = vec4(min(r, c.a), c.g, min(b, c.a), c.a);\n"
    "    vec4 before = texture(uFeedback, uv);\n"
    "    return mix(now, max(now, before), uParam.y * 0.9);\n"
    "}\n";

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjSourceInfo) || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "split";
    out->name = "Colour Split";
    out->kind = NVJ_SOURCE_EFFECT_VIDEO;
    out->parameter_count = PARAM_COUNT;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjParameterInfo) || source_index != 0u || parameter_index >= PARAM_COUNT) {
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    out->type = NVJ_PARAM_FLOAT;
    out->minimum = 0.0;
    out->maximum = 1.0;
    if (parameter_index == PARAM_SHIFT) {
        out->id = "shift";
        out->name = "Shift";
        out->default_number = 0.3;
        out->description = "Moves red to the right and blue to the left";
    } else {
        out->id = "echo";
        out->name = "Echo";
        out->default_number = 0.0;
        out->description = "Keeps the brightest colour of the last pictures";
    }
    return NVJ_OK;
}

static int32_t describe_gpu_effect(uint32_t source_index, NvjGpuEffect* out)
{
    if (out == NULL || out->size < sizeof(NvjGpuEffect) || source_index != 0u) {
        return NVJ_FAILED;
    }
    out->pass_count = 1u;
    out->passes[0].fragment = kPass;
    out->passes[0].scale = 1.0f;
    out->passes[0].flags = NVJ_GPU_PASS_FEEDBACK;
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    EffectInstance* self;
    if (host == NULL || source_index != 0u) {
        return NULL;
    }
    self = (EffectInstance*)calloc(1, sizeof(EffectInstance));
    if (self == NULL) {
        return NULL;
    }
    self->shift = 0.3;
    return self;
}

static void destroy(void* instance)
{
    EffectInstance* self = (EffectInstance*)instance;
    if (self != NULL) {
        free(self->previous);
        free(self);
    }
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    EffectInstance* self = (EffectInstance*)instance;
    if (self == NULL || value == NULL || value->type != NVJ_PARAM_FLOAT || !(value->number >= 0.0 && value->number <= 1.0)) {
        return NVJ_FAILED;
    }
    if (index == PARAM_SHIFT) {
        self->shift = value->number;
    } else if (index == PARAM_ECHO) {
        self->echo = value->number;
    } else {
        return NVJ_FAILED;
    }
    return NVJ_OK;
}

static uint8_t at(const NvjEffectFrame* frame, int32_t x, uint32_t y, uint32_t channel)
{
    if (x < 0) {
        x = 0;
    }
    if (x >= (int32_t)frame->width) {
        x = (int32_t)frame->width - 1;
    }
    return frame->input[(size_t)y * frame->stride + (size_t)x * 4u + channel];
}

static int32_t process_frame(void* instance, NvjEffectFrame* frame)
{
    EffectInstance* self = (EffectInstance*)instance;
    const size_t bytes = frame != NULL ? (size_t)frame->stride * frame->height : 0u;
    int32_t offset;
    uint32_t x;
    uint32_t y;
    if (self == NULL || frame == NULL || frame->input == NULL || frame->output == NULL || frame->pixel_format != NVJ_PIXEL_RGBA8_STRAIGHT || frame->stride < frame->width * 4u) {
        return NVJ_FAILED;
    }
    if (self->previous_bytes != bytes) {
        free(self->previous);
        self->previous = (uint8_t*)calloc(bytes, 1u);
        self->previous_bytes = self->previous != NULL ? bytes : 0u;
    }
    offset = (int32_t)lround(self->shift * 0.02 * (double)frame->width);
    for (y = 0; y < frame->height; ++y) {
        uint8_t* out = frame->output + (size_t)y * frame->stride;
        for (x = 0; x < frame->width; ++x) {
            uint8_t now[4];
            uint32_t c;
            now[0] = at(frame, (int32_t)x + offset, y, 0u);
            now[1] = at(frame, (int32_t)x, y, 1u);
            now[2] = at(frame, (int32_t)x - offset, y, 2u);
            now[3] = at(frame, (int32_t)x, y, 3u);
            for (c = 0; c < 4u; ++c) {
                double value = now[c];
                if (self->previous != NULL) {
                    const double before = self->previous[(size_t)y * frame->stride + x * 4u + c];
                    const double brighter = before > value ? before : value;
                    value = value + (brighter - value) * self->echo * 0.9;
                }
                out[x * 4u + c] = (uint8_t)(value + 0.5);
            }
        }
    }
    if (self->previous != NULL) {
        memcpy(self->previous, frame->output, bytes);
    }
    return NVJ_OK;
}

NYREXVJ_PLUGIN_EXPORT int32_t nyrexvj_plugin_entry(const NvjHost* host, NvjPlugin* plugin)
{
    if (host == NULL || plugin == NULL || plugin->size < sizeof(NvjPlugin)) {
        return NVJ_FAILED;
    }
    plugin->size = sizeof(NvjPlugin);
    plugin->api_major = NYREXVJ_PLUGIN_API_MAJOR;
    plugin->api_minor = NYREXVJ_PLUGIN_API_MINOR;
    plugin->id = "nyrexvj-example-gpu-effect";
    plugin->name = "Example Graphics Card Effect";
    plugin->version = "1.0.0";
    plugin->source_count = 1u;
    plugin->get_source = get_source;
    plugin->create = create;
    plugin->destroy = destroy;
    plugin->modulation = NULL;
    plugin->frame = NULL;
    plugin->get_parameter_info = get_parameter_info;
    plugin->set_parameter = set_parameter;
    plugin->sync_update = NULL;
    plugin->process_frame = process_frame;
    plugin->describe_gpu_effect = describe_gpu_effect;
    return NVJ_OK;
}
