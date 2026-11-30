#include "core/onnx_lite_kernels.hpp"

#include <algorithm>
#include <atomic>

#if defined(__x86_64__) || defined(_M_X64)
#define NVJ_ONNX_X86 1
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#else
#define NVJ_ONNX_X86 0
#endif

#if NVJ_ONNX_X86 && !defined(_MSC_VER)
#define NVJ_ONNX_AVX2_TARGET __attribute__((target("avx2,fma")))
#else
#define NVJ_ONNX_AVX2_TARGET
#endif

namespace nvj::onnx {

namespace {

std::atomic<int> g_requested{0};

bool detectAvx2() {
#if NVJ_ONNX_X86
#if defined(_MSC_VER)
    int info[4] = {0, 0, 0, 0};
    __cpuid(info, 0);
    if (info[0] < 7) {
        return false;
    }
    __cpuid(info, 1);
    const bool osxsave = (info[2] & (1 << 27)) != 0;
    const bool avx = (info[2] & (1 << 28)) != 0;
    const bool fma = (info[2] & (1 << 12)) != 0;
    if (!osxsave || !avx || !fma) {
        return false;
    }
    if ((_xgetbv(0) & 6u) != 6u) {
        return false;
    }
    __cpuidex(info, 7, 0);
    return (info[1] & (1 << 5)) != 0;
#else
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#endif
#else
    return false;
#endif
}

}

bool avx2Supported() {
    static const bool supported = detectAvx2();
    return supported;
}

void setKernel(Kernel kernel) {
    g_requested.store(static_cast<int>(kernel));
}

Kernel requestedKernel() {
    return static_cast<Kernel>(g_requested.load());
}

Kernel activeKernel() {
    const Kernel wanted = requestedKernel();
    if (wanted == Kernel::Generic) {
        return Kernel::Generic;
    }
    return avx2Supported() ? Kernel::Avx2 : Kernel::Generic;
}

const char* kernelName(Kernel kernel) {
    switch (kernel) {
    case Kernel::Generic:
        return "generic";
    case Kernel::Avx2:
        return "avx2";
    default:
        return "auto";
    }
}

void gemmGeneric(const float* packed, int rows, int depth, const float* columns, int columnStride, int columnCount, const float* bias, float* out, std::size_t outStride) {
    const int blocks = (rows + kRowBlock - 1) / kRowBlock;
    for (int block = 0; block < blocks; ++block) {
        const float* a = packed + static_cast<std::size_t>(block) * static_cast<std::size_t>(depth) * kRowBlock;
        const int valid = std::min(kRowBlock, rows - block * kRowBlock);
        for (int n = 0; n < columnCount; n += 8) {
            float acc[kRowBlock][8] = {};
            const float* b = columns + n;
            const float* ap = a;
            for (int k = 0; k < depth; ++k) {
                for (int r = 0; r < kRowBlock; ++r) {
                    const float av = ap[r];
                    for (int j = 0; j < 8; ++j) {
                        acc[r][j] += av * b[j];
                    }
                }
                b += columnStride;
                ap += kRowBlock;
            }
            const int width = std::min(8, columnCount - n);
            for (int r = 0; r < valid; ++r) {
                const int row = block * kRowBlock + r;
                const float offset = bias != nullptr ? bias[row] : 0.0f;
                float* dst = out + static_cast<std::size_t>(row) * outStride + static_cast<std::size_t>(n);
                for (int j = 0; j < width; ++j) {
                    dst[j] = acc[r][j] + offset;
                }
            }
        }
    }
}

#if NVJ_ONNX_X86

NVJ_ONNX_AVX2_TARGET void gemmAvx2(const float* packed, int rows, int depth, const float* columns, int columnStride, int columnCount, const float* bias, float* out, std::size_t outStride) {
    const int blocks = (rows + kRowBlock - 1) / kRowBlock;
    for (int block = 0; block < blocks; ++block) {
        const float* a = packed + static_cast<std::size_t>(block) * static_cast<std::size_t>(depth) * kRowBlock;
        const int valid = std::min(kRowBlock, rows - block * kRowBlock);
        for (int n = 0; n < columnCount; n += kColumnBlock) {
            __m256 c00 = _mm256_setzero_ps();
            __m256 c01 = _mm256_setzero_ps();
            __m256 c10 = _mm256_setzero_ps();
            __m256 c11 = _mm256_setzero_ps();
            __m256 c20 = _mm256_setzero_ps();
            __m256 c21 = _mm256_setzero_ps();
            __m256 c30 = _mm256_setzero_ps();
            __m256 c31 = _mm256_setzero_ps();
            const float* b = columns + n;
            const float* ap = a;
            for (int k = 0; k < depth; ++k) {
                const __m256 b0 = _mm256_loadu_ps(b);
                const __m256 b1 = _mm256_loadu_ps(b + 8);
                const __m256 a0 = _mm256_broadcast_ss(ap);
                const __m256 a1 = _mm256_broadcast_ss(ap + 1);
                const __m256 a2 = _mm256_broadcast_ss(ap + 2);
                const __m256 a3 = _mm256_broadcast_ss(ap + 3);
                c00 = _mm256_fmadd_ps(a0, b0, c00);
                c01 = _mm256_fmadd_ps(a0, b1, c01);
                c10 = _mm256_fmadd_ps(a1, b0, c10);
                c11 = _mm256_fmadd_ps(a1, b1, c11);
                c20 = _mm256_fmadd_ps(a2, b0, c20);
                c21 = _mm256_fmadd_ps(a2, b1, c21);
                c30 = _mm256_fmadd_ps(a3, b0, c30);
                c31 = _mm256_fmadd_ps(a3, b1, c31);
                b += columnStride;
                ap += kRowBlock;
            }
            const __m256 lows[kRowBlock] = {c00, c10, c20, c30};
            const __m256 highs[kRowBlock] = {c01, c11, c21, c31};
            const int width = std::min(kColumnBlock, columnCount - n);
            for (int r = 0; r < valid; ++r) {
                const int row = block * kRowBlock + r;
                const __m256 offset = _mm256_set1_ps(bias != nullptr ? bias[row] : 0.0f);
                const __m256 lo = _mm256_add_ps(lows[r], offset);
                const __m256 hi = _mm256_add_ps(highs[r], offset);
                float* dst = out + static_cast<std::size_t>(row) * outStride + static_cast<std::size_t>(n);
                if (width == kColumnBlock) {
                    _mm256_storeu_ps(dst, lo);
                    _mm256_storeu_ps(dst + 8, hi);
                } else {
                    alignas(32) float tmp[kColumnBlock];
                    _mm256_store_ps(tmp, lo);
                    _mm256_store_ps(tmp + 8, hi);
                    for (int j = 0; j < width; ++j) {
                        dst[j] = tmp[j];
                    }
                }
            }
        }
    }
}

#else

void gemmAvx2(const float* packed, int rows, int depth, const float* columns, int columnStride, int columnCount, const float* bias, float* out, std::size_t outStride) {
    gemmGeneric(packed, rows, depth, columns, columnStride, columnCount, bias, out, outStride);
}

#endif

}
