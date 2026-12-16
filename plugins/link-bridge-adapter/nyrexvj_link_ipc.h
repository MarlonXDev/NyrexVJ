#ifndef NYREXVJ_LINK_IPC_H
#define NYREXVJ_LINK_IPC_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NVJ_LINK_IPC_VERSION 1u
#define NVJ_LINK_IPC_DEFAULT_PORT 20812u
#define NVJ_LINK_IPC_HEADER_BYTES 16u
#define NVJ_LINK_IPC_MAX_PAYLOAD 128u
#define NVJ_LINK_IPC_READER_BYTES 4096u
#define NVJ_LINK_IPC_NAME_BYTES 32u
#define NVJ_LINK_IPC_HELLO_BYTES 48u
#define NVJ_LINK_IPC_STATE_BYTES 40u
#define NVJ_LINK_IPC_STATE_RATE_HZ 100u
#define NVJ_LINK_IPC_STALE_SECONDS 0.5
#define NVJ_LINK_IPC_SILENCE_SECONDS 3.0
#define NVJ_LINK_IPC_HEARTBEAT_SECONDS 1.0
#define NVJ_LINK_IPC_REVISION 2u
#define NVJ_LINK_IPC_AUTH_BYTES 32u
#define NVJ_LINK_IPC_TOKEN_ENV "NYREXVJ_LINK_BRIDGE_TOKEN"

#define NVJ_LINK_IPC_OK 1
#define NVJ_LINK_IPC_NEED_MORE 0
#define NVJ_LINK_IPC_BAD_MAGIC (-1)
#define NVJ_LINK_IPC_BAD_VERSION (-2)
#define NVJ_LINK_IPC_TOO_LARGE (-3)

#define NVJ_LINK_IPC_CAP_TEMPO 0x01u
#define NVJ_LINK_IPC_CAP_TRANSPORT 0x02u
#define NVJ_LINK_IPC_CAP_AUTH 0x04u

#define NVJ_LINK_IPC_STATUS_OFFLINE 0u
#define NVJ_LINK_IPC_STATUS_CONNECTING 1u
#define NVJ_LINK_IPC_STATUS_ALONE 2u
#define NVJ_LINK_IPC_STATUS_ACTIVE 3u

#define NVJ_LINK_IPC_FLAG_TEMPO 0x01u
#define NVJ_LINK_IPC_FLAG_BEAT 0x02u
#define NVJ_LINK_IPC_FLAG_TRANSPORT 0x04u
#define NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO 0x08u
#define NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT 0x10u
#define NVJ_LINK_IPC_FLAG_MASK 0x1Fu

#define NVJ_LINK_IPC_GOODBYE_BUSY 1u
#define NVJ_LINK_IPC_GOODBYE_PROTOCOL 2u
#define NVJ_LINK_IPC_GOODBYE_SHUTDOWN 3u
#define NVJ_LINK_IPC_GOODBYE_TIMEOUT 4u
#define NVJ_LINK_IPC_GOODBYE_UNAUTHORIZED 5u

typedef enum NvjLinkIpcType {
    NVJ_LINK_IPC_HELLO = 1,
    NVJ_LINK_IPC_STATE = 2,
    NVJ_LINK_IPC_SET_QUANTUM = 3,
    NVJ_LINK_IPC_REQUEST_TEMPO = 4,
    NVJ_LINK_IPC_REQUEST_PLAYING = 5,
    NVJ_LINK_IPC_HEARTBEAT = 6,
    NVJ_LINK_IPC_GOODBYE = 7,
    NVJ_LINK_IPC_AUTH = 8
} NvjLinkIpcType;

typedef struct NvjLinkIpcHello {
    uint16_t protocol;
    uint32_t caps;
    double quantum;
    char name[NVJ_LINK_IPC_NAME_BYTES];
} NvjLinkIpcHello;

typedef struct NvjLinkIpcState {
    uint8_t status;
    uint8_t playing;
    uint16_t flags;
    uint32_t peers;
    double tempo;
    double beat;
    double quantum;
    double age;
} NvjLinkIpcState;

typedef struct NvjLinkIpcFrame {
    uint16_t type;
    uint32_t sequence;
    uint32_t length;
    uint8_t payload[NVJ_LINK_IPC_MAX_PAYLOAD];
} NvjLinkIpcFrame;

typedef struct NvjLinkIpcReader {
    uint8_t buffer[NVJ_LINK_IPC_READER_BYTES];
    size_t fill;
    int error;
    uint16_t found_version;
} NvjLinkIpcReader;

static const uint8_t nvj_link_ipc_magic[4] = {'N', 'V', 'L', 'B'};

static inline void nvj_link_ipc_put_u16(uint8_t* out, uint16_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
}

static inline void nvj_link_ipc_put_u32(uint8_t* out, uint32_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
    out[2] = (uint8_t)((value >> 16) & 0xFFu);
    out[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static inline void nvj_link_ipc_put_f64(uint8_t* out, double value)
{
    uint64_t bits = 0u;
    int i;
    memcpy(&bits, &value, sizeof(bits));
    for (i = 0; i < 8; ++i) {
        out[i] = (uint8_t)((bits >> (8 * i)) & 0xFFu);
    }
}

static inline uint16_t nvj_link_ipc_get_u16(const uint8_t* in)
{
    return (uint16_t)((uint16_t)in[0] | (uint16_t)((uint16_t)in[1] << 8));
}

static inline uint32_t nvj_link_ipc_get_u32(const uint8_t* in)
{
    return (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
}

static inline double nvj_link_ipc_get_f64(const uint8_t* in)
{
    uint64_t bits = 0u;
    double value;
    int i;
    for (i = 0; i < 8; ++i) {
        bits |= (uint64_t)in[i] << (8 * i);
    }
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline size_t nvj_link_ipc_frame(uint8_t* out, size_t capacity, uint16_t type, uint32_t sequence, const uint8_t* payload, uint32_t length)
{
    if (out == NULL || length > NVJ_LINK_IPC_MAX_PAYLOAD || capacity < NVJ_LINK_IPC_HEADER_BYTES + (size_t)length || (length > 0u && payload == NULL)) {
        return 0u;
    }
    memcpy(out, nvj_link_ipc_magic, 4);
    nvj_link_ipc_put_u16(out + 4, (uint16_t)NVJ_LINK_IPC_VERSION);
    nvj_link_ipc_put_u16(out + 6, type);
    nvj_link_ipc_put_u32(out + 8, length);
    nvj_link_ipc_put_u32(out + 12, sequence);
    if (length > 0u) {
        memcpy(out + NVJ_LINK_IPC_HEADER_BYTES, payload, length);
    }
    return NVJ_LINK_IPC_HEADER_BYTES + (size_t)length;
}

static inline size_t nvj_link_ipc_encode_hello(uint8_t* payload, const NvjLinkIpcHello* hello)
{
    size_t i;
    memset(payload, 0, NVJ_LINK_IPC_HELLO_BYTES);
    nvj_link_ipc_put_u16(payload, hello->protocol);
    nvj_link_ipc_put_u32(payload + 4, hello->caps);
    nvj_link_ipc_put_f64(payload + 8, hello->quantum);
    for (i = 0; i + 1u < NVJ_LINK_IPC_NAME_BYTES && hello->name[i] != '\0'; ++i) {
        payload[16 + i] = (uint8_t)hello->name[i];
    }
    return NVJ_LINK_IPC_HELLO_BYTES;
}

static inline int nvj_link_ipc_decode_hello(const uint8_t* payload, size_t length, NvjLinkIpcHello* out)
{
    size_t i;
    if (payload == NULL || out == NULL || length < NVJ_LINK_IPC_HELLO_BYTES) {
        return 0;
    }
    memset(out, 0, sizeof(*out));
    out->protocol = nvj_link_ipc_get_u16(payload);
    out->caps = nvj_link_ipc_get_u32(payload + 4);
    out->quantum = nvj_link_ipc_get_f64(payload + 8);
    for (i = 0; i + 1u < NVJ_LINK_IPC_NAME_BYTES; ++i) {
        const uint8_t c = payload[16 + i];
        if (c == 0u) {
            break;
        }
        out->name[i] = (c >= 0x20u && c < 0x7Fu) ? (char)c : '?';
    }
    return 1;
}

static inline size_t nvj_link_ipc_encode_state(uint8_t* payload, const NvjLinkIpcState* state)
{
    memset(payload, 0, NVJ_LINK_IPC_STATE_BYTES);
    payload[0] = state->status;
    payload[1] = state->playing;
    nvj_link_ipc_put_u16(payload + 2, state->flags);
    nvj_link_ipc_put_u32(payload + 4, state->peers);
    nvj_link_ipc_put_f64(payload + 8, state->tempo);
    nvj_link_ipc_put_f64(payload + 16, state->beat);
    nvj_link_ipc_put_f64(payload + 24, state->quantum);
    nvj_link_ipc_put_f64(payload + 32, state->age);
    return NVJ_LINK_IPC_STATE_BYTES;
}

static inline int nvj_link_ipc_decode_state(const uint8_t* payload, size_t length, NvjLinkIpcState* out)
{
    if (payload == NULL || out == NULL || length < NVJ_LINK_IPC_STATE_BYTES || payload[0] > 3u || payload[1] > 1u) {
        return 0;
    }
    out->status = payload[0];
    out->playing = payload[1];
    out->flags = (uint16_t)(nvj_link_ipc_get_u16(payload + 2) & NVJ_LINK_IPC_FLAG_MASK);
    out->peers = nvj_link_ipc_get_u32(payload + 4);
    out->tempo = nvj_link_ipc_get_f64(payload + 8);
    out->beat = nvj_link_ipc_get_f64(payload + 16);
    out->quantum = nvj_link_ipc_get_f64(payload + 24);
    out->age = nvj_link_ipc_get_f64(payload + 32);
    return 1;
}

static inline void nvj_link_ipc_reader_init(NvjLinkIpcReader* reader)
{
    reader->fill = 0u;
    reader->error = 0;
    reader->found_version = 0u;
}

static inline size_t nvj_link_ipc_reader_space(const NvjLinkIpcReader* reader)
{
    return sizeof(reader->buffer) - reader->fill;
}

static inline uint8_t* nvj_link_ipc_reader_tail(NvjLinkIpcReader* reader)
{
    return reader->buffer + reader->fill;
}

static inline void nvj_link_ipc_reader_advance(NvjLinkIpcReader* reader, size_t count)
{
    const size_t space = nvj_link_ipc_reader_space(reader);
    reader->fill += count < space ? count : space;
}

static inline size_t nvj_link_ipc_reader_append(NvjLinkIpcReader* reader, const uint8_t* data, size_t count)
{
    const size_t space = nvj_link_ipc_reader_space(reader);
    const size_t take = count < space ? count : space;
    if (take > 0u) {
        memcpy(reader->buffer + reader->fill, data, take);
        reader->fill += take;
    }
    return take;
}

static inline int nvj_link_ipc_reader_next(NvjLinkIpcReader* reader, NvjLinkIpcFrame* frame)
{
    uint32_t length;
    size_t total;
    if (reader->error != 0) {
        return reader->error;
    }
    if (reader->fill >= 4u && memcmp(reader->buffer, nvj_link_ipc_magic, 4) != 0) {
        reader->error = NVJ_LINK_IPC_BAD_MAGIC;
        return reader->error;
    }
    if (reader->fill >= 6u) {
        const uint16_t version = nvj_link_ipc_get_u16(reader->buffer + 4);
        if (version != (uint16_t)NVJ_LINK_IPC_VERSION) {
            reader->found_version = version;
            reader->error = NVJ_LINK_IPC_BAD_VERSION;
            return reader->error;
        }
    }
    if (reader->fill >= 12u && nvj_link_ipc_get_u32(reader->buffer + 8) > NVJ_LINK_IPC_MAX_PAYLOAD) {
        reader->error = NVJ_LINK_IPC_TOO_LARGE;
        return reader->error;
    }
    if (reader->fill < NVJ_LINK_IPC_HEADER_BYTES) {
        return NVJ_LINK_IPC_NEED_MORE;
    }
    length = nvj_link_ipc_get_u32(reader->buffer + 8);
    total = NVJ_LINK_IPC_HEADER_BYTES + (size_t)length;
    if (reader->fill < total) {
        return NVJ_LINK_IPC_NEED_MORE;
    }
    frame->type = nvj_link_ipc_get_u16(reader->buffer + 6);
    frame->sequence = nvj_link_ipc_get_u32(reader->buffer + 12);
    frame->length = length;
    if (length > 0u) {
        memcpy(frame->payload, reader->buffer + NVJ_LINK_IPC_HEADER_BYTES, length);
    }
    reader->fill -= total;
    if (reader->fill > 0u) {
        memmove(reader->buffer, reader->buffer + total, reader->fill);
    }
    return NVJ_LINK_IPC_OK;
}

static inline int nvj_link_ipc_hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static inline int nvj_link_ipc_parse_token(const char* text, uint8_t* out)
{
    size_t i;
    if (text == NULL || out == NULL || strlen(text) != 2u * NVJ_LINK_IPC_AUTH_BYTES) {
        return 0;
    }
    for (i = 0; i < NVJ_LINK_IPC_AUTH_BYTES; ++i) {
        const int high = nvj_link_ipc_hex_value(text[2u * i]);
        const int low = nvj_link_ipc_hex_value(text[2u * i + 1u]);
        if (high < 0 || low < 0) {
            return 0;
        }
        out[i] = (uint8_t)((high << 4) | low);
    }
    return 1;
}

static inline int nvj_link_ipc_same_token(const uint8_t* a, const uint8_t* b, size_t length)
{
    uint8_t difference = 0u;
    size_t i;
    if (a == NULL || b == NULL || length != NVJ_LINK_IPC_AUTH_BYTES) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        difference = (uint8_t)(difference | (a[i] ^ b[i]));
    }
    return difference == 0u;
}

#ifdef __cplusplus
}
#endif

#endif
