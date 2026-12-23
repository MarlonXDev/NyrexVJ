#pragma once

#include <cmath>

#if defined(__SSE2__) || defined(_M_X64)
#define NVJ_LANES_SSE2 1
#include <emmintrin.h>
#elif defined(__aarch64__)
#define NVJ_LANES_NEON 1
#include <arm_neon.h>
#endif

namespace nvj {

#if defined(NVJ_LANES_SSE2)

struct Lanes4 {
    __m128 v;

    static Lanes4 load(const float* from) { return {_mm_loadu_ps(from)}; }
    static Lanes4 all(float value) { return {_mm_set1_ps(value)}; }
    void store(float* to) const { _mm_storeu_ps(to, v); }
};

inline Lanes4 operator+(Lanes4 a, Lanes4 b) { return {_mm_add_ps(a.v, b.v)}; }
inline Lanes4 operator-(Lanes4 a, Lanes4 b) { return {_mm_sub_ps(a.v, b.v)}; }
inline Lanes4 operator*(Lanes4 a, Lanes4 b) { return {_mm_mul_ps(a.v, b.v)}; }
inline Lanes4 lower(Lanes4 a, Lanes4 b) { return {_mm_min_ps(a.v, b.v)}; }
inline Lanes4 higher(Lanes4 a, Lanes4 b) { return {_mm_max_ps(a.v, b.v)}; }
inline Lanes4 root(Lanes4 a) { return {_mm_sqrt_ps(a.v)}; }
inline Lanes4 size(Lanes4 a) { return {_mm_andnot_ps(_mm_set1_ps(-0.0f), a.v)}; }
inline Lanes4 backwards(Lanes4 a) { return {_mm_shuffle_ps(a.v, a.v, _MM_SHUFFLE(0, 1, 2, 3))}; }
inline Lanes4 evens(Lanes4 a, Lanes4 b) { return {_mm_shuffle_ps(a.v, b.v, _MM_SHUFFLE(2, 0, 2, 0))}; }
inline Lanes4 odds(Lanes4 a, Lanes4 b) { return {_mm_shuffle_ps(a.v, b.v, _MM_SHUFFLE(3, 1, 3, 1))}; }
inline Lanes4 firstTwice(Lanes4 a) { return {_mm_unpacklo_ps(a.v, a.v)}; }
inline Lanes4 lastTwice(Lanes4 a) { return {_mm_unpackhi_ps(a.v, a.v)}; }
inline Lanes4 whereAbove(Lanes4 a, Lanes4 b, Lanes4 yes, Lanes4 no) {
    const __m128 mask = _mm_cmpgt_ps(a.v, b.v);
    return {_mm_or_ps(_mm_and_ps(mask, yes.v), _mm_andnot_ps(mask, no.v))};
}
inline Lanes4 keepWhereBelow(Lanes4 a, Lanes4 b, Lanes4 value) { return {_mm_and_ps(_mm_cmplt_ps(a.v, b.v), value.v)}; }

struct PowerOfTwo {
    Lanes4 fraction;
    Lanes4 exponent;
};

inline PowerOfTwo powerOfTwo(Lanes4 positive) {
    const __m128i bits = _mm_castps_si128(positive.v);
    const __m128i exponent = _mm_sub_epi32(_mm_srli_epi32(bits, 23), _mm_set1_epi32(126));
    const __m128i fraction = _mm_or_si128(_mm_and_si128(bits, _mm_set1_epi32(0x007fffff)), _mm_set1_epi32(0x3f000000));
    return {{_mm_castsi128_ps(fraction)}, {_mm_cvtepi32_ps(exponent)}};
}

struct Lanes2 {
    __m128d v;

    static Lanes2 of(double first, double second) { return {_mm_set_pd(second, first)}; }
    static Lanes2 all(double value) { return {_mm_set1_pd(value)}; }
    double first() const { return _mm_cvtsd_f64(v); }
    double second() const { return _mm_cvtsd_f64(_mm_unpackhi_pd(v, v)); }
};

inline Lanes2 operator+(Lanes2 a, Lanes2 b) { return {_mm_add_pd(a.v, b.v)}; }
inline Lanes2 operator-(Lanes2 a, Lanes2 b) { return {_mm_sub_pd(a.v, b.v)}; }
inline Lanes2 operator*(Lanes2 a, Lanes2 b) { return {_mm_mul_pd(a.v, b.v)}; }

#elif defined(NVJ_LANES_NEON)

struct Lanes4 {
    float32x4_t v;

    static Lanes4 load(const float* from) { return {vld1q_f32(from)}; }
    static Lanes4 all(float value) { return {vdupq_n_f32(value)}; }
    void store(float* to) const { vst1q_f32(to, v); }
};

inline Lanes4 operator+(Lanes4 a, Lanes4 b) { return {vaddq_f32(a.v, b.v)}; }
inline Lanes4 operator-(Lanes4 a, Lanes4 b) { return {vsubq_f32(a.v, b.v)}; }
inline Lanes4 operator*(Lanes4 a, Lanes4 b) { return {vmulq_f32(a.v, b.v)}; }
inline Lanes4 lower(Lanes4 a, Lanes4 b) { return {vminq_f32(a.v, b.v)}; }
inline Lanes4 higher(Lanes4 a, Lanes4 b) { return {vmaxq_f32(a.v, b.v)}; }
inline Lanes4 root(Lanes4 a) { return {vsqrtq_f32(a.v)}; }
inline Lanes4 size(Lanes4 a) { return {vabsq_f32(a.v)}; }
inline Lanes4 backwards(Lanes4 a) {
    const float32x4_t swapped = vrev64q_f32(a.v);
    return {vextq_f32(swapped, swapped, 2)};
}
inline Lanes4 evens(Lanes4 a, Lanes4 b) { return {vuzp1q_f32(a.v, b.v)}; }
inline Lanes4 odds(Lanes4 a, Lanes4 b) { return {vuzp2q_f32(a.v, b.v)}; }
inline Lanes4 firstTwice(Lanes4 a) { return {vzip1q_f32(a.v, a.v)}; }
inline Lanes4 lastTwice(Lanes4 a) { return {vzip2q_f32(a.v, a.v)}; }
inline Lanes4 whereAbove(Lanes4 a, Lanes4 b, Lanes4 yes, Lanes4 no) { return {vbslq_f32(vcgtq_f32(a.v, b.v), yes.v, no.v)}; }
inline Lanes4 keepWhereBelow(Lanes4 a, Lanes4 b, Lanes4 value) { return {vreinterpretq_f32_u32(vandq_u32(vcltq_f32(a.v, b.v), vreinterpretq_u32_f32(value.v)))}; }

struct PowerOfTwo {
    Lanes4 fraction;
    Lanes4 exponent;
};

inline PowerOfTwo powerOfTwo(Lanes4 positive) {
    const uint32x4_t bits = vreinterpretq_u32_f32(positive.v);
    const int32x4_t exponent = vsubq_s32(vreinterpretq_s32_u32(vshrq_n_u32(bits, 23)), vdupq_n_s32(126));
    const uint32x4_t fraction = vorrq_u32(vandq_u32(bits, vdupq_n_u32(0x007fffffu)), vdupq_n_u32(0x3f000000u));
    return {{vreinterpretq_f32_u32(fraction)}, {vcvtq_f32_s32(exponent)}};
}

struct Lanes2 {
    float64x2_t v;

    static Lanes2 of(double first, double second) { return {vsetq_lane_f64(second, vdupq_n_f64(first), 1)}; }
    static Lanes2 all(double value) { return {vdupq_n_f64(value)}; }
    double first() const { return vgetq_lane_f64(v, 0); }
    double second() const { return vgetq_lane_f64(v, 1); }
};

inline Lanes2 operator+(Lanes2 a, Lanes2 b) { return {vaddq_f64(a.v, b.v)}; }
inline Lanes2 operator-(Lanes2 a, Lanes2 b) { return {vsubq_f64(a.v, b.v)}; }
inline Lanes2 operator*(Lanes2 a, Lanes2 b) { return {vmulq_f64(a.v, b.v)}; }

#else

struct Lanes4 {
    float v[4];

    static Lanes4 load(const float* from) { return {{from[0], from[1], from[2], from[3]}}; }
    static Lanes4 all(float value) { return {{value, value, value, value}}; }
    void store(float* to) const {
        for (int i = 0; i < 4; ++i) {
            to[i] = v[i];
        }
    }
};

template <class Change>
inline Lanes4 eachLane(Change change) {
    return {{change(0), change(1), change(2), change(3)}};
}

inline Lanes4 operator+(Lanes4 a, Lanes4 b) { return eachLane([&](int i) { return a.v[i] + b.v[i]; }); }
inline Lanes4 operator-(Lanes4 a, Lanes4 b) { return eachLane([&](int i) { return a.v[i] - b.v[i]; }); }
inline Lanes4 operator*(Lanes4 a, Lanes4 b) { return eachLane([&](int i) { return a.v[i] * b.v[i]; }); }
inline Lanes4 lower(Lanes4 a, Lanes4 b) { return eachLane([&](int i) { return a.v[i] < b.v[i] ? a.v[i] : b.v[i]; }); }
inline Lanes4 higher(Lanes4 a, Lanes4 b) { return eachLane([&](int i) { return a.v[i] > b.v[i] ? a.v[i] : b.v[i]; }); }
inline Lanes4 root(Lanes4 a) { return eachLane([&](int i) { return std::sqrt(a.v[i]); }); }
inline Lanes4 size(Lanes4 a) { return eachLane([&](int i) { return std::fabs(a.v[i]); }); }
inline Lanes4 backwards(Lanes4 a) { return {{a.v[3], a.v[2], a.v[1], a.v[0]}}; }
inline Lanes4 evens(Lanes4 a, Lanes4 b) { return {{a.v[0], a.v[2], b.v[0], b.v[2]}}; }
inline Lanes4 odds(Lanes4 a, Lanes4 b) { return {{a.v[1], a.v[3], b.v[1], b.v[3]}}; }
inline Lanes4 firstTwice(Lanes4 a) { return {{a.v[0], a.v[0], a.v[1], a.v[1]}}; }
inline Lanes4 lastTwice(Lanes4 a) { return {{a.v[2], a.v[2], a.v[3], a.v[3]}}; }
inline Lanes4 whereAbove(Lanes4 a, Lanes4 b, Lanes4 yes, Lanes4 no) { return eachLane([&](int i) { return a.v[i] > b.v[i] ? yes.v[i] : no.v[i]; }); }
inline Lanes4 keepWhereBelow(Lanes4 a, Lanes4 b, Lanes4 value) { return eachLane([&](int i) { return a.v[i] < b.v[i] ? value.v[i] : 0.0f; }); }

struct PowerOfTwo {
    Lanes4 fraction;
    Lanes4 exponent;
};

inline PowerOfTwo powerOfTwo(Lanes4 positive) {
    PowerOfTwo parts;
    for (int i = 0; i < 4; ++i) {
        int exponent = 0;
        parts.fraction.v[i] = std::frexp(positive.v[i], &exponent);
        parts.exponent.v[i] = static_cast<float>(exponent);
    }
    return parts;
}

struct Lanes2 {
    double v[2];

    static Lanes2 of(double first, double second) { return {{first, second}}; }
    static Lanes2 all(double value) { return {{value, value}}; }
    double first() const { return v[0]; }
    double second() const { return v[1]; }
};

inline Lanes2 operator+(Lanes2 a, Lanes2 b) { return {{a.v[0] + b.v[0], a.v[1] + b.v[1]}}; }
inline Lanes2 operator-(Lanes2 a, Lanes2 b) { return {{a.v[0] - b.v[0], a.v[1] - b.v[1]}}; }
inline Lanes2 operator*(Lanes2 a, Lanes2 b) { return {{a.v[0] * b.v[0], a.v[1] * b.v[1]}}; }

#endif

inline float highestOf(Lanes4 a) {
    float value[4];
    a.store(value);
    const float first = value[0] > value[1] ? value[0] : value[1];
    const float second = value[2] > value[3] ? value[2] : value[3];
    return first > second ? first : second;
}

inline float sumOf(Lanes4 a) {
    float value[4];
    a.store(value);
    return (value[0] + value[1]) + (value[2] + value[3]);
}

}
