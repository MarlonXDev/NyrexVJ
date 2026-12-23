#include "nyrexvj_plugin.h"
#include "test_env.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#define EFFECT_SLEEP(ms) Sleep(ms)
#else
#include <unistd.h>
#define EFFECT_SLEEP(ms) usleep((useconds_t)(ms) * 1000u)
#endif

#define PARAM_GAIN 0
#define PARAM_MARK 1
#define PARAM_COUNT_VALUE 2
#define PARAM_MODE 3
#define PARAM_TEXT 4
#define PARAM_TOTAL 5

typedef struct EffectInstance {
    double gain;
    double mark;
    double count;
    double mode;
    uint32_t calls;
    uint32_t sets;
} EffectInstance;

static const char* const kModes[2] = {"copy", "swap"};

static const char* fault(void)
{
    static char buffer[64];
    const char* text = nvj_env_text("NVJ_EFFECT_FAULT", buffer, sizeof(buffer));
    return text == NULL ? "" : text;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "mix";
    out->name = "Mix";
    out->kind = NVJ_SOURCE_EFFECT_VIDEO;
    out->parameter_count = PARAM_TOTAL;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    uint32_t i;
    if (out == NULL || source_index != 0u || parameter_index >= PARAM_TOTAL) {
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
        out->maximum = 1.0;
        out->default_number = 1.0;
        break;
    case PARAM_MARK:
        out->id = "mark";
        out->name = "Mark";
        out->type = NVJ_PARAM_BOOLEAN;
        out->default_number = 0.0;
        break;
    case PARAM_COUNT_VALUE:
        out->id = "count";
        out->name = "Count";
        out->type = NVJ_PARAM_INTEGER;
        out->minimum = 0.0;
        out->maximum = 10.0;
        out->default_number = 0.0;
        break;
    case PARAM_MODE:
        out->id = "mode";
        out->name = "Mode";
        out->type = NVJ_PARAM_ENUM;
        out->enum_count = 2u;
        for (i = 0; i < 2u; ++i) {
            out->enum_names[i] = kModes[i];
        }
        break;
    default:
        out->id = "text";
        out->name = "Text";
        out->type = NVJ_PARAM_STRING;
        out->default_text = "x";
        break;
    }
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    EffectInstance* self;
    if (host == NULL || source_index != 0u || strcmp(fault(), "createfail") == 0) {
        return NULL;
    }
    self = (EffectInstance*)calloc(1, sizeof(EffectInstance));
    if (self == NULL) {
        return NULL;
    }
    self->gain = 1.0;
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
    self->sets += 1u;
    if (strcmp(fault(), "setfail") == 0 && index == PARAM_COUNT_VALUE && value->number > 5.0) {
        return NVJ_FAILED;
    }
    switch (index) {
    case PARAM_GAIN:
        self->gain = value->number;
        return NVJ_OK;
    case PARAM_MARK:
        self->mark = value->number;
        return NVJ_OK;
    case PARAM_COUNT_VALUE:
        self->count = value->number;
        return NVJ_OK;
    case PARAM_MODE:
        self->mode = value->number;
        return NVJ_OK;
    case PARAM_TEXT:
        return NVJ_OK;
    default:
        return NVJ_FAILED;
    }
}

static void crash_now(void)
{
    volatile int* volatile nothing = NULL;
    *nothing = 1;
}

static int crash_once_pending(void)
{
    char buffer[512];
    const char* marker = nvj_env_text("NVJ_EFFECT_MARKER", buffer, sizeof(buffer));
    FILE* file;
    if (marker == NULL || marker[0] == '\0') {
        return 0;
    }
    file = fopen(marker, "rb");
    if (file != NULL) {
        fclose(file);
        return 0;
    }
    file = fopen(marker, "wb");
    if (file != NULL) {
        fclose(file);
    }
    return 1;
}

static uint8_t clamp8(double value)
{
    if (value < 0.0) {
        return 0u;
    }
    if (value > 255.0) {
        return 255u;
    }
    return (uint8_t)(value + 0.5);
}

static int32_t process_frame(void* instance, NvjEffectFrame* frame)
{
    EffectInstance* self = (EffectInstance*)instance;
    const char* mode = fault();
    uint32_t x;
    uint32_t y;
    if (self == NULL || frame == NULL || frame->input == NULL || frame->output == NULL) {
        return NVJ_FAILED;
    }
    self->calls += 1u;
    if (strcmp(mode, "fail") == 0) {
        return NVJ_FAILED;
    }
    if (strcmp(mode, "failthird") == 0 && self->calls == 3u) {
        return NVJ_FAILED;
    }
    if (strcmp(mode, "crash") == 0) {
        crash_now();
    }
    if (strcmp(mode, "crashonce") == 0 && crash_once_pending()) {
        crash_now();
    }
    if (strcmp(mode, "slow") == 0) {
        EFFECT_SLEEP(400);
    }
    if (strcmp(mode, "delay") == 0) {
        EFFECT_SLEEP(40);
    }
    if (strcmp(mode, "framechange") == 0) {
        frame->width += 1u;
        return NVJ_OK;
    }
    if (strcmp(mode, "pixelformat") == 0) {
        frame->pixel_format = 99u;
        return NVJ_OK;
    }
    if (strcmp(mode, "untouched") == 0) {
        return NVJ_OK;
    }
    if (frame->pixel_format != NVJ_PIXEL_RGBA8_STRAIGHT || frame->flags != 0u || frame->stride != frame->width * 4u || frame->width == 0u || frame->height == 0u) {
        return NVJ_FAILED;
    }
    for (y = 0; y < frame->height; ++y) {
        const uint8_t* in = frame->input + (size_t)y * frame->stride;
        uint8_t* out = frame->output + (size_t)y * frame->stride;
        for (x = 0; x < frame->width; ++x) {
            const uint8_t r = in[x * 4u + 0u];
            const uint8_t g = in[x * 4u + 1u];
            const uint8_t b = in[x * 4u + 2u];
            const uint8_t a = in[x * 4u + 3u];
            if (self->mode >= 0.5) {
                out[x * 4u + 0u] = clamp8((double)b * self->gain);
                out[x * 4u + 1u] = clamp8((double)g * self->gain);
                out[x * 4u + 2u] = clamp8((double)r * self->gain + self->count);
            } else {
                out[x * 4u + 0u] = clamp8((double)r * self->gain);
                out[x * 4u + 1u] = clamp8((double)g * self->gain);
                out[x * 4u + 2u] = clamp8((double)b * self->gain + self->count);
            }
            out[x * 4u + 3u] = a;
        }
    }
    if (self->mark >= 0.5) {
        for (x = 0; x < frame->width; ++x) {
            uint8_t* out = frame->output + (size_t)x * 4u;
            out[0] = 255u;
            out[1] = 0u;
            out[2] = 255u;
            out[3] = 255u;
        }
    }
    if (strcmp(mode, "guard") == 0) {
        memset(frame->output + (size_t)frame->stride * frame->height, 0x11, 8u);
    }
    return NVJ_OK;
}

NYREXVJ_PLUGIN_EXPORT int32_t nyrexvj_plugin_entry(const NvjHost* host, NvjPlugin* plugin)
{
    if (host == NULL || plugin == NULL || plugin->size < sizeof(NvjPlugin) || strcmp(fault(), "entryfail") == 0) {
        return NVJ_FAILED;
    }
    plugin->size = sizeof(NvjPlugin);
    plugin->api_major = NYREXVJ_PLUGIN_API_MAJOR;
    plugin->api_minor = NYREXVJ_PLUGIN_API_MINOR;
    plugin->id = "test-effect";
    plugin->name = "Test Effect";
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
    plugin->process_frame = strcmp(fault(), "noprocess") == 0 ? NULL : process_frame;
    return NVJ_OK;
}
