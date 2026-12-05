#include "scene3d/translucent_order.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>
#include <tuple>

namespace nvj {

namespace {

double distanceBetween(const Vec3& a, const Vec3& b) {
    const double dx = static_cast<double>(a.x) - static_cast<double>(b.x);
    const double dy = static_cast<double>(a.y) - static_cast<double>(b.y);
    const double dz = static_cast<double>(a.z) - static_cast<double>(b.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

double axialDepth(const Vec3& centre, const TranslucentView& view) {
    return static_cast<double>(dot(centre - view.eye, view.axis));
}

double finiteOrFar(double value) {
    return std::isfinite(value) ? value : std::numeric_limits<double>::infinity();
}

float finiteOrZero(float value) {
    return std::isfinite(value) ? value : 0.0f;
}

TranslucentItem cleaned(const TranslucentItem& item) {
    TranslucentItem out = item;
    out.centre = {finiteOrZero(item.centre.x), finiteOrZero(item.centre.y), finiteOrZero(item.centre.z)};
    out.radius = finiteOrZero(item.radius);
    return out;
}

bool tieBefore(const TranslucentItem& a, const TranslucentItem& b, size_t indexA, size_t indexB) {
    if (a.radius != b.radius) {
        return a.radius > b.radius;
    }
    if (a.key != b.key) {
        return a.key < b.key;
    }
    if (a.centre.x != b.centre.x) {
        return a.centre.x < b.centre.x;
    }
    if (a.centre.y != b.centre.y) {
        return a.centre.y < b.centre.y;
    }
    if (a.centre.z != b.centre.z) {
        return a.centre.z < b.centre.z;
    }
    return indexA < indexB;
}

}

const char* translucentOrderKey(TranslucentOrder order) {
    switch (order) {
    case TranslucentOrder::Stable:
        return "stable";
    case TranslucentOrder::Weighted:
        return "weighted";
    case TranslucentOrder::Sorted:
        break;
    }
    return "sorted";
}

bool translucentOrderFromKey(const std::string& text, TranslucentOrder& order) {
    if (text == "sorted") {
        order = TranslucentOrder::Sorted;
        return true;
    }
    if (text == "stable") {
        order = TranslucentOrder::Stable;
        return true;
    }
    if (text == "weighted") {
        order = TranslucentOrder::Weighted;
        return true;
    }
    return false;
}

std::uint64_t translucentKey(std::initializer_list<float> values, std::uint64_t seed) {
    std::uint64_t hash = 1469598103934665603ull ^ seed;
    for (const float value : values) {
        std::uint32_t bits = 0;
        const float normal = value == 0.0f ? 0.0f : value;
        std::memcpy(&bits, &normal, sizeof(bits));
        for (int shift = 0; shift < 32; shift += 8) {
            hash = (hash ^ ((bits >> shift) & 0xffu)) * 1099511628211ull;
        }
    }
    return hash;
}

float translucentTolerance(float sceneScale) {
    const float scale = std::isfinite(sceneScale) && sceneScale > 0.0f ? sceneScale : 1.0f;
    return std::max(scale * kTranslucentTieShare, 1e-6f);
}

std::vector<size_t> sortTranslucent(const std::vector<TranslucentItem>& source, const TranslucentView& view, TranslucentOrder order) {
    std::vector<size_t> result(source.size());
    std::iota(result.begin(), result.end(), size_t{0});
    if (source.size() < 2) {
        return result;
    }
    if (order != TranslucentOrder::Stable) {
        std::vector<double> depth(source.size());
        for (size_t i = 0; i < source.size(); ++i) {
            depth[i] = finiteOrFar(axialDepth(source[i].centre, view));
        }
        std::stable_sort(result.begin(), result.end(), [&](size_t a, size_t b) { return depth[a] > depth[b]; });
        return result;
    }

    std::vector<TranslucentItem> items;
    items.reserve(source.size());
    for (const TranslucentItem& item : source) {
        items.push_back(cleaned(item));
    }
    std::vector<double> distance(items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        distance[i] = finiteOrFar(distanceBetween(items[i].centre, view.eye));
    }
    std::sort(result.begin(), result.end(), [&](size_t a, size_t b) {
        if (distance[a] != distance[b]) {
            return distance[a] > distance[b];
        }
        return tieBefore(items[a], items[b], a, b);
    });
    const double tolerance = static_cast<double>(translucentTolerance(view.scale));
    size_t begin = 0;
    while (begin < result.size()) {
        const double leader = distance[result[begin]];
        size_t end = begin + 1;
        while (end < result.size() && (std::isinf(leader) ? std::isinf(distance[result[end]]) : leader - distance[result[end]] <= tolerance)) {
            ++end;
        }
        if (end - begin > 1) {
            std::sort(result.begin() + static_cast<std::ptrdiff_t>(begin), result.begin() + static_cast<std::ptrdiff_t>(end), [&](size_t a, size_t b) { return tieBefore(items[a], items[b], a, b); });
        }
        begin = end;
    }
    return result;
}

float weightedDepthWeight(float eyeDepth, float nearPlane, float farPlane, float alpha) {
    const float span = std::max(farPlane - nearPlane, 1e-6f);
    const float depth = std::clamp((eyeDepth - nearPlane) / span, 0.0f, 1.0f);
    const float shaped = 0.03f / (1e-5f + depth * depth * depth * depth);
    return std::clamp(alpha, 0.0f, 1.0f) * std::clamp(shaped, 1e-2f, 1e3f);
}

float weightedLogReveal(float alpha) {
    return std::log(1.0f - std::clamp(alpha, 0.0f, 0.999f));
}

WeightedResult resolveWeighted(const std::vector<WeightedFragment>& fragments, float nearPlane, float farPlane) {
    double sum[3] = {0.0, 0.0, 0.0};
    double weightSum = 0.0;
    double logReveal = 0.0;
    for (const WeightedFragment& f : fragments) {
        const double w = static_cast<double>(weightedDepthWeight(f.eyeDepth, nearPlane, farPlane, f.alpha));
        for (size_t k = 0; k < 3; ++k) {
            sum[k] += static_cast<double>(f.colour[k]) * static_cast<double>(f.alpha) * w;
        }
        weightSum += static_cast<double>(f.alpha) * w;
        logReveal += static_cast<double>(weightedLogReveal(f.alpha));
    }
    WeightedResult result;
    if (weightSum <= 1e-9) {
        return result;
    }
    const double coverage = 1.0 - std::exp(logReveal);
    for (size_t k = 0; k < 3; ++k) {
        result.colour[k] = static_cast<float>(sum[k] / weightSum);
    }
    result.coverage = static_cast<float>(coverage);
    return result;
}

WeightedResult resolveOrdered(std::vector<WeightedFragment> fragments) {
    std::stable_sort(fragments.begin(), fragments.end(), [](const WeightedFragment& a, const WeightedFragment& b) { return a.eyeDepth > b.eyeDepth; });
    double colour[3] = {0.0, 0.0, 0.0};
    double coverage = 0.0;
    for (const WeightedFragment& f : fragments) {
        const double a = std::clamp(static_cast<double>(f.alpha), 0.0, 1.0);
        for (size_t k = 0; k < 3; ++k) {
            colour[k] = static_cast<double>(f.colour[k]) * a + colour[k] * (1.0 - a);
        }
        coverage = a + coverage * (1.0 - a);
    }
    WeightedResult result;
    if (coverage > 1e-9) {
        for (size_t k = 0; k < 3; ++k) {
            result.colour[k] = static_cast<float>(colour[k] / coverage);
        }
    }
    result.coverage = static_cast<float>(coverage);
    return result;
}

}
