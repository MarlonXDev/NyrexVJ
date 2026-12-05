#include "check.hpp"

#include "core/spatial_depth.hpp"
#include "scene3d/doc_build.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_world.hpp"
#include "scene3d/translucent_order.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace nvj;

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

std::vector<size_t> legacyOrder(const std::vector<TranslucentItem>& items, Vec3 eye, Vec3 axis) {
    struct Entry {
        size_t index;
        float depth;
    };
    std::vector<Entry> list;
    for (size_t i = 0; i < items.size(); ++i) {
        list.push_back({i, dot(items[i].centre - eye, axis)});
    }
    std::stable_sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return a.depth > b.depth; });
    std::vector<size_t> out;
    for (const Entry& e : list) {
        out.push_back(e.index);
    }
    return out;
}

std::vector<std::uint64_t> labels(const std::vector<TranslucentItem>& items, const std::vector<size_t>& order) {
    std::vector<std::uint64_t> out;
    for (const size_t i : order) {
        out.push_back(items[i].key);
    }
    return out;
}

Vec3 snapped(std::mt19937& random, int steps) {
    std::uniform_int_distribution<int> pick(-steps, steps);
    return {static_cast<float>(pick(random)) * 0.5f, static_cast<float>(pick(random)) * 0.5f, static_cast<float>(pick(random)) * 0.5f};
}

float ulps(float value, int count) {
    for (int i = 0; i < std::abs(count); ++i) {
        value = std::nextafter(value, count > 0 ? std::numeric_limits<float>::infinity() : -std::numeric_limits<float>::infinity());
    }
    return value;
}

void testKeysAndHashes() {
    for (const TranslucentOrder order : {TranslucentOrder::Sorted, TranslucentOrder::Stable, TranslucentOrder::Weighted}) {
        TranslucentOrder back = TranslucentOrder::Weighted;
        if (order == TranslucentOrder::Weighted) {
            back = TranslucentOrder::Sorted;
        }
        CHECK(translucentOrderFromKey(translucentOrderKey(order), back));
        CHECK(back == order);
    }
    TranslucentOrder keep = TranslucentOrder::Stable;
    CHECK(!translucentOrderFromKey("", keep));
    CHECK(!translucentOrderFromKey("Stable", keep));
    CHECK(!translucentOrderFromKey("oit", keep));
    CHECK(keep == TranslucentOrder::Stable);

    CHECK(translucentKey({1.0f, 2.0f, 3.0f}) == translucentKey({1.0f, 2.0f, 3.0f}));
    CHECK(translucentKey({1.0f, 2.0f, 3.0f}) != translucentKey({1.0f, 2.0f, 3.5f}));
    CHECK(translucentKey({1.0f, 2.0f}) != translucentKey({2.0f, 1.0f}));
    CHECK(translucentKey({0.0f}) == translucentKey({-0.0f}));
    CHECK(translucentKey({1.0f}, 7) != translucentKey({1.0f}, 8));
    std::set<std::uint64_t> seen;
    for (int i = 0; i < 2000; ++i) {
        seen.insert(translucentKey({static_cast<float>(i), 0.5f}));
    }
    CHECK(seen.size() == 2000);
    CHECK(translucentTolerance(2.0f) > translucentTolerance(1.0f));
    CHECK(translucentTolerance(0.0f) > 0.0f && translucentTolerance(std::nanf("")) > 0.0f && translucentTolerance(-3.0f) > 0.0f);
}

void testSortedIsTheOldOrder() {
    std::mt19937 random(11);
    int sets = 0;
    int same = 0;
    for (int round = 0; round < 3000; ++round) {
        const size_t count = 1 + static_cast<size_t>(random() % 40);
        std::vector<TranslucentItem> items(count);
        for (size_t i = 0; i < count; ++i) {
            items[i].centre = snapped(random, round % 2 == 0 ? 2 : 12);
            items[i].radius = 0.5f + static_cast<float>(random() % 4);
            items[i].key = random();
        }
        const Vec3 eye = snapped(random, 12) + Vec3{0.25f, 0.5f, 6.0f};
        const Vec3 axis = normalize(snapped(random, 3) - eye);
        TranslucentView view;
        view.eye = eye;
        view.axis = axis;
        view.scale = 3.0f;
        ++sets;
        if (sortTranslucent(items, view, TranslucentOrder::Sorted) == legacyOrder(items, eye, axis)) {
            ++same;
        }
    }
    CHECK(sets == 3000 && same == sets);
    std::printf("sorted order equals the old order in %d of %d random sets\n", same, sets);

    TranslucentView view;
    view.eye = {0.0f, 0.0f, 5.0f};
    view.axis = {0.0f, 0.0f, -1.0f};
    CHECK(sortTranslucent({}, view, TranslucentOrder::Sorted).empty());
    CHECK(sortTranslucent({}, view, TranslucentOrder::Stable).empty());
    TranslucentItem one;
    CHECK(sortTranslucent({one}, view, TranslucentOrder::Stable) == std::vector<size_t>{0});
}

void testStableIsIndependentOfTheListOrder() {
    TranslucentView view;
    view.eye = {0.0f, 0.0f, 8.0f};
    view.axis = {0.0f, 0.0f, -1.0f};
    view.scale = 2.0f;

    std::vector<TranslucentItem> items(6);
    const Vec3 same{1.0f, 0.5f, -1.0f};
    for (size_t i = 0; i < items.size(); ++i) {
        items[i].centre = same;
        items[i].radius = 1.0f + static_cast<float>(i % 3);
        items[i].key = 100 + i;
    }
    items[3].centre = {-1.0f, 0.5f, -1.0f};
    items[4].centre = {1.0f, -0.5f, -1.0f};
    std::vector<size_t> permutation(items.size());
    std::iota(permutation.begin(), permutation.end(), size_t{0});
    std::vector<std::uint64_t> reference;
    int permutations = 0;
    int agreeing = 0;
    do {
        std::vector<TranslucentItem> shuffled;
        for (const size_t i : permutation) {
            shuffled.push_back(items[i]);
        }
        const std::vector<size_t> order = sortTranslucent(shuffled, view, TranslucentOrder::Stable);
        const std::vector<std::uint64_t> sequence = labels(shuffled, order);
        if (reference.empty()) {
            reference = sequence;
        }
        ++permutations;
        agreeing += sequence == reference ? 1 : 0;
    } while (std::next_permutation(permutation.begin(), permutation.end()));
    CHECK(permutations == 720 && agreeing == 720);
    std::printf("stable order: %d of %d list orders give the same sequence\n", agreeing, permutations);

    std::vector<size_t> sortedOrder = sortTranslucent(items, view, TranslucentOrder::Stable);
    CHECK(items[sortedOrder.front()].radius >= items[sortedOrder.back()].radius);

    std::mt19937 random(5);
    int randomSets = 0;
    int randomAgree = 0;
    for (int round = 0; round < 400; ++round) {
        std::vector<TranslucentItem> set(30);
        for (size_t i = 0; i < set.size(); ++i) {
            set[i].centre = snapped(random, 2);
            set[i].radius = 0.5f + static_cast<float>(random() % 3);
            set[i].key = 1000 + (random() % 5) * 17;
        }
        const std::vector<std::uint64_t> expected = labels(set, sortTranslucent(set, view, TranslucentOrder::Stable));
        bool ok = true;
        for (int shuffle = 0; shuffle < 20; ++shuffle) {
            std::vector<TranslucentItem> mixed = set;
            std::shuffle(mixed.begin(), mixed.end(), random);
            const std::vector<size_t> order = sortTranslucent(mixed, view, TranslucentOrder::Stable);
            ok = ok && labels(mixed, order) == expected;
            std::vector<size_t> sorted = order;
            std::sort(sorted.begin(), sorted.end());
            for (size_t i = 0; i < sorted.size(); ++i) {
                ok = ok && sorted[i] == i;
            }
        }
        ++randomSets;
        randomAgree += ok ? 1 : 0;
    }
    CHECK(randomSets == 400 && randomAgree == 400);
    std::printf("stable order: %d of %d random sets with many equal distances agree over 20 shuffles each\n", randomAgree, randomSets);
}

void testStableIgnoresRoundingNoise() {
    TranslucentView view;
    view.eye = {0.0f, 1.0f, 9.0f};
    view.axis = {0.0f, 0.0f, -1.0f};
    view.scale = 1.5f;
    std::mt19937 random(23);
    int sets = 0;
    int unchanged = 0;
    for (int round = 0; round < 500; ++round) {
        std::vector<TranslucentItem> items(8);
        for (size_t i = 0; i < items.size(); ++i) {
            const float x = static_cast<float>(i / 2) * 0.7f - 1.0f;
            items[i].centre = {(i % 2 == 0 ? 1.0f : -1.0f) * (0.4f + x * x), 0.25f * static_cast<float>(i / 2), -1.0f};
            items[i].radius = 1.0f;
            items[i].key = 40 + i;
        }
        const std::vector<std::uint64_t> clean = labels(items, sortTranslucent(items, view, TranslucentOrder::Stable));
        bool ok = true;
        for (int trial = 0; trial < 10; ++trial) {
            std::vector<TranslucentItem> noisy = items;
            for (TranslucentItem& item : noisy) {
                item.centre.x = ulps(item.centre.x, static_cast<int>(random() % 7) - 3);
                item.centre.y = ulps(item.centre.y, static_cast<int>(random() % 7) - 3);
                item.centre.z = ulps(item.centre.z, static_cast<int>(random() % 7) - 3);
            }
            ok = ok && labels(noisy, sortTranslucent(noisy, view, TranslucentOrder::Stable)) == clean;
        }
        ++sets;
        unchanged += ok ? 1 : 0;
    }
    CHECK(unchanged == sets);
    std::printf("stable order: %d of %d sets keep their order with up to 3 ulps of noise on every coordinate\n", unchanged, sets);
}

void testToleranceBand() {
    TranslucentView view;
    view.eye = {0.0f, 0.0f, 10.0f};
    view.axis = {0.0f, 0.0f, -1.0f};
    view.scale = 1.0f;
    const float band = translucentTolerance(view.scale);
    std::vector<TranslucentItem> items(3);
    items[0].centre = {0.0f, 0.0f, 0.0f};
    items[0].radius = 1.0f;
    items[0].key = 1;
    items[1].centre = {0.0f, 0.0f, band * 0.4f};
    items[1].radius = 2.0f;
    items[1].key = 2;
    items[2].centre = {0.0f, 0.0f, band * 40.0f};
    items[2].radius = 0.5f;
    items[2].key = 3;
    const std::vector<size_t> order = sortTranslucent(items, view, TranslucentOrder::Stable);
    CHECK(order == (std::vector<size_t>{1, 0, 2}));

    items[1].radius = 0.25f;
    CHECK(sortTranslucent(items, view, TranslucentOrder::Stable) == (std::vector<size_t>{0, 1, 2}));
    items[1].radius = 1.0f;
    items[1].key = 0;
    CHECK(sortTranslucent(items, view, TranslucentOrder::Stable) == (std::vector<size_t>{1, 0, 2}));
}

void testNonFiniteInput() {
    TranslucentView view;
    view.eye = {0.0f, 0.0f, 9.0f};
    view.axis = {0.0f, 0.0f, -1.0f};
    view.scale = 1.0f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    std::vector<TranslucentItem> items(6);
    for (size_t i = 0; i < items.size(); ++i) {
        items[i].centre = {static_cast<float>(i), 0.0f, -static_cast<float>(i)};
        items[i].radius = 1.0f;
        items[i].key = 9 + i;
    }
    items[1].centre.x = nan;
    items[2].centre.z = inf;
    items[4].radius = nan;
    for (const TranslucentOrder order : {TranslucentOrder::Sorted, TranslucentOrder::Stable}) {
        const std::vector<size_t> result = sortTranslucent(items, view, order);
        std::vector<size_t> sorted = result;
        std::sort(sorted.begin(), sorted.end());
        bool permutation = sorted.size() == items.size();
        for (size_t i = 0; i < sorted.size(); ++i) {
            permutation = permutation && sorted[i] == i;
        }
        CHECK(permutation);
        CHECK(sortTranslucent(items, view, order) == result);
    }
}

struct Pass {
    int flips = 0;
    int outsideFlips = 0;
    int truthCrossings = 0;
    int bandFlips = 0;
    int bandEvents = 0;
    int tiedFlips = 0;
    int quickReversals = 0;
};

Pass walkTheCamera(const std::vector<TranslucentItem>& items, TranslucentOrder order, int steps, float scale, bool orbit, bool freeAxis) {
    Pass pass;
    std::vector<size_t> previous;
    std::vector<std::vector<int>> lastFlip(items.size(), std::vector<int>(items.size(), -100));
    std::vector<double> previousDistance;
    for (int step = 0; step <= steps; ++step) {
        const double t = static_cast<double>(step) / static_cast<double>(steps);
        const double angle = t * 2.0 * 3.14159265358979;
        Vec3 eye;
        Vec3 axis;
        if (orbit) {
            const double radius = 7.0 + 3.0 * std::sin(angle * 3.0);
            eye = {static_cast<float>(radius * std::sin(angle)), 1.5f + static_cast<float>(std::sin(angle * 2.0)), static_cast<float>(radius * std::cos(angle))};
            axis = freeAxis ? normalize(Vec3{static_cast<float>(std::sin(angle * 5.0)), 0.1f, static_cast<float>(-std::cos(angle * 5.0))}) : normalize(Vec3{0.0f, 0.0f, 0.0f} - eye);
        } else {
            eye = {0.0f, 1.0f, 9.0f};
            axis = normalize(Vec3{static_cast<float>(std::sin(angle)), 0.0f, static_cast<float>(-std::cos(angle))});
        }
        TranslucentView view;
        view.eye = eye;
        view.axis = axis;
        view.scale = scale;
        const std::vector<size_t> now = sortTranslucent(items, view, order);
        std::vector<double> distance(items.size());
        for (size_t i = 0; i < items.size(); ++i) {
            const Vec3 d = items[i].centre - eye;
            distance[i] = std::sqrt(static_cast<double>(d.x) * d.x + static_cast<double>(d.y) * d.y + static_cast<double>(d.z) * d.z);
        }
        if (!previous.empty()) {
            std::vector<size_t> rankBefore(items.size());
            std::vector<size_t> rankNow(items.size());
            for (size_t r = 0; r < previous.size(); ++r) {
                rankBefore[previous[r]] = r;
                rankNow[now[r]] = r;
            }
            for (size_t a = 0; a < items.size(); ++a) {
                for (size_t b = a + 1; b < items.size(); ++b) {
                    const bool flipped = (rankBefore[a] < rankBefore[b]) != (rankNow[a] < rankNow[b]);
                    const double gapBefore = previousDistance[a] - previousDistance[b];
                    const double gapNow = distance[a] - distance[b];
                    const double band = static_cast<double>(translucentTolerance(scale));
                    const bool inBandBefore = std::fabs(gapBefore) <= band;
                    const bool inBandNow = std::fabs(gapNow) <= band;
                    if (flipped) {
                        ++pass.flips;
                        if (step - lastFlip[a][b] <= 2) {
                            ++pass.quickReversals;
                        }
                        lastFlip[a][b] = step;
                        if (inBandBefore && inBandNow) {
                            ++pass.tiedFlips;
                        } else if (inBandBefore || inBandNow) {
                            ++pass.bandFlips;
                        } else {
                            ++pass.outsideFlips;
                        }
                    }
                    if (!inBandBefore && !inBandNow && (gapBefore > 0.0) != (gapNow > 0.0)) {
                        ++pass.truthCrossings;
                    }
                    if (inBandBefore != inBandNow || (inBandBefore && inBandNow && (gapBefore > 0.0) != (gapNow > 0.0))) {
                        ++pass.bandEvents;
                    }
                }
            }
        }
        previous = now;
        previousDistance = distance;
    }
    return pass;
}

std::vector<TranslucentItem> mirroredScene() {
    std::vector<TranslucentItem> items;
    std::uint64_t key = 500;
    for (int ring = 0; ring < 3; ++ring) {
        const float radius = 1.0f + 0.9f * static_cast<float>(ring);
        for (int side = 0; side < 2; ++side) {
            TranslucentItem item;
            item.centre = {(side == 0 ? 1.0f : -1.0f) * radius, 0.4f * static_cast<float>(ring), 0.0f};
            item.radius = 0.8f;
            item.key = key++;
            items.push_back(item);
        }
    }
    TranslucentItem core;
    core.centre = {0.0f, 0.0f, 0.0f};
    core.radius = 0.5f;
    core.key = key++;
    items.push_back(core);
    TranslucentItem shell;
    shell.centre = {0.0f, 0.0f, 0.0f};
    shell.radius = 2.4f;
    shell.key = key++;
    items.push_back(shell);
    return items;
}

void testCameraPaths() {
    const std::vector<TranslucentItem> items = mirroredScene();
    const Pass stable = walkTheCamera(items, TranslucentOrder::Stable, 3600, 3.0f, true, false);
    CHECK(stable.outsideFlips == stable.truthCrossings);
    CHECK(stable.tiedFlips == 0);
    CHECK(stable.bandFlips <= stable.bandEvents);
    CHECK(stable.quickReversals == 0);
    CHECK(stable.truthCrossings > 20);
    std::printf("camera orbit with dolly, stable order: %d order changes = %d at real distance crossings (%d expected) + %d where a pair enters or leaves the tie band (at most %d possible), %d inside the tie band, %d reversed within 2 frames\n", stable.flips, stable.outsideFlips, stable.truthCrossings, stable.bandFlips, stable.bandEvents, stable.tiedFlips, stable.quickReversals);

    const Pass turning = walkTheCamera(items, TranslucentOrder::Stable, 3600, 3.0f, false, true);
    CHECK(turning.flips == 0);
    const Pass legacyTurning = walkTheCamera(items, TranslucentOrder::Sorted, 3600, 3.0f, false, true);
    CHECK(legacyTurning.flips > 0);
    std::printf("camera turning on the spot: stable order %d changes, sorted along the view axis %d changes\n", turning.flips, legacyTurning.flips);

    const Pass legacyOrbit = walkTheCamera(items, TranslucentOrder::Sorted, 3600, 3.0f, true, false);
    CHECK(legacyOrbit.flips > 0);
    std::printf("camera orbit with dolly, sorted along the axis to the scene centre: %d order changes (ties by list order)\n", legacyOrbit.flips);

    for (const float scale : {0.05f, 1.0f, 40.0f}) {
        std::vector<TranslucentItem> scaled = items;
        for (TranslucentItem& item : scaled) {
            item.centre = item.centre * (scale);
            item.radius *= scale;
        }
        std::vector<TranslucentItem> shifted = scaled;
        const Pass pass = walkTheCamera(shifted, TranslucentOrder::Stable, 600, 3.0f * scale, true, false);
        CHECK(pass.tiedFlips == 0);
        CHECK(pass.quickReversals == 0);
        CHECK(pass.outsideFlips == pass.truthCrossings);
    }
}

void testWeightedMath() {
    CHECK(weightedDepthWeight(1.0f, 1.0f, 11.0f, 1.0f) >= weightedDepthWeight(5.0f, 1.0f, 11.0f, 1.0f));
    CHECK(weightedDepthWeight(5.0f, 1.0f, 11.0f, 1.0f) >= weightedDepthWeight(11.0f, 1.0f, 11.0f, 1.0f));
    CHECK(weightedDepthWeight(5.0f, 1.0f, 11.0f, 0.2f) < weightedDepthWeight(5.0f, 1.0f, 11.0f, 0.9f));
    CHECK(weightedDepthWeight(5.0f, 1.0f, 11.0f, 0.0f) == 0.0f);
    CHECK(weightedDepthWeight(-4.0f, 1.0f, 11.0f, 1.0f) <= 1000.0f);
    CHECK(weightedDepthWeight(99.0f, 1.0f, 11.0f, 1.0f) >= 0.01f);
    CHECK(weightedDepthWeight(5.0f, 3.0f, 3.0f, 1.0f) > 0.0f);
    CHECK(std::fabs(weightedLogReveal(0.5f) - std::log(0.5f)) < 1e-6f);
    CHECK(weightedLogReveal(0.0f) == 0.0f);
    CHECK(std::isfinite(weightedLogReveal(1.0f)) && weightedLogReveal(1.0f) < -6.0f);
    CHECK(std::isfinite(weightedLogReveal(5.0f)));

    WeightedFragment single;
    single.colour = {0.8f, 0.4f, 0.1f};
    single.alpha = 0.35f;
    single.eyeDepth = 4.0f;
    const WeightedResult one = resolveWeighted({single}, 1.0f, 11.0f);
    const WeightedResult ordered = resolveOrdered({single});
    CHECK(std::fabs(one.coverage - 0.35f) < 1e-6f && std::fabs(ordered.coverage - 0.35f) < 1e-6f);
    for (size_t k = 0; k < 3; ++k) {
        CHECK(std::fabs(one.colour[k] - single.colour[k]) < 1e-6f);
        CHECK(std::fabs(ordered.colour[k] - single.colour[k]) < 1e-6f);
    }
    CHECK(resolveWeighted({}, 1.0f, 11.0f).coverage == 0.0f);
    WeightedFragment clear;
    clear.alpha = 0.0f;
    CHECK(resolveWeighted({clear, clear}, 1.0f, 11.0f).coverage == 0.0f);

    std::mt19937 random(31);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    double worstOrderDifference = 0.0;
    double worstCoverageDifference = 0.0;
    double meanColourError = 0.0;
    double worstColourError = 0.0;
    double worstSeparatedError = 0.0;
    int compared = 0;
    for (int round = 0; round < 4000; ++round) {
        const size_t count = 2 + random() % 5;
        std::vector<WeightedFragment> fragments(count);
        for (WeightedFragment& f : fragments) {
            f.colour = {unit(random), unit(random), unit(random)};
            f.alpha = 0.05f + 0.9f * unit(random);
            f.eyeDepth = 1.0f + 10.0f * unit(random);
        }
        const WeightedResult base = resolveWeighted(fragments, 1.0f, 11.0f);
        std::vector<WeightedFragment> mixed = fragments;
        std::shuffle(mixed.begin(), mixed.end(), random);
        const WeightedResult other = resolveWeighted(mixed, 1.0f, 11.0f);
        for (size_t k = 0; k < 3; ++k) {
            worstOrderDifference = std::max(worstOrderDifference, static_cast<double>(std::fabs(base.colour[k] - other.colour[k])));
        }
        worstOrderDifference = std::max(worstOrderDifference, static_cast<double>(std::fabs(base.coverage - other.coverage)));
        const WeightedResult exact = resolveOrdered(fragments);
        worstCoverageDifference = std::max(worstCoverageDifference, static_cast<double>(std::fabs(base.coverage - exact.coverage)));
        double error = 0.0;
        for (size_t k = 0; k < 3; ++k) {
            error = std::max(error, static_cast<double>(std::fabs(base.colour[k] - exact.colour[k])));
        }
        meanColourError += error;
        worstColourError = std::max(worstColourError, error);
        ++compared;
        if (count == 2) {
            std::vector<WeightedFragment> pair = fragments;
            pair[0].eyeDepth = 1.5f;
            pair[1].eyeDepth = 10.5f;
            pair[0].alpha = 0.97f;
            const WeightedResult weighted = resolveWeighted(pair, 1.0f, 11.0f);
            const WeightedResult truth = resolveOrdered(pair);
            for (size_t k = 0; k < 3; ++k) {
                worstSeparatedError = std::max(worstSeparatedError, static_cast<double>(std::fabs(weighted.colour[k] - truth.colour[k])));
            }
        }
    }
    meanColourError /= std::max(compared, 1);
    CHECK(worstOrderDifference < 1e-5);
    CHECK(worstCoverageDifference < 1e-5);
    CHECK(worstSeparatedError < 0.035);
    CHECK(worstColourError <= 1.0);
    std::printf("weighted blending: list order changes colour by at most %.1e, coverage equals the ordered result within %.1e, colour differs from the ordered result by a mean of %.3f and at most %.3f, well separated near and far %.4f\n", worstOrderDifference, worstCoverageDifference, meanColourError, worstColourError, worstSeparatedError);
}

void testDepthPlanes() {
    double worstCentre = 0.0;
    double worstSceneFar = 0.0;
    double worstAtFarPlane = 0.0;
    int combinations = 0;
    bool ordered = true;
    for (const float radius : {0.5f, 1.0f, 3.0f, 25.0f, 100.0f}) {
        for (const float ratio : {0.05f, 0.2f, 1.0f, 5.0f, 20.0f}) {
            for (const float move : {0.0f, 1.0f, 4.0f}) {
                const float distance = ratio * radius;
                const SceneDepthPlanes planes = sceneDepthPlanes(distance, radius, move * radius);
                ordered = ordered && planes.nearPlane > 0.0f && planes.nearPlane < distance && planes.farPlane > distance + radius && planes.farPlane > planes.nearPlane * 2.0f;
                nvj::SpatialLens lens;
                lens.nearPlane = planes.nearPlane;
                lens.farPlane = planes.farPlane;
                const double centre = static_cast<double>(depthResolution(lens, distance, kStageDepthBits)) / static_cast<double>(distance);
                const double sceneFar = static_cast<double>(depthResolution(lens, distance + radius, kStageDepthBits)) / static_cast<double>(radius);
                const double atFar = static_cast<double>(depthResolution(lens, planes.farPlane, kStageDepthBits)) / static_cast<double>(planes.farPlane);
                worstCentre = std::max(worstCentre, centre);
                worstSceneFar = std::max(worstSceneFar, sceneFar);
                worstAtFarPlane = std::max(worstAtFarPlane, atFar);
                ++combinations;
            }
        }
    }
    CHECK(combinations == 75);
    CHECK(ordered);
    CHECK(worstCentre < 4e-6);
    CHECK(worstSceneFar < 2e-3);
    CHECK(worstAtFarPlane < 3e-2);
    std::printf("depth buffer of the scene renderer over %d combinations of distance, radius and move: step at the scene centre at most %.2e of the distance, step on the far side of the scene at most %.2e of the radius, step at the far plane at most %.2e of its distance\n", combinations, worstCentre, worstSceneFar, worstAtFarPlane);

    const SceneDepthPlanes standard = sceneDepthPlanes(5.0f, 1.0f, 0.0f);
    CHECK(near(standard.nearPlane, 0.1f) && near(standard.farPlane, 13.0f));
    const SceneDepthPlanes tiny = sceneDepthPlanes(0.001f, 1.0f, 0.0f);
    CHECK(tiny.nearPlane == 1e-3f);
}

void testDocumentKey() {
    SceneDoc fresh = makeDefaultDoc();
    CHECK(fresh.translucency == TranslucentOrder::Sorted);
    CHECK(docToJson(fresh).find("translucency") == std::string::npos);
    CHECK(docRequiredVersion(fresh) == 1);

    for (const TranslucentOrder order : {TranslucentOrder::Stable, TranslucentOrder::Weighted}) {
        SceneDoc doc = makeDefaultDoc();
        doc.translucency = order;
        const std::string text = docToJson(doc);
        CHECK(text.find(std::string("\"translucency\": \"") + translucentOrderKey(order) + "\"") != std::string::npos || text.find(std::string("\"translucency\":\"") + translucentOrderKey(order) + "\"") != std::string::npos);
        CHECK(docRequiredVersion(doc) == 1);
        SceneDoc back;
        std::string error;
        CHECK(docFromJson(text, back, error));
        CHECK(back.translucency == order);
        CHECK(docToJson(back) == text);
        DocAssets none;
        none.loadModel = [](const std::string&, const GltfLimits&) -> std::shared_ptr<const GltfResult> { return nullptr; };
        none.loadImage = [](const std::string&, std::string& error2) -> std::shared_ptr<const SceneImage> {
            error2 = "not here";
            return nullptr;
        };
        const GltfResult built = buildSceneFromDoc(back, none);
        CHECK(built.ok && built.scene.translucency == order);
    }

    for (const char* bad : {"\"translucency\": 3", "\"translucency\": true", "\"translucency\": \"oit\"", "\"translucency\": null", "\"translucency\": []", "\"translucency\": \"\""}) {
        const std::string text = std::string("{\"format\": \"nyxscene\", \"version\": 1, \"name\": \"x\", ") + bad + ", \"objects\": []}";
        SceneDoc doc;
        doc.translucency = TranslucentOrder::Sorted;
        std::string error;
        CHECK(docFromJson(text, doc, error));
        CHECK(doc.translucency == TranslucentOrder::Sorted);
    }
}

}

int main() {
    testKeysAndHashes();
    testSortedIsTheOldOrder();
    testStableIsIndependentOfTheListOrder();
    testStableIgnoresRoundingNoise();
    testToleranceBand();
    testNonFiniteInput();
    testCameraPaths();
    testWeightedMath();
    testDepthPlanes();
    testDocumentKey();
    return testing::finish();
}
