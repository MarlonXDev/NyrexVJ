#pragma once

#include "scene3d/geometry_graph.hpp"

#include <vector>

namespace nvj {

struct GeometryExample {
    const char* name;
    const char* about;
    GeometryGraph (*build)();
};

const std::vector<GeometryExample>& geometryExamples();

}
