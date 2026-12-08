#include "abi/v1_4/nyrexvj_plugin.h"
#include "abi_entry.h"

static const AbiEntry kTable[] = {ABI_COMMON_TABLE, ABI_SIZE(NvjHost), ABI_FIELD(NvjHost, has_capability), ABI_FIELD(NvjHost, get_limits), ABI_FIELD(NvjHost, set_error), ABI_SIZE(NvjLimits),
    ABI_FIELD(NvjPlugin, get_parameter_info), ABI_FIELD(NvjPlugin, set_parameter), ABI_FIELD(NvjPlugin, sync_update), ABI_FIELD(NvjPlugin, process_frame), ABI_FIELD(NvjPlugin, describe_gpu_effect), ABI_SIZE(NvjGpuPass), ABI_FIELD(NvjGpuPass, size), ABI_FIELD(NvjGpuPass, fragment), ABI_FIELD(NvjGpuPass, scale), ABI_FIELD(NvjGpuPass, flags), ABI_SIZE(NvjGpuEffect), ABI_FIELD(NvjGpuEffect, size), ABI_FIELD(NvjGpuEffect, pass_count), ABI_FIELD(NvjGpuEffect, passes), ABI_CONST(NVJ_GPU_PASS_FEEDBACK), ABI_CONST(NYREXVJ_PLUGIN_MAX_GPU_PASSES), ABI_CONST(NYREXVJ_PLUGIN_MAX_GPU_SOURCE),
    ABI_SIZE(NvjEffectFrame), ABI_FIELD(NvjEffectFrame, size), ABI_FIELD(NvjEffectFrame, width), ABI_FIELD(NvjEffectFrame, height), ABI_FIELD(NvjEffectFrame, stride), ABI_FIELD(NvjEffectFrame, pixel_format), ABI_FIELD(NvjEffectFrame, flags), ABI_FIELD(NvjEffectFrame, time), ABI_FIELD(NvjEffectFrame, delta), ABI_FIELD(NvjEffectFrame, input), ABI_FIELD(NvjEffectFrame, output),
    ABI_CONST(NVJ_SOURCE_EFFECT_VIDEO), ABI_CONST(NVJ_PIXEL_RGBA8_STRAIGHT),
    ABI_SIZE(NvjParameterInfo), ABI_FIELD(NvjParameterInfo, size), ABI_FIELD(NvjParameterInfo, id), ABI_FIELD(NvjParameterInfo, name), ABI_FIELD(NvjParameterInfo, type), ABI_FIELD(NvjParameterInfo, minimum), ABI_FIELD(NvjParameterInfo, maximum), ABI_FIELD(NvjParameterInfo, default_number), ABI_FIELD(NvjParameterInfo, default_text), ABI_FIELD(NvjParameterInfo, enum_count), ABI_FIELD(NvjParameterInfo, enum_names), ABI_FIELD(NvjParameterInfo, unit), ABI_FIELD(NvjParameterInfo, description),
    ABI_SIZE(NvjValue), ABI_FIELD(NvjValue, size), ABI_FIELD(NvjValue, type), ABI_FIELD(NvjValue, number), ABI_FIELD(NvjValue, text),
    ABI_SIZE(NvjSyncRequest), ABI_FIELD(NvjSyncRequest, size), ABI_FIELD(NvjSyncRequest, flags), ABI_FIELD(NvjSyncRequest, time), ABI_FIELD(NvjSyncRequest, delta), ABI_FIELD(NvjSyncRequest, host_bpm), ABI_FIELD(NvjSyncRequest, quantum), ABI_FIELD(NvjSyncRequest, set_bpm), ABI_FIELD(NvjSyncRequest, set_playing),
    ABI_SIZE(NvjSyncState), ABI_FIELD(NvjSyncState, size), ABI_FIELD(NvjSyncState, status), ABI_FIELD(NvjSyncState, flags), ABI_FIELD(NvjSyncState, participants), ABI_FIELD(NvjSyncState, bpm), ABI_FIELD(NvjSyncState, beat), ABI_FIELD(NvjSyncState, quantum), ABI_FIELD(NvjSyncState, age), ABI_FIELD(NvjSyncState, playing),
    ABI_CONST(NVJ_SOURCE_SYNC), ABI_CONST(NVJ_PARAM_FLOAT), ABI_CONST(NVJ_PARAM_INTEGER), ABI_CONST(NVJ_PARAM_BOOLEAN), ABI_CONST(NVJ_PARAM_ENUM), ABI_CONST(NVJ_PARAM_STRING),
    ABI_CONST(NVJ_SYNC_OFFLINE), ABI_CONST(NVJ_SYNC_CONNECTING), ABI_CONST(NVJ_SYNC_ALONE), ABI_CONST(NVJ_SYNC_ACTIVE),
    ABI_CONST(NVJ_SYNC_HAS_TEMPO), ABI_CONST(NVJ_SYNC_HAS_BEAT), ABI_CONST(NVJ_SYNC_HAS_TRANSPORT), ABI_CONST(NVJ_SYNC_CAN_SET_TEMPO), ABI_CONST(NVJ_SYNC_CAN_SET_TRANSPORT),
    ABI_CONST(NVJ_SYNC_REQUEST_TEMPO), ABI_CONST(NVJ_SYNC_REQUEST_TRANSPORT),
    ABI_CONST(NYREXVJ_PLUGIN_MAX_SOURCES_V12), ABI_CONST(NYREXVJ_PLUGIN_MAX_PARAMETERS_V12), ABI_CONST(NYREXVJ_PLUGIN_MAX_ENUM_VALUES), ABI_CONST(NYREXVJ_PLUGIN_MAX_STRING)};

size_t abi_v1_4_count(void)
{
    return sizeof(kTable) / sizeof(kTable[0]);
}

const AbiEntry* abi_v1_4_entry(size_t index)
{
    return index < abi_v1_4_count() ? &kTable[index] : NULL;
}
