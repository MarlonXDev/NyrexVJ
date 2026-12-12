#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif

#include "nyrexvj_plugin.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PEER_VERSION 1
#define PEER_TYPE_STATE 1
#define PEER_TYPE_HELLO 2
#define PEER_TYPE_TEMPO 3
#define PEER_TYPE_TRANSPORT 4
#define PEER_FLAG_PLAYING 1
#define PEER_FLAG_TRANSPORT 2
#define PEER_SIZE 56
#define PEER_TIMEOUT 0.5
#define HELLO_INTERVAL 0.2
#define DRAIN_LIMIT 64

typedef struct PeerInstance {
    int sock;
    int hasTarget;
    struct sockaddr_in target;
    int haveData;
    uint32_t session;
    uint32_t lastSequence;
    uint32_t participants;
    uint32_t flags;
    double bpm;
    double beat;
    double measured;
    double received;
    double lastHello;
} PeerInstance;

static double mono(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1.0e-9;
}

static void put32(uint8_t* p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static void put64(uint8_t* p, uint64_t v)
{
    put32(p, (uint32_t)(v & 0xffffffffull));
    put32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t get32(const uint8_t* p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get64(const uint8_t* p)
{
    return (uint64_t)get32(p) | ((uint64_t)get32(p + 4) << 32);
}

static double getDouble(const uint8_t* p)
{
    uint64_t bits = get64(p);
    double v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static void putDouble(uint8_t* p, double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put64(p, bits);
}

static void sendPacket(PeerInstance* self, uint8_t type, double value)
{
    uint8_t data[PEER_SIZE];
    if (!self->hasTarget || self->sock < 0) {
        return;
    }
    memset(data, 0, sizeof(data));
    data[0] = 'N';
    data[1] = 'V';
    data[2] = 'P';
    data[3] = 'S';
    data[4] = PEER_VERSION;
    data[5] = type;
    putDouble(data + 48, value);
    sendto(self->sock, data, sizeof(data), MSG_DONTWAIT, (const struct sockaddr*)&self->target, sizeof(self->target));
}

static void take(PeerInstance* self, const uint8_t* data, double now)
{
    uint32_t session;
    uint32_t sequence;
    double bpm;
    double beat;
    if (data[0] != 'N' || data[1] != 'V' || data[2] != 'P' || data[3] != 'S' || data[4] != PEER_VERSION || data[5] != PEER_TYPE_STATE) {
        return;
    }
    session = get32(data + 8);
    sequence = get32(data + 12);
    bpm = getDouble(data + 24);
    beat = getDouble(data + 32);
    if (!(bpm >= 20.0 && bpm <= 300.0) || !(beat > -1.0e9 && beat < 1.0e12)) {
        return;
    }
    if (self->haveData && session == self->session && (int32_t)(sequence - self->lastSequence) <= 0) {
        return;
    }
    self->session = session;
    self->lastSequence = sequence;
    self->participants = get32(data + 16);
    self->flags = (uint32_t)data[6];
    self->bpm = bpm;
    self->beat = beat;
    self->measured = (double)get64(data + 40) * 1.0e-9;
    self->received = now;
    self->haveData = 1;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "peer";
    out->name = "Loopback peer";
    out->kind = NVJ_SOURCE_SYNC;
    out->parameter_count = 1u;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    if (out == NULL || source_index != 0u || parameter_index != 0u) {
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    out->id = "port";
    out->name = "Peer port";
    out->type = NVJ_PARAM_INTEGER;
    out->minimum = 0.0;
    out->maximum = 65535.0;
    out->default_number = 0.0;
    out->description = "UDP port of the peer on 127.0.0.1, 0 for none";
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    PeerInstance* self;
    struct sockaddr_in any;
    if (host == NULL || source_index != 0u) {
        return NULL;
    }
    self = (PeerInstance*)calloc(1, sizeof(PeerInstance));
    if (self == NULL) {
        return NULL;
    }
    self->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (self->sock < 0) {
        free(self);
        return NULL;
    }
    memset(&any, 0, sizeof(any));
    any.sin_family = AF_INET;
    any.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    any.sin_port = 0;
    if (bind(self->sock, (struct sockaddr*)&any, sizeof(any)) != 0) {
        close(self->sock);
        free(self);
        return NULL;
    }
    return self;
}

static void destroy(void* instance)
{
    PeerInstance* self = (PeerInstance*)instance;
    if (self != NULL) {
        if (self->sock >= 0) {
            close(self->sock);
        }
        free(self);
    }
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    PeerInstance* self = (PeerInstance*)instance;
    if (self == NULL || value == NULL || index != 0u || value->type != NVJ_PARAM_INTEGER || value->number < 0.0 || value->number > 65535.0) {
        return NVJ_FAILED;
    }
    self->haveData = 0;
    self->hasTarget = value->number >= 1.0;
    if (self->hasTarget) {
        memset(&self->target, 0, sizeof(self->target));
        self->target.sin_family = AF_INET;
        self->target.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        self->target.sin_port = htons((uint16_t)value->number);
        sendPacket(self, PEER_TYPE_HELLO, 0.0);
        self->lastHello = mono();
    }
    return NVJ_OK;
}

static void crash_once_on_tempo(void)
{
    const char* path = getenv("NVJ_NET_SYNC_CRASH_MARK");
    FILE* marker;
    if (path == NULL || path[0] == '\0') {
        return;
    }
    marker = fopen(path, "rb");
    if (marker != NULL) {
        fclose(marker);
        return;
    }
    marker = fopen(path, "wb");
    if (marker != NULL) {
        fclose(marker);
    }
    abort();
}

static int32_t sync_update(void* instance, const NvjSyncRequest* request, NvjSyncState* state)
{
    PeerInstance* self = (PeerInstance*)instance;
    uint8_t data[128];
    double now;
    int i;
    if (self == NULL || request == NULL || state == NULL) {
        return NVJ_FAILED;
    }
    now = mono();
    if ((request->flags & NVJ_SYNC_REQUEST_TEMPO) != 0u) {
        crash_once_on_tempo();
    }
    if ((request->flags & NVJ_SYNC_REQUEST_TEMPO) != 0u) {
        sendPacket(self, PEER_TYPE_TEMPO, request->set_bpm);
    }
    if ((request->flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u) {
        sendPacket(self, PEER_TYPE_TRANSPORT, request->set_playing != 0u ? 1.0 : 0.0);
    }
    for (i = 0; i < DRAIN_LIMIT; ++i) {
        ssize_t n = recvfrom(self->sock, data, sizeof(data), MSG_DONTWAIT, NULL, NULL);
        if (n < 0) {
            break;
        }
        if (n == PEER_SIZE) {
            take(self, data, now);
        }
    }
    if (self->hasTarget && (!self->haveData || now - self->received > PEER_TIMEOUT) && now - self->lastHello >= HELLO_INTERVAL) {
        sendPacket(self, PEER_TYPE_HELLO, 0.0);
        self->lastHello = now;
    }
    memset(state, 0, sizeof(*state));
    state->size = sizeof(*state);
    state->quantum = request->quantum;
    if (!self->hasTarget || !self->haveData) {
        state->status = self->hasTarget ? NVJ_SYNC_CONNECTING : NVJ_SYNC_OFFLINE;
        return NVJ_OK;
    }
    if (now - self->received > PEER_TIMEOUT) {
        state->status = NVJ_SYNC_OFFLINE;
        return NVJ_OK;
    }
    state->status = self->participants >= 2u ? NVJ_SYNC_ACTIVE : NVJ_SYNC_ALONE;
    state->participants = self->participants;
    state->flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
    if ((self->flags & PEER_FLAG_TRANSPORT) != 0u) {
        state->flags |= NVJ_SYNC_HAS_TRANSPORT;
    }
    state->bpm = self->bpm;
    state->beat = self->beat;
    state->age = now > self->measured ? now - self->measured : 0.0;
    state->playing = (self->flags & PEER_FLAG_PLAYING) != 0u ? 1u : 0u;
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
    plugin->id = "test-net-sync";
    plugin->name = "Loopback Peer Sync";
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
