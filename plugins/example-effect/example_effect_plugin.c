#include "nyrexvj_plugin.h"

#include <stdlib.h>
#include <string.h>

#define PARAM_GAIN 0
#define PARAM_INVERT 1
#define PARAM_FLIP 2
#define PARAM_CHANNELS 3
#define PARAM_COUNT 4

enum {
    CHANNELS_ALL = 0,
    CHANNELS_RED = 1,
    CHANNELS_GREEN = 2,
    CHANNELS_BLUE = 3
};

typedef struct EffectInstance {
    double gain;
    double invert;
    uint32_t flip;
    uint32_t channels;
} EffectInstance;

static const char* const kChannelNames[4] = {"All", "Red", "Green", "Blue"};

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjSourceInfo) || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "tone";
    out->name = "Tone";
    out->kind = NVJ_SOURCE_EFFECT_VIDEO;
    out->parameter_count = PARAM_COUNT;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    uint32_t i;
    if (out == NULL || out->size < sizeof(NvjParameterInfo) || source_index != 0u || parameter_index >= PARAM_COUNT) {
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    switch (parameter_index) {
    case PARAM_GAIN:
        out->id = "gain";
        out->name = "Gain";
        out->type = NVJ_PARAM_FLOAT;
        out->minimum = 0.0;
        out->maximum = 2.0;
        out->default_number = 1.0;
        out->unit = "x";
        out->description = "Multiplies the colour of every pixel";
        break;
    case PARAM_INVERT:
        out->id = "invert";
        out->name = "Invert";
        out->type = NVJ_PARAM_FLOAT;
        out->minimum = 0.0;
        out->maximum = 1.0;
        out->default_number = 0.0;
        out->description = "Fades the colour to its negative";
        break;
    case PARAM_FLIP:
        out->id = "flip";
        out->name = "Flip upside down";
        out->type = NVJ_PARAM_BOOLEAN;
        out->default_number = 0.0;
        out->description = "Turns the picture upside down";
        break;
    default:
        out->id = "channels";
        out->name = "Channels";
        out->type = NVJ_PARAM_ENUM;
        out->enum_count = 4u;
        for (i = 0; i < 4u; ++i) {
            out->enum_names[i] = kChannelNames[i];
        }
        out->default_number = 0.0;
        out->description = "Keeps only one colour channel";
        break;
    }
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
    self->gain = 1.0;
    self->invert = 0.0;
    self->flip = 0u;
    self->channels = CHANNELS_ALL;
    return self;
}

static void destroy(void* instance)
{
    free(instance);
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    EffectInstance* self = (EffectInstance*)instance;
    if (self == NULL || value == NULL) {
        return NVJ_FAILED;
    }
    switch (index) {
    case PARAM_GAIN:
        if (value->type != NVJ_PARAM_FLOAT || !(value->number >= 0.0 && value->number <= 2.0)) {
            return NVJ_FAILED;
        }
        self->gain = value->number;
        return NVJ_OK;
    case PARAM_INVERT:
        if (value->type != NVJ_PARAM_FLOAT || !(value->number >= 0.0 && value->number <= 1.0)) {
            return NVJ_FAILED;
        }
        self->invert = value->number;
        return NVJ_OK;
    case PARAM_FLIP:
        if (value->type != NVJ_PARAM_BOOLEAN) {
            return NVJ_FAILED;
        }
        self->flip = value->number >= 0.5 ? 1u : 0u;
        return NVJ_OK;
    case PARAM_CHANNELS:
        if (value->type != NVJ_PARAM_ENUM || !(value->number >= 0.0 && value->number <= 3.0)) {
            return NVJ_FAILED;
        }
        self->channels = (uint32_t)(value->number + 0.5);
        return NVJ_OK;
    default:
        return NVJ_FAILED;
    }
}

static uint8_t tone(double value, double gain, double invert)
{
    double result = value * gain;
    if (result > 255.0) {
        result = 255.0;
    }
    result = result + (255.0 - 2.0 * result) * invert;
    if (result < 0.0) {
        result = 0.0;
    }
    if (result > 255.0) {
        result = 255.0;
    }
    return (uint8_t)(result + 0.5);
}

static int32_t process_frame(void* instance, NvjEffectFrame* frame)
{
    EffectInstance* self = (EffectInstance*)instance;
    uint32_t x;
    uint32_t y;
    if (self == NULL || frame == NULL || frame->input == NULL || frame->output == NULL || frame->pixel_format != NVJ_PIXEL_RGBA8_STRAIGHT || frame->stride < frame->width * 4u) {
        return NVJ_FAILED;
    }
    for (y = 0; y < frame->height; ++y) {
        const uint32_t source_row = self->flip != 0u ? frame->height - 1u - y : y;
        const uint8_t* in = frame->input + (size_t)source_row * frame->stride;
        uint8_t* out = frame->output + (size_t)y * frame->stride;
        for (x = 0; x < frame->width; ++x) {
            uint32_t c;
            for (c = 0; c < 3u; ++c) {
                const int keep = self->channels == CHANNELS_ALL || self->channels == c + 1u;
                out[x * 4u + c] = keep ? tone((double)in[x * 4u + c], self->gain, self->invert) : 0u;
            }
            out[x * 4u + 3u] = in[x * 4u + 3u];
        }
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
    plugin->id = "nyrexvj-example-effect";
    plugin->name = "Example Video Effect";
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
#ifdef NYREXVJ_CAP_EFFECT_GPU_PASSES
    plugin->describe_gpu_effect = NULL;
#endif
    return NVJ_OK;
}
