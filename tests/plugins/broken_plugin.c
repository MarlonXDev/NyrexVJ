#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#endif

#include "nyrexvj_plugin.h"
#include "test_env.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

#define MODE_SLOW 1
#define MODE_HANG 2
#define MODE_FAIL 3
#define MODE_CRASH 4
#define MODE_RANGE 5
#define MODE_CREATE_FAIL 6
#define MODE_ENTRY_FAIL 7
#define MODE_NO_ENTRY 8
#define MODE_DUPLICATE_SOURCE 9
#define MODE_API_MISMATCH 10
#define MODE_LOAD_SLOW 11
#define MODE_OVERFLOW 12
#define MODE_IMAGE_CHANGED 13
#define MODE_SLOW_FRAME 14
#define MODE_TOO_MANY_SOURCES 15
#define MODE_ID_MISMATCH 16
#define MODE_NO_MODULATION 17
#define MODE_CRASH_CREATE 18
#define MODE_CRASH_LOAD 19
#define MODE_LOG_SPAM 20
#define MODE_TABLE_OVERFLOW 21
#define MODE_TABLE_SIZE 22
#define MODE_SOURCE_OVERFLOW 23
#define MODE_BUSY_FRAME 24
#define MODE_ERROR_TEXT 25
#define MODE_ENTRY_TEXT 26
#define MODE_CRASH_ONCE 27
#define MODE_LOAD_HANG 28
#define MODE_MEMHOG 29
#define MODE_FINE 99

#ifndef NVJ_BROKEN_MODE
#error NVJ_BROKEN_MODE must be defined
#endif

typedef struct BrokenInstance {
    const NvjHost* host;
    uint32_t source;
    uint32_t calls;
} BrokenInstance;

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

static void crash_now(void)
{
    volatile int* volatile target = NULL;
    *target = 1;
}

static int32_t get_source(uint32_t index, NvjSourceInfo* out)
{
    if (out == NULL) {
        return NVJ_FAILED;
    }
#if NVJ_BROKEN_MODE == MODE_SOURCE_OVERFLOW
    memset((char*)out + sizeof(NvjSourceInfo), 0x11, 8);
#endif
    if (index == 0) {
        out->id = "mod";
        out->name = "Broken modulation";
        out->kind = NVJ_SOURCE_MODULATION;
        out->parameter_count = 0;
        return NVJ_OK;
    }
    if (index == 1) {
#if NVJ_BROKEN_MODE == MODE_DUPLICATE_SOURCE
        out->id = "mod";
#else
        out->id = "img";
#endif
        out->name = "Broken image";
        out->kind = NVJ_SOURCE_FRAME;
        out->parameter_count = 0;
        return NVJ_OK;
    }
#if NVJ_BROKEN_MODE == MODE_TOO_MANY_SOURCES
    if (index < 9) {
        static char ids[9][8];
        ids[index][0] = 's';
        ids[index][1] = (char)('0' + index);
        ids[index][2] = 0;
        out->id = ids[index];
        out->name = "Extra";
        out->kind = NVJ_SOURCE_MODULATION;
        out->parameter_count = 0;
        return NVJ_OK;
    }
#endif
    return NVJ_FAILED;
}

static void* create(uint32_t source_index, const NvjHost* host)
{
#if NVJ_BROKEN_MODE == MODE_CREATE_FAIL
    (void)source_index;
    (void)host;
    return NULL;
#else
    BrokenInstance* self;
#if NVJ_BROKEN_MODE == MODE_CRASH_CREATE
    crash_now();
#endif
#if NVJ_BROKEN_MODE == MODE_CRASH_ONCE
    {
        char markerBuffer[512];
        const char* marker = nvj_env_text("NVJ_BROKEN_MARKER", markerBuffer, sizeof(markerBuffer));
        if (marker != NULL && marker[0] != '\0') {
            FILE* existing = fopen(marker, "rb");
            if (existing == NULL) {
                FILE* created = fopen(marker, "wb");
                if (created != NULL) {
                    fputs("crashed", created);
                    fclose(created);
                }
                crash_now();
            } else {
                fclose(existing);
            }
        }
    }
#endif
    self = (BrokenInstance*)calloc(1, sizeof(BrokenInstance));
    if (self == NULL) {
        return NULL;
    }
    self->host = host;
    self->source = source_index;
    return self;
#endif
}

static void destroy(void* instance)
{
    free(instance);
}

static int32_t modulation(void* instance, double time, double delta, float* value)
{
    BrokenInstance* self = (BrokenInstance*)instance;
    (void)time;
    (void)delta;
    if (self == NULL || value == NULL) {
        return NVJ_FAILED;
    }
    self->calls += 1u;
#if NVJ_BROKEN_MODE == MODE_SLOW
    pause_ms(60u);
    *value = 0.5f;
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_HANG
    for (;;) {
        pause_ms(10u);
    }
#elif NVJ_BROKEN_MODE == MODE_FAIL
    *value = 0.5f;
    return NVJ_FAILED;
#elif NVJ_BROKEN_MODE == MODE_CRASH
    if (self->calls > 2u) {
        crash_now();
    }
    *value = 0.5f;
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_RANGE
    if (self->calls == 1u) {
        *value = (float)NAN;
    } else if (self->calls == 2u) {
        *value = 5.0f;
    } else if (self->calls == 3u) {
        *value = -3.0f;
    } else if (self->calls == 4u) {
        *value = (float)INFINITY;
    } else {
        *value = 0.25f;
    }
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_MEMHOG
    {
        void* (*volatile allocate)(size_t) = malloc;
        void* block = allocate((size_t)1 << 30);
        if (block != NULL) {
            const char* touch = getenv("NVJ_MEMHOG_TOUCH");
            if (touch != NULL && touch[0] == '1') {
                volatile unsigned char* bytes = (volatile unsigned char*)block;
                size_t at;
#ifdef __APPLE__
                const char* path = getenv("NVJ_MEMHOG_NOTES");
                FILE* notes = path != NULL ? fopen(path, "a") : NULL;
                struct timespec began;
                clock_gettime(CLOCK_MONOTONIC, &began);
#endif
                for (at = 0; at < ((size_t)1 << 30); at += 4096u) {
                    bytes[at] = 1u;
#ifdef __APPLE__
                    if (notes != NULL && (at & (((size_t)1 << 25) - 1u)) == 0u) {
                        struct timespec now;
                        clock_gettime(CLOCK_MONOTONIC, &now);
                        fprintf(notes, "%u MiB after %.0f ms, ", (unsigned)(at >> 20), (double)(now.tv_sec - began.tv_sec) * 1000.0 + (double)(now.tv_nsec - began.tv_nsec) / 1000000.0);
                        fflush(notes);
                    }
#endif
                }
#ifdef __APPLE__
                if (notes != NULL) {
                    fclose(notes);
                }
#endif
            }
            free(block);
            *value = 0.9f;
        } else {
            *value = 0.1f;
        }
        return NVJ_OK;
    }
#elif NVJ_BROKEN_MODE == MODE_ERROR_TEXT
    if (self->host != NULL && NYREXVJ_HAS_FIELD(self->host, NvjHost, set_error) && self->host->set_error != NULL) {
        self->host->set_error(self->host->context, "the device was unplugged");
    }
    *value = 0.5f;
    return NVJ_FAILED;
#elif NVJ_BROKEN_MODE == MODE_LOG_SPAM
    if (self->host != NULL && self->host->log != NULL) {
        int i;
        for (i = 0; i < 50; ++i) {
            char text[32];
            snprintf(text, sizeof(text), "spam %u", (unsigned)self->calls);
            ++self->calls;
            self->host->log(self->host->context, NVJ_LOG_INFO, text);
        }
    }
    *value = 0.5f;
    return NVJ_OK;
#else
    *value = 0.5f;
    return NVJ_OK;
#endif
}

static int32_t frame(void* instance, double time, double delta, NvjImage* image)
{
    BrokenInstance* self = (BrokenInstance*)instance;
    (void)time;
    (void)delta;
    if (self == NULL || image == NULL || image->data == NULL) {
        return NVJ_FAILED;
    }
    self->calls += 1u;
#if NVJ_BROKEN_MODE == MODE_OVERFLOW
    memset(image->data, 0x40, (size_t)image->stride * image->height + 16u);
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_IMAGE_CHANGED
    memset(image->data, 0x40, (size_t)image->stride * image->height);
    image->width = 10u;
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_SLOW_FRAME
    pause_ms(250u);
    memset(image->data, 0x40, (size_t)image->stride * image->height);
    return NVJ_OK;
#elif NVJ_BROKEN_MODE == MODE_BUSY_FRAME
    pause_ms(60u);
    memset(image->data, 0x40, (size_t)image->stride * image->height);
    return NVJ_OK;
#else
    memset(image->data, 0x40, (size_t)image->stride * image->height);
    return NVJ_OK;
#endif
}

#if NVJ_BROKEN_MODE == MODE_NO_ENTRY
#define ENTRY_NAME nyrexvj_plugin_other_name
#else
#define ENTRY_NAME nyrexvj_plugin_entry
#endif

NYREXVJ_PLUGIN_EXPORT int32_t ENTRY_NAME(const NvjHost* host, NvjPlugin* plugin)
{
    if (host == NULL || plugin == NULL) {
        return NVJ_FAILED;
    }
#if NVJ_BROKEN_MODE == MODE_ENTRY_FAIL
    return NVJ_FAILED;
#endif
#if NVJ_BROKEN_MODE == MODE_ENTRY_TEXT
    if (NYREXVJ_HAS_FIELD(host, NvjHost, set_error) && host->set_error != NULL) {
        host->set_error(host->context, "no license file found");
    }
    return NVJ_FAILED;
#endif
#if NVJ_BROKEN_MODE == MODE_CRASH_LOAD
    crash_now();
#endif
#if NVJ_BROKEN_MODE == MODE_LOAD_SLOW
    pause_ms(2500u);
#endif
#if NVJ_BROKEN_MODE == MODE_LOAD_HANG
    for (;;) {
        pause_ms(10u);
    }
#endif
#if NVJ_BROKEN_MODE == MODE_API_MISMATCH
    plugin->api_major = 2u;
    plugin->api_minor = 0u;
#else
    plugin->api_major = NYREXVJ_PLUGIN_API_MAJOR;
    plugin->api_minor = NYREXVJ_PLUGIN_API_MINOR;
#endif
#if NVJ_BROKEN_MODE == MODE_ID_MISMATCH
    plugin->id = "someone-else";
#else
    plugin->id = "broken";
#endif
    plugin->name = "Broken Plugin";
    plugin->version = "0.0.1";
#if NVJ_BROKEN_MODE == MODE_TOO_MANY_SOURCES
    plugin->source_count = 9;
#else
    plugin->source_count = 2;
#endif
    plugin->get_source = get_source;
    plugin->create = create;
    plugin->destroy = destroy;
#if NVJ_BROKEN_MODE == MODE_NO_MODULATION
    plugin->modulation = NULL;
#else
    plugin->modulation = modulation;
#endif
    plugin->frame = frame;
#if NVJ_BROKEN_MODE == MODE_TABLE_OVERFLOW
    memset((char*)plugin + sizeof(NvjPlugin), 0x22, 8);
#endif
#if NVJ_BROKEN_MODE == MODE_TABLE_SIZE
    plugin->size = (uint32_t)sizeof(NvjPlugin) + 64u;
#endif
    return NVJ_OK;
}
