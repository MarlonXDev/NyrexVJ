#include "nyrexvj_plugin.h"
#include "test_env.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PARAM_PROBE 0
#define PARAM_LEVEL 1
#define PARAM_COUNT_VALUE 2
#define PARAM_CHOICE 3
#define PARAM_ON 4
#define PARAM_TEXT 5
#define PARAM_TOTAL 6

typedef struct TypedInstance {
    uint32_t source;
    uint32_t probe;
    double level;
    double count;
    double choice;
    double on;
    char text[NYREXVJ_PLUGIN_MAX_STRING];
    uint32_t sets;
} TypedInstance;

static const char* const kProbes[6] = {"level", "count", "choice", "on", "text", "sets"};
static const char* const kChoices[3] = {"a", "b", "c"};
static char g_names[NYREXVJ_PLUGIN_MAX_SOURCES_V12][16];

static const char* fault(void)
{
    static char buffer[64];
    const char* text = nvj_env_text("NVJ_TYPED_FAULT", buffer, sizeof(buffer));
    return text == NULL ? "" : text;
}

static uint32_t source_total(void)
{
    char buffer[16];
    const char* text = nvj_env_text("NVJ_TYPED_SOURCES", buffer, sizeof(buffer));
    int value = text == NULL ? 2 : atoi(text);
    if (value < 1) {
        value = 1;
    }
    return (uint32_t)value;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || index >= source_total()) {
        return NVJ_FAILED;
    }
    if (index == 0u) {
        out->id = "echo";
        out->name = "Echo";
        out->parameter_count = strcmp(fault(), "toomanyparams") == 0 ? 17u : PARAM_TOTAL;
    } else {
        sprintf(g_names[index % NYREXVJ_PLUGIN_MAX_SOURCES_V12], "filler%u", (unsigned)index);
        out->id = g_names[index % NYREXVJ_PLUGIN_MAX_SOURCES_V12];
        out->name = out->id;
        out->parameter_count = 0u;
    }
    out->kind = NVJ_SOURCE_MODULATION;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    uint32_t i;
    if (out == NULL || source_index != 0u) {
        return NVJ_FAILED;
    }
    if (strcmp(fault(), "infofail") == 0 && parameter_index == 2u) {
        return NVJ_FAILED;
    }
    if (parameter_index >= PARAM_TOTAL) {
        if (strcmp(fault(), "toomanyparams") == 0 && parameter_index < 17u) {
            memset(out, 0, sizeof(*out));
            out->size = sizeof(*out);
            out->id = "extra";
            out->name = "Extra";
            out->type = NVJ_PARAM_FLOAT;
            out->maximum = 1.0;
            return NVJ_OK;
        }
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    switch (parameter_index) {
    case PARAM_PROBE:
        out->id = "probe";
        out->name = "Output";
        out->type = NVJ_PARAM_ENUM;
        out->enum_count = 6u;
        for (i = 0; i < 6u; ++i) {
            out->enum_names[i] = kProbes[i];
        }
        break;
    case PARAM_LEVEL:
        out->id = "level";
        out->name = "Level";
        out->type = NVJ_PARAM_FLOAT;
        out->minimum = 0.0;
        out->maximum = 1.0;
        out->default_number = 0.25;
        out->unit = "x";
        out->description = "A float between 0 and 1";
        break;
    case PARAM_COUNT_VALUE:
        out->id = strcmp(fault(), "dupid") == 0 ? "level" : "count";
        out->name = "Count";
        out->type = strcmp(fault(), "badtype") == 0 ? 42u : NVJ_PARAM_INTEGER;
        out->minimum = 0.0;
        out->maximum = 10.0;
        out->default_number = 3.0;
        break;
    case PARAM_CHOICE:
        out->id = "choice";
        out->name = "Choice";
        out->type = NVJ_PARAM_ENUM;
        out->enum_count = strcmp(fault(), "toomanyenum") == 0 ? 9u : 3u;
        for (i = 0; i < 3u; ++i) {
            out->enum_names[i] = kChoices[i];
        }
        for (i = 3u; i < out->enum_count && i < NYREXVJ_PLUGIN_MAX_ENUM_VALUES; ++i) {
            out->enum_names[i] = "more";
        }
        out->default_number = 1.0;
        break;
    case PARAM_ON:
        out->id = "on";
        out->name = "On";
        out->type = NVJ_PARAM_BOOLEAN;
        break;
    default:
        out->id = "text";
        out->name = "Text";
        out->type = NVJ_PARAM_STRING;
        out->default_text = "hi";
        break;
    }
    if (strcmp(fault(), "overflow") == 0 && parameter_index == 1u) {
        memset(out, 0xAA, sizeof(*out) + 16u);
    }
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    TypedInstance* self;
    if (host == NULL || source_index >= source_total()) {
        return NULL;
    }
    self = (TypedInstance*)calloc(1, sizeof(TypedInstance));
    if (self == NULL) {
        return NULL;
    }
    self->source = source_index;
    self->level = 0.25;
    self->count = 3.0;
    self->choice = 1.0;
    strcpy(self->text, "hi");
    return self;
}

static void destroy(void* instance)
{
    free(instance);
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    TypedInstance* self = (TypedInstance*)instance;
    if (self == NULL || value == NULL || self->source != 0u) {
        return NVJ_FAILED;
    }
    if (strcmp(fault(), "setcrash") == 0 && index == PARAM_ON && value->number >= 0.5) {
        volatile int* volatile nothing = NULL;
        *nothing = 1;
    }
    if (strcmp(fault(), "setfail") == 0 && index == PARAM_COUNT_VALUE) {
        return NVJ_FAILED;
    }
    self->sets += 1u;
    switch (index) {
    case PARAM_PROBE:
        if (value->type != NVJ_PARAM_ENUM || value->number < 0.0 || value->number > 5.0) {
            return NVJ_FAILED;
        }
        self->probe = (uint32_t)value->number;
        return NVJ_OK;
    case PARAM_LEVEL:
        if (value->type != NVJ_PARAM_FLOAT) {
            return NVJ_FAILED;
        }
        self->level = value->number;
        return NVJ_OK;
    case PARAM_COUNT_VALUE:
        if (value->type != NVJ_PARAM_INTEGER) {
            return NVJ_FAILED;
        }
        self->count = value->number;
        return NVJ_OK;
    case PARAM_CHOICE:
        if (value->type != NVJ_PARAM_ENUM) {
            return NVJ_FAILED;
        }
        self->choice = value->number;
        return NVJ_OK;
    case PARAM_ON:
        if (value->type != NVJ_PARAM_BOOLEAN) {
            return NVJ_FAILED;
        }
        self->on = value->number >= 0.5 ? 1.0 : 0.0;
        return NVJ_OK;
    case PARAM_TEXT:
        if (value->type != NVJ_PARAM_STRING) {
            return NVJ_FAILED;
        }
        memcpy(self->text, value->text, sizeof(self->text));
        self->text[sizeof(self->text) - 1u] = '\0';
        return NVJ_OK;
    default:
        return NVJ_FAILED;
    }
}

static int32_t modulation(void* instance, double time, double delta, float* value)
{
    TypedInstance* self = (TypedInstance*)instance;
    double result = 0.0;
    (void)time;
    (void)delta;
    if (self == NULL || value == NULL) {
        return NVJ_FAILED;
    }
    if (self->source != 0u) {
        *value = (float)self->source / 32.0f;
        return NVJ_OK;
    }
    switch (self->probe) {
    case 0:
        result = self->level;
        break;
    case 1:
        result = self->count / 10.0;
        break;
    case 2:
        result = self->choice / 2.0;
        break;
    case 3:
        result = self->on;
        break;
    case 4:
        result = (double)strlen(self->text) / 63.0;
        break;
    default:
        result = (double)self->sets / 16.0;
        break;
    }
    *value = (float)(result < 0.0 ? 0.0 : (result > 1.0 ? 1.0 : result));
    return NVJ_OK;
}

NYREXVJ_PLUGIN_EXPORT int32_t nyrexvj_plugin_entry(const NvjHost* host, NvjPlugin* plugin)
{
    if (host == NULL || plugin == NULL) {
        return NVJ_FAILED;
    }
    plugin->size = sizeof(NvjPlugin);
    plugin->api_major = NYREXVJ_PLUGIN_API_MAJOR;
    plugin->api_minor = NYREXVJ_PLUGIN_API_MINOR;
    plugin->id = "test-typed";
    plugin->name = "Test Typed Parameters";
    plugin->version = "1.0.0";
    plugin->source_count = source_total();
    plugin->get_source = get_source;
    plugin->create = create;
    plugin->destroy = destroy;
    plugin->modulation = modulation;
    plugin->frame = NULL;
    plugin->get_parameter_info = get_parameter_info;
    plugin->set_parameter = strcmp(fault(), "nosetter") == 0 ? NULL : set_parameter;
    plugin->sync_update = NULL;
    return NVJ_OK;
}
