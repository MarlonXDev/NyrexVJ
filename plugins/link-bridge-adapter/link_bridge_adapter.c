#include "nyrexvj_plugin.h"
#include "nyrexvj_link_ipc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET LinkSocket;
typedef CRITICAL_SECTION LinkMutex;
typedef HANDLE LinkThread;
#define LINK_INVALID_SOCKET INVALID_SOCKET
#define LINK_THREAD_RETURN DWORD WINAPI
#define LINK_THREAD_ARG LPVOID
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int LinkSocket;
typedef pthread_mutex_t LinkMutex;
typedef pthread_t LinkThread;
#define LINK_INVALID_SOCKET (-1)
#define LINK_THREAD_RETURN void*
#define LINK_THREAD_ARG void*
#endif

#define PARAM_PORT 0u
#define PARAM_COUNT 1u

#define PORT_MIN 1024
#define PORT_MAX 65535

#define OUT_BYTES 512u
#define OUT_LIMIT 384u
#define FLOOD_WINDOW 0.25
#define FLOOD_FRAMES 500u
#define HANDSHAKE_SECONDS 1.0
#define CONNECT_SECONDS 0.3
#define MAX_READS_PER_TURN 32

#define REASON_STOP 0
#define REASON_PORT 1
#define REASON_CLOSED 2
#define REASON_IO 3
#define REASON_PROTOCOL 4
#define REASON_VERSION 5
#define REASON_HANDSHAKE 6
#define REASON_SILENCE 7
#define REASON_FLOOD 8
#define REASON_GOODBYE 9
#define REASON_UNAUTHORIZED 10
#define REASON_NO_TOKEN 11

#define LINK_ONLINE_OFFLINE 0
#define LINK_ONLINE_CONNECTING 1

typedef char link_status_match_offline[(NVJ_LINK_IPC_STATUS_OFFLINE == NVJ_SYNC_OFFLINE) ? 1 : -1];
typedef char link_status_match_connecting[(NVJ_LINK_IPC_STATUS_CONNECTING == NVJ_SYNC_CONNECTING) ? 1 : -1];
typedef char link_status_match_alone[(NVJ_LINK_IPC_STATUS_ALONE == NVJ_SYNC_ALONE) ? 1 : -1];
typedef char link_status_match_active[(NVJ_LINK_IPC_STATUS_ACTIVE == NVJ_SYNC_ACTIVE) ? 1 : -1];
typedef char link_flags_match_tempo[(NVJ_LINK_IPC_FLAG_TEMPO == NVJ_SYNC_HAS_TEMPO) ? 1 : -1];
typedef char link_flags_match_beat[(NVJ_LINK_IPC_FLAG_BEAT == NVJ_SYNC_HAS_BEAT) ? 1 : -1];
typedef char link_flags_match_transport[(NVJ_LINK_IPC_FLAG_TRANSPORT == NVJ_SYNC_HAS_TRANSPORT) ? 1 : -1];
typedef char link_flags_match_set_tempo[(NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO == NVJ_SYNC_CAN_SET_TEMPO) ? 1 : -1];
typedef char link_flags_match_set_transport[(NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT == NVJ_SYNC_CAN_SET_TRANSPORT) ? 1 : -1];

typedef struct BridgeInstance {
    const NvjHost* host;
    LinkMutex lock;
    LinkThread thread;
    int thread_started;
    int stop;
    int port;
    unsigned int port_serial;
    double quantum;
    int quantum_dirty;
    int tempo_pending;
    double tempo_value;
    int transport_pending;
    unsigned int transport_value;
    int online;
    int have_state;
    NvjLinkIpcState state;
    uint32_t caps;
    double state_at;
    unsigned long long frames;
    unsigned long long lost;
    unsigned long long duplicates;
    unsigned long long malformed;
    unsigned long long connects;
    unsigned long long event_serial;
    unsigned long long logged_serial;
    int event_level;
    char event_text[160];
    NvjLinkIpcReader reader;
} BridgeInstance;

static double mono_seconds(void)
{
#if defined(_WIN32)
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec span;
    clock_gettime(CLOCK_MONOTONIC, &span);
    return (double)span.tv_sec + (double)span.tv_nsec * 1e-9;
#endif
}

static void sleep_ms(unsigned int ms)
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

static void mutex_init(LinkMutex* mutex)
{
#if defined(_WIN32)
    InitializeCriticalSection(mutex);
#else
    pthread_mutex_init(mutex, NULL);
#endif
}

static void mutex_destroy(LinkMutex* mutex)
{
#if defined(_WIN32)
    DeleteCriticalSection(mutex);
#else
    pthread_mutex_destroy(mutex);
#endif
}

static void mutex_lock(LinkMutex* mutex)
{
#if defined(_WIN32)
    EnterCriticalSection(mutex);
#else
    pthread_mutex_lock(mutex);
#endif
}

static void mutex_unlock(LinkMutex* mutex)
{
#if defined(_WIN32)
    LeaveCriticalSection(mutex);
#else
    pthread_mutex_unlock(mutex);
#endif
}

static void socket_close(LinkSocket socket_handle)
{
#if defined(_WIN32)
    closesocket(socket_handle);
#else
    close(socket_handle);
#endif
}

static int socket_would_block(void)
{
#if defined(_WIN32)
    const int code = WSAGetLastError();
    return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS || code == WSAEINTR;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
#endif
}

static int socket_prepare(LinkSocket socket_handle)
{
    int enable = 1;
#if defined(_WIN32)
    u_long nonblocking = 1;
    if (ioctlsocket(socket_handle, FIONBIO, &nonblocking) != 0) {
        return 0;
    }
#else
    const int flags = fcntl(socket_handle, F_GETFL, 0);
    if (flags < 0 || fcntl(socket_handle, F_SETFL, flags | O_NONBLOCK) != 0) {
        return 0;
    }
    fcntl(socket_handle, F_SETFD, FD_CLOEXEC);
#endif
    setsockopt(socket_handle, IPPROTO_TCP, TCP_NODELAY, (const char*)&enable, sizeof(enable));
#ifdef SO_NOSIGPIPE
    setsockopt(socket_handle, SOL_SOCKET, SO_NOSIGPIPE, (const char*)&enable, sizeof(enable));
#endif
    return 1;
}

static int socket_wait(LinkSocket socket_handle, int want_write, int timeout_ms, int* readable, int* writable, int* broken)
{
    int ready;
#if defined(_WIN32)
    WSAPOLLFD item;
    item.fd = socket_handle;
    item.events = (SHORT)(POLLRDNORM | (want_write ? POLLWRNORM : 0));
    item.revents = 0;
    ready = WSAPoll(&item, 1, timeout_ms);
#else
    struct pollfd item;
    item.fd = socket_handle;
    item.events = (short)(POLLIN | (want_write ? POLLOUT : 0));
    item.revents = 0;
    ready = poll(&item, 1, timeout_ms);
#endif
    *readable = 0;
    *writable = 0;
    *broken = 0;
    if (ready < 0) {
        if (socket_would_block()) {
            return 0;
        }
        return -1;
    }
    if (ready == 0) {
        return 0;
    }
#if defined(_WIN32)
    *readable = (item.revents & (POLLRDNORM | POLLHUP)) != 0;
    *writable = (item.revents & POLLWRNORM) != 0;
    *broken = (item.revents & (POLLERR | POLLNVAL)) != 0;
#else
    *readable = (item.revents & (POLLIN | POLLHUP)) != 0;
    *writable = (item.revents & POLLOUT) != 0;
    *broken = (item.revents & (POLLERR | POLLNVAL)) != 0;
#endif
    return 1;
}

static int stop_requested(BridgeInstance* self)
{
    int stop;
    mutex_lock(&self->lock);
    stop = self->stop;
    mutex_unlock(&self->lock);
    return stop;
}

static void push_event(BridgeInstance* self, int level, const char* text)
{
    mutex_lock(&self->lock);
    self->event_level = level;
    strncpy(self->event_text, text, sizeof(self->event_text) - 1u);
    self->event_text[sizeof(self->event_text) - 1u] = '\0';
    self->event_serial += 1u;
    mutex_unlock(&self->lock);
}

static void set_online(BridgeInstance* self, int online, int clear_state)
{
    mutex_lock(&self->lock);
    self->online = online;
    if (clear_state) {
        self->have_state = 0;
        self->tempo_pending = 0;
        self->transport_pending = 0;
        self->quantum_dirty = 1;
    }
    mutex_unlock(&self->lock);
}

static int connect_loopback(BridgeInstance* self, int port, LinkSocket* out)
{
    struct sockaddr_in address;
    LinkSocket handle;
    double deadline;
    int result;
    *out = LINK_INVALID_SOCKET;
    handle = socket(AF_INET, SOCK_STREAM, 0);
    if (handle == LINK_INVALID_SOCKET) {
        return 0;
    }
    if (!socket_prepare(handle)) {
        socket_close(handle);
        return 0;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons((unsigned short)port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    result = connect(handle, (const struct sockaddr*)&address, (int)sizeof(address));
    if (result != 0 && !socket_would_block()) {
        socket_close(handle);
        return 0;
    }
    if (result != 0) {
        deadline = mono_seconds() + CONNECT_SECONDS;
        for (;;) {
            int readable = 0;
            int writable = 0;
            int broken = 0;
            int wait = socket_wait(handle, 1, 20, &readable, &writable, &broken);
            if (wait < 0 || broken || stop_requested(self)) {
                socket_close(handle);
                return 0;
            }
            if (wait > 0 && (writable || readable)) {
                int error = 0;
#if defined(_WIN32)
                int length = (int)sizeof(error);
#else
                socklen_t length = (socklen_t)sizeof(error);
#endif
                if (getsockopt(handle, SOL_SOCKET, SO_ERROR, (char*)&error, &length) != 0 || error != 0) {
                    socket_close(handle);
                    return 0;
                }
                break;
            }
            if (mono_seconds() > deadline) {
                socket_close(handle);
                return 0;
            }
        }
    }
    *out = handle;
    return 1;
}

typedef struct Outbound {
    uint8_t bytes[OUT_BYTES];
    size_t length;
    uint32_t sequence;
} Outbound;

static int outbound_push(Outbound* out, uint16_t type, const uint8_t* payload, uint32_t length)
{
    size_t written;
    if (out->length + NVJ_LINK_IPC_HEADER_BYTES + length > OUT_LIMIT) {
        return 0;
    }
    out->sequence += 1u;
    written = nvj_link_ipc_frame(out->bytes + out->length, OUT_BYTES - out->length, type, out->sequence, payload, length);
    if (written == 0u) {
        return 0;
    }
    out->length += written;
    return 1;
}

static int outbound_flush(LinkSocket handle, Outbound* out)
{
    int flags = 0;
    int sent;
#ifdef MSG_NOSIGNAL
    flags |= MSG_NOSIGNAL;
#endif
    while (out->length > 0u) {
        sent = (int)send(handle, (const char*)out->bytes, (int)out->length, flags);
        if (sent < 0) {
            return socket_would_block() ? 1 : 0;
        }
        if (sent == 0) {
            return 1;
        }
        out->length -= (size_t)sent;
        if (out->length > 0u) {
            memmove(out->bytes, out->bytes + sent, out->length);
        }
    }
    return 1;
}

static int valid_quantum(double value)
{
    return value >= 1.0 && value <= 16.0;
}

static void queue_hello(Outbound* out, double quantum)
{
    NvjLinkIpcHello hello;
    uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
    memset(&hello, 0, sizeof(hello));
    hello.protocol = (uint16_t)NVJ_LINK_IPC_VERSION;
    hello.caps = 0u;
    hello.quantum = valid_quantum(quantum) ? quantum : 4.0;
    strcpy(hello.name, "nyrexvj-link-adapter 1.1.0");
    nvj_link_ipc_encode_hello(payload, &hello);
    outbound_push(out, NVJ_LINK_IPC_HELLO, payload, NVJ_LINK_IPC_HELLO_BYTES);
}

static int read_token(uint8_t* out)
{
#if defined(_WIN32)
    char text[2u * NVJ_LINK_IPC_AUTH_BYTES + 8u];
    const DWORD length = GetEnvironmentVariableA(NVJ_LINK_IPC_TOKEN_ENV, text, (DWORD)sizeof(text));
    if (length == 0u || length >= sizeof(text)) {
        return 0;
    }
    return nvj_link_ipc_parse_token(text, out);
#else
    return nvj_link_ipc_parse_token(getenv(NVJ_LINK_IPC_TOKEN_ENV), out);
#endif
}

static int run_session(BridgeInstance* self, LinkSocket handle, unsigned int port_serial, int* streamed)
{
    Outbound out;
    NvjLinkIpcFrame frame;
    const double started = mono_seconds();
    double last_rx = started;
    double last_heartbeat = started;
    double window_start = started;
    unsigned int window_frames = 0u;
    uint32_t last_sequence = 0u;
    int have_sequence = 0;
    int got_hello = 0;
    NvjLinkIpcHello hello;

    memset(&out, 0, sizeof(out));
    memset(&hello, 0, sizeof(hello));
    nvj_link_ipc_reader_init(&self->reader);

    for (;;) {
        double now = mono_seconds();
        int send_tempo = 0;
        int send_transport = 0;
        int send_quantum = 0;
        double tempo_value = 0.0;
        unsigned int transport_value = 0u;
        double quantum_value = 4.0;
        int readable = 0;
        int writable = 0;
        int broken = 0;
        int reads;

        mutex_lock(&self->lock);
        if (self->stop) {
            mutex_unlock(&self->lock);
            return REASON_STOP;
        }
        if (self->port_serial != port_serial) {
            mutex_unlock(&self->lock);
            return REASON_PORT;
        }
        quantum_value = self->quantum;
        if (got_hello) {
            send_quantum = self->quantum_dirty;
            self->quantum_dirty = 0;
            send_tempo = self->tempo_pending && (hello.caps & NVJ_LINK_IPC_CAP_TEMPO) != 0u;
            send_transport = self->transport_pending && (hello.caps & NVJ_LINK_IPC_CAP_TRANSPORT) != 0u;
            tempo_value = self->tempo_value;
            transport_value = self->transport_value;
        }
        self->tempo_pending = 0;
        self->transport_pending = 0;
        mutex_unlock(&self->lock);

        if (got_hello) {
            uint8_t payload[8];
            if (send_quantum && valid_quantum(quantum_value)) {
                nvj_link_ipc_put_f64(payload, quantum_value);
                outbound_push(&out, NVJ_LINK_IPC_SET_QUANTUM, payload, 8u);
            }
            if (send_tempo) {
                nvj_link_ipc_put_f64(payload, tempo_value);
                outbound_push(&out, NVJ_LINK_IPC_REQUEST_TEMPO, payload, 8u);
            }
            if (send_transport) {
                payload[0] = transport_value != 0u ? 1u : 0u;
                outbound_push(&out, NVJ_LINK_IPC_REQUEST_PLAYING, payload, 1u);
            }
            if (now - last_heartbeat >= NVJ_LINK_IPC_HEARTBEAT_SECONDS) {
                outbound_push(&out, NVJ_LINK_IPC_HEARTBEAT, NULL, 0u);
                last_heartbeat = now;
            }
        }
        if (!outbound_flush(handle, &out)) {
            return REASON_IO;
        }
        if (out.length > OUT_LIMIT / 2u && now - last_rx > 1.0) {
            return REASON_IO;
        }

        if (socket_wait(handle, out.length > 0u, 10, &readable, &writable, &broken) < 0 || broken) {
            return REASON_IO;
        }

        for (reads = 0; readable && reads < MAX_READS_PER_TURN; ++reads) {
            int received;
            int status;
            if (nvj_link_ipc_reader_space(&self->reader) == 0u) {
                return REASON_PROTOCOL;
            }
            received = (int)recv(handle, (char*)nvj_link_ipc_reader_tail(&self->reader), (int)nvj_link_ipc_reader_space(&self->reader), 0);
            if (received == 0) {
                return REASON_CLOSED;
            }
            if (received < 0) {
                if (socket_would_block()) {
                    break;
                }
                return REASON_CLOSED;
            }
            nvj_link_ipc_reader_advance(&self->reader, (size_t)received);
            now = mono_seconds();
            while ((status = nvj_link_ipc_reader_next(&self->reader, &frame)) == NVJ_LINK_IPC_OK) {
                last_rx = now;
                if (now - window_start > FLOOD_WINDOW) {
                    window_start = now;
                    window_frames = 0u;
                }
                window_frames += 1u;
                if (window_frames > FLOOD_FRAMES) {
                    return REASON_FLOOD;
                }
                switch (frame.type) {
                case NVJ_LINK_IPC_HELLO:
                    if (!got_hello) {
                        if (!nvj_link_ipc_decode_hello(frame.payload, frame.length, &hello) || hello.protocol != (uint16_t)NVJ_LINK_IPC_VERSION) {
                            return REASON_VERSION;
                        }
                        got_hello = 1;
                        mutex_lock(&self->lock);
                        self->caps = hello.caps;
                        quantum_value = self->quantum;
                        mutex_unlock(&self->lock);
                        queue_hello(&out, quantum_value);
                        if ((hello.caps & NVJ_LINK_IPC_CAP_AUTH) != 0u) {
                            uint8_t token[NVJ_LINK_IPC_AUTH_BYTES];
                            if (!read_token(token)) {
                                return REASON_NO_TOKEN;
                            }
                            outbound_push(&out, NVJ_LINK_IPC_AUTH, token, NVJ_LINK_IPC_AUTH_BYTES);
                            memset(token, 0, sizeof(token));
                        }
                        mutex_lock(&self->lock);
                        self->quantum_dirty = 0;
                        mutex_unlock(&self->lock);
                    }
                    break;
                case NVJ_LINK_IPC_STATE: {
                    NvjLinkIpcState state;
                    int32_t gap;
                    if (!got_hello) {
                        mutex_lock(&self->lock);
                        self->malformed += 1u;
                        mutex_unlock(&self->lock);
                        break;
                    }
                    if (!nvj_link_ipc_decode_state(frame.payload, frame.length, &state)) {
                        mutex_lock(&self->lock);
                        self->malformed += 1u;
                        mutex_unlock(&self->lock);
                        break;
                    }
                    gap = have_sequence ? (int32_t)(frame.sequence - last_sequence) : 1;
                    if (gap <= 0) {
                        mutex_lock(&self->lock);
                        self->duplicates += 1u;
                        mutex_unlock(&self->lock);
                        break;
                    }
                    have_sequence = 1;
                    last_sequence = frame.sequence;
                    mutex_lock(&self->lock);
                    if (gap > 1) {
                        self->lost += (unsigned long long)(gap - 1);
                    }
                    self->state = state;
                    self->state_at = now;
                    self->have_state = 1;
                    self->frames += 1u;
                    mutex_unlock(&self->lock);
                    *streamed = 1;
                    break;
                }
                case NVJ_LINK_IPC_GOODBYE:
                    if (frame.length >= 2u && nvj_link_ipc_get_u16(frame.payload) == NVJ_LINK_IPC_GOODBYE_UNAUTHORIZED) {
                        return REASON_UNAUTHORIZED;
                    }
                    return REASON_GOODBYE;
                default:
                    break;
                }
            }
            if (status == NVJ_LINK_IPC_BAD_VERSION) {
                return REASON_VERSION;
            }
            if (status < 0) {
                return REASON_PROTOCOL;
            }
        }

        now = mono_seconds();
        if (!got_hello && now - started > HANDSHAKE_SECONDS) {
            return REASON_HANDSHAKE;
        }
        if (now - last_rx > NVJ_LINK_IPC_SILENCE_SECONDS) {
            return REASON_SILENCE;
        }
    }
}

static void wait_before_retry(BridgeInstance* self, unsigned int milliseconds, unsigned int port_serial)
{
    unsigned int waited = 0u;
    while (waited < milliseconds) {
        unsigned int serial;
        mutex_lock(&self->lock);
        serial = self->port_serial;
        mutex_unlock(&self->lock);
        if (stop_requested(self) || serial != port_serial) {
            return;
        }
        sleep_ms(10u);
        waited += 10u;
    }
}

static const char* reason_text(int reason)
{
    switch (reason) {
    case REASON_PORT:
        return "the port was changed";
    case REASON_CLOSED:
        return "the bridge closed the connection";
    case REASON_IO:
        return "the connection broke";
    case REASON_PROTOCOL:
        return "the bridge sent data that is not part of the protocol";
    case REASON_VERSION:
        return "the bridge does not speak protocol version 1";
    case REASON_HANDSHAKE:
        return "the bridge did not say hello in time";
    case REASON_SILENCE:
        return "the bridge sent nothing for 3 seconds";
    case REASON_FLOOD:
        return "the bridge sent far more frames than the protocol allows";
    case REASON_GOODBYE:
        return "the bridge refused the connection (another program is connected)";
    case REASON_UNAUTHORIZED:
        return "the bridge refused the access token (it was started by another NyrexVJ or by hand with another token)";
    case REASON_NO_TOKEN:
        return "the bridge asks for an access token, but NyrexVJ gave none to this plugin";
    default:
        return "stopped";
    }
}

static LINK_THREAD_RETURN reader_main(LINK_THREAD_ARG argument)
{
    BridgeInstance* self = (BridgeInstance*)argument;
    static const unsigned int delays[5] = {200u, 400u, 800u, 1600u, 2000u};
    unsigned int step = 0u;
    for (;;) {
        LinkSocket handle = LINK_INVALID_SOCKET;
        unsigned int port_serial;
        int port;
        int streamed = 0;
        int reason;
        char text[160];
        unsigned int wait = delays[step];

        mutex_lock(&self->lock);
        port = self->port;
        port_serial = self->port_serial;
        mutex_unlock(&self->lock);
        if (stop_requested(self)) {
            break;
        }
        set_online(self, LINK_ONLINE_OFFLINE, 1);
        if (connect_loopback(self, port, &handle)) {
            set_online(self, LINK_ONLINE_CONNECTING, 1);
            mutex_lock(&self->lock);
            self->connects += 1u;
            mutex_unlock(&self->lock);
            reason = run_session(self, handle, port_serial, &streamed);
            socket_close(handle);
            set_online(self, LINK_ONLINE_OFFLINE, 1);
            if (reason == REASON_STOP) {
                break;
            }
            snprintf(text, sizeof(text), "Lost the Link bridge on port %d: %s", port, reason_text(reason));
            push_event(self, reason == REASON_PORT ? NVJ_LOG_INFO : NVJ_LOG_WARNING, text);
            if (streamed) {
                step = 0u;
            } else if (step < 4u) {
                step += 1u;
            }
            wait = delays[step];
            if (reason == REASON_VERSION) {
                wait = 3000u;
            } else if (reason == REASON_FLOOD || reason == REASON_GOODBYE || reason == REASON_UNAUTHORIZED || reason == REASON_NO_TOKEN) {
                wait = 2000u;
            } else if (reason == REASON_PORT) {
                wait = 0u;
            }
        } else {
            if (step == 0u) {
                snprintf(text, sizeof(text), "No Link bridge on 127.0.0.1:%d, trying again", port);
                push_event(self, NVJ_LOG_INFO, text);
            }
            if (step < 4u) {
                step += 1u;
            }
        }
        wait_before_retry(self, wait, port_serial);
    }
    set_online(self, LINK_ONLINE_OFFLINE, 1);
    return 0;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjSourceInfo) || index != 0u) {
        return NVJ_FAILED;
    }
    out->id = "bridge";
    out->name = "Ableton Link bridge";
    out->kind = NVJ_SOURCE_SYNC;
    out->parameter_count = PARAM_COUNT;
    return NVJ_OK;
}

static int32_t get_parameter_info(uint32_t source_index, uint32_t parameter_index, NvjParameterInfo* out)
{
    if (out == NULL || out->size < sizeof(NvjParameterInfo) || source_index != 0u || parameter_index != PARAM_PORT) {
        return NVJ_FAILED;
    }
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    out->id = "port";
    out->name = "Bridge port";
    out->type = NVJ_PARAM_INTEGER;
    out->minimum = (double)PORT_MIN;
    out->maximum = (double)PORT_MAX;
    out->default_number = (double)NVJ_LINK_IPC_DEFAULT_PORT;
    out->unit = "";
    out->description = "TCP port of the Link bridge on this computer (127.0.0.1)";
    return NVJ_OK;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
    BridgeInstance* self;
#if defined(_WIN32)
    WSADATA data;
#endif
    if (host == NULL || source_index != 0u) {
        return NULL;
    }
#if defined(_WIN32)
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return NULL;
    }
#endif
    self = (BridgeInstance*)calloc(1, sizeof(BridgeInstance));
    if (self == NULL) {
#if defined(_WIN32)
        WSACleanup();
#endif
        return NULL;
    }
    self->host = host;
    self->port = (int)NVJ_LINK_IPC_DEFAULT_PORT;
    self->quantum = 4.0;
    self->quantum_dirty = 1;
    self->online = LINK_ONLINE_OFFLINE;
    mutex_init(&self->lock);
#if defined(_WIN32)
    self->thread = CreateThread(NULL, 0, reader_main, self, 0, NULL);
    self->thread_started = self->thread != NULL;
#else
    self->thread_started = pthread_create(&self->thread, NULL, reader_main, self) == 0;
#endif
    if (!self->thread_started) {
        mutex_destroy(&self->lock);
        free(self);
#if defined(_WIN32)
        WSACleanup();
#endif
        return NULL;
    }
    return self;
}

static void destroy(void* instance)
{
    BridgeInstance* self = (BridgeInstance*)instance;
    if (self == NULL) {
        return;
    }
    mutex_lock(&self->lock);
    self->stop = 1;
    mutex_unlock(&self->lock);
    if (self->thread_started) {
#if defined(_WIN32)
        WaitForSingleObject(self->thread, INFINITE);
        CloseHandle(self->thread);
#else
        pthread_join(self->thread, NULL);
#endif
    }
    mutex_destroy(&self->lock);
    free(self);
#if defined(_WIN32)
    WSACleanup();
#endif
}

static int32_t set_parameter(void* instance, uint32_t index, const NvjValue* value)
{
    BridgeInstance* self = (BridgeInstance*)instance;
    int port;
    if (self == NULL || value == NULL || index != PARAM_PORT || value->type != NVJ_PARAM_INTEGER) {
        return NVJ_FAILED;
    }
    if (!(value->number >= (double)PORT_MIN && value->number <= (double)PORT_MAX)) {
        return NVJ_FAILED;
    }
    port = (int)value->number;
    mutex_lock(&self->lock);
    if (port != self->port) {
        self->port = port;
        self->port_serial += 1u;
    }
    mutex_unlock(&self->lock);
    return NVJ_OK;
}

static double clamp_age(double value)
{
    if (!(value > 0.0)) {
        return 0.0;
    }
    return value > 1.0 ? 1.0 : value;
}

static int32_t sync_update(void* instance, const NvjSyncRequest* request, NvjSyncState* state)
{
    BridgeInstance* self = (BridgeInstance*)instance;
    NvjLinkIpcState copy;
    uint32_t caps;
    double state_at;
    int online;
    int have_state;
    int emit = 0;
    int level = NVJ_LOG_INFO;
    char text[sizeof(self->event_text)];
    double now;

    if (self == NULL || request == NULL || state == NULL) {
        return NVJ_FAILED;
    }
    now = mono_seconds();
    memset(&copy, 0, sizeof(copy));
    text[0] = '\0';

    mutex_lock(&self->lock);
    if (NYREXVJ_HAS_FIELD(request, NvjSyncRequest, quantum) && valid_quantum(request->quantum) && request->quantum != self->quantum) {
        self->quantum = request->quantum;
        self->quantum_dirty = 1;
    }
    if (NYREXVJ_HAS_FIELD(request, NvjSyncRequest, set_bpm) && (request->flags & NVJ_SYNC_REQUEST_TEMPO) != 0u && request->set_bpm >= 20.0 && request->set_bpm <= 999.0) {
        self->tempo_pending = 1;
        self->tempo_value = request->set_bpm;
    }
    if (NYREXVJ_HAS_FIELD(request, NvjSyncRequest, set_playing) && (request->flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u) {
        self->transport_pending = 1;
        self->transport_value = request->set_playing != 0u ? 1u : 0u;
    }
    online = self->online;
    have_state = self->have_state;
    copy = self->state;
    caps = self->caps;
    state_at = self->state_at;
    if (self->event_serial != self->logged_serial) {
        self->logged_serial = self->event_serial;
        memcpy(text, self->event_text, sizeof(text));
        level = self->event_level;
        emit = 1;
    }
    mutex_unlock(&self->lock);

    if (emit && NYREXVJ_HAS_FIELD(self->host, NvjHost, log) && self->host->log != NULL) {
        self->host->log(self->host->context, level, text);
    }

    memset(state, 0, sizeof(*state));
    state->size = sizeof(*state);
    state->quantum = NYREXVJ_HAS_FIELD(request, NvjSyncRequest, quantum) ? request->quantum : 4.0;
    if (!have_state || now - state_at > NVJ_LINK_IPC_STALE_SECONDS) {
        state->status = online == LINK_ONLINE_CONNECTING || have_state ? NVJ_SYNC_CONNECTING : NVJ_SYNC_OFFLINE;
        return NVJ_OK;
    }

    if (copy.status != NVJ_SYNC_ALONE && copy.status != NVJ_SYNC_ACTIVE) {
        state->status = copy.status;
        return NVJ_OK;
    }
    state->status = copy.peers > 0u ? NVJ_SYNC_ACTIVE : NVJ_SYNC_ALONE;
    state->participants = 1u + (copy.peers > 255u ? 255u : copy.peers);
    state->flags = (uint32_t)copy.flags & (NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT);
    if ((caps & NVJ_LINK_IPC_CAP_TEMPO) == 0u) {
        state->flags &= ~(uint32_t)NVJ_SYNC_CAN_SET_TEMPO;
    }
    if ((caps & NVJ_LINK_IPC_CAP_TRANSPORT) == 0u) {
        state->flags &= ~(uint32_t)NVJ_SYNC_CAN_SET_TRANSPORT;
    }
    if (!(isfinite(copy.tempo) && copy.tempo > 0.0)) {
        state->flags &= ~(uint32_t)NVJ_SYNC_HAS_TEMPO;
    }
    if (!isfinite(copy.beat)) {
        state->flags &= ~(uint32_t)NVJ_SYNC_HAS_BEAT;
    }
    state->bpm = (state->flags & NVJ_SYNC_HAS_TEMPO) != 0u ? copy.tempo : 0.0;
    state->beat = (state->flags & NVJ_SYNC_HAS_BEAT) != 0u ? copy.beat : 0.0;
    if (valid_quantum(copy.quantum)) {
        state->quantum = copy.quantum;
    }
    state->age = clamp_age(copy.age) + (now > state_at ? now - state_at : 0.0);
    if (state->age > 1.0) {
        state->age = 1.0;
    }
    state->playing = (state->flags & NVJ_SYNC_HAS_TRANSPORT) != 0u && copy.playing != 0u ? 1u : 0u;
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
    plugin->id = "nyrexvj-link-bridge";
    plugin->name = "Ableton Link bridge";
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
