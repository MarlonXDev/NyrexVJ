#pragma once

#include "scene3d/scene_model.hpp"

namespace nvj {

enum class PrimitiveKind { Sphere, Cube, Cylinder, Cone, Plane, Torus, TorusKnot, Model, Graph, Capsule, Pyramid, Ring, Tube, Disc, Prism, Icosphere, Text };

constexpr int kPrimitiveKindCount = 17;

const char* primitiveKey(PrimitiveKind kind);
const char* primitiveLabel(PrimitiveKind kind);
bool primitiveFromKey(const std::string& key, PrimitiveKind& kind);
SceneMesh primitiveMesh(PrimitiveKind kind);
SceneMesh prismMesh(int sides);
MaterialPicture pictureOn(PrimitiveKind kind);
void fitPictureUvs(SceneMesh& mesh, PrimitiveKind kind);

}
