#include "check.hpp"
#include "scene3d/gizmo_math.hpp"

#include <cmath>

namespace g = nvj::gizmo;

namespace {

bool near(float a, float b, float tolerance = 1e-3f) {
    return std::fabs(a - b) <= tolerance;
}

bool nearVec(nvj::Vec3 a, nvj::Vec3 b, float tolerance = 1e-3f) {
    return near(a.x, b.x, tolerance) && near(a.y, b.y, tolerance) && near(a.z, b.z, tolerance);
}

bool sameRotation(nvj::Vec3 a, nvj::Vec3 b) {
    const nvj::Quat qa = g::eulerDegreesToQuat(a);
    const nvj::Quat qb = g::eulerDegreesToQuat(b);
    const float d = std::fabs(qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w);
    return d > 0.99999f;
}

nvj::DocObject object(const char* id, const char* parent, nvj::Vec3 position, nvj::Vec3 rotation, nvj::Vec3 scale) {
    nvj::DocObject o;
    o.id = id;
    o.parent = parent;
    o.name = id;
    o.position = position;
    o.rotation = rotation;
    o.scale = scale;
    return o;
}

void testEulerRoundTrip() {
    const nvj::Vec3 cases[] = {{0, 0, 0}, {30, 0, 0}, {0, 45, 0}, {0, 0, 60}, {10, 20, 30}, {-35, 120, -70}, {89, 10, 0}, {-60, -170, 175}};
    for (const nvj::Vec3& c : cases) {
        const nvj::Vec3 back = g::quatToEulerDegrees(g::eulerDegreesToQuat(c));
        CHECK(sameRotation(c, back));
    }
    CHECK(nearVec(g::quatToEulerDegrees(g::eulerDegreesToQuat({10, 20, 30})), {10, 20, 30}, 0.01f));
    CHECK(sameRotation({90, 30, 0}, g::quatToEulerDegrees(g::eulerDegreesToQuat({90, 30, 0}))));
    CHECK(nearVec(g::tidyDegrees({190, -190, 360.0004f}), {-170, 170, 0}, 0.01f));
}

void testWorldMatrices() {
    nvj::SceneDoc doc;
    doc.objects.push_back(object("a", "", {1, 0, 0}, {0, 90, 0}, {2, 2, 2}));
    doc.objects.push_back(object("b", "a", {0, 0, 1}, {0, 0, 0}, {1, 1, 1}));
    CHECK(nearVec(g::objectWorldPosition(doc, 0), {1, 0, 0}));
    CHECK(nearVec(g::objectWorldPosition(doc, 1), {3, 0, 0}));
    CHECK(nearVec(g::objectWorldAxis(doc, 1, g::Axis::Z), {1, 0, 0}));
    CHECK(nearVec(g::objectWorldAxis(doc, 0, g::Axis::Y), {0, 1, 0}));
    doc.objects[0].parent = "b";
    CHECK(nearVec(g::objectWorldPosition(doc, 0), g::objectWorldPosition(doc, 0)));
    CHECK(std::isfinite(g::objectWorldPosition(doc, 1).x));
}

void testMoveUnderRotatedParent() {
    nvj::SceneDoc doc;
    doc.objects.push_back(object("a", "", {1, 0, 0}, {0, 90, 0}, {2, 2, 2}));
    doc.objects.push_back(object("b", "a", {0, 0, 1}, {0, 0, 0}, {1, 1, 1}));
    const nvj::Vec3 start = doc.objects[1].position;
    doc.objects[1].position = g::moveAlongWorldAxis(doc, 1, start, g::Axis::X, 1.0f);
    CHECK(nearVec(g::objectWorldPosition(doc, 1), {4, 0, 0}));
    doc.objects[1].position = g::moveAlongWorldAxis(doc, 1, doc.objects[1].position, g::Axis::Y, -2.0f);
    CHECK(nearVec(g::objectWorldPosition(doc, 1), {4, -2, 0}));
    const nvj::Vec3 top = g::moveAlongWorldAxis(doc, 0, doc.objects[0].position, g::Axis::Z, 0.5f);
    CHECK(nearVec(top, {1, 0, 0.5f}));
}

void testRotateAroundWorldAxis() {
    nvj::SceneDoc doc;
    doc.objects.push_back(object("a", "", {0, 0, 0}, {0, 0, 0}, {1, 1, 1}));
    const nvj::Vec3 turned = g::rotateAroundWorldAxis(doc, 0, {0, 0, 0}, g::Axis::Y, 0.5f * 3.14159265f);
    CHECK(nearVec(turned, {0, 90, 0}, 0.01f));
    doc.objects[0].rotation = {0, 90, 0};
    const nvj::Vec3 then = g::rotateAroundWorldAxis(doc, 0, doc.objects[0].rotation, g::Axis::X, 0.25f * 3.14159265f);
    doc.objects[0].rotation = then;
    CHECK(nearVec(g::objectWorldAxis(doc, 0, g::Axis::Z), {1, 0, 0}, 0.01f));
    CHECK(nearVec(g::objectWorldAxis(doc, 0, g::Axis::Y), {0, 0.7071f, 0.7071f}, 0.01f));
    doc.objects.push_back(object("b", "a", {0, 0, 0}, {0, 0, 0}, {1, 1, 1}));
    doc.objects[0].rotation = {0, 90, 0};
    const nvj::Vec3 child = g::rotateAroundWorldAxis(doc, 1, {0, 0, 0}, g::Axis::Y, 0.5f * 3.14159265f);
    doc.objects[1].rotation = child;
    CHECK(nearVec(g::objectWorldAxis(doc, 1, g::Axis::X), {-1, 0, 0}, 0.01f));
    CHECK(nearVec(g::rotateAroundWorldAxis(doc, 0, {1, 2, 3}, g::Axis::None, 1.0f), {1, 2, 3}));
}

void testScale() {
    CHECK(nearVec(g::scaleAlongAxis({1, 2, 3}, g::Axis::X, 2.0f), {2, 2, 3}));
    CHECK(nearVec(g::scaleAlongAxis({1, 2, 3}, g::Axis::Free, 0.5f), {0.5f, 1.0f, 1.5f}));
    CHECK(nearVec(g::scaleAlongAxis({1, 1, 1}, g::Axis::Z, 0.0f), {1, 1, 0.01f}));
    CHECK(nearVec(g::scaleAlongAxis({-1, 1, 1}, g::Axis::X, 3.0f), {-3, 1, 1}));
    CHECK(g::scaleAlongAxis({500, 1, 1}, g::Axis::X, 100.0f).x <= 1000.0f);
}

void testProjectionAndPicking() {
    const nvj::Mat4 viewProj = nvj::perspective(1.0f, 16.0f / 9.0f, 0.1f, 100.0f) * nvj::lookAt({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    const g::Viewport view{100.0f, 50.0f, 1600.0f, 900.0f};
    const g::Screen center = g::project(viewProj, view, {0, 0, 0});
    CHECK(center.visible && near(center.x, 900.0f, 0.5f) && near(center.y, 500.0f, 0.5f));
    const g::Screen right = g::project(viewProj, view, {1, 0, 0});
    const g::Screen up = g::project(viewProj, view, {0, 1, 0});
    CHECK(right.x > center.x && near(right.y, center.y, 0.5f));
    CHECK(up.y < center.y && near(up.x, center.x, 0.5f));
    CHECK(!g::project(viewProj, view, {0, 0, 10}).visible);
    nvj::SceneDoc doc;
    doc.objects.push_back(object("a", "", {0, 0, 0}, {0, 0, 0}, {1, 1, 1}));
    doc.objects.push_back(object("b", "", {1, 0, 0}, {0, 0, 0}, {1, 1, 1}));
    CHECK(g::pickObject(doc, viewProj, view, center.x + 3.0f, center.y, 20.0f) == 0);
    CHECK(g::pickObject(doc, viewProj, view, right.x - 2.0f, right.y + 2.0f, 20.0f) == 1);
    CHECK(g::pickObject(doc, viewProj, view, 120.0f, 60.0f, 20.0f) == -1);
    doc.objects[1].visible = false;
    CHECK(g::pickObject(doc, viewProj, view, right.x, right.y, 20.0f) == -1);
    const float amount = g::moveAmount(right.x - center.x, 0.0f, center, right, 1.0f);
    CHECK(near(amount, 1.0f, 0.001f));
    CHECK(near(g::moveAmount(0.0f, 40.0f, center, right, 1.0f), 0.0f));
    CHECK(near(g::moveAmount(10.0f, 0.0f, center, center, 1.0f), 0.0f));
}

void testHelpers() {
    CHECK(near(g::distanceToSegment(5, 5, 0, 0, 10, 0), 5.0f));
    CHECK(near(g::distanceToSegment(-3, 4, 0, 0, 10, 0), 5.0f));
    CHECK(near(g::distanceToSegment(1, 1, 0, 0, 0, 0), std::sqrt(2.0f)));
    CHECK(near(g::snapped(0.26f, 0.1f), 0.3f));
    CHECK(near(g::snapped(-0.04f, 0.1f), 0.0f) && !std::signbit(g::snapped(-0.04f, 0.1f)));
    CHECK(near(g::snapped(1.234f, 0.0f), 1.234f));
    CHECK(near(g::wrappedAngleDelta(3.0f, -3.0f), 2.0f * 3.14159265f - 6.0f, 1e-4f));
    CHECK(near(g::screenAngle(0, 0, 0, 1), 1.5707963f));
}

}

int main() {
    testEulerRoundTrip();
    testWorldMatrices();
    testMoveUnderRotatedParent();
    testRotateAroundWorldAxis();
    testScale();
    testProjectionAndPicking();
    testHelpers();
    return testing::finish();
}
