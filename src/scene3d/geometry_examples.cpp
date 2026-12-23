#include "scene3d/geometry_examples.hpp"

#include <string>
#include <utility>

namespace nvj {

namespace {

GeoNode& chain(GeometryGraph& graph, GeoNodeType type) {
    GeoNode node = makeGeoNode(type, geoNewNodeId(graph));
    if (geoInputCount(type) > 0 && !graph.nodes.empty()) {
        node.inputs[0] = graph.nodes.back().id;
    }
    graph.nodes.push_back(std::move(node));
    return graph.nodes.back();
}

GeometryGraph crystalRing() {
    GeometryGraph graph;
    graph.name = "Crystal Ring";
    chain(graph, GeoNodeType::Primitive).primitive = PrimitiveKind::Pyramid;
    chain(graph, GeoNodeType::Transform).scale = {0.32f, 1.1f, 0.32f};
    GeoNode& material = chain(graph, GeoNodeType::Material);
    material.color = {0.35f, 0.7f, 1.0f};
    material.metallic = 0.1f;
    material.roughness = 0.2f;
    material.emissive = {0.1f, 0.35f, 1.0f};
    material.emissiveStrength = 0.08f;
    GeoNode& audio = chain(graph, GeoNodeType::Audio);
    audio.source = BindSource::Kick;
    audio.target = BindTarget::Emissive;
    audio.bindAmount = 0.6f;
    GeoNode& ring = chain(graph, GeoNodeType::Instance);
    ring.instance = GeoInstanceKind::Ring;
    ring.count = 14;
    ring.radius = 1.6f;
    chain(graph, GeoNodeType::Output);
    return graph;
}

GeometryGraph twistedTower() {
    GeometryGraph graph;
    graph.name = "Twisted Tower";
    chain(graph, GeoNodeType::Primitive).primitive = PrimitiveKind::Cube;
    chain(graph, GeoNodeType::Subdivide).levels = 4;
    chain(graph, GeoNodeType::Transform).scale = {0.7f, 1.7f, 0.7f};
    chain(graph, GeoNodeType::Twist).amount = 70.0f;
    GeoNode& material = chain(graph, GeoNodeType::Material);
    material.color = {0.95f, 0.55f, 0.2f};
    material.metallic = 0.85f;
    material.roughness = 0.28f;
    GeoNode& audio = chain(graph, GeoNodeType::Audio);
    audio.source = BindSource::Bass;
    audio.target = BindTarget::Twist;
    audio.bindAmount = 0.6f;
    chain(graph, GeoNodeType::Output);
    return graph;
}

GeometryGraph asteroidField() {
    GeometryGraph graph;
    graph.name = "Asteroid Field";
    chain(graph, GeoNodeType::Primitive).primitive = PrimitiveKind::Sphere;
    GeoNode& noise = chain(graph, GeoNodeType::Noise);
    noise.amount = 0.35f;
    noise.frequency = 1.6f;
    noise.octaves = 4;
    noise.seed = 7;
    chain(graph, GeoNodeType::Transform).scale = {0.32f, 0.26f, 0.32f};
    GeoNode& material = chain(graph, GeoNodeType::Material);
    material.color = {0.46f, 0.42f, 0.4f};
    material.roughness = 0.95f;
    GeoNode& field = chain(graph, GeoNodeType::Instance);
    field.instance = GeoInstanceKind::Scatter;
    field.count = 60;
    field.radius = 2.6f;
    field.jitter = 0.7f;
    field.seed = 3;
    chain(graph, GeoNodeType::Output);
    return graph;
}

}

const std::vector<GeometryExample>& geometryExamples() {
    static const std::vector<GeometryExample> examples = {
        {"Crystal Ring", "One crystal becomes a ring of them that lights up with the kick. Shows Instance and Audio.", crystalRing},
        {"Twisted Tower", "A block that turns around itself and turns more with the bass. Shows that Subdivide has to come before Twist.", twistedTower},
        {"Asteroid Field", "Rough stones spread out at random. Shows Noise and the Scatter kind of Instance.", asteroidField},
    };
    return examples;
}

}
