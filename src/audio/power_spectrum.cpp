#include "audio/power_spectrum.hpp"

#include "audio/lanes.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace nvj {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr std::size_t kPoints = PowerSpectrum::kSamples / 2;
constexpr std::size_t kTurn = 16;

struct Complex4 {
    Lanes4 re;
    Lanes4 im;
};

struct Wave {
    std::array<float, kPoints> re;
    std::array<float, kPoints> im;

    Complex4 at(std::size_t index) const { return {Lanes4::load(re.data() + index), Lanes4::load(im.data() + index)}; }
    void put(std::size_t index, Complex4 value) {
        value.re.store(re.data() + index);
        value.im.store(im.data() + index);
    }
};

struct Scratch {
    std::array<float, PowerSpectrum::kSamples> line;
    Wave first;
    Wave second;
    std::array<float, PowerSpectrum::kBins> power;
};

struct Tables {
    std::array<float, PowerSpectrum::kSamples> window;
    Wave turn{};
    std::array<float, kPoints + 1> splitCos;
    std::array<float, kPoints + 1> splitSin;

    Tables() {
        for (std::size_t i = 0; i < window.size(); ++i) {
            window[i] = 0.5f - 0.5f * std::cos(2.0f * kPi * static_cast<float>(i) / static_cast<float>(window.size() - 1));
        }
        for (std::size_t half = 1; half < kPoints; half *= 2) {
            for (std::size_t k = 0; k < half; ++k) {
                const float angle = -kPi * static_cast<float>(k) / static_cast<float>(half);
                turn.re[half + k] = std::cos(angle);
                turn.im[half + k] = std::sin(angle);
            }
        }
        for (std::size_t k = 0; k <= kPoints; ++k) {
            const float angle = -kPi * static_cast<float>(k) / static_cast<float>(kPoints);
            splitCos[k] = std::cos(angle);
            splitSin[k] = std::sin(angle);
        }
    }

    Complex4 turnOf(std::size_t index) const { return {Lanes4::all(turn.re[index]), Lanes4::all(turn.im[index])}; }
};

const Tables& tables() {
    static const Tables shared;
    return shared;
}

inline Complex4 turned(Complex4 value, Complex4 by) {
    return {value.re * by.re - value.im * by.im, value.re * by.im + value.im * by.re};
}

inline Complex4 operator+(Complex4 a, Complex4 b) {
    return {a.re + b.re, a.im + b.im};
}

inline Complex4 operator-(Complex4 a, Complex4 b) {
    return {a.re - b.re, a.im - b.im};
}

struct Four {
    Complex4 a;
    Complex4 b;
    Complex4 c;
    Complex4 d;
};

inline Four twoSteps(Four x, Complex4 near, Complex4 far, Complex4 farther) {
    const Complex4 c = turned(x.c, near);
    const Complex4 d = turned(x.d, near);
    const Complex4 upper = x.a + c;
    const Complex4 lower = x.a - c;
    const Complex4 upperTurned = turned(x.b + d, far);
    const Complex4 lowerTurned = turned(x.b - d, farther);
    return {upper + upperTurned, lower + lowerTurned, upper - upperTurned, lower - lowerTurned};
}

void loadWindowed(const float* ring, std::size_t oldest, float gain, const Tables& table, std::array<float, PowerSpectrum::kSamples>& line, Wave& out) {
    std::copy(ring + oldest, ring + PowerSpectrum::kSamples, line.begin());
    std::copy(ring, ring + oldest, line.begin() + static_cast<std::ptrdiff_t>(PowerSpectrum::kSamples - oldest));
    const Lanes4 loud = Lanes4::all(gain);
    for (std::size_t i = 0; i < kPoints; i += 4) {
        const Lanes4 a = Lanes4::load(line.data() + 2 * i) * Lanes4::load(table.window.data() + 2 * i) * loud;
        const Lanes4 b = Lanes4::load(line.data() + 2 * i + 4) * Lanes4::load(table.window.data() + 2 * i + 4) * loud;
        out.put(i, {evens(a, b), odds(a, b)});
    }
}

void widePass(const Wave& in, Wave& out, std::size_t half, const Tables& table) {
    const std::size_t row = kPoints / half;
    const std::size_t quarter = row / 4;
    for (std::size_t k = 0; k < half; ++k) {
        const Complex4 near = table.turnOf(half + k);
        const Complex4 far = table.turnOf(2 * half + k);
        const Complex4 farther = table.turnOf(3 * half + k);
        const std::size_t from = k * row;
        const std::size_t to = k * quarter;
        const std::size_t step = half * quarter;
        for (std::size_t r = 0; r < quarter; r += 4) {
            const Four x = twoSteps({in.at(from + r), in.at(from + quarter + r), in.at(from + 2 * quarter + r), in.at(from + 3 * quarter + r)}, near, far, farther);
            out.put(to + r, x.a);
            out.put(to + step + r, x.b);
            out.put(to + 2 * step + r, x.c);
            out.put(to + 3 * step + r, x.d);
        }
    }
}

void longPass(const Wave& in, Wave& out, std::size_t half, const Tables& table) {
    const std::size_t quarter = kPoints / half / 4 * half;
    for (std::size_t row = 0; row < quarter; row += half) {
        const std::size_t to = row * 4;
        for (std::size_t k = 0; k < half; k += 4) {
            const Four x = twoSteps({in.at(row + k), in.at(row + quarter + k), in.at(row + 2 * quarter + k), in.at(row + 3 * quarter + k)}, table.turn.at(half + k), table.turn.at(2 * half + k), table.turn.at(3 * half + k));
            out.put(to + k, x.a);
            out.put(to + half + k, x.b);
            out.put(to + 2 * half + k, x.c);
            out.put(to + 3 * half + k, x.d);
        }
    }
}

void turnTable(const std::array<float, kPoints>& in, std::array<float, kPoints>& out) {
    constexpr std::size_t kColumns = kPoints / kTurn;
    for (std::size_t row = 0; row < kTurn; row += 4) {
        const float* const from = in.data() + row * kColumns;
        for (std::size_t column = 0; column < kColumns; column += 4) {
            const Lanes4 a = Lanes4::load(from + column);
            const Lanes4 b = Lanes4::load(from + kColumns + column);
            const Lanes4 c = Lanes4::load(from + 2 * kColumns + column);
            const Lanes4 d = Lanes4::load(from + 3 * kColumns + column);
            const Lanes4 abEven = evens(a, b);
            const Lanes4 cdEven = evens(c, d);
            const Lanes4 abOdd = odds(a, b);
            const Lanes4 cdOdd = odds(c, d);
            float* const to = out.data() + column * kTurn + row;
            evens(abEven, cdEven).store(to);
            evens(abOdd, cdOdd).store(to + kTurn);
            odds(abEven, cdEven).store(to + 2 * kTurn);
            odds(abOdd, cdOdd).store(to + 3 * kTurn);
        }
    }
}

float powerAt(const Wave& wave, std::size_t k, const Tables& table) {
    const std::size_t a = k % kPoints;
    const std::size_t b = (kPoints - k) % kPoints;
    const float evenRe = 0.5f * (wave.re[a] + wave.re[b]);
    const float evenIm = 0.5f * (wave.im[a] - wave.im[b]);
    const float oddRe = 0.5f * (wave.im[a] + wave.im[b]);
    const float oddIm = 0.5f * (wave.re[b] - wave.re[a]);
    const float re = evenRe + oddRe * table.splitCos[k] - oddIm * table.splitSin[k];
    const float im = evenIm + oddRe * table.splitSin[k] + oddIm * table.splitCos[k];
    return re * re + im * im;
}

void split(const Wave& wave, std::size_t highestBin, const Tables& table, std::array<float, PowerSpectrum::kBins>& power) {
    const Lanes4 half = Lanes4::all(0.5f);
    power[0] = powerAt(wave, 0, table);
    std::size_t k = 1;
    for (; k <= highestBin && k + 3 < kPoints; k += 4) {
        const Complex4 a = wave.at(k);
        const Complex4 mirrored = wave.at(kPoints - k - 3);
        const Complex4 b = {backwards(mirrored.re), backwards(mirrored.im)};
        const Lanes4 cosine = Lanes4::load(table.splitCos.data() + k);
        const Lanes4 sine = Lanes4::load(table.splitSin.data() + k);
        const Lanes4 evenRe = half * (a.re + b.re);
        const Lanes4 evenIm = half * (a.im - b.im);
        const Lanes4 oddRe = half * (a.im + b.im);
        const Lanes4 oddIm = half * (b.re - a.re);
        const Lanes4 re = evenRe + oddRe * cosine - oddIm * sine;
        const Lanes4 im = evenIm + oddRe * sine + oddIm * cosine;
        (re * re + im * im).store(power.data() + k);
    }
    for (; k <= highestBin; ++k) {
        power[k] = powerAt(wave, k, table);
    }
}

}

const float* PowerSpectrum::measure(const float* ring, std::size_t oldest, float gain, std::size_t highestBin) {
    thread_local Scratch scratch;
    const Tables& table = tables();
    loadWindowed(ring, oldest, gain, table, scratch.line, scratch.first);
    widePass(scratch.first, scratch.second, 1, table);
    widePass(scratch.second, scratch.first, 4, table);
    turnTable(scratch.first.re, scratch.second.re);
    turnTable(scratch.first.im, scratch.second.im);
    longPass(scratch.second, scratch.first, 16, table);
    longPass(scratch.first, scratch.second, 64, table);
    longPass(scratch.second, scratch.first, 256, table);
    split(scratch.first, std::min(highestBin, kPoints), table, scratch.power);
    return scratch.power.data();
}

}
