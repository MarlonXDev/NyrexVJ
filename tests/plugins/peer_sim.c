#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PEER_MAGIC0 'N'
#define PEER_MAGIC1 'V'
#define PEER_MAGIC2 'P'
#define PEER_MAGIC3 'S'
#define PEER_VERSION 1
#define PEER_TYPE_STATE 1
#define PEER_TYPE_HELLO 2
#define PEER_TYPE_TEMPO 3
#define PEER_TYPE_TRANSPORT 4
#define PEER_FLAG_PLAYING 1
#define PEER_FLAG_TRANSPORT 2
#define PEER_SIZE 56
#define QUEUE_SIZE 512
#define REQUEST_LIMIT 32

typedef struct Delayed {
    uint64_t release;
    uint8_t data[PEER_SIZE];
} Delayed;

typedef struct Request {
    uint64_t apply;
    int tempo;
    double value;
} Request;

typedef struct Options {
    double bpm;
    double beat0;
    double rate;
    double jitterMs;
    double loss;
    double dup;
    double periodMs;
    double ackMs;
    int playing;
    int transport;
    uint32_t participants;
    uint64_t seed;
} Options;

static Options options;
static uint64_t rngState = 1;
static uint64_t refNs = 0;
static double refBeat = 0.0;
static double bpm = 120.0;
static int playing = 1;
static uint32_t session = 1;
static uint32_t sequence = 0;
static int targetKnown = 0;
static struct sockaddr_in target;
static Delayed queue[QUEUE_SIZE];
static int queued = 0;
static Request requests[REQUEST_LIMIT];
static int requestCount = 0;
static int sock = -1;

static uint64_t mono(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static double uniform(void)
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 7;
    rngState ^= rngState << 17;
    return (double)(rngState >> 11) / 9007199254740992.0;
}

static double beatAt(uint64_t t)
{
    return refBeat + ((double)(int64_t)(t - refNs)) * 1.0e-9 * bpm * options.rate / 60.0;
}

static void announce(const char* what)
{
    printf("%s %llu %.9f %.6f %.9f %d\n", what, (unsigned long long)refNs, refBeat, bpm, options.rate, playing);
    fflush(stdout);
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

static void putDouble(uint8_t* p, double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put64(p, bits);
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

static void rebase(uint64_t t)
{
    refBeat = beatAt(t);
    refNs = t;
}

static void applyRequest(const Request* request, uint64_t t)
{
    if (request->tempo) {
        if (request->value >= 20.0 && request->value <= 300.0) {
            rebase(t);
            bpm = request->value;
            announce("timeline");
        }
    } else {
        playing = request->value >= 0.5 ? 1 : 0;
        rebase(t);
        announce("timeline");
    }
}

static void schedule(int tempo, double value, uint64_t t)
{
    Request request;
    request.apply = t + (uint64_t)(options.ackMs * 1.0e6);
    request.tempo = tempo;
    request.value = value;
    if (options.ackMs <= 0.0) {
        applyRequest(&request, t);
        return;
    }
    if (requestCount < REQUEST_LIMIT) {
        requests[requestCount++] = request;
    }
}

static void makeDatagram(uint8_t* out, uint8_t type, uint64_t t)
{
    memset(out, 0, PEER_SIZE);
    out[0] = PEER_MAGIC0;
    out[1] = PEER_MAGIC1;
    out[2] = PEER_MAGIC2;
    out[3] = PEER_MAGIC3;
    out[4] = PEER_VERSION;
    out[5] = type;
    out[6] = (uint8_t)((playing ? PEER_FLAG_PLAYING : 0) | (options.transport ? PEER_FLAG_TRANSPORT : 0));
    put32(out + 8, session);
    put32(out + 12, ++sequence);
    put32(out + 16, options.participants);
    putDouble(out + 24, bpm);
    putDouble(out + 32, beatAt(t));
    put64(out + 40, t);
}

static void enqueue(const uint8_t* data, uint64_t release)
{
    if (queued >= QUEUE_SIZE) {
        return;
    }
    queue[queued].release = release;
    memcpy(queue[queued].data, data, PEER_SIZE);
    ++queued;
}

static void tick(uint64_t t)
{
    uint8_t data[PEER_SIZE];
    uint64_t release;
    if (!targetKnown) {
        return;
    }
    makeDatagram(data, PEER_TYPE_STATE, t);
    if (uniform() < options.loss) {
        return;
    }
    release = t + (uint64_t)(uniform() * options.jitterMs * 1.0e6);
    enqueue(data, release);
    if (uniform() < options.dup) {
        enqueue(data, t + (uint64_t)(uniform() * options.jitterMs * 1.0e6));
    }
}

static void flushDue(uint64_t t)
{
    int i = 0;
    while (i < queued) {
        if (queue[i].release <= t) {
            if (targetKnown) {
                sendto(sock, queue[i].data, PEER_SIZE, 0, (const struct sockaddr*)&target, sizeof(target));
            }
            queue[i] = queue[queued - 1];
            --queued;
        } else {
            ++i;
        }
    }
}

static void applyDue(uint64_t t)
{
    int i = 0;
    while (i < requestCount) {
        if (requests[i].apply <= t) {
            Request request = requests[i];
            requests[i] = requests[requestCount - 1];
            --requestCount;
            applyRequest(&request, t);
        } else {
            ++i;
        }
    }
}

static void receiveAll(uint64_t t)
{
    uint8_t data[128];
    struct sockaddr_in from;
    socklen_t length;
    ssize_t n;
    for (;;) {
        length = sizeof(from);
        n = recvfrom(sock, data, sizeof(data), MSG_DONTWAIT, (struct sockaddr*)&from, &length);
        if (n < 0) {
            break;
        }
        if (n != PEER_SIZE || data[0] != PEER_MAGIC0 || data[1] != PEER_MAGIC1 || data[2] != PEER_MAGIC2 || data[3] != PEER_MAGIC3 || data[4] != PEER_VERSION) {
            continue;
        }
        if (data[5] == PEER_TYPE_HELLO) {
            target = from;
            targetKnown = 1;
        } else if (data[5] == PEER_TYPE_TEMPO) {
            schedule(1, getDouble(data + 48), t);
        } else if (data[5] == PEER_TYPE_TRANSPORT) {
            schedule(0, getDouble(data + 48), t);
        }
    }
}

static void command(char* line, uint64_t t)
{
    double value = 0.0;
    if (sscanf(line, "tempo %lf", &value) == 1) {
        if (value >= 20.0 && value <= 300.0) {
            rebase(t);
            bpm = value;
            announce("timeline");
        }
    } else if (sscanf(line, "play %lf", &value) == 1) {
        playing = value >= 0.5 ? 1 : 0;
        rebase(t);
        announce("timeline");
    } else if (sscanf(line, "rate %lf", &value) == 1) {
        if (value > 0.5 && value < 2.0) {
            rebase(t);
            options.rate = value;
            announce("timeline");
        }
    } else if (sscanf(line, "loss %lf", &value) == 1) {
        options.loss = value;
    } else if (strncmp(line, "timeline", 8) == 0) {
        announce("timeline");
    } else if (strncmp(line, "quit", 4) == 0) {
        exit(0);
    }
}

static int readCommands(uint64_t t)
{
    static char buffer[256];
    static size_t used = 0;
    ssize_t n = read(STDIN_FILENO, buffer + used, sizeof(buffer) - 1 - used);
    size_t start = 0;
    size_t i;
    if (n == 0) {
        return 0;
    }
    if (n < 0) {
        return errno == EAGAIN || errno == EINTR ? 1 : 0;
    }
    used += (size_t)n;
    for (i = 0; i < used; ++i) {
        if (buffer[i] == '\n') {
            buffer[i] = '\0';
            command(buffer + start, t);
            start = i + 1;
        }
    }
    if (start > 0) {
        memmove(buffer, buffer + start, used - start);
        used -= start;
    }
    if (used >= sizeof(buffer) - 1) {
        used = 0;
    }
    return 1;
}

static void parse(int argc, char** argv)
{
    int i;
    options.bpm = 120.0;
    options.beat0 = 0.37;
    options.rate = 1.0;
    options.periodMs = 10.0;
    options.playing = 1;
    options.transport = 1;
    options.participants = 2;
    options.seed = 1;
    for (i = 1; i + 1 < argc; i += 2) {
        const char* key = argv[i];
        const char* value = argv[i + 1];
        if (strcmp(key, "--bpm") == 0) {
            options.bpm = atof(value);
        } else if (strcmp(key, "--beat0") == 0) {
            options.beat0 = atof(value);
        } else if (strcmp(key, "--rate") == 0) {
            options.rate = atof(value);
        } else if (strcmp(key, "--jitter-ms") == 0) {
            options.jitterMs = atof(value);
        } else if (strcmp(key, "--loss") == 0) {
            options.loss = atof(value);
        } else if (strcmp(key, "--dup") == 0) {
            options.dup = atof(value);
        } else if (strcmp(key, "--period-ms") == 0) {
            options.periodMs = atof(value);
        } else if (strcmp(key, "--ack-ms") == 0) {
            options.ackMs = atof(value);
        } else if (strcmp(key, "--playing") == 0) {
            options.playing = atoi(value);
        } else if (strcmp(key, "--transport") == 0) {
            options.transport = atoi(value);
        } else if (strcmp(key, "--participants") == 0) {
            options.participants = (uint32_t)atoi(value);
        } else if (strcmp(key, "--seed") == 0) {
            options.seed = (uint64_t)strtoull(value, NULL, 10);
        }
    }
    if (options.bpm < 20.0 || options.bpm > 300.0 || options.periodMs < 1.0 || options.rate < 0.5 || options.rate > 2.0) {
        fprintf(stderr, "peer_sim: bad option\n");
        exit(2);
    }
}

int main(int argc, char** argv)
{
    struct sockaddr_in address;
    socklen_t length = sizeof(address);
    uint64_t nextTick;
    uint64_t period;
    struct pollfd fds[2];
    parse(argc, argv);
    rngState = options.seed * 2654435761ull + 88172645463325252ull;
    if (rngState == 0) {
        rngState = 1;
    }
    session = (uint32_t)(mono() & 0x7fffffffu) | 1u;
    bpm = options.bpm;
    playing = options.playing;
    refNs = mono();
    refBeat = options.beat0;
    signal(SIGPIPE, SIG_IGN);
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        return 3;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    if (bind(sock, (struct sockaddr*)&address, sizeof(address)) != 0 || getsockname(sock, (struct sockaddr*)&address, &length) != 0) {
        return 4;
    }
    printf("ready %u %d\n", (unsigned)ntohs(address.sin_port), (int)getpid());
    fflush(stdout);
    announce("timeline");
    period = (uint64_t)(options.periodMs * 1.0e6);
    nextTick = mono() + period;
    fds[0].fd = sock;
    fds[0].events = POLLIN;
    fds[1].fd = STDIN_FILENO;
    fds[1].events = POLLIN;
    for (;;) {
        uint64_t t = mono();
        uint64_t wake;
        int timeout;
        int i;
        if (t >= nextTick) {
            tick(t);
            nextTick += period;
            if (nextTick + period < t) {
                nextTick = t + period;
            }
        }
        flushDue(t);
        applyDue(t);
        t = mono();
        wake = nextTick;
        for (i = 0; i < queued; ++i) {
            if (queue[i].release < wake) {
                wake = queue[i].release;
            }
        }
        for (i = 0; i < requestCount; ++i) {
            if (requests[i].apply < wake) {
                wake = requests[i].apply;
            }
        }
        timeout = wake > t ? (int)((wake - t + 999999ull) / 1000000ull) : 0;
        if (poll(fds, 2, timeout) < 0 && errno != EINTR) {
            return 5;
        }
        if ((fds[0].revents & POLLIN) != 0) {
            receiveAll(mono());
        }
        if ((fds[1].revents & (POLLIN | POLLHUP)) != 0) {
            if (!readCommands(mono())) {
                return 0;
            }
        }
    }
}
