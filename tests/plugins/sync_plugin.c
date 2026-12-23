#include "nyrexvj_plugin.h"
#include "test_env.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

#define MODE_ACTIVE 0
#define MODE_ALONE 1
#define MODE_CONNECTING 2
#define MODE_OFFLINE 3
#define MODE_CRASH 4
#define MODE_HANG 5
#define MODE_BADSTATUS 6
#define MODE_NAN 7

#define PARAM_MODE 0
#define PARAM_TEMPO 1
#define PARAM_PLAYING 2
#define PARAM_PEERS 3
#define PARAM_NAME 4
#define PARAM_COUNT 5

typedef struct SyncInstance {
    const NvjHost* host;
    uint32_t source;
    uint32_t mode;
    double tempo;
    uint32_t playing;
    uint32_t peers;
    char name[NYREXVJ_PLUGIN_MAX_STRING];
    double beat;
    double quantum;
    uint32_t tempo_sets;
    uint32_t transport_sets;
} SyncInstance;

static const char* const kModes[8] = {"active", "alone", "connecting", "offline", "crash", "hang", "badstatus", "nan"};

static void pause_ms(unsigned int ms)
{
#if defined(_WIN32)
    Sleep(ms);
#else
    struct timespec span;
    span.tv_sec = (time_t)(ms / 1000u);
    span.tv_nsec = (long)(ms % 1000u) * 1000000L;
    nanosleep(&span, NULL);
#endif
}

static int fault_is(const char* name)
{
    char buffer[64];
    const char* text = nvj_env_text("NVJ_SYNC_FAULT", buffer, sizeof(buffer));
    return text != NULL && strcmp(text, name) == 0;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || index >= 2u) {
        return NVJ_FAILED;
    }
    out->id = index == 0u ? "clock" : "fixed";
    out->name = index == 0u ? "Test clock" : "Fixed clock";
    out->kind = NVJ_SOURCE_SYNC;
    out->parameter_count = index == 0u ? PARAM_COUNT : 0u;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    uint32_t i;
    if (out == NULL || source_index != 0u || parameter_index >= PARAM_COUNT) {
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    switch (parameter_index) {
    case PARAM_MODE:
        out->id = "mode";
        out->name = "Mode";
        out->type = NVJ_PARAM_ENUM;
        out->enum_count = 8u;
        for (i = 0; i < 8u; ++i) {
            out->enum_names[i] = kModes[i];
        }
        out->default_number = MODE_ACTIVE;
        out->description = "What the test clock pretends to be";
        break;
    case PARAM_TEMPO:
        out->id = "tempo";
        out->name = "Network tempo";
        out->type = NVJ_PARAM_FLOAT;
        out->minimum = 20.0;
        out->maximum = 300.0;
        out->default_number = 120.0;
        out->unit = "BPM";
        break;
    case PARAM_PLAYING:
        out->id = "playing";
        out->name = "Playing";
        out->type = NVJ_PARAM_BOOLEAN;
        out->default_number = 0.0;
        break;
    case PARAM_PEERS:
        out->id = "peers";
        out->name = "Peers";
        out->type = NVJ_PARAM_INTEGER;
        out->minimum = 0.0;
        out->maximum = 8.0;
        out->default_number = 1.0;
        break;
    default:
        out->id = "name";
        out->name = "Session name";
        out->type = NVJ_PARAM_STRING;
        out->default_text = "test-session";
        break;
    }
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    SyncInstance* self;
    if (host == NULL || source_index >= 2u) {
        return NULL;
    }
    self = (SyncInstance*)calloc(1, sizeof(SyncInstance));
    if (self == NULL) {
        return NULL;
    }
    self->host = host;
    self->source = source_index;
    self->mode = MODE_ACTIVE;
    self->tempo = source_index == 0u ? 120.0 : 90.0;
    self->playing = source_index == 0u ? 0u : 1u;
    self->peers = 1u;
    self->quantum = 4.0;
    strcpy(self->name, "test-session");
    return self;
}

static void destroy(void* instance)
{
    free(instance);
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    SyncInstance* self = (SyncInstance*)instance;
    if (self == NULL || value == NULL || self->source != 0u) {
        return NVJ_FAILED;
    }
    switch (index) {
    case PARAM_MODE:
        if (value->type != NVJ_PARAM_ENUM || value->number < 0.0 || value->number > 7.0) {
            return NVJ_FAILED;
        }
        self->mode = (uint32_t)value->number;
        return NVJ_OK;
    case PARAM_TEMPO:
        if (value->type != NVJ_PARAM_FLOAT || !(value->number >= 20.0 && value->number <= 300.0)) {
            return NVJ_FAILED;
        }
        self->tempo = value->number;
        return NVJ_OK;
    case PARAM_PLAYING:
        if (value->type != NVJ_PARAM_BOOLEAN) {
            return NVJ_FAILED;
        }
        self->playing = value->number >= 0.5 ? 1u : 0u;
        return NVJ_OK;
    case PARAM_PEERS:
        if (value->type != NVJ_PARAM_INTEGER || value->number < 0.0 || value->number > 8.0) {
            return NVJ_FAILED;
        }
        self->peers = (uint32_t)value->number;
        return NVJ_OK;
    case PARAM_NAME:
        if (value->type != NVJ_PARAM_STRING) {
            return NVJ_FAILED;
        }
        memcpy(self->name, value->text, sizeof(self->name));
        self->name[sizeof(self->name) - 1u] = '\0';
        return NVJ_OK;
    default:
        return NVJ_FAILED;
    }
}

static int32_t sync_update(void* instance, const NvjSyncRequest* request, NvjSyncState* state)
{
    SyncInstance* self = (SyncInstance*)instance;
    double delta;
    if (self == NULL || request == NULL || state == NULL) {
        return NVJ_FAILED;
    }
    if (self->mode == MODE_CRASH) {
        volatile int* volatile nothing = NULL;
        *nothing = 1;
    }
    if (self->mode == MODE_HANG) {
        pause_ms(400u);
    }
    if ((request->flags & NVJ_SYNC_REQUEST_TEMPO) != 0u && request->set_bpm >= 20.0 && request->set_bpm <= 300.0 && self->source == 0u) {
        self->tempo = request->set_bpm;
        self->tempo_sets += 1u;
    }
    if ((request->flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u && self->source == 0u) {
        self->playing = request->set_playing != 0u ? 1u : 0u;
        self->transport_sets += 1u;
    }
    if (request->quantum >= 1.0 && request->quantum <= 16.0) {
        self->quantum = request->quantum;
    }
    delta = request->delta;
    if (delta < 0.0 || delta > 1.0) {
        delta = 0.0;
    }
    self->beat += delta * self->tempo / 60.0;

    state->size = sizeof(*state);
    state->flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
    state->bpm = self->tempo;
    state->beat = self->beat;
    state->quantum = self->quantum;
    state->age = 0.001;
    state->playing = self->playing;
    switch (self->mode) {
    case MODE_ALONE:
        state->status = NVJ_SYNC_ALONE;
        state->participants = 1u;
        break;
    case MODE_CONNECTING:
        state->status = NVJ_SYNC_CONNECTING;
        state->participants = 0u;
        state->flags = 0u;
        break;
    case MODE_OFFLINE:
        state->status = NVJ_SYNC_OFFLINE;
        state->participants = 0u;
        state->flags = 0u;
        break;
    case MODE_BADSTATUS:
        state->status = 99u;
        state->participants = 1u;
        break;
    case MODE_NAN:
        state->status = NVJ_SYNC_ACTIVE;
        state->participants = self->peers + 1u;
        state->bpm = NAN;
        break;
    default:
        state->status = NVJ_SYNC_ACTIVE;
        state->participants = self->peers + 1u;
        break;
    }
    if (fault_is("readonly")) {
        state->flags &= ~(NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT);
    }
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
    plugin->id = "test-sync";
    plugin->name = "Test Sync Provider";
    plugin->version = "1.0.0";
    plugin->source_count = 2u;
    plugin->get_source = get_source;
    plugin->create = create;
    plugin->destroy = destroy;
    plugin->modulation = NULL;
    plugin->frame = NULL;
    plugin->get_parameter_info = get_parameter_info;
    plugin->set_parameter = set_parameter;
    plugin->sync_update = fault_is("nosync") ? NULL : sync_update;
    return NVJ_OK;
}
