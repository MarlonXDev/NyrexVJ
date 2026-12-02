#include "nyrexvj_plugin.h"

#include <stdlib.h>
#include <string.h>

#define PARAM_TEMPO 0
#define PARAM_PEERS 1
#define PARAM_CONNECTED 2
#define PARAM_COUNT 3

typedef struct SyncInstance {
    const NvjHost* host;
    double tempo;
    double beat;
    uint32_t peers;
    uint32_t connected;
    uint32_t playing;
} SyncInstance;

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjSourceInfo) || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "session";
    out->name = "Simulated session";
    out->kind = NVJ_SOURCE_SYNC;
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
    switch (parameter_index) {
    case PARAM_TEMPO:
        out->id = "tempo";
        out->name = "Session tempo";
        out->type = NVJ_PARAM_FLOAT;
        out->minimum = 40.0;
        out->maximum = 240.0;
        out->default_number = 124.0;
        out->unit = "BPM";
        out->description = "The tempo of the simulated session";
        break;
    case PARAM_PEERS:
        out->id = "peers";
        out->name = "Other participants";
        out->type = NVJ_PARAM_INTEGER;
        out->minimum = 0.0;
        out->maximum = 16.0;
        out->default_number = 1.0;
        out->description = "How many other participants the session has";
        break;
    default:
        out->id = "connected";
        out->name = "Connected";
        out->type = NVJ_PARAM_BOOLEAN;
        out->default_number = 1.0;
        out->description = "Turn off to simulate a lost connection";
        break;
    }
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    SyncInstance* self;
    if (host == NULL || source_index != 0u) {
        return NULL;
    }
    self = (SyncInstance*)calloc(1, sizeof(SyncInstance));
    if (self == NULL) {
        return NULL;
    }
    self->host = host;
    self->tempo = 124.0;
    self->peers = 1u;
    self->connected = 1u;
    self->playing = 1u;
    return self;
}

static void destroy(void* instance)
{
    free(instance);
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    SyncInstance* self = (SyncInstance*)instance;
    if (self == NULL || value == NULL) {
        return NVJ_FAILED;
    }
    switch (index) {
    case PARAM_TEMPO:
        if (value->type != NVJ_PARAM_FLOAT || !(value->number >= 40.0 && value->number <= 240.0)) {
            return NVJ_FAILED;
        }
        self->tempo = value->number;
        return NVJ_OK;
    case PARAM_PEERS:
        if (value->type != NVJ_PARAM_INTEGER || value->number < 0.0 || value->number > 16.0) {
            return NVJ_FAILED;
        }
        self->peers = (uint32_t)value->number;
        return NVJ_OK;
    case PARAM_CONNECTED:
        if (value->type != NVJ_PARAM_BOOLEAN) {
            return NVJ_FAILED;
        }
        self->connected = value->number >= 0.5 ? 1u : 0u;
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
    if ((request->flags & NVJ_SYNC_REQUEST_TEMPO) != 0u && request->set_bpm >= 40.0 && request->set_bpm <= 240.0) {
        self->tempo = request->set_bpm;
    }
    if ((request->flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u) {
        self->playing = request->set_playing != 0u ? 1u : 0u;
    }
    delta = request->delta;
    if (delta < 0.0 || delta > 1.0) {
        delta = 0.0;
    }
    self->beat += delta * self->tempo / 60.0;

    state->size = sizeof(*state);
    state->bpm = self->tempo;
    state->beat = self->beat;
    state->quantum = request->quantum;
    state->age = 0.0;
    state->playing = self->playing;
    if (self->connected == 0u) {
        state->status = NVJ_SYNC_OFFLINE;
        state->flags = 0u;
        state->participants = 0u;
        return NVJ_OK;
    }
    state->status = self->peers > 0u ? NVJ_SYNC_ACTIVE : NVJ_SYNC_ALONE;
    state->participants = self->peers + 1u;
    state->flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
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
    plugin->id = "nyrexvj-example-sync";
    plugin->name = "Example Sync Provider";
    plugin->version = "1.0.0";
    plugin->source_count = 1u;
    plugin->get_source = get_source;
    plugin->create = create;
    plugin->destroy = destroy;
    plugin->modulation = NULL;
    plugin->frame = NULL;
    plugin->get_parameter_info = get_parameter_info;
    plugin->set_parameter = set_parameter;
    plugin->sync_update = sync_update;
    return NVJ_OK;
}
