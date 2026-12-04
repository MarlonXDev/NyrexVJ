#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef int PmError;
typedef int PmDeviceID;
typedef void PortMidiStream;
typedef int32_t PmMessage;
typedef int32_t PmTimestamp;

typedef struct {
    int structVersion;
    const char* interf;
    const char* name;
    int input;
    int output;
    int opened;
} PmDeviceInfo;

typedef struct {
    PmMessage message;
    PmTimestamp timestamp;
} PmEvent;

#define MAX_NAMES 8
#define OPEN_FAILED (-10000)
#define WRITE_FAILED (-9999)

typedef struct {
    int isInput;
    FILE* file;
    int hasPending;
    PmMessage pending;
} Stream;

static char* names[MAX_NAMES];
static int nameCount;
static PmDeviceInfo infos[MAX_NAMES * 2];
static const char* directory;
static int initialized;

static long long nowNs(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

PmError Pm_Initialize(void) {
    if (initialized) {
        return 0;
    }
    initialized = 1;
    directory = getenv("NVJ_PM_DIR");
    const char* list = getenv("NVJ_PM_DEVICES");
    if (list == NULL) {
        list = "NyrexVJ Bridge";
    }
    char* copy = strdup(list);
    char* save = NULL;
    for (char* token = strtok_r(copy, ";", &save); token != NULL && nameCount < MAX_NAMES; token = strtok_r(NULL, ";", &save)) {
        names[nameCount++] = strdup(token);
    }
    free(copy);
    for (int i = 0; i < nameCount; ++i) {
        for (int k = 0; k < 2; ++k) {
            PmDeviceInfo* info = &infos[i * 2 + k];
            info->structVersion = 200;
            info->interf = "NVJSHIM";
            info->name = names[i];
            info->input = k == 0 ? 1 : 0;
            info->output = k == 0 ? 0 : 1;
        }
    }
    return 0;
}

PmError Pm_Terminate(void) {
    initialized = 0;
    return 0;
}

int Pm_CountDevices(void) {
    return nameCount * 2;
}

const PmDeviceInfo* Pm_GetDeviceInfo(PmDeviceID id) {
    if (id < 0 || id >= nameCount * 2) {
        return NULL;
    }
    return &infos[id];
}

PmDeviceID Pm_GetDefaultInputDeviceID(void) {
    return nameCount > 0 ? 0 : -1;
}

PmDeviceID Pm_GetDefaultOutputDeviceID(void) {
    return nameCount > 0 ? 1 : -1;
}

const char* Pm_GetErrorText(PmError error) {
    return error == 0 ? "" : "midi shim error";
}

int Pm_HasHostError(PortMidiStream* stream) {
    (void)stream;
    return 0;
}

static Stream* openStream(PmDeviceID id, int isInput) {
    if (id < 0 || id >= nameCount * 2 || directory == NULL) {
        return NULL;
    }
    char path[1024];
    snprintf(path, sizeof(path), "%s/%d.%s", directory, id / 2, isInput ? "in" : "out");
    FILE* file = fopen(path, isInput ? "a+b" : "ab");
    if (file == NULL) {
        return NULL;
    }
    Stream* stream = calloc(1, sizeof(Stream));
    stream->isInput = isInput;
    stream->file = file;
    if (isInput) {
        fseek(file, 0, SEEK_END);
    } else {
        setvbuf(file, NULL, _IOLBF, 0);
    }
    return stream;
}

PmError Pm_OpenInput(PortMidiStream** out, PmDeviceID id, void* driver, int32_t buffer, void* proc, void* info) {
    (void)driver;
    (void)buffer;
    (void)proc;
    (void)info;
    Stream* stream = openStream(id, 1);
    if (stream == NULL) {
        return OPEN_FAILED;
    }
    *out = stream;
    return 0;
}

PmError Pm_OpenOutput(PortMidiStream** out, PmDeviceID id, void* driver, int32_t buffer, void* proc, void* info, int32_t latency) {
    (void)driver;
    (void)buffer;
    (void)proc;
    (void)info;
    (void)latency;
    Stream* stream = openStream(id, 0);
    if (stream == NULL) {
        return OPEN_FAILED;
    }
    *out = stream;
    return 0;
}

PmError Pm_Close(PortMidiStream* handle) {
    Stream* stream = handle;
    if (stream == NULL) {
        return 0;
    }
    fclose(stream->file);
    free(stream);
    return 0;
}

static void fill(Stream* stream) {
    if (stream->hasPending) {
        return;
    }
    char line[128];
    long position = ftell(stream->file);
    clearerr(stream->file);
    if (fgets(line, sizeof(line), stream->file) == NULL) {
        return;
    }
    size_t length = strlen(line);
    if (length == 0 || line[length - 1] != '\n') {
        fseek(stream->file, position, SEEK_SET);
        return;
    }
    unsigned status = 0;
    unsigned data1 = 0;
    unsigned data2 = 0;
    if (sscanf(line, "%x %x %x", &status, &data1, &data2) >= 1) {
        stream->pending = (PmMessage)((status & 0xFF) | ((data1 & 0xFF) << 8) | ((data2 & 0xFF) << 16));
        stream->hasPending = 1;
    }
}

PmError Pm_Poll(PortMidiStream* handle) {
    Stream* stream = handle;
    if (stream == NULL || !stream->isInput) {
        return 0;
    }
    fill(stream);
    return stream->hasPending ? 1 : 0;
}

int Pm_Read(PortMidiStream* handle, PmEvent* buffer, int32_t length) {
    Stream* stream = handle;
    if (stream == NULL || !stream->isInput || length <= 0) {
        return 0;
    }
    int count = 0;
    while (count < length) {
        fill(stream);
        if (!stream->hasPending) {
            break;
        }
        buffer[count].message = stream->pending;
        buffer[count].timestamp = 0;
        stream->hasPending = 0;
        ++count;
    }
    return count;
}

PmError Pm_WriteShort(PortMidiStream* handle, PmTimestamp when, PmMessage message) {
    (void)when;
    Stream* stream = handle;
    if (stream == NULL || stream->isInput) {
        return WRITE_FAILED;
    }
    fprintf(stream->file, "%lld %u %u %u\n", nowNs(), (unsigned)(message & 0xFF), (unsigned)((message >> 8) & 0xFF), (unsigned)((message >> 16) & 0xFF));
    return 0;
}

PmError Pm_WriteSysEx(PortMidiStream* handle, PmTimestamp when, unsigned char* message) {
    (void)when;
    Stream* stream = handle;
    if (stream == NULL || stream->isInput) {
        return WRITE_FAILED;
    }
    fprintf(stream->file, "%lld sysex", nowNs());
    for (int i = 0; i < 4096; ++i) {
        fprintf(stream->file, " %u", (unsigned)message[i]);
        if (message[i] == 0xF7) {
            break;
        }
    }
    fputc('\n', stream->file);
    return 0;
}
