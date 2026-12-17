#include "scene3d/primitives.hpp"

#include "scene3d/procedural.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace nvj {

namespace {

constexpr float kPi = 3.14159265358979f;

void fixWinding(SceneMesh& mesh) {
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3& a = mesh.positions[mesh.indices[i]];
        const Vec3& b = mesh.positions[mesh.indices[i + 1]];
        const Vec3& c = mesh.positions[mesh.indices[i + 2]];
        const Vec3 face = cross(b - a, c - a);
        const Vec3 average = mesh.normals[mesh.indices[i]] + mesh.normals[mesh.indices[i + 1]] + mesh.normals[mesh.indices[i + 2]];
        if (dot(face, average) < 0.0f) {
            std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
        }
    }
}

void addVertex(SceneMesh& mesh, Vec3 position, Vec3 normal, float u, float v) {
    mesh.positions.push_back(position);
    mesh.normals.push_back(normal);
    mesh.uvs.push_back(u);
    mesh.uvs.push_back(v);
}

void normalizeExtent(SceneMesh& mesh) {
    constexpr float big = std::numeric_limits<float>::max();
    Vec3 lo{big, big, big};
    Vec3 hi{-big, -big, -big};
    for (const Vec3& p : mesh.positions) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    const Vec3 center = (lo + hi) * 0.5f;
    const float extent = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, 1e-6f});
    for (Vec3& p : mesh.positions) {
        p = (p - center) * (1.0f / extent);
    }
}

void ensureUvs(SceneMesh& mesh) {
    if (!mesh.uvs.empty()) {
        return;
    }
    for (const Vec3& p : mesh.positions) {
        mesh.uvs.push_back(std::atan2(p.z, p.x) / (2.0f * kPi) + 0.5f);
        mesh.uvs.push_back(std::acos(std::clamp(p.y / std::max(length(p), 1e-6f), -1.0f, 1.0f)) / kPi);
    }
}

SceneMesh stripColors(SceneMesh mesh) {
    mesh.colors.clear();
    return mesh;
}

SceneMesh cubeMesh() {
    SceneMesh mesh;
    struct Face {
        Vec3 n;
        Vec3 u;
        Vec3 v;
    };
    const Face faces[6] = {
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
    };
    for (const Face& f : faces) {
        const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
        const Vec3 c = f.n * 0.5f;
        addVertex(mesh, c - f.u * 0.5f - f.v * 0.5f, f.n, 0.0f, 0.0f);
        addVertex(mesh, c + f.u * 0.5f - f.v * 0.5f, f.n, 1.0f, 0.0f);
        addVertex(mesh, c + f.u * 0.5f + f.v * 0.5f, f.n, 1.0f, 1.0f);
        addVertex(mesh, c - f.u * 0.5f + f.v * 0.5f, f.n, 0.0f, 1.0f);
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    fixWinding(mesh);
    return mesh;
}

SceneMesh coneOrCylinder(bool cone) {
    constexpr int segments = 48;
    SceneMesh mesh;
    for (int j = 0; j <= segments; ++j) {
        const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segments);
        const float ca = std::cos(a);
        const float sa = std::sin(a);
        const float u = static_cast<float>(j) / static_cast<float>(segments);
        if (cone) {
            const Vec3 n = normalize(Vec3{ca, 0.5f, sa});
            addVertex(mesh, {0.5f * ca, -0.5f, 0.5f * sa}, n, u, 0.0f);
            addVertex(mesh, {0.0f, 0.5f, 0.0f}, n, u, 1.0f);
        } else {
            addVertex(mesh, {0.5f * ca, -0.5f, 0.5f * sa}, {ca, 0.0f, sa}, u, 0.0f);
            addVertex(mesh, {0.5f * ca, 0.5f, 0.5f * sa}, {ca, 0.0f, sa}, u, 1.0f);
        }
    }
    for (int j = 0; j < segments; ++j) {
        const uint32_t a = static_cast<uint32_t>(j) * 2;
        mesh.indices.insert(mesh.indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }
    const int caps = cone ? 1 : 2;
    for (int cap = 0; cap < caps; ++cap) {
        const float y = cap == 0 ? -0.5f : 0.5f;
        const Vec3 normal{0.0f, cap == 0 ? -1.0f : 1.0f, 0.0f};
        const uint32_t center = static_cast<uint32_t>(mesh.positions.size());
        addVertex(mesh, {0.0f, y, 0.0f}, normal, 0.5f, 0.5f);
        for (int j = 0; j <= segments; ++j) {
            const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segments);
            addVertex(mesh, {0.5f * std::cos(a), y, 0.5f * std::sin(a)}, normal, 0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a));
        }
        for (int j = 0; j < segments; ++j) {
            const uint32_t ring = center + 1 + static_cast<uint32_t>(j);
            mesh.indices.insert(mesh.indices.end(), {center, ring, ring + 1});
        }
    }
    fixWinding(mesh);
    return mesh;
}

SceneMesh planeMesh() {
    SceneMesh mesh;
    addVertex(mesh, {-0.5f, 0.0f, -0.5f}, {0.0f, 1.0f, 0.0f}, 0.0f, 0.0f);
    addVertex(mesh, {0.5f, 0.0f, -0.5f}, {0.0f, 1.0f, 0.0f}, 1.0f, 0.0f);
    addVertex(mesh, {0.5f, 0.0f, 0.5f}, {0.0f, 1.0f, 0.0f}, 1.0f, 1.0f);
    addVertex(mesh, {-0.5f, 0.0f, 0.5f}, {0.0f, 1.0f, 0.0f}, 0.0f, 1.0f);
    mesh.indices = {0, 2, 1, 0, 3, 2};
    fixWinding(mesh);
    return mesh;
}

SceneMesh capsuleMesh() {
    constexpr int segments = 40;
    constexpr int rings = 12;
    constexpr float radius = 0.25f;
    constexpr float half = 0.25f;
    SceneMesh mesh;
    const int rows = rings * 2 + 2;
    for (int r = 0; r <= rows; ++r) {
        float y = 0.0f;
        float ring = 0.0f;
        float ny = 0.0f;
        if (r <= rings) {
            const float a = 0.5f * kPi * (1.0f - static_cast<float>(r) / static_cast<float>(rings));
            ring = std::cos(a);
            ny = std::sin(a);
            y = half + radius * ny;
        } else if (r >= rings + 2) {
            const float a = 0.5f * kPi * static_cast<float>(r - rings - 2) / static_cast<float>(rings);
            ring = std::cos(a);
            ny = -std::sin(a);
            y = -half + radius * ny;
        } else {
            ring = 1.0f;
            ny = 0.0f;
            y = -half;
        }
        for (int j = 0; j <= segments; ++j) {
            const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segments);
            const Vec3 n = normalize(Vec3{ring * std::cos(a), ny, ring * std::sin(a)});
            addVertex(mesh, {radius * ring * std::cos(a), y, radius * ring * std::sin(a)}, n, static_cast<float>(j) / segments, static_cast<float>(r) / rows);
        }
    }
    const uint32_t stride = segments + 1;
    for (int r = 0; r < rows; ++r) {
        for (int j = 0; j < segments; ++j) {
            const uint32_t a = static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(j);
            mesh.indices.insert(mesh.indices.end(), {a, a + stride, a + 1, a + 1, a + stride, a + stride + 1});
        }
    }
    fixWinding(mesh);
    normalizeExtent(mesh);
    return mesh;
}

SceneMesh pyramidMesh(int sides, bool flatTop) {
    SceneMesh mesh;
    const float top = 0.5f;
    const float bottom = -0.5f;
    for (int j = 0; j < sides; ++j) {
        const float a0 = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(sides);
        const float a1 = 2.0f * kPi * static_cast<float>(j + 1) / static_cast<float>(sides);
        const Vec3 p0{0.5f * std::cos(a0), bottom, 0.5f * std::sin(a0)};
        const Vec3 p1{0.5f * std::cos(a1), bottom, 0.5f * std::sin(a1)};
        if (flatTop) {
            const Vec3 q0{p0.x, top, p0.z};
            const Vec3 q1{p1.x, top, p1.z};
            const Vec3 n = normalize(cross(p1 - p0, q0 - p0)) * -1.0f;
            const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
            addVertex(mesh, p0, n, 0.0f, 0.0f);
            addVertex(mesh, p1, n, 1.0f, 0.0f);
            addVertex(mesh, q1, n, 1.0f, 1.0f);
            addVertex(mesh, q0, n, 0.0f, 1.0f);
            mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        } else {
            const Vec3 apex{0.0f, top, 0.0f};
            const Vec3 n = normalize(cross(p1 - p0, apex - p0)) * -1.0f;
            const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
            addVertex(mesh, p0, n, 0.0f, 0.0f);
            addVertex(mesh, p1, n, 1.0f, 0.0f);
            addVertex(mesh, apex, n, 0.5f, 1.0f);
            mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2});
        }
    }
    for (int cap = 0; cap < (flatTop ? 2 : 1); ++cap) {
        const float y = cap == 0 ? bottom : top;
        const Vec3 normal{0.0f, cap == 0 ? -1.0f : 1.0f, 0.0f};
        const uint32_t center = static_cast<uint32_t>(mesh.positions.size());
        addVertex(mesh, {0.0f, y, 0.0f}, normal, 0.5f, 0.5f);
        for (int j = 0; j <= sides; ++j) {
            const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(sides);
            addVertex(mesh, {0.5f * std::cos(a), y, 0.5f * std::sin(a)}, normal, 0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a));
        }
        for (int j = 0; j < sides; ++j) {
            const uint32_t ring = center + 1 + static_cast<uint32_t>(j);
            mesh.indices.insert(mesh.indices.end(), {center, ring, ring + 1});
        }
    }
    fixWinding(mesh);
    return mesh;
}

SceneMesh ringMesh(float inner, float height) {
    constexpr int segments = 64;
    SceneMesh mesh;
    const float outer = 0.5f;
    const float h = height * 0.5f;
    for (int side = 0; side < 4; ++side) {
        const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
        for (int j = 0; j <= segments; ++j) {
            const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segments);
            const float ca = std::cos(a);
            const float sa = std::sin(a);
            const float u = static_cast<float>(j) / segments;
            if (side == 0) {
                addVertex(mesh, {outer * ca, -h, outer * sa}, {ca, 0.0f, sa}, u, 0.0f);
                addVertex(mesh, {outer * ca, h, outer * sa}, {ca, 0.0f, sa}, u, 1.0f);
            } else if (side == 1) {
                addVertex(mesh, {inner * ca, -h, inner * sa}, {-ca, 0.0f, -sa}, u, 0.0f);
                addVertex(mesh, {inner * ca, h, inner * sa}, {-ca, 0.0f, -sa}, u, 1.0f);
            } else {
                const float y = side == 2 ? h : -h;
                const Vec3 n{0.0f, side == 2 ? 1.0f : -1.0f, 0.0f};
                addVertex(mesh, {inner * ca, y, inner * sa}, n, u, 0.0f);
                addVertex(mesh, {outer * ca, y, outer * sa}, n, u, 1.0f);
            }
        }
        for (int j = 0; j < segments; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(j) * 2;
            mesh.indices.insert(mesh.indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
        }
    }
    fixWinding(mesh);
    return mesh;
}

SceneMesh discMesh() {
    constexpr int segments = 64;
    SceneMesh mesh;
    addVertex(mesh, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.5f, 0.5f);
    for (int j = 0; j <= segments; ++j) {
        const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segments);
        addVertex(mesh, {0.5f * std::cos(a), 0.0f, 0.5f * std::sin(a)}, {0.0f, 1.0f, 0.0f}, 0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a));
    }
    for (int j = 0; j < segments; ++j) {
        mesh.indices.insert(mesh.indices.end(), {0u, static_cast<uint32_t>(j + 1), static_cast<uint32_t>(j + 2)});
    }
    fixWinding(mesh);
    return mesh;
}

SceneMesh icosphereMesh() {
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    std::vector<Vec3> points = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    const uint32_t faces[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    SceneMesh mesh;
    for (const auto& f : faces) {
        const Vec3 a = normalize(points[f[0]]);
        const Vec3 b = normalize(points[f[1]]);
        const Vec3 c = normalize(points[f[2]]);
        const Vec3 ab = normalize((a + b) * 0.5f);
        const Vec3 bc = normalize((b + c) * 0.5f);
        const Vec3 ca = normalize((c + a) * 0.5f);
        const Vec3 tris[4][3] = {{a, ab, ca}, {b, bc, ab}, {c, ca, bc}, {ab, bc, ca}};
        for (const auto& tri : tris) {
            const Vec3 n = normalize(tri[0] + tri[1] + tri[2]);
            const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
            for (const Vec3& p : tri) {
                addVertex(mesh, p * 0.5f, n, 0.0f, 0.0f);
            }
            mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2});
        }
    }
    mesh.uvs.clear();
    fixWinding(mesh);
    return mesh;
}

}

const char* primitiveKey(PrimitiveKind kind) {
    static const char* const keys[kPrimitiveKindCount] = {"sphere", "cube", "cylinder", "cone", "plane", "torus", "torusknot", "model", "graph", "capsule", "pyramid", "ring", "tube", "disc", "prism", "icosphere"};
    const int index = static_cast<int>(kind);
    return index >= 0 && index < kPrimitiveKindCount ? keys[index] : "sphere";
}

const char* primitiveLabel(PrimitiveKind kind) {
    static const char* const labels[kPrimitiveKindCount] = {"Sphere", "Cube", "Cylinder", "Cone", "Plane", "Torus", "Torus Knot", "Model", "Geometry graph", "Capsule", "Pyramid", "Ring", "Tube", "Disc", "Prism", "Icosphere"};
    const int index = static_cast<int>(kind);
    return index >= 0 && index < kPrimitiveKindCount ? labels[index] : "Sphere";
}

bool primitiveFromKey(const std::string& key, PrimitiveKind& kind) {
    for (int i = 0; i < kPrimitiveKindCount; ++i) {
        if (key == primitiveKey(static_cast<PrimitiveKind>(i))) {
            kind = static_cast<PrimitiveKind>(i);
            return true;
        }
    }
    return false;
}

SceneMesh prismMesh(int sides) {
    return pyramidMesh(std::clamp(sides, 3, 64), true);
}

SceneMesh primitiveMesh(PrimitiveKind kind) {
    SceneMesh mesh;
    switch (kind) {
    case PrimitiveKind::Sphere:
        mesh = stripColors(plainSphereMesh());
        break;
    case PrimitiveKind::Cube:
        mesh = cubeMesh();
        break;
    case PrimitiveKind::Cylinder:
        mesh = coneOrCylinder(false);
        break;
    case PrimitiveKind::Cone:
        mesh = coneOrCylinder(true);
        break;
    case PrimitiveKind::Plane:
        mesh = planeMesh();
        break;
    case PrimitiveKind::Torus:
        mesh = stripColors(plainTorusMesh());
        normalizeExtent(mesh);
        break;
    case PrimitiveKind::TorusKnot:
        mesh = stripColors(plainTorusKnotMesh());
        normalizeExtent(mesh);
        break;
    case PrimitiveKind::Capsule:
        mesh = capsuleMesh();
        break;
    case PrimitiveKind::Pyramid:
        mesh = pyramidMesh(4, false);
        break;
    case PrimitiveKind::Ring:
        mesh = ringMesh(0.36f, 0.12f);
        break;
    case PrimitiveKind::Tube:
        mesh = ringMesh(0.4f, 1.0f);
        break;
    case PrimitiveKind::Disc:
        mesh = discMesh();
        break;
    case PrimitiveKind::Prism:
        mesh = pyramidMesh(6, true);
        break;
    case PrimitiveKind::Icosphere:
        mesh = icosphereMesh();
        break;
    case PrimitiveKind::Model:
    case PrimitiveKind::Graph:
        break;
    }
    if (kind == PrimitiveKind::Sphere) {
        for (Vec3& p : mesh.positions) {
            p = p * 0.5f;
        }
    }
    ensureUvs(mesh);
    return mesh;
}

}
