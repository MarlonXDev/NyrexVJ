#include "check.hpp"

#include "core/color_model.hpp"
#include "core/video_color.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace nvj;

bool near(double a, double b, double eps) {
    return std::fabs(a - b) <= eps;
}

bool relNear(double a, double b, double rel) {
    return std::fabs(a - b) <= rel * std::max(std::fabs(b), 1e-12);
}

std::uint32_t lcg(std::uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

double unit(std::uint32_t& state) {
    return static_cast<double>(lcg(state) >> 8) / 16777216.0;
}

struct Pair {
    double input;
    double expected;
};

void testPqPublishedValues() {
    const std::array<Pair, 13> table = {{{0.0001, 0.001667188218}, {0.001, 0.006302377055}, {0.01, 0.021486213799}, {0.1, 0.062336865663}, {1.0, 0.149945732100}, {10.0, 0.299699092421}, {48.0, 0.436408014714}, {100.0, 0.508078421517}, {203.0, 0.580688881042}, {400.0, 0.652578597563}, {1000.0, 0.751827096247}, {4000.0, 0.902572393311}, {10000.0, 1.0}}};
    for (const Pair& row : table) {
        CHECK(near(nitsToPq(row.input), row.expected, 2e-11));
        CHECK(relNear(pqToNits(row.expected), row.input, 1e-8));
    }
    const std::array<Pair, 6> eotf = {{{0.1, 0.3245655915}, {0.25, 5.1541760098}, {0.5, 92.2457089941}, {0.58, 201.6662621769}, {0.75, 983.3778555871}, {0.9, 3905.6446528345}}};
    for (const Pair& row : eotf) {
        CHECK(relNear(pqToNits(row.input), row.expected, 1e-9));
    }
    struct Code {
        double nits;
        int full;
        int narrow;
    };
    const std::array<Code, 6> codes = {{{100.0, 520, 509}, {203.0, 594, 573}, {1000.0, 769, 723}, {4000.0, 923, 855}, {10000.0, 1023, 940}, {0.0, 0, 64}}};
    for (const Code& code : codes) {
        const double signal = nitsToPq(code.nits);
        CHECK(static_cast<int>(std::lround(signal * 1023.0)) == code.full);
        CHECK(static_cast<int>(std::lround(64.0 + 876.0 * signal)) == code.narrow);
    }
    for (int code = 1; code <= 1023; ++code) {
        const double signal = code / 1023.0;
        CHECK(near(nitsToPq(pqToNits(signal)), signal, 1e-12));
    }
    CHECK(pqToNits(0.0) == 0.0);
    CHECK(near(pqToNits(1.0), 10000.0, 1e-6));
}

void testPqOotf() {
    const std::array<Pair, 7> ootf = {{{0.0001, 0.01686169}, {0.0003024, 0.24004758}, {0.001, 2.35534913}, {0.01, 53.59761738}, {0.1, 779.98836083}, {0.5, 4670.12489145}, {1.0, 9999.99372367}}};
    for (const Pair& row : ootf) {
        CHECK(relNear(pqOotf(row.input), row.expected, 2e-7));
    }
    const std::array<Pair, 6> oetf = {{{0.0001, 0.0277905003}, {0.001, 0.1980947716}, {0.01, 0.4469070010}, {0.1, 0.7247698167}, {0.5, 0.9192281430}, {1.0, 0.9999999343}}};
    for (const Pair& row : oetf) {
        CHECK(near(pqOetf(row.input), row.expected, 2e-9));
    }
    CHECK(pqOotf(0.0) == 0.0);
    CHECK(near(pqOetf(0.0), 0.0, 1e-6));
    CHECK(near(pqOotf(1.0), 10000.0, 0.01));
    CHECK(relNear(pqOotf(0.0003024 + 1e-12), pqOotf(0.0003024), 1e-2));
    double previous = -1.0;
    for (int i = 0; i <= 2000; ++i) {
        const double e = i / 2000.0;
        const double nits = pqOotf(e);
        CHECK(nits >= previous);
        previous = nits;
        CHECK(pqOetf(e) >= 0.0 && pqOetf(e) <= 1.0);
    }
    CHECK(pqOotf(-1.0) == 0.0);
    CHECK(near(pqOotf(7.0), pqOotf(1.0), 1e-9));
}

void testHlgPublishedValues() {
    const std::array<Pair, 4> inverse = {{{0.25, 0.020833333333}, {0.5, 0.083333333333}, {0.75, 0.264962559786}, {1.0, 1.000000024367}}};
    for (const Pair& row : inverse) {
        CHECK(near(hlgInverseOetf(row.input), row.expected, 1e-9));
    }
    const std::array<Pair, 4> oetf = {{{0.01, 0.173205080757}, {0.18, 0.672358132598}, {0.265, 0.750027752501}, {0.5, 0.871643471345}}};
    for (const Pair& row : oetf) {
        CHECK(near(hlgOetf(row.input), row.expected, 1e-9));
    }
    CHECK(near(hlgOetf(1.0 / 12.0), 0.5, 1e-12));
    CHECK(near(hlgInverseOetf(0.75), 0.265, 5e-4));
    struct Eotf {
        double peak;
        double signal;
        double nits;
    };
    const std::array<Eotf, 6> eotf = {{{1000.0, 0.5, 50.69702849}, {1000.0, 0.75, 203.15214535}, {1000.0, 1.0, 1000.00002924}, {600.0, 0.5, 38.34317391}, {600.0, 0.75, 137.94891763}, {600.0, 1.0, 600.00001618}}};
    for (const Eotf& row : eotf) {
        const Color3 grey = hlgEotf({row.signal, row.signal, row.signal}, row.peak);
        for (double channel : grey) {
            CHECK(relNear(channel, row.nits, 1e-6));
        }
    }
    CHECK(near(hlgEotf({0.75, 0.75, 0.75}, 1000.0)[1], kDefaultReferenceWhiteNits, 0.5));
    CHECK(near(nitsToPq(hlgEotf({0.75, 0.75, 0.75}, 1000.0)[0]), nitsToPq(203.0), 0.002));
}

void testHlgOotfProperties() {
    const Color3 w = lumaCoefficients(Primaries::Rec2020);
    std::uint32_t state = 11;
    for (double peak : {400.0, 600.0, 1000.0, 1500.0, 2000.0}) {
        const double gamma = hlgSystemGamma(peak);
        for (int i = 0; i < 300; ++i) {
            const Color3 scene{unit(state), unit(state), unit(state)};
            const Color3 display = hlgOotf(scene, peak);
            const double ys = w[0] * scene[0] + w[1] * scene[1] + w[2] * scene[2];
            const double yd = w[0] * display[0] + w[1] * display[1] + w[2] * display[2];
            CHECK(relNear(yd, peak * std::pow(ys, gamma), 1e-9));
            const Color3 signal{unit(state), unit(state), unit(state)};
            const Color3 light = hlgEotf(signal, peak);
            const Color3 back = hlgInverseEotf(light, peak);
            for (size_t c = 0; c < 3; ++c) {
                CHECK(near(back[c], signal[c], 2e-7));
            }
        }
        const Color3 white = hlgOotf({1.0, 1.0, 1.0}, peak);
        for (double channel : white) {
            CHECK(near(channel, peak, 1e-9));
        }
    }
    const Color3 black = hlgOotf({0.0, 0.0, 0.0}, 1000.0);
    CHECK(black[0] == 0.0 && black[1] == 0.0 && black[2] == 0.0);
    const Color3 none = hlgInverseEotf({0.0, 0.0, 0.0}, 1000.0);
    CHECK(none[0] == 0.0 && none[1] == 0.0 && none[2] == 0.0);
    const Color3 nan = hlgEotf({std::nan(""), 0.5, 0.5}, 1000.0);
    CHECK(std::isfinite(nan[1]) && std::isfinite(nan[2]));
    const Color3 fallbackPeak = hlgOotf({0.5, 0.5, 0.5}, -5.0);
    const Color3 defaultPeak = hlgOotf({0.5, 0.5, 0.5}, kDefaultPeakNits);
    CHECK(fallbackPeak == defaultPeak);
}

void testBt709AndBt2020() {
    const std::array<Pair, 7> oetf = {{{0.0, 0.0}, {0.001, 0.0045}, {0.018, 0.081247944035}, {0.05, 0.186452725745}, {0.18, 0.409007728864}, {0.5, 0.705515089922}, {1.0, 1.0}}};
    for (const Pair& row : oetf) {
        CHECK(near(bt709Oetf(row.input), row.expected, 1e-9));
        CHECK(near(bt2020Oetf(row.input, 10), row.expected, 1e-12));
    }
    CHECK(near(bt709Oetf(0.18), 0.409, 5e-4));
    const std::array<Pair, 4> inverse = {{{0.0045, 0.001}, {0.409, 0.179993914429}, {0.5, 0.259589400506}, {1.0, 1.0}}};
    for (const Pair& row : inverse) {
        CHECK(near(bt709InverseOetf(row.input), row.expected, 1e-9));
    }
    for (int bits : {10, 12}) {
        for (int i = 0; i <= 2000; ++i) {
            const double l = i / 2000.0;
            CHECK(near(bt2020InverseOetf(bt2020Oetf(l, bits), bits), l, 1e-9));
        }
    }
    CHECK(near(bt709InverseOetf(bt709Oetf(0.0179)), 0.0179, 1e-12));
    const double beta = 0.018053968510807;
    CHECK(near(bt2020Oetf(beta - 1e-13, 12), bt2020Oetf(beta + 1e-13, 12), 1e-9));
    CHECK(near(4.5 * beta, 1.09929682680944 * std::pow(beta, 0.45) - 0.09929682680944, 1e-12));
    const double gap = std::fabs(bt2020Oetf(0.18, 12) - bt2020Oetf(0.18, 10));
    CHECK(gap > 1e-5 && gap < 1e-3);
    CHECK(bt709Oetf(-1.0) == 0.0);
    CHECK(near(bt709Oetf(5.0), 1.0, 1e-12));
    double previous = -1.0;
    for (int i = 0; i <= 1000; ++i) {
        const double v = bt709Oetf(i / 1000.0);
        CHECK(v >= previous);
        previous = v;
    }
}

void testBt1886() {
    CHECK(relNear(bt1886Eotf(0.5, 100.0, 0.0), 18.9464570814, 1e-10));
    CHECK(near(bt1886Eotf(1.0, 100.0, 0.0), 100.0, 1e-10));
    CHECK(bt1886Eotf(0.0, 100.0, 0.0) == 0.0);
    CHECK(near(bt1886Eotf(0.0, 100.0, 0.05), 0.05, 1e-9));
    CHECK(near(bt1886Eotf(1.0, 100.0, 0.05), 100.0, 1e-9));
    CHECK(near(bt1886Eotf(0.5, 1.0, 0.0), std::pow(0.5, 2.4), 1e-12));
    for (double black : {0.0, 0.01, 0.05, 0.5}) {
        double previous = -1.0;
        for (int i = 0; i <= 1000; ++i) {
            const double v = i / 1000.0;
            const double nits = bt1886Eotf(v, 100.0, black);
            CHECK(nits >= previous);
            previous = nits;
            CHECK(near(bt1886InverseEotf(nits, 100.0, black), v, 1e-9));
        }
    }
    CHECK(bt1886InverseEotf(0.0, 100.0, 0.0) == 0.0);
    CHECK(bt1886InverseEotf(-3.0, 100.0, 0.0) == 0.0);
    CHECK(near(bt1886Eotf(0.5, -1.0, -1.0), bt1886Eotf(0.5, 100.0, 0.0), 1e-12));
    CHECK(near(bt1886Eotf(0.5, 100.0, 200.0), bt1886Eotf(0.5, 100.0, 0.0), 1e-12));
}

void testSdrCurvesAgainstReference() {
    struct Row {
        Transfer transfer;
        double encoded;
        double linear;
    };
    const std::array<Row, 14> rows = {{{Transfer::Srgb, 0.04045, 0.003130804954}, {Transfer::Srgb, 0.1, 0.010022825575}, {Transfer::Srgb, 0.2, 0.033104766571}, {Transfer::Srgb, 0.5, 0.214041140482}, {Transfer::Srgb, 0.75, 0.522521553968}, {Transfer::Gamma22, 0.1, 0.006309573445}, {Transfer::Gamma22, 0.5, 0.217637640824}, {Transfer::Gamma22, 0.75, 0.531049225103}, {Transfer::Gamma24, 0.1, 0.003981071706}, {Transfer::Gamma24, 0.5, 0.189464570814}, {Transfer::Gamma24, 0.75, 0.501356941303}, {Transfer::Gamma26, 0.1, 0.002511886432}, {Transfer::Gamma26, 0.5, 0.164938488847}, {Transfer::Gamma26, 0.75, 0.473324826985}}};
    for (const Row& row : rows) {
        CHECK(near(sdrToLinear(row.transfer, row.encoded), row.linear, 2e-11));
        CHECK(near(linearToSdr(row.transfer, row.linear), row.encoded, 1e-7));
    }
    for (Transfer t : {Transfer::Srgb, Transfer::Gamma22, Transfer::Gamma24, Transfer::Gamma26}) {
        CHECK(sdrToLinear(t, 0.0) == 0.0);
        CHECK(near(sdrToLinear(t, 1.0), 1.0, 1e-12));
        CHECK(linearToSdr(t, 0.0) == 0.0);
        CHECK(near(linearToSdr(t, 1.0), 1.0, 1e-12));
    }
}

struct Chromaticity {
    double x;
    double y;
};

struct PrimariesCase {
    Primaries primaries;
    std::array<Chromaticity, 3> colours;
    Matrix3 toXyz;
    Matrix3 fromXyz;
};

void testPrimariesAgainstPublishedMatrices() {
    const std::array<PrimariesCase, 3> cases = {{
        {Primaries::Rec709, {{{0.640, 0.330}, {0.300, 0.600}, {0.150, 0.060}}}, {0.4124, 0.3576, 0.1805, 0.2126, 0.7152, 0.0722, 0.0193, 0.1192, 0.9505}, {3.2406, -1.5372, -0.4986, -0.9689, 1.8758, 0.0415, 0.0557, -0.2040, 1.0570}},
        {Primaries::DisplayP3, {{{0.680, 0.320}, {0.265, 0.690}, {0.150, 0.060}}}, {0.4866, 0.2657, 0.1982, 0.2290, 0.6917, 0.0793, 0.0000, 0.0451, 1.0439}, {2.4935, -0.9314, -0.4027, -0.8295, 1.7627, 0.0236, 0.0358, -0.0762, 0.9569}},
        {Primaries::Rec2020, {{{0.708, 0.292}, {0.170, 0.797}, {0.131, 0.046}}}, {0.6370, 0.1446, 0.1689, 0.2627, 0.6780, 0.0593, 0.0000, 0.0281, 1.0610}, {1.7167, -0.3557, -0.2534, -0.6667, 1.6165, 0.0158, 0.0176, -0.0428, 0.9421}},
    }};
    for (const PrimariesCase& c : cases) {
        const Matrix3 toXyz = rgbToXyz(c.primaries);
        const Matrix3 fromXyz = xyzToRgb(c.primaries);
        for (size_t i = 0; i < 9; ++i) {
            CHECK(near(toXyz[i], c.toXyz[i], 6e-4));
            CHECK(near(fromXyz[i], c.fromXyz[i], 6e-4));
        }
        for (size_t colour = 0; colour < 3; ++colour) {
            const double x = toXyz[colour];
            const double y = toXyz[3 + colour];
            const double z = toXyz[6 + colour];
            const double sum = x + y + z;
            CHECK(near(x / sum, c.colours[colour].x, 1e-9));
            CHECK(near(y / sum, c.colours[colour].y, 1e-9));
        }
        const Color3 white = applyMatrix(toXyz, {1.0, 1.0, 1.0});
        CHECK(near(white[0], 0.95046, 2e-5) && near(white[1], 1.0, 1e-9) && near(white[2], 1.08906, 2e-5));
        CHECK(near(white[0] / (white[0] + white[1] + white[2]), 0.3127, 1e-9));
        CHECK(near(white[1] / (white[0] + white[1] + white[2]), 0.3290, 1e-9));
    }
}

void testPrimariesConversions() {
    struct Conversion {
        Primaries from;
        Primaries to;
        Matrix3 expected;
    };
    const std::array<Conversion, 6> conversions = {{
        {Primaries::Rec709, Primaries::Rec2020, {0.6274, 0.3293, 0.0433, 0.0691, 0.9195, 0.0114, 0.0164, 0.0880, 0.8956}},
        {Primaries::Rec2020, Primaries::Rec709, {1.6605, -0.5876, -0.0728, -0.1246, 1.1329, -0.0083, -0.0182, -0.1006, 1.1187}},
        {Primaries::Rec709, Primaries::DisplayP3, {0.8225, 0.1775, 0.0, 0.0332, 0.9668, 0.0, 0.0171, 0.0724, 0.9105}},
        {Primaries::DisplayP3, Primaries::Rec709, {1.2249, -0.2249, 0.0, -0.0421, 1.0421, 0.0, -0.0196, -0.0786, 1.0983}},
        {Primaries::DisplayP3, Primaries::Rec2020, {0.7538, 0.1986, 0.0476, 0.0457, 0.9418, 0.0125, -0.0012, 0.0176, 0.9836}},
        {Primaries::Rec2020, Primaries::DisplayP3, {1.3436, -0.2822, -0.0614, -0.0653, 1.0758, -0.0105, 0.0028, -0.0196, 1.0168}},
    }};
    for (const Conversion& c : conversions) {
        const Matrix3 m = primariesMatrix(c.from, c.to);
        for (size_t i = 0; i < 9; ++i) {
            CHECK(near(m[i], c.expected[i], 2e-4));
        }
        for (double grey : {0.0, 0.001, 0.2, 0.5, 1.0, 4.0}) {
            const Color3 out = applyMatrix(m, {grey, grey, grey});
            CHECK(near(out[0], grey, 1e-12) && near(out[1], grey, 1e-12) && near(out[2], grey, 1e-12));
        }
        const double rowSum0 = m[0] + m[1] + m[2];
        const double rowSum1 = m[3] + m[4] + m[5];
        const double rowSum2 = m[6] + m[7] + m[8];
        CHECK(near(rowSum0, 1.0, 1e-12) && near(rowSum1, 1.0, 1e-12) && near(rowSum2, 1.0, 1e-12));
        const Matrix3 back = primariesMatrix(c.to, c.from);
        std::uint32_t state = 21;
        for (int i = 0; i < 50; ++i) {
            const Color3 colour{unit(state), unit(state), unit(state)};
            const Color3 round = applyMatrix(back, applyMatrix(m, colour));
            CHECK(near(round[0], colour[0], 1e-9) && near(round[1], colour[1], 1e-9) && near(round[2], colour[2], 1e-9));
        }
    }
    const Matrix3 p3to2020 = primariesMatrix(Primaries::DisplayP3, Primaries::Rec2020);
    const Matrix3 viaXyz = primariesMatrix(Primaries::DisplayP3, Primaries::Rec709);
    const Matrix3 onward = primariesMatrix(Primaries::Rec709, Primaries::Rec2020);
    const Color3 sample{0.3, 0.6, 0.2};
    const Color3 direct = applyMatrix(p3to2020, sample);
    const Color3 chained = applyMatrix(onward, applyMatrix(viaXyz, sample));
    CHECK(near(direct[0], chained[0], 1e-9) && near(direct[1], chained[1], 1e-9) && near(direct[2], chained[2], 1e-9));
}

void testDitherPattern() {
    std::set<int> seen;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int value = ditherPattern(x, y);
            CHECK(value >= 0 && value < 64);
            seen.insert(value);
            CHECK(ditherPattern(x + 8, y) == value);
            CHECK(ditherPattern(x, y + 16) == value);
            CHECK(ditherPattern(x + 64, y + 24) == value);
        }
    }
    CHECK(seen.size() == 64);
    const std::array<int, 8> row0 = {0, 32, 8, 40, 2, 34, 10, 42};
    const std::array<int, 8> row1 = {48, 16, 56, 24, 50, 18, 58, 26};
    for (int x = 0; x < 8; ++x) {
        CHECK(ditherPattern(x, 0) == row0[static_cast<size_t>(x)]);
        CHECK(ditherPattern(x, 1) == row1[static_cast<size_t>(x)]);
    }
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const double t = ditherThreshold(x, y);
            CHECK(t > 0.0 && t < 1.0);
            CHECK(near(t * 64.0 - 0.5, static_cast<double>(ditherPattern(x, y)), 1e-12));
        }
    }
    CHECK(ditherPattern(-1, -1) == ditherPattern(7, 7));
}

void testDitherQuantize() {
    for (int k = 0; k <= 255; ++k) {
        const double exact = k / 255.0;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                CHECK(ditherQuantize8(exact, x, y) == k);
            }
        }
    }
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            CHECK(ditherQuantize8(0.0, x, y) == 0);
            CHECK(ditherQuantize8(1.0, x, y) == 255);
            CHECK(ditherQuantize8(-4.0, x, y) == 0);
            CHECK(ditherQuantize8(9.0, x, y) == 255);
        }
    }
    std::uint32_t state = 5;
    double worstMean = 0.0;
    for (int i = 0; i < 4000; ++i) {
        const double value = unit(state);
        const double scaled = value * 255.0;
        double sum = 0.0;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                const int level = ditherQuantize8(value, x, y);
                sum += level;
                CHECK(std::fabs(level - scaled) < 1.0);
                CHECK(std::abs(level - static_cast<int>(std::lround(scaled))) <= 1);
            }
        }
        worstMean = std::max(worstMean, std::fabs(sum / 64.0 - scaled));
    }
    CHECK(worstMean <= 1.0 / 128.0 + 1e-9);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            int previous = -1;
            for (int i = 0; i <= 2550; ++i) {
                const int level = ditherQuantize8(i / 2550.0, x, y);
                CHECK(level >= previous);
                previous = level;
            }
        }
    }
    double undithered = 0.0;
    double dithered = 0.0;
    for (int i = 0; i < 200; ++i) {
        const double value = (100.0 + 0.3 + i * 0.001) / 255.0;
        const double target = value * 255.0;
        undithered = std::max(undithered, std::fabs(std::round(target) - target));
        double sum = 0.0;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                sum += ditherQuantize8(value, x, y);
            }
        }
        dithered = std::max(dithered, std::fabs(sum / 64.0 - target));
    }
    CHECK(undithered > 0.29);
    CHECK(dithered < 0.01);
}

int referenceMatrixClass(int code, int height) {
    if (code == 8) {
        return 3;
    }
    if (code == 9 || code == 10) {
        return 2;
    }
    if (code == 1) {
        return 1;
    }
    if (code == 6 || code == 5) {
        return 0;
    }
    return height >= 720 ? 1 : 0;
}

void testMatrixAndRangeRules() {
    for (int code = -5; code <= 40; ++code) {
        for (int height : {0, 1, 288, 480, 576, 719, 720, 1080, 2160, 4320}) {
            CHECK(resolveMatrixClass(code, height) == referenceMatrixClass(code, height));
        }
    }
    CHECK(resolveMatrixClass(kSpcBt709, 480) == kMatrixClass709);
    CHECK(resolveMatrixClass(kSpcSmpte170m, 2160) == kMatrixClass601);
    CHECK(resolveMatrixClass(kSpcBt2020Cl, 1080) == kMatrixClass2020);
    CHECK(resolveMatrixClass(kSpcUnspecified, 719) == kMatrixClass601);
    CHECK(resolveMatrixClass(kSpcUnspecified, 720) == kMatrixClass709);
    for (int matrixClass = 0; matrixClass <= 3; ++matrixClass) {
        for (int range = 0; range <= 2; ++range) {
            for (int jpeg = 0; jpeg <= 1; ++jpeg) {
                const bool expected = matrixClass == 3 || range == 2 || jpeg == 1;
                CHECK(resolveFullRange(matrixClass, range, jpeg == 1) == expected);
            }
        }
    }
    CHECK(!resolveFullRange(kMatrixClass709, 0, false));
    CHECK(!resolveFullRange(kMatrixClass709, 1, false));
}

void testTransferClassification() {
    for (int code : {1, 2, 4, 6, 7, 13}) {
        CHECK(videoTransferInfo(code).handling == TransferHandling::Plain);
        CHECK(videoTransferInfo(code).known);
    }
    CHECK(videoTransferInfo(14).handling == TransferHandling::SdrBt2020);
    CHECK(videoTransferInfo(15).handling == TransferHandling::SdrBt2020);
    CHECK(videoTransferInfo(16).handling == TransferHandling::Pq);
    CHECK(videoTransferInfo(18).handling == TransferHandling::Hlg);
    for (int code : {5, 8, 9, 10, 11, 12, 17}) {
        CHECK(videoTransferInfo(code).handling == TransferHandling::Off);
        CHECK(videoTransferInfo(code).known);
    }
    for (int code : {0, 3}) {
        CHECK(videoTransferInfo(code).handling == TransferHandling::Off);
        CHECK(!videoTransferInfo(code).known);
        CHECK(std::string(videoTransferInfo(code).name) == "reserved");
    }
    for (int code : {-1, 19, 20, 255, 100000}) {
        CHECK(videoTransferInfo(code).handling == TransferHandling::Off);
        CHECK(!videoTransferInfo(code).known);
        CHECK(std::string(videoTransferInfo(code).name) == "unknown");
    }
    CHECK(isHdrTransferCode(16) && isHdrTransferCode(18));
    CHECK(!isHdrTransferCode(14) && !isHdrTransferCode(15) && !isHdrTransferCode(2) && !isHdrTransferCode(17));
    std::set<std::string> names;
    for (int code = 0; code <= 18; ++code) {
        CHECK(std::string(videoTransferInfo(code).name).size() >= 2);
        if (videoTransferInfo(code).known) {
            names.insert(videoTransferInfo(code).name);
        }
    }
    CHECK(names.size() == 17);
}

void testPrimariesAndMatrixClassification() {
    for (int code : {1, 2, 5, 6, 7}) {
        CHECK(videoPrimariesInfo(code).handling == PrimariesHandling::Plain);
    }
    for (int code : {9, 11, 12}) {
        CHECK(videoPrimariesInfo(code).handling == PrimariesHandling::Wide);
    }
    for (int code : {4, 8, 10, 22}) {
        CHECK(videoPrimariesInfo(code).handling == PrimariesHandling::Off);
        CHECK(videoPrimariesInfo(code).known);
    }
    for (int code : {0, 3, 13, 21, 23, 99, -2}) {
        CHECK(videoPrimariesInfo(code).handling == PrimariesHandling::Off);
        CHECK(!videoPrimariesInfo(code).known);
    }
    for (int code : {0, 1, 5, 6, 8, 9}) {
        CHECK(videoMatrixInfo(code).handling == MatrixHandling::Exact);
    }
    CHECK(videoMatrixInfo(2).handling == MatrixHandling::Guessed);
    for (int code : {4, 7, 10, 11, 12, 13, 14, 15, 16, 17}) {
        CHECK(videoMatrixInfo(code).handling == MatrixHandling::Off);
        CHECK(videoMatrixInfo(code).known);
    }
    for (int code : {3, 18, 99, -1}) {
        CHECK(videoMatrixInfo(code).handling == MatrixHandling::Off);
        CHECK(!videoMatrixInfo(code).known);
    }
}

std::vector<VideoColorNote> notesFor(int transfer, int primaries, int matrix, bool toneMap = true, bool follow = false, bool dolby = false, bool plus = false) {
    VideoColorInput input;
    input.transfer = transfer;
    input.primaries = primaries;
    input.matrix = matrix;
    input.toneMapOn = toneMap;
    input.followMetadata = follow;
    input.dolbyVision = dolby;
    input.hdr10Plus = plus;
    return videoColorNotes(input);
}

void testColorNotes() {
    CHECK(notesFor(1, 1, 1).empty());
    CHECK(notesFor(2, 2, 2).empty());
    CHECK(notesFor(2, 1, 6).empty());
    CHECK(notesFor(13, 1, 1).empty());
    CHECK(notesFor(6, 6, 6).empty());
    CHECK(notesFor(16, 9, 9).empty());
    CHECK(notesFor(18, 9, 9).empty());
    CHECK(notesFor(16, 12, 9).empty());
    {
        const std::vector<VideoColorNote> notes = notesFor(14, 9, 9);
        CHECK(notes.size() == 2);
        CHECK(notes[0].finding == VideoColorFinding::TransferSdrBt2020 && notes[0].code == 14);
        CHECK(notes[1].finding == VideoColorFinding::PrimariesWide && notes[1].code == 9 && notes[1].name == "BT.2020");
    }
    {
        const std::vector<VideoColorNote> notes = notesFor(15, 12, 1);
        CHECK(notes.size() == 2);
        CHECK(notes[1].finding == VideoColorFinding::PrimariesWide && notes[1].name == "Display P3");
    }
    {
        const std::vector<VideoColorNote> notes = notesFor(17, 8, 7);
        CHECK(notes.size() == 3);
        CHECK(notes[0] == (VideoColorNote{VideoColorFinding::TransferOff, 17, "SMPTE ST 428"}));
        CHECK(notes[1] == (VideoColorNote{VideoColorFinding::PrimariesOffSdr, 8, "generic film"}));
        CHECK(notes[2] == (VideoColorNote{VideoColorFinding::MatrixOff, 7, "SMPTE 240M"}));
    }
    {
        const std::vector<VideoColorNote> notes = notesFor(19, 3, 3);
        CHECK(notes.size() == 3);
        CHECK(notes[0].name == "unknown" && notes[1].name == "reserved" && notes[2].name == "reserved");
    }
    CHECK(notesFor(16, 2, 9).size() == 1);
    CHECK(notesFor(16, 2, 9)[0].finding == VideoColorFinding::PrimariesAssumedHdr);
    CHECK(notesFor(16, 2, 9, false).empty());
    CHECK(notesFor(16, 1, 9).size() == 1);
    CHECK(notesFor(16, 1, 9, true, true).empty());
    CHECK(notesFor(18, 1, 9, true, true).empty());
    CHECK(notesFor(18, 5, 9).size() == 1);
    {
        const std::vector<VideoColorNote> notes = notesFor(16, 9, 9, true, false, true, true);
        CHECK(notes.size() == 2);
        CHECK(notes[0].finding == VideoColorFinding::DolbyVision);
        CHECK(notes[1].finding == VideoColorFinding::Hdr10Plus);
    }
    CHECK(notesFor(1, 1, 1, true, false, false, true).size() == 1);
    CHECK(notesFor(1, 1, 1, true, false, true, false).size() == 1);
    for (int transfer = -2; transfer <= 25; ++transfer) {
        for (int primaries = -2; primaries <= 25; ++primaries) {
            for (int matrix = -2; matrix <= 20; ++matrix) {
                const std::vector<VideoColorNote> notes = notesFor(transfer, primaries, matrix);
                CHECK(notes.size() <= 3);
                for (const VideoColorNote& note : notes) {
                    CHECK(!note.name.empty());
                }
            }
        }
    }
}

}

void testDeinterlaceBlend() {
    std::vector<std::uint8_t> rows = {0, 100, 200, 50, 255, 255};
    nvj::deinterlaceBlend(rows.data(), rows.size(), 2, 3, false);
    CHECK(rows[0] == 100 && rows[1] == 75 && rows[2] == 228 && rows[3] == 153 && rows[4] == 255 && rows[5] == 255);
    std::vector<std::uint8_t> wide = {0x00, 0x10, 0x00, 0x30};
    nvj::deinterlaceBlend(wide.data(), wide.size(), 2, 2, true);
    CHECK(wide[0] == 0x00 && wide[1] == 0x20);
    std::vector<std::uint8_t> one = {9, 9};
    nvj::deinterlaceBlend(one.data(), one.size(), 2, 1, false);
    CHECK(one[0] == 9);
}

int main() {
    testDeinterlaceBlend();
    testPqPublishedValues();
    testPqOotf();
    testHlgPublishedValues();
    testHlgOotfProperties();
    testBt709AndBt2020();
    testBt1886();
    testSdrCurvesAgainstReference();
    testPrimariesAgainstPublishedMatrices();
    testPrimariesConversions();
    testDitherPattern();
    testDitherQuantize();
    testMatrixAndRangeRules();
    testTransferClassification();
    testPrimariesAndMatrixClassification();
    testColorNotes();
    return testing::finish();
}
