#include "scene3d/doc_build.hpp"

#include "core/text_layout.hpp"
#include "core/text_tokens.hpp"
#include "scene3d/text_mesh.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <map>
#include <memory>

namespace nvj {

namespace {

constexpr float kDegrees = 0.01745329252f;

float linear(float v) {
    return std::pow(std::clamp(v, 0.0f, 1.0f), 2.2f);
}

Quat eulerToQuat(Vec3 degrees) {
    const Quat x = axisAngle({1.0f, 0.0f, 0.0f}, degrees.x * kDegrees);
    const Quat y = axisAngle({0.0f, 1.0f, 0.0f}, degrees.y * kDegrees);
    const Quat z = axisAngle({0.0f, 0.0f, 1.0f}, degrees.z * kDegrees);
    return y * x * z;
}

std::vector<NodeBinding> convertBindings(const DocBindings& bindings) {
    std::vector<NodeBinding> out;
    for (const DocBinding& b : bindings) {
        if (b.enabled && b.amount != 0.0f) {
            out.push_back({b.source, b.target, b.amount});
        }
    }
    return out;
}

SceneCamera convertCamera(const DocCamera& source) {
    SceneCamera camera;
    camera.authored = true;
    camera.fovDegrees = source.fovDegrees;
    camera.distance = source.distance;
    camera.pitchDegrees = source.pitchDegrees;
    camera.yawDegrees = source.yawDegrees;
    camera.orbitSpeed = source.orbitSpeed;
    camera.pitchSway = source.pitchSway;
    camera.move = source.move;
    camera.rollDegrees = source.rollDegrees;
    camera.beats = source.beats;
    camera.bindings = convertBindings(source.bindings);
    return camera;
}

float wireOf(const DocMaterial& material) {
    return material.wireframe && material.shading == MaterialShading::Standard ? material.wireWidth : 0.0f;
}

std::string shownText(const std::string& text) {
    std::string shown = textHasTokens(text) ? expandTextTokens(text, TokenValues{}, static_cast<long long>(std::time(nullptr))) : text;
    const bool blank = shown.find_first_not_of(" \t\n") == std::string::npos;
    return blank && textHasTokens(text) ? "00:00" : shown;
}

bool cancelled(const GltfLimits& limits) {
    return limits.cancel != nullptr && limits.cancel->load();
}

struct MergedModel {
    int meshOffset = 0;
    int materialOffset = 0;
    int imageOffset = 0;
};

void mergeModel(Scene& dst, const Scene& src, int wrapperIndex, int nodeOffset, int meshOffset, int materialOffset, int imageOffset, bool addGeometry) {
    if (addGeometry) {
        dst.images.insert(dst.images.end(), src.images.begin(), src.images.end());
        for (SceneMaterial material : src.materials) {
            for (int* texture : {&material.baseTexture, &material.metallicRoughnessTexture, &material.normalTexture, &material.emissiveTexture}) {
                if (*texture >= 0) {
                    *texture += imageOffset;
                }
            }
            dst.materials.push_back(material);
        }
        for (SceneMesh mesh : src.meshes) {
            if (mesh.material >= 0) {
                mesh.material += materialOffset;
            }
            dst.meshes.push_back(std::move(mesh));
        }
    }
    const int skinOffset = static_cast<int>(dst.skins.size());
    for (SceneSkin skin : src.skins) {
        for (int& joint : skin.joints) {
            joint += nodeOffset;
        }
        dst.skins.push_back(std::move(skin));
    }
    for (SceneNode node : src.nodes) {
        if (node.skin >= 0) {
            node.skin += skinOffset;
        }
        for (int& child : node.children) {
            child += nodeOffset;
        }
        for (int& mesh : node.meshes) {
            mesh += meshOffset;
        }
        dst.nodes.push_back(std::move(node));
    }
    for (const int root : src.roots) {
        dst.nodes[static_cast<size_t>(wrapperIndex)].children.push_back(root + nodeOffset);
    }
    if (!src.animations.empty() && !src.animations.front().channels.empty()) {
        if (dst.animations.empty()) {
            dst.animations.push_back(SceneAnimation{"Models", 0.0f, {}});
        }
        SceneAnimation& combined = dst.animations.front();
        const SceneAnimation& first = src.animations.front();
        for (SceneChannel channel : first.channels) {
            channel.node += nodeOffset;
            channel.loop = first.duration;
            combined.channels.push_back(std::move(channel));
        }
        combined.duration = std::max(combined.duration, first.duration);
    }
}

}

GltfResult buildSceneFromDoc(const SceneDoc& source, const DocAssets& assets, const GltfLimits& limits) {
    const auto begin = std::chrono::steady_clock::now();
    GltfResult result;
    SceneDoc doc = source;
    sanitizeDoc(doc);
    Scene& scene = result.scene;
    for (const std::string& note : doc.notes) {
        result.warnings.push_back(note);
    }
    scene.name = doc.name;
    scene.shading = Shading::Pbr;
    scene.exposure = doc.exposure;
    scene.sky.top = {linear(doc.sky.top[0]), linear(doc.sky.top[1]), linear(doc.sky.top[2])};
    scene.sky.horizon = {linear(doc.sky.horizon[0]), linear(doc.sky.horizon[1]), linear(doc.sky.horizon[2])};
    scene.sky.ground = {linear(doc.sky.ground[0]), linear(doc.sky.ground[1]), linear(doc.sky.ground[2])};
    scene.sky.intensity = doc.sky.intensity;
    scene.background.transparent = doc.background.transparent;
    scene.background.color = doc.background.color;
    scene.background.opacity = doc.background.opacity;
    scene.translucency = doc.translucency;
    scene.look = doc.look;
    scene.camera = convertCamera(docCameraAt(doc, doc.activeCamera));
    if (doc.cutBeats > 0.0f && docCameraCount(doc) > 1) {
        scene.cameraCutBeats = doc.cutBeats;
        scene.cameraGlide = doc.glide;
        scene.cameraGlideShape = doc.glideShape;
        for (int i = 0; i < docCameraCount(doc); ++i) {
            scene.cameras.push_back(convertCamera(docCameraAt(doc, i)));
        }
    }
    for (const DocLight& l : doc.lights) {
        SceneLight light;
        light.name = l.name;
        light.kind = l.kind;
        light.position = l.position;
        light.direction = normalize(l.target - l.position);
        light.color = {linear(l.color[0]), linear(l.color[1]), linear(l.color[2])};
        light.intensity = l.intensity;
        light.angle = l.angle;
        light.softness = l.softness;
        light.shadow = l.shadow;
        light.beam = l.beam;
        light.bindings = convertBindings(l.bindings);
        scene.lights.push_back(std::move(light));
    }

    std::map<std::string, int> imageIndex;
    const auto imageFor = [&](const std::string& name) -> int {
        if (name.empty()) {
            return -1;
        }
        const auto known = imageIndex.find(name);
        if (known != imageIndex.end()) {
            return known->second;
        }
        int index = -1;
        std::string error;
        std::shared_ptr<const SceneImage> image = assets.loadImage ? assets.loadImage(name, error) : nullptr;
        if (image && !image->rgba.empty()) {
            scene.images.push_back(*image);
            index = static_cast<int>(scene.images.size()) - 1;
        } else {
            result.warnings.push_back("texture '" + name + "' is missing" + (error.empty() ? std::string() : ": " + error));
        }
        imageIndex[name] = index;
        return index;
    };

    std::map<std::string, int> shaderIndex;
    const auto shaderFor = [&](const std::string& name, const std::string& objectName) -> int {
        const auto known = shaderIndex.find(name);
        if (known != shaderIndex.end()) {
            return known->second;
        }
        int index = -1;
        std::string text;
        std::string error;
        if (scene.materialShaders.size() >= static_cast<size_t>(kMaterialMaxPrograms)) {
            result.warnings.push_back("object '" + objectName + "': more than " + std::to_string(kMaterialMaxPrograms) + " material shaders, the standard material is used");
        } else if (!assets.loadShader || !assets.loadShader(name, text, error)) {
            result.warnings.push_back("material shader '" + name + "' is missing" + (error.empty() ? std::string() : ": " + error) + ", the standard material is used");
        } else {
            SceneMaterialShader shader;
            shader.name = name;
            shader.info = parseMaterialShader(text);
            if (!shader.info.ok) {
                result.warnings.push_back("material shader '" + name + "'" + (shader.info.errorLine > 0 ? " line " + std::to_string(shader.info.errorLine) : std::string()) + ": " + shader.info.error + ", the standard material is used");
            } else {
                shader.text = std::move(text);
                scene.materialShaders.push_back(std::move(shader));
                index = static_cast<int>(scene.materialShaders.size()) - 1;
            }
        }
        shaderIndex[name] = index;
        return index;
    };
    const auto applyShading = [&](SceneMaterial& material, const DocMaterial& source, const std::string& objectName) {
        if (source.shading == MaterialShading::Glass) {
            material.shading = MaterialShading::Glass;
            material.values = glassValues(source.glass);
            return;
        }
        if (source.shading != MaterialShading::Custom || source.shader.empty()) {
            return;
        }
        const int index = shaderFor(source.shader, objectName);
        if (index < 0) {
            return;
        }
        const MaterialShaderInfo& info = scene.materialShaders[static_cast<size_t>(index)].info;
        material.shading = MaterialShading::Custom;
        material.shader = index;
        material.values = materialDefaults(info);
        for (size_t p = 0; p < info.params.size(); ++p) {
            const DocShaderValue* value = findShaderValue(source, info.params[p].name);
            if (value == nullptr) {
                continue;
            }
            const size_t components = info.params[p].kind == MaterialParamKind::Color ? 3 : 1;
            for (size_t c = 0; c < components; ++c) {
                material.values[p * 4 + c] = clampParamValue(info.params[p], value->value[c]);
            }
        }
    };

    const auto applyPicture = [&](SceneMaterial& material, const DocPicture& wanted, PrimitiveKind kind, const std::string& objectName) {
        if (wanted.kind == PictureKind::None) {
            return;
        }
        const PictureSource source{wanted.kind, wanted.clip};
        auto known = std::find(scene.pictures.begin(), scene.pictures.end(), source);
        if (known == scene.pictures.end()) {
            if (scene.pictures.size() >= kSceneMaxPictures) {
                result.warnings.push_back("object '" + objectName + "': more than " + std::to_string(kSceneMaxPictures) + " different pictures in one scene, this one is left out");
                return;
            }
            known = scene.pictures.insert(scene.pictures.end(), source);
        }
        material.picture = pictureOn(kind);
        material.picture.source = static_cast<int>(known - scene.pictures.begin());
        material.picture.use = wanted.use;
        material.picture.fit = wanted.fit;
        material.picture.light = wanted.light;
        material.picture.flip ^= (wanted.upsideDown ? kPictureUpsideDown : 0) | (wanted.mirror ? kPictureMirrored : 0);
    };
    std::vector<std::unique_ptr<Text3dBuilder>> textBuilders;
    const auto textMesh = [&](const DocObject& object, SceneText& live, SceneMesh& mesh) {
        live.text = object.text.text;
        live.style = object.text.style;
        live.shown = shownText(object.text.text);
        Text3dBuilder* builder = nullptr;
        for (const std::unique_ptr<Text3dBuilder>& candidate : textBuilders) {
            builder = candidate->style() == object.text.style ? candidate.get() : builder;
        }
        if (builder == nullptr) {
            auto fresh = std::make_unique<Text3dBuilder>();
            std::string problem;
            if (!fresh->open(object.text.style, problem)) {
                result.warnings.push_back("object '" + object.name + "': " + problem);
                return false;
            }
            builder = fresh.get();
            textBuilders.push_back(std::move(fresh));
        }
        Text3dMesh built = builder->build(text::decodeUtf8(live.shown).text);
        if (built.mesh.positions.empty()) {
            result.warnings.push_back("object '" + object.name + "' has no text that can be shown");
            return false;
        }
        if (builder->otherFont()) {
            result.warnings.push_back("object '" + object.name + "': the chosen font was not found and another one is used");
        }
        if (built.missing) {
            result.warnings.push_back("object '" + object.name + "': some characters are not in the font and show as a question mark");
        }
        if (built.shortened) {
            result.warnings.push_back("object '" + object.name + "': the text is too long and was cut");
        }
        mesh = std::move(built.mesh);
        return true;
    };

    size_t vertices = 0;
    std::vector<bool> shown(doc.objects.size(), true);
    for (size_t i = 0; i < doc.objects.size(); ++i) {
        int at = static_cast<int>(i);
        int steps = 0;
        while (at >= 0 && steps <= kDocMaxDepth + 1) {
            if (!doc.objects[static_cast<size_t>(at)].visible) {
                shown[i] = false;
                break;
            }
            at = docObjectById(doc, doc.objects[static_cast<size_t>(at)].parent);
            ++steps;
        }
    }
    struct Link {
        int child = 0;
        std::string parent;
        std::string name;
    };
    std::vector<Link> links;
    std::map<std::string, int> nodeOfObject;
    std::map<std::string, MergedModel> mergedModels;
    std::map<uint64_t, int> graphMeshes;
    const auto addRoot = [&](const DocObject& object, int nodeIndex) {
        nodeOfObject[object.id] = nodeIndex;
        if (object.parent.empty()) {
            scene.roots.push_back(nodeIndex);
        } else {
            links.push_back({nodeIndex, object.parent, object.name});
        }
    };
    for (size_t objectIndex = 0; objectIndex < doc.objects.size(); ++objectIndex) {
        const DocObject& object = doc.objects[objectIndex];
        if (cancelled(limits)) {
            result.interrupted = true;
            result.error = "loading was cancelled";
            return result;
        }
        if (!shown[objectIndex]) {
            continue;
        }
        SceneNode node;
        node.name = object.name;
        node.translation = object.position;
        node.rotation = eulerToQuat(object.rotation);
        node.scale = object.scale;
        node.framing = object.framing;
        if (object.repeat.kind != RepeatKind::None && object.repeat.count > 1) {
            node.repeat = object.repeat;
        }
        for (const DocAnimation& a : object.animations) {
            if (!a.enabled) {
                continue;
            }
            NodeMotion motion;
            motion.kind = a.kind;
            motion.speed = a.speed;
            motion.amount = a.kind == MotionKind::Sway ? a.amount * kDegrees : a.amount;
            motion.axis = a.axis;
            motion.phase = a.phase;
            motion.beats = a.beats;
            node.motions.push_back(motion);
        }
        node.bindings = convertBindings(object.bindings);
        const int nodeIndex = static_cast<int>(scene.nodes.size());
        if (object.kind == PrimitiveKind::Model) {
            if (object.model.empty()) {
                result.warnings.push_back("object '" + object.name + "' has no model");
                continue;
            }
            std::shared_ptr<const GltfResult> model = assets.loadModel ? assets.loadModel(object.model, limits) : nullptr;
            if (cancelled(limits)) {
                result.interrupted = true;
                result.error = "loading was cancelled";
                return result;
            }
            if (!model || !model->ok) {
                result.warnings.push_back("model '" + object.model + "' could not be loaded" + (model && !model->error.empty() ? ": " + model->error : std::string()));
                continue;
            }
            for (const std::string& warning : model->warnings) {
                result.warnings.push_back(object.model + ": " + warning);
            }
            const auto reused = mergedModels.find(object.model);
            const bool addGeometry = reused == mergedModels.end();
            size_t modelVertices = 0;
            for (const SceneMesh& mesh : model->scene.meshes) {
                modelVertices += addGeometry ? mesh.positions.size() : 0;
            }
            const size_t newMeshes = addGeometry ? model->scene.meshes.size() : 0;
            if (vertices + modelVertices > limits.maxVertices || scene.nodes.size() + model->scene.nodes.size() + 1 > limits.maxNodes || scene.meshes.size() + newMeshes > limits.maxMeshes) {
                result.error = "the scene is too large for its models";
                return result;
            }
            if (scene.skins.size() + model->scene.skins.size() > limits.maxSkins) {
                result.warnings.push_back("model '" + object.model + "' was skipped because the scene would have more than " + std::to_string(limits.maxSkins) + " animated figures");
                continue;
            }
            vertices += modelVertices;
            const int nodeOffset = nodeIndex + 1;
            const Mat4 wrapper = composeTrs(node.translation, node.rotation, node.scale);
            for (SceneFileCamera camera : model->scene.fileCameras) {
                if (scene.fileCameras.size() >= kSceneMaxFileCameras) {
                    break;
                }
                camera.world = wrapper * camera.world;
                camera.name = camera.name.empty() ? object.name : object.name + ": " + camera.name;
                scene.fileCameras.push_back(std::move(camera));
            }
            for (SceneLight light : model->scene.fileLights) {
                if (scene.fileLights.size() >= kSceneMaxFileLights) {
                    break;
                }
                const Vec3 origin = transformPoint(wrapper, {0.0f, 0.0f, 0.0f});
                light.position = light.kind == LightKind::Directional ? normalize(transformPoint(wrapper, light.position) - origin) : transformPoint(wrapper, light.position);
                light.direction = normalize(transformPoint(wrapper, light.direction) - origin);
                light.name = light.name.empty() ? object.name : object.name + ": " + light.name;
                scene.fileLights.push_back(std::move(light));
            }
            scene.nodes.push_back(std::move(node));
            MergedModel offsets;
            if (addGeometry) {
                offsets = {static_cast<int>(scene.meshes.size()), static_cast<int>(scene.materials.size()), static_cast<int>(scene.images.size())};
                mergedModels[object.model] = offsets;
            } else {
                offsets = reused->second;
            }
            mergeModel(scene, model->scene, nodeIndex, nodeOffset, offsets.meshOffset, offsets.materialOffset, offsets.imageOffset, addGeometry);
            if (object.material.shading != MaterialShading::Standard || object.material.picture.kind != PictureKind::None || object.material.wireframe) {
                SceneMaterial overrideMaterial;
                applyShading(overrideMaterial, object.material, object.name);
                applyPicture(overrideMaterial, object.material.picture, object.kind, object.name);
                overrideMaterial.wire = wireOf(object.material);
                if (overrideMaterial.shading != MaterialShading::Standard || overrideMaterial.picture.source >= 0 || overrideMaterial.wire > 0.0f) {
                    for (size_t m = 0; overrideMaterial.picture.source >= 0 && m < model->scene.meshes.size(); ++m) {
                        fitPictureUvs(scene.meshes[static_cast<size_t>(offsets.meshOffset) + m], object.kind);
                    }
                    scene.materials.push_back(overrideMaterial);
                    SceneNode& wrapperNode = scene.nodes[static_cast<size_t>(nodeIndex)];
                    wrapperNode.materialOverride = static_cast<int>(scene.materials.size()) - 1;
                    const int slots = static_cast<int>(model->scene.materials.size());
                    if (object.material.slot >= 0 && object.material.slot < slots) {
                        wrapperNode.overrideSlot = offsets.materialOffset + object.material.slot;
                    } else {
                        wrapperNode.overrideSlot = -1;
                        if (object.material.slot >= 0) {
                            result.warnings.push_back("object '" + object.name + "': the model has no material slot " + std::to_string(object.material.slot + 1) + ", every slot gets the material");
                        }
                    }
                }
            }
            addRoot(object, nodeIndex);
            continue;
        }
        if (object.kind == PrimitiveKind::Graph) {
            if (!limits.allowGraphs) {
                result.warnings.push_back("Geometry graphs are off in the settings, object skipped: " + object.name);
                continue;
            }
            const int graphIndex = docGraphIndex(doc, object.graph);
            if (graphIndex < 0) {
                result.warnings.push_back("The geometry graph does not exist, object skipped: " + object.name + " (" + object.graph + ")");
                continue;
            }
            const GeometryGraph& graph = doc.graphs[static_cast<size_t>(graphIndex)];
            const std::shared_ptr<const GeoResult> built = evaluateGeometryGraphCached(graph);
            if (!built->ok) {
                result.warnings.push_back("The geometry graph has errors, object skipped: " + object.name + " (" + graph.name + ")");
                for (const std::string& problem : built->errors) {
                    result.warnings.push_back(problem);
                }
                continue;
            }
            for (const std::string& note : built->notes) {
                result.warnings.push_back(note);
            }
            const size_t copies = std::max<size_t>(built->instances.size(), 1);
            const bool shareable = built->hasMaterial && object.material.shading == MaterialShading::Standard && object.material.picture.kind == PictureKind::None && !object.material.wireframe;
            const auto shared = shareable ? graphMeshes.find(built->hash) : graphMeshes.end();
            const size_t newVertices = shared == graphMeshes.end() ? built->vertices : 0;
            if (vertices + newVertices > limits.maxVertices || scene.nodes.size() + copies + 1 > limits.maxNodes || scene.meshes.size() + (shared == graphMeshes.end() ? 1 : 0) > limits.maxMeshes) {
                result.error = "the scene is too large for its geometry graphs";
                return result;
            }
            vertices += newVertices;
            int meshIndex = 0;
            if (shared != graphMeshes.end()) {
                meshIndex = shared->second;
            } else {
                SceneMesh mesh = built->mesh;
                SceneMaterial material;
                if (built->hasMaterial) {
                    const GeoMaterial& gm = built->material;
                    material.baseColor = {linear(gm.color[0]), linear(gm.color[1]), linear(gm.color[2]), 1.0f};
                    material.metallic = gm.metallic;
                    material.roughness = gm.roughness;
                    material.emissive = {linear(gm.emissive[0]), linear(gm.emissive[1]), linear(gm.emissive[2])};
                    material.emissiveStrength = gm.emissiveStrength;
                    material.followPalette = gm.followPalette;
                } else {
                    material.baseColor = {linear(object.material.color[0]), linear(object.material.color[1]), linear(object.material.color[2]), object.material.opacity};
                    material.alphaMode = object.material.opacity < 1.0f ? AlphaMode::Blend : AlphaMode::Opaque;
                    material.metallic = object.material.metallic;
                    material.roughness = object.material.roughness;
                    material.emissive = {linear(object.material.emissive[0]), linear(object.material.emissive[1]), linear(object.material.emissive[2])};
                    material.emissiveStrength = object.material.emissiveStrength;
                    material.followPalette = object.material.followPalette;
                }
                material.doubleSided = object.material.doubleSided;
                applyShading(material, object.material, object.name);
                applyPicture(material, object.material.picture, object.kind, object.name);
                if (material.picture.source >= 0) {
                    fitPictureUvs(mesh, object.kind);
                }
                material.wire = wireOf(object.material);
                scene.materials.push_back(material);
                mesh.material = static_cast<int>(scene.materials.size()) - 1;
                meshIndex = static_cast<int>(scene.meshes.size());
                scene.meshes.push_back(std::move(mesh));
                if (shareable) {
                    graphMeshes[built->hash] = meshIndex;
                }
            }
            for (const GeoBinding& binding : built->bindings) {
                if (node.bindings.size() < kDocMaxBindings * 2) {
                    node.bindings.push_back({binding.source, binding.target, binding.amount});
                }
            }
            if (built->instances.empty()) {
                node.meshes = {meshIndex};
                scene.nodes.push_back(std::move(node));
            } else {
                for (size_t k = 0; k < built->instances.size(); ++k) {
                    node.children.push_back(nodeIndex + 1 + static_cast<int>(k));
                }
                scene.nodes.push_back(std::move(node));
                for (size_t k = 0; k < built->instances.size(); ++k) {
                    const GeoInstance& item = built->instances[k];
                    SceneNode child;
                    child.name = object.name + " " + std::to_string(k + 1);
                    child.translation = item.position;
                    child.rotation = eulerToQuat(item.rotation);
                    child.scale = {item.scale, item.scale, item.scale};
                    child.meshes = {meshIndex};
                    scene.nodes.push_back(std::move(child));
                }
            }
            addRoot(object, nodeIndex);
            continue;
        }
        SceneMesh mesh = primitiveMesh(object.kind);
        SceneText live;
        if (object.kind == PrimitiveKind::Text && !textMesh(object, live, mesh)) {
            continue;
        }
        vertices += mesh.positions.size();
        if (vertices > limits.maxVertices || scene.nodes.size() + 1 > limits.maxNodes || scene.meshes.size() + 1 > limits.maxMeshes) {
            result.error = "the scene is too large";
            return result;
        }
        SceneMaterial material;
        material.baseColor = {linear(object.material.color[0]), linear(object.material.color[1]), linear(object.material.color[2]), object.material.opacity};
        material.alphaMode = object.material.opacity < 1.0f ? AlphaMode::Blend : AlphaMode::Opaque;
        material.metallic = object.material.metallic;
        material.roughness = object.material.roughness;
        material.emissive = {linear(object.material.emissive[0]), linear(object.material.emissive[1]), linear(object.material.emissive[2])};
        material.emissiveStrength = object.material.emissiveStrength;
        material.followPalette = object.material.followPalette;
        material.doubleSided = object.material.doubleSided;
        material.baseTexture = imageFor(object.material.texture);
        material.normalTexture = imageFor(object.material.normalTexture);
        material.emissiveTexture = imageFor(object.material.emissiveTexture);
        applyShading(material, object.material, object.name);
        applyPicture(material, object.material.picture, object.kind, object.name);
        if (material.picture.source >= 0) {
            fitPictureUvs(mesh, object.kind);
        }
        material.wire = wireOf(object.material);
        scene.materials.push_back(material);
        mesh.material = static_cast<int>(scene.materials.size()) - 1;
        node.meshes = {static_cast<int>(scene.meshes.size())};
        if (object.kind == PrimitiveKind::Text && textHasTokens(object.text.text)) {
            live.mesh = static_cast<int>(scene.meshes.size());
            scene.texts.push_back(std::move(live));
        }
        scene.meshes.push_back(std::move(mesh));
        scene.nodes.push_back(std::move(node));
        addRoot(object, nodeIndex);
    }
    for (const Link& link : links) {
        const auto parent = nodeOfObject.find(link.parent);
        if (parent != nodeOfObject.end()) {
            scene.nodes[static_cast<size_t>(parent->second)].children.push_back(link.child);
        } else {
            scene.roots.push_back(link.child);
            result.warnings.push_back("object '" + link.name + "' lost its parent and was moved to the top level");
        }
    }
    if (scene.meshes.empty()) {
        result.error = "the scene has no objects that can be drawn";
        return result;
    }
    std::string error;
    if (!validateScene(scene, error)) {
        result.error = error;
        return result;
    }
    if (scene.look.fog.enabled) {
        scene.floor = sceneFloor(scene);
    }
    const SceneStats stats = sceneStats(scene);
    if (stats.gpuBytes > limits.maxGpuBytes) {
        result.error = "the scene needs about " + std::to_string(stats.gpuBytes / (1024 * 1024)) + " MiB of graphics memory, the limit is " + std::to_string(limits.maxGpuBytes / (1024 * 1024)) + " MiB";
        return result;
    }
    result.ok = true;
    result.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    return result;
}

}
