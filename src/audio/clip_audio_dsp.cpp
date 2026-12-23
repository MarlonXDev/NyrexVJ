#include "audio/clip_audio_dsp.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr double kPi = 3.14159265358979323846;

double clampHz(double rate, double hz) {
    return std::clamp(hz, 10.0, rate * 0.45);
}

BiquadCoefficients normalised(double b0, double b1, double b2, double a0, double a1, double a2) {
    BiquadCoefficients c;
    c.b0 = b0 / a0;
    c.b1 = b1 / a0;
    c.b2 = b2 / a0;
    c.a1 = a1 / a0;
    c.a2 = a2 / a0;
    return c;
}

double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 40; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < sum * 1e-14) {
            break;
        }
    }
    return sum;
}

double sinc(double x) {
    if (std::fabs(x) < 1e-9) {
        return 1.0;
    }
    return std::sin(kPi * x) / (kPi * x);
}

}

BiquadCoefficients lowShelf(double rate, double hz, double gainDb) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampHz(rate, hz) / rate;
    const double cs = std::cos(w0);
    const double alpha = std::sin(w0) / 2.0 * std::sqrt(2.0);
    const double beta = 2.0 * std::sqrt(a) * alpha;
    return normalised(a * ((a + 1.0) - (a - 1.0) * cs + beta), 2.0 * a * ((a - 1.0) - (a + 1.0) * cs), a * ((a + 1.0) - (a - 1.0) * cs - beta), (a + 1.0) + (a - 1.0) * cs + beta, -2.0 * ((a - 1.0) + (a + 1.0) * cs), (a + 1.0) + (a - 1.0) * cs - beta);
}

BiquadCoefficients highShelf(double rate, double hz, double gainDb) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampHz(rate, hz) / rate;
    const double cs = std::cos(w0);
    const double alpha = std::sin(w0) / 2.0 * std::sqrt(2.0);
    const double beta = 2.0 * std::sqrt(a) * alpha;
    return normalised(a * ((a + 1.0) + (a - 1.0) * cs + beta), -2.0 * a * ((a - 1.0) + (a + 1.0) * cs), a * ((a + 1.0) + (a - 1.0) * cs - beta), (a + 1.0) - (a - 1.0) * cs + beta, 2.0 * ((a - 1.0) - (a + 1.0) * cs), (a + 1.0) - (a - 1.0) * cs - beta);
}

BiquadCoefficients peaking(double rate, double hz, double q, double gainDb) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * clampHz(rate, hz) / rate;
    const double cs = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    return normalised(1.0 + alpha * a, -2.0 * cs, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * cs, 1.0 - alpha / a);
}

BiquadCoefficients lowPass(double rate, double hz, double q) {
    const double w0 = 2.0 * kPi * clampHz(rate, hz) / rate;
    const double cs = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    return normalised((1.0 - cs) / 2.0, 1.0 - cs, (1.0 - cs) / 2.0, 1.0 + alpha, -2.0 * cs, 1.0 - alpha);
}

BiquadCoefficients highPass(double rate, double hz, double q) {
    const double w0 = 2.0 * kPi * clampHz(rate, hz) / rate;
    const double cs = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    return normalised((1.0 + cs) / 2.0, -(1.0 + cs), (1.0 + cs) / 2.0, 1.0 + alpha, -2.0 * cs, 1.0 - alpha);
}

double biquadMagnitudeDb(const BiquadCoefficients& c, double rate, double hz) {
    const double w = 2.0 * kPi * hz / rate;
    const double cw = std::cos(w);
    const double sw = std::sin(w);
    const double c2 = std::cos(2.0 * w);
    const double s2 = std::sin(2.0 * w);
    const double nr = c.b0 + c.b1 * cw + c.b2 * c2;
    const double ni = -(c.b1 * sw + c.b2 * s2);
    const double dr = 1.0 + c.a1 * cw + c.a2 * c2;
    const double di = -(c.a1 * sw + c.a2 * s2);
    const double num = nr * nr + ni * ni;
    const double den = dr * dr + di * di;
    return 10.0 * std::log10(std::max(num, 1e-30) / std::max(den, 1e-30));
}

void Biquad::set(const BiquadCoefficients& coefficients) {
    c_ = coefficients;
}

void Biquad::reset() {
    z1_[0] = z1_[1] = z2_[0] = z2_[1] = 0.0;
}

void Biquad::process(float* stereo, size_t frames) {
    for (size_t n = 0; n < frames; ++n) {
        for (int ch = 0; ch < 2; ++ch) {
            const double x = stereo[2 * n + static_cast<size_t>(ch)];
            const double y = c_.b0 * x + z1_[ch];
            z1_[ch] = c_.b1 * x - c_.a1 * y + z2_[ch];
            z2_[ch] = c_.b2 * x - c_.a2 * y;
            stereo[2 * n + static_cast<size_t>(ch)] = static_cast<float>(y);
        }
    }
}

void StripDsp::prepare(int rate) {
    rate_ = rate > 0 ? rate : kClipAudioRate;
    reset();
}

void StripDsp::reset() {
    low_.reset();
    mid_.reset();
    high_.reset();
    filter_.reset();
    configured_ = false;
    gainValid_ = false;
    gain_ = 0.0f;
}

void StripDsp::configure(const AudioStrip& strip) {
    const bool lowChanged = !configured_ || strip.eqLowDb != applied_.eqLowDb;
    const bool midChanged = !configured_ || strip.eqMidDb != applied_.eqMidDb;
    const bool highChanged = !configured_ || strip.eqHighDb != applied_.eqHighDb;
    const bool filterChanged = !configured_ || strip.filter != applied_.filter || strip.filterHz != applied_.filterHz;
    const double rate = static_cast<double>(rate_);
    if (lowChanged) {
        low_.set(lowShelf(rate, kLowHz, strip.eqLowDb));
    }
    if (midChanged) {
        mid_.set(peaking(rate, kMidHz, kMidQ, strip.eqMidDb));
    }
    if (highChanged) {
        high_.set(highShelf(rate, kHighHz, strip.eqHighDb));
    }
    if (filterChanged) {
        if (strip.filter == StripFilter::LowPass) {
            filter_.set(lowPass(rate, strip.filterHz, kFilterQ));
        } else if (strip.filter == StripFilter::HighPass) {
            filter_.set(highPass(rate, strip.filterHz, kFilterQ));
        }
    }
    applied_ = strip;
    configured_ = true;
    eqActive_ = strip.hasEq();
    filterActive_ = strip.filter != StripFilter::Off;
}

void StripDsp::process(const AudioStrip& strip, bool audible, float* stereo, size_t frames) {
    if (frames == 0) {
        return;
    }
    configure(strip);
    if (filterActive_) {
        filter_.process(stereo, frames);
    }
    if (eqActive_) {
        if (strip.eqLowDb != 0.0f) {
            low_.process(stereo, frames);
        }
        if (strip.eqMidDb != 0.0f) {
            mid_.process(stereo, frames);
        }
        if (strip.eqHighDb != 0.0f) {
            high_.process(stereo, frames);
        }
    }
    const float base = audible ? dbToGain(strip.gainDb) : 0.0f;
    const float pan = std::clamp(strip.pan, -1.0f, 1.0f);
    const float targetLeft = base * (pan > 0.0f ? 1.0f - pan : 1.0f);
    const float targetRight = base * (pan < 0.0f ? 1.0f + pan : 1.0f);
    if (!gainValid_) {
        gain_ = targetLeft;
        gainRight_ = targetRight;
        gainValid_ = true;
    }
    if (gain_ == targetLeft && gainRight_ == targetRight) {
        if (targetLeft != 1.0f || targetRight != 1.0f) {
            for (size_t n = 0; n < frames; ++n) {
                stereo[2 * n] *= targetLeft;
                stereo[2 * n + 1] *= targetRight;
            }
        }
        return;
    }
    const float startLeft = gain_;
    const float startRight = gainRight_;
    const float inverse = 1.0f / static_cast<float>(frames);
    for (size_t n = 0; n < frames; ++n) {
        const bool last = n + 1 == frames;
        const float t = static_cast<float>(n + 1) * inverse;
        stereo[2 * n] *= last ? targetLeft : startLeft + (targetLeft - startLeft) * t;
        stereo[2 * n + 1] *= last ? targetRight : startRight + (targetRight - startRight) * t;
    }
    gain_ = targetLeft;
    gainRight_ = targetRight;
}

void Limiter::prepare(int rate) {
    const double seconds = 0.08;
    releaseCoefficient_ = static_cast<float>(std::exp(-1.0 / (seconds * static_cast<double>(rate > 0 ? rate : kClipAudioRate))));
    reset();
    stats_ = LimiterStats{};
}

void Limiter::reset() {
    gain_ = 1.0f;
    head_ = 0;
    std::memset(delay_, 0, sizeof(delay_));
    for (float& need : need_) {
        need = 1.0f;
    }
}

void Limiter::setCeilingDb(float db) {
    ceiling_ = std::pow(10.0f, std::clamp(finiteAudioOr(db, kDefaultCeilingDb), kMinCeilingDb, kMaxCeilingDb) / 20.0f);
}

void Limiter::process(float* stereo, size_t frames) {
    for (size_t n = 0; n < frames; ++n) {
        float l = stereo[2 * n];
        float r = stereo[2 * n + 1];
        if (!std::isfinite(l)) {
            l = 0.0f;
        }
        if (!std::isfinite(r)) {
            r = 0.0f;
        }
        const float peak = std::max(std::fabs(l), std::fabs(r));
        if (peak > 1.0f) {
            ++stats_.overSamples;
        }
        const float needNew = peak > ceiling_ ? ceiling_ / peak : 1.0f;
        const float outL = delay_[head_][0];
        const float outR = delay_[head_][1];
        const float needOut = need_[head_];
        delay_[head_][0] = l;
        delay_[head_][1] = r;
        need_[head_] = needNew;

        float maxSlope = 0.0f;
        float minNeed = 1.0f;
        const auto consider = [&](float need, int d) {
            if (need < minNeed) {
                minNeed = need;
            }
            if (need < gain_) {
                const float slope = (gain_ - need) / static_cast<float>(d + 1);
                if (slope > maxSlope) {
                    maxSlope = slope;
                }
            }
        };
        consider(needOut, 0);
        for (int i = 1; i < kLookahead; ++i) {
            consider(need_[(head_ + static_cast<size_t>(i)) % static_cast<size_t>(kLookahead)], i);
        }
        consider(needNew, kLookahead);
        if (maxSlope > 0.0f) {
            gain_ -= maxSlope;
        } else {
            gain_ = std::min(minNeed, gain_ + (1.0f - gain_) * (1.0f - releaseCoefficient_));
        }
        if (needOut < gain_) {
            gain_ = needOut;
        }
        head_ = (head_ + 1) % static_cast<size_t>(kLookahead);

        float yl = outL * gain_;
        float yr = outR * gain_;
        const float tolerance = ceiling_ * 1.00001f;
        if (std::fabs(yl) > ceiling_) {
            if (std::fabs(yl) > tolerance) {
                ++stats_.clampedSamples;
            }
            yl = std::copysign(ceiling_, yl);
        }
        if (std::fabs(yr) > ceiling_) {
            if (std::fabs(yr) > tolerance) {
                ++stats_.clampedSamples;
            }
            yr = std::copysign(ceiling_, yr);
        }
        if (gain_ < 0.999f) {
            ++stats_.limitedSamples;
            stats_.maxReductionDb = std::max(stats_.maxReductionDb, -20.0f * std::log10(std::max(gain_, 1e-6f)));
        }
        stats_.peak = std::max(stats_.peak, std::max(std::fabs(yl), std::fabs(yr)));
        stereo[2 * n] = yl;
        stereo[2 * n + 1] = yr;
    }
}

void StreamResampler::configure(int sourceRate, int targetRate) {
    sourceRate_ = std::max(sourceRate, 1);
    targetRate_ = std::max(targetRate, 1);
    passthrough_ = sourceRate_ == targetRate_;
    step_ = static_cast<double>(sourceRate_) / static_cast<double>(targetRate_);
    cutoff_ = std::min(1.0, 1.0 / step_);
    buildTable();
    reset();
}

void StreamResampler::buildTable() {
    table_.clear();
    if (passthrough_) {
        return;
    }
    const int widen = std::max(1, static_cast<int>(std::ceil(1.0 / std::min(1.0, 1.0 / step_))));
    const int half = kHalfTaps * widen;
    const int taps = half * 2;
    table_.assign(static_cast<size_t>(kPhases + 1) * static_cast<size_t>(taps), 0.0f);
    const double beta = 8.0;
    const double norm = besselI0(beta);
    for (int p = 0; p <= kPhases; ++p) {
        const double frac = static_cast<double>(p) / static_cast<double>(kPhases);
        double sum = 0.0;
        for (int t = 0; t < taps; ++t) {
            const double x = static_cast<double>(t - half + 1) - frac;
            const double ratio = x / static_cast<double>(half);
            double window = 0.0;
            if (std::fabs(ratio) < 1.0) {
                window = besselI0(beta * std::sqrt(1.0 - ratio * ratio)) / norm;
            }
            const double value = cutoff_ * sinc(cutoff_ * x) * window;
            table_[static_cast<size_t>(p) * static_cast<size_t>(taps) + static_cast<size_t>(t)] = static_cast<float>(value);
            sum += value;
        }
        if (sum > 0.0) {
            for (int t = 0; t < taps; ++t) {
                table_[static_cast<size_t>(p) * static_cast<size_t>(taps) + static_cast<size_t>(t)] /= static_cast<float>(sum);
            }
        }
    }
}

size_t StreamResampler::historyFrames() const {
    return passthrough_ ? 0 : static_cast<size_t>(table_.size() / (static_cast<size_t>(kPhases) + 1) / 2);
}

void StreamResampler::reset(double startOffset) {
    const size_t lead = historyFrames();
    input_.assign(lead * 2, 0.0f);
    consumed_ = 0;
    position_ = static_cast<double>(lead) + std::max(0.0, startOffset);
}

void StreamResampler::push(const float* stereo, size_t frames) {
    input_.insert(input_.end(), stereo, stereo + frames * 2);
}

size_t StreamResampler::available() const {
    const size_t frames = input_.size() / 2;
    if (passthrough_) {
        return frames - std::min(frames, static_cast<size_t>(position_));
    }
    const size_t taps = table_.size() / (static_cast<size_t>(kPhases) + 1);
    const size_t half = taps / 2;
    if (frames <= half + 1) {
        return 0;
    }
    const double usable = static_cast<double>(frames - half) - position_;
    return usable <= 0.0 ? 0 : static_cast<size_t>(std::ceil(usable / step_));
}

void StreamResampler::compact() {
    const size_t taps = passthrough_ ? 0 : table_.size() / (static_cast<size_t>(kPhases) + 1);
    const size_t keep = taps / 2 + 1;
    const size_t base = static_cast<size_t>(position_);
    if (base > keep + 4096) {
        const size_t drop = base - keep;
        input_.erase(input_.begin(), input_.begin() + static_cast<std::ptrdiff_t>(drop * 2));
        position_ -= static_cast<double>(drop);
    }
}

size_t StreamResampler::pull(float* stereo, size_t frames) {
    size_t produced = 0;
    if (passthrough_) {
        const size_t have = input_.size() / 2;
        const size_t base = static_cast<size_t>(position_);
        const size_t count = std::min(frames, have - std::min(have, base));
        if (count > 0) {
            std::copy_n(input_.data() + base * 2, count * 2, stereo);
        }
        position_ += static_cast<double>(count);
        compact();
        return count;
    }
    const size_t taps = table_.size() / (static_cast<size_t>(kPhases) + 1);
    const size_t half = taps / 2;
    const size_t have = input_.size() / 2;
    while (produced < frames) {
        const size_t i0 = static_cast<size_t>(position_);
        if (i0 + half >= have) {
            break;
        }
        const double frac = position_ - static_cast<double>(i0);
        const double scaled = frac * static_cast<double>(kPhases);
        const size_t p = std::min(static_cast<size_t>(scaled), static_cast<size_t>(kPhases) - 1);
        const float blend = static_cast<float>(scaled - static_cast<double>(p));
        const float* a = table_.data() + p * taps;
        const float* b = a + taps;
        const float* in = input_.data() + (i0 + 1 - half) * 2;
        float l = 0.0f;
        float r = 0.0f;
        for (size_t t = 0; t < taps; ++t) {
            const float h = a[t] + (b[t] - a[t]) * blend;
            l += in[2 * t] * h;
            r += in[2 * t + 1] * h;
        }
        stereo[2 * produced] = l;
        stereo[2 * produced + 1] = r;
        ++produced;
        position_ += step_;
    }
    compact();
    return produced;
}

}
