#include "check.hpp"

#include "scene3d/builtin_docs.hpp"
#include "scene3d/doc_build.hpp"
#include "scene3d/gltf.hpp"
#include "scene3d/material.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_model.hpp"
#include "scene3d/scene_pack.hpp"

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace nvj;

namespace {

void testParse() {
    const MaterialShaderInfo glass = parseMaterialShader(glassShaderText());
    CHECK(glass.ok);
    CHECK(glass.name == "Glass");
    CHECK(glass.background);
    CHECK(glass.blend == MaterialBlend::Replace);
    CHECK(glass.params.size() == 7);
    CHECK(materialParamIndex(glass, "ior") == static_cast<int>(GlassSlot::Ior));
    CHECK(materialParamIndex(glass, "refraction") == static_cast<int>(GlassSlot::Refraction));
    CHECK(materialParamIndex(glass, "dispersion") == static_cast<int>(GlassSlot::Dispersion));
    CHECK(materialParamIndex(glass, "fresnel") == static_cast<int>(GlassSlot::Fresnel));
    CHECK(materialParamIndex(glass, "tint") == static_cast<int>(GlassSlot::Tint));
    CHECK(materialParamIndex(glass, "transmission") == static_cast<int>(GlassSlot::Transmission));
    CHECK(materialParamIndex(glass, "blur") == static_cast<int>(GlassSlot::Blur));
    CHECK(glass.params[static_cast<size_t>(GlassSlot::Tint)].kind == MaterialParamKind::Color);
    CHECK(!glass.hasVertex);

    const MaterialShaderInfo example = parseMaterialShader(exampleMaterialShaderText());
    CHECK(example.ok);
    CHECK(example.hasVertex);
    CHECK(!example.background);
    CHECK(example.blend == MaterialBlend::Opaque);
    CHECK(example.vertex.find("materialVertex") != std::string::npos);
    CHECK(example.fragment.find("materialFragment") != std::string::npos);
    CHECK(example.vertex.find("materialFragment") == std::string::npos);
    CHECK(example.vertexLine > 1 && example.fragmentLine > example.vertexLine);
    const std::string defines = materialParamDefines(example);
    CHECK(defines.find("#define colour uParam[0].rgb") != std::string::npos);
    CHECK(defines.find("#define rim uParam[1].x") != std::string::npos);
    const MaterialValues defaults = materialDefaults(example);
    CHECK(std::fabs(defaults[4] - 1.5f) < 1e-6f);
    CHECK(std::fabs(defaults[0] - 0.1f) < 1e-6f && std::fabs(defaults[2] - 1.0f) < 1e-6f);
}

void testParseErrors() {
    CHECK(!isMaterialShaderText("void main() {}"));
    CHECK(isMaterialShaderText("\n\n// nyrexvj-material 1\n"));
    CHECK(isMaterialShaderText("\xEF\xBB\xBF// NyrexVJ-Material 1\n"));
    const auto fails = [](const std::string& text, int line) {
        const MaterialShaderInfo info = parseMaterialShader(text);
        return !info.ok && !info.error.empty() && (line == 0 || info.errorLine == line);
    };
    CHECK(fails("void main() {}", 1));
    CHECK(fails("// nyrexvj-material 2\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 1));
    CHECK(fails("// nyrexvj-material 1\nvec4 nothing() { return vec4(1.0); }\n", 0));
    CHECK(fails("// nyrexvj-material 1\n// param Big float 0 1 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n// param a float 1 0 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n// param a float 0 1 0\n// param a float 0 1 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 3));
    CHECK(fails("// nyrexvj-material 1\n// param position float 0 1 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n// param nyrexThing float 0 1 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n// blend: sideways\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n// param a vec2 0 1 0\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\nuniform sampler2D secret;\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n#version 450\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n#extension GL_ARB_foo : enable\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 2));
    CHECK(fails("// nyrexvj-material 1\n//@vertex\nvec3 other(vec3 p) { return p; }\n//@fragment\nvec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n", 3));
    std::string many = "// nyrexvj-material 1\n";
    for (int i = 0; i < kMaterialMaxParams + 1; ++i) {
        many += "// param p" + std::to_string(i) + " float 0 1 0\n";
    }
    many += "vec4 materialFragment(MaterialInput m) { return vec4(1.0); }\n";
    CHECK(fails(many, kMaterialMaxParams + 2));
    CHECK(fails("// nyrexvj-material 1\n" + std::string(kMaterialMaxShaderBytes, ' '), 0));
    const MaterialShaderInfo plain = parseMaterialShader("// nyrexvj-material 1\n// param amount float -1 1 5 How much\nvec4 materialFragment(MaterialInput m) { return vec4(amount); }\n");
    CHECK(plain.ok);
    CHECK(plain.params.size() == 1 && plain.params[0].label == "How much");
    CHECK(plain.params[0].fallback[0] == 1.0f);
    CHECK(clampParamValue(plain.params[0], -9.0f) == -1.0f);
    CHECK(clampParamValue(plain.params[0], NAN) == plain.params[0].fallback[0]);
    CHECK(plain.fragmentLine == 3);
}

void testCompileLog() {
    const std::string mesa = materialCompileLog("Fragment", "0:12(5): error: `foo' undeclared\n");
    CHECK(mesa.rfind("Fragment:\n", 0) == 0);
    CHECK(mesa.find("0:12: error: `foo' undeclared") != std::string::npos);
    const std::string nvidia = materialCompileLog("Vertex", "0(7) : error C1008: undefined variable \"x\"\n");
    CHECK(nvidia.find("0:7: error C1008: undefined variable") != std::string::npos);
    const std::string amd = materialCompileLog("Fragment", "ERROR: 0:33: 'y' : undeclared identifier\n");
    CHECK(amd.find("0:33: ") != std::string::npos);
    const std::string warning = materialCompileLog("Fragment", "WARNING: 0:4: unused\n");
    CHECK(warning.find("0:4: warning: unused") != std::string::npos);
}

void testGlass() {
    CHECK(glassPresets().size() >= 4);
    for (const char* key : {"clear", "crystal", "rainbow", "frosted"}) {
        CHECK(glassPresetIndex(key) >= 0);
    }
    CHECK(glassPresetIndex("nothing") < 0);
    GlassSettings wild;
    wild.ior = 9.0f;
    wild.refraction = -3.0f;
    wild.dispersion = NAN;
    wild.tint = {2.0f, -1.0f, 0.5f};
    clampGlass(wild);
    CHECK(wild.ior == kGlassMaxIor && wild.refraction == 0.0f && wild.dispersion == GlassSettings{}.dispersion);
    CHECK(wild.tint[0] == 1.0f && wild.tint[1] == 0.0f && wild.tint[2] == 0.5f);
    const MaterialValues values = glassValues(glassPresets()[static_cast<size_t>(glassPresetIndex("rainbow"))].settings);
    CHECK(values[static_cast<size_t>(GlassSlot::Dispersion) * 4] == 1.0f);
    CHECK(values[static_cast<size_t>(GlassSlot::Ior) * 4] == 1.6f);
}

void testDocRoundTrip() {
    SceneDoc doc;
    doc.name = "Glass test";
    DocObject prism = makeDefaultObject(PrimitiveKind::Prism);
    prism.id = "p1";
    prism.material.shading = MaterialShading::Glass;
    prism.material.glass.ior = 1.7f;
    prism.material.glass.dispersion = 0.4f;
    prism.material.glass.tint = {0.9f, 0.95f, 1.0f};
    prism.bindings[0].enabled = true;
    prism.bindings[0].source = BindSource::Bass;
    prism.bindings[0].target = BindTarget::Dispersion;
    prism.bindings[0].amount = 0.5f;
    doc.objects.push_back(prism);
    DocObject custom = makeDefaultObject(PrimitiveKind::Sphere);
    custom.id = "s1";
    custom.material.shading = MaterialShading::Custom;
    custom.material.shader = "rim_glow.glsl";
    setShaderValue(custom.material, "rim", {2.5f, 0.0f, 0.0f, 0.0f});
    setShaderValue(custom.material, "colour", {1.0f, 0.2f, 0.1f, 1.0f});
    doc.objects.push_back(custom);
    DocObject model = makeDefaultObject(PrimitiveKind::Model);
    model.id = "m1";
    model.model = "glass_prism.glb";
    model.material.shading = MaterialShading::Glass;
    model.material.slot = 0;
    doc.objects.push_back(model);
    CHECK(docUsesMaterials(doc));
    CHECK(docRequiredVersion(doc) == kDocMaterialVersion);
    const std::string text = docToJson(doc);
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(text, back, error));
    CHECK(back.objects.size() == 3);
    if (back.objects.size() == 3) {
        CHECK(back.objects[0].material.shading == MaterialShading::Glass);
        CHECK(std::fabs(back.objects[0].material.glass.ior - 1.7f) < 1e-5f);
        CHECK(std::fabs(back.objects[0].material.glass.dispersion - 0.4f) < 1e-5f);
        CHECK(back.objects[0].bindings[0].enabled && back.objects[0].bindings[0].target == BindTarget::Dispersion);
        CHECK(back.objects[1].material.shading == MaterialShading::Custom);
        CHECK(back.objects[1].material.shader == "rim_glow.glsl");
        const DocShaderValue* rim = findShaderValue(back.objects[1].material, "rim");
        CHECK(rim != nullptr && std::fabs(rim->value[0] - 2.5f) < 1e-5f);
        const DocShaderValue* colour = findShaderValue(back.objects[1].material, "colour");
        CHECK(colour != nullptr && std::fabs(colour->value[1] - 0.2f) < 1e-5f);
        CHECK(back.objects[2].material.slot == 0 && back.objects[2].material.shading == MaterialShading::Glass);
    }
    SceneDoc plain;
    plain.objects.push_back(makeDefaultObject(PrimitiveKind::Cube));
    CHECK(!docUsesMaterials(plain));
    CHECK(docRequiredVersion(plain) < kDocMaterialVersion);
    const std::string plainText = docToJson(plain);
    CHECK(plainText.find("shading") == std::string::npos && plainText.find("\"glass\"") == std::string::npos);

    SceneDoc unsafe = doc;
    unsafe.objects[1].material.shader = "../evil.glsl";
    sanitizeDoc(unsafe);
    CHECK(unsafe.objects[1].material.shader.empty() && unsafe.objects[1].material.shading == MaterialShading::Standard);
    CHECK(!isShaderAssetName("a/b.glsl") && !isShaderAssetName("x.png") && isShaderAssetName("ok.frag"));

    const std::string future = "{\"format\":\"nyxscene\",\"version\":6,\"objects\":[{\"id\":\"a\",\"name\":\"A\",\"kind\":\"cube\",\"material\":{\"shading\":\"hologram\"}}]}";
    SceneDoc unknown;
    CHECK(docFromJson(future, unknown, error));
    CHECK(unknown.objects.size() == 1 && unknown.objects[0].material.shading == MaterialShading::Standard);
    CHECK(!unknown.notes.empty());
}

void testPresets() {
    std::vector<DocMaterialPreset> presets;
    DocMaterialPreset a;
    a.name = "My prism";
    a.material.shading = MaterialShading::Glass;
    a.material.glass.blur = 0.3f;
    presets.push_back(a);
    DocMaterialPreset b;
    b.name = "Glow";
    b.material.shading = MaterialShading::Custom;
    b.material.shader = "rim_glow.glsl";
    setShaderValue(b.material, "rim", {3.0f, 0.0f, 0.0f, 0.0f});
    presets.push_back(b);
    const std::string text = materialPresetsToJson(presets);
    std::vector<DocMaterialPreset> back;
    std::string error;
    CHECK(materialPresetsFromJson(text, back, error));
    CHECK(back.size() == 2);
    if (back.size() == 2) {
        CHECK(back[0].name == "My prism" && back[0].material.shading == MaterialShading::Glass && std::fabs(back[0].material.glass.blur - 0.3f) < 1e-5f);
        CHECK(back[1].material.shader == "rim_glow.glsl" && findShaderValue(back[1].material, "rim") != nullptr);
    }
    CHECK(!materialPresetsFromJson("not json", back, error));
    CHECK(!materialPresetsFromJson("{\"format\":\"nyrexvj-material-presets\",\"version\":9,\"presets\":[]}", back, error));
    CHECK(materialPresetsFromJson("{\"format\":\"nyrexvj-material-presets\",\"version\":1,\"presets\":[{\"name\":\"bad\",\"shading\":\"custom\"},{\"name\":\"ok\",\"shading\":\"glass\"}]}", back, error));
    CHECK(back.size() == 1 && back[0].name == "ok");
    DocMaterial target;
    target.color = {0.1f, 0.2f, 0.3f};
    target.texture = "wood.png";
    applyMaterialPreset(target, presets[0].material);
    CHECK(target.shading == MaterialShading::Glass && target.texture == "wood.png" && target.color[1] == 0.2f);
}

DocAssets shaderAssets(const std::map<std::string, std::string>& files, const std::shared_ptr<const GltfResult>& model) {
    DocAssets assets;
    assets.loadShader = [files](const std::string& name, std::string& text, std::string& error) {
        const auto found = files.find(name);
        if (found == files.end()) {
            error = "missing";
            return false;
        }
        text = found->second;
        return true;
    };
    assets.loadModel = [model](const std::string&, const GltfLimits&) { return model; };
    return assets;
}

void testBuild() {
    SceneDoc doc;
    DocObject prism = makeDefaultObject(PrimitiveKind::Prism);
    prism.id = "p";
    prism.material.shading = MaterialShading::Glass;
    prism.material.glass = glassPresets()[static_cast<size_t>(glassPresetIndex("crystal"))].settings;
    doc.objects.push_back(prism);
    DocObject glow = makeDefaultObject(PrimitiveKind::Sphere);
    glow.id = "g";
    glow.material.shading = MaterialShading::Custom;
    glow.material.shader = "rim_glow.glsl";
    setShaderValue(glow.material, "rim", {99.0f, 0.0f, 0.0f, 0.0f});
    doc.objects.push_back(glow);
    DocObject broken = makeDefaultObject(PrimitiveKind::Cube);
    broken.id = "b";
    broken.material.shading = MaterialShading::Custom;
    broken.material.shader = "broken.glsl";
    doc.objects.push_back(broken);
    DocObject missing = makeDefaultObject(PrimitiveKind::Cube);
    missing.id = "m";
    missing.material.shading = MaterialShading::Custom;
    missing.material.shader = "gone.glsl";
    doc.objects.push_back(missing);

    auto prismModel = std::make_shared<GltfResult>();
    const std::vector<uint8_t> glb = glassPrismGlb();
    *prismModel = loadGltfMemory(glb.data(), glb.size(), std::filesystem::path(), GltfLimits{});
    CHECK(prismModel->ok);
    CHECK(prismModel->ok && prismModel->scene.materials.size() == 1 && prismModel->scene.materials[0].alphaMode == AlphaMode::Blend);
    DocObject model = makeDefaultObject(PrimitiveKind::Model);
    model.id = "x";
    model.model = kGlassPrismModelName;
    model.material.shading = MaterialShading::Glass;
    doc.objects.push_back(model);
    DocObject wrongSlot = model;
    wrongSlot.id = "y";
    wrongSlot.material.slot = 5;
    doc.objects.push_back(wrongSlot);

    const std::map<std::string, std::string> files = {{"rim_glow.glsl", exampleMaterialShaderText()}, {"broken.glsl", "// nyrexvj-material 1\nvec4 oops() { return vec4(1.0); }\n"}};
    const GltfResult result = buildSceneFromDoc(doc, shaderAssets(files, prismModel));
    CHECK(result.ok);
    if (!result.ok) {
        std::fprintf(stderr, "build error: %s\n", result.error.c_str());
        return;
    }
    const Scene& scene = result.scene;
    CHECK(scene.materialShaders.size() == 1);
    CHECK(!scene.materialShaders.empty() && scene.materialShaders[0].name == "rim_glow.glsl" && scene.materialShaders[0].info.ok);
    int glassCount = 0;
    int customCount = 0;
    for (const SceneMaterial& m : scene.materials) {
        if (m.shading == MaterialShading::Glass) {
            ++glassCount;
            CHECK(std::fabs(m.values[static_cast<size_t>(GlassSlot::Ior) * 4] - 1.7f) < 1e-5f || std::fabs(m.values[static_cast<size_t>(GlassSlot::Ior) * 4] - 1.5f) < 1e-5f);
        }
        if (m.shading == MaterialShading::Custom) {
            ++customCount;
            CHECK(m.shader == 0);
            CHECK(m.values[4] == 4.0f);
            CHECK(std::fabs(m.values[8] - 0.2f) < 1e-6f);
        }
    }
    CHECK(glassCount == 3);
    CHECK(customCount == 1);
    bool warnedBroken = false;
    bool warnedMissing = false;
    bool warnedSlot = false;
    for (const std::string& warning : result.warnings) {
        warnedBroken = warnedBroken || warning.find("broken.glsl") != std::string::npos;
        warnedMissing = warnedMissing || warning.find("gone.glsl") != std::string::npos;
        warnedSlot = warnedSlot || (warning.find("this material slot") != std::string::npos && warning.ends_with(", 6"));
    }
    CHECK(warnedBroken && warnedMissing && warnedSlot);
    int overrides = 0;
    for (const SceneNode& node : scene.nodes) {
        if (node.materialOverride >= 0) {
            ++overrides;
            CHECK(scene.materials[static_cast<size_t>(node.materialOverride)].shading == MaterialShading::Glass);
        }
    }
    CHECK(overrides == 2);
    size_t overridden = 0;
    for (const SceneInstance& instance : evaluateScene(scene, -1, 0.0f)) {
        overridden += instance.materialOverride >= 0 ? 1u : 0u;
    }
    CHECK(overridden == 2);
    CHECK(prismModel->scene.materials[0].shading == MaterialShading::Standard);
}

void testBindings() {
    Scene scene;
    scene.meshes.push_back(primitiveMesh(PrimitiveKind::Cube));
    scene.materials.push_back(SceneMaterial{});
    SceneNode node;
    node.meshes = {0};
    node.bindings.push_back({BindSource::Bass, BindTarget::Dispersion, 0.5f});
    node.bindings.push_back({BindSource::Beat, BindTarget::Refraction, 0.8f});
    node.bindings.push_back({BindSource::Kick, BindTarget::ShaderA, 0.25f});
    node.bindings.push_back({BindSource::Level, BindTarget::Fresnel, 100.0f});
    scene.nodes.push_back(node);
    scene.roots = {0};
    SceneAudio audio;
    audio.bass = 1.0f;
    audio.beat = 0.5f;
    audio.kick = 1.0f;
    audio.level = 1.0f;
    audio.materials = true;
    const std::vector<SceneInstance> instances = evaluateScene(scene, -1, 0.0f, &audio);
    CHECK(instances.size() == 1);
    if (instances.size() == 1) {
        CHECK(std::fabs(instances[0].dispersion - 0.5f) < 1e-6f);
        CHECK(std::fabs(instances[0].refraction - 0.4f) < 1e-6f);
        CHECK(std::fabs(instances[0].shaderA - 0.25f) < 1e-6f);
        CHECK(instances[0].fresnel == kSceneMaxShaderMod);
    }
    audio.materials = false;
    const std::vector<SceneInstance> off = evaluateScene(scene, -1, 0.0f, &audio);
    CHECK(off.size() == 1 && off[0].dispersion == 0.0f && off[0].refraction == 0.0f);
    CHECK(bindTargetIsMaterial(BindTarget::Dispersion) && bindTargetIsShaderMaterial(BindTarget::ShaderB));
    CHECK(!bindTargetIsCameraMove(BindTarget::Refraction) && bindTargetIsCameraMove(BindTarget::MoveZ));
    CHECK(!bindTargetIsCamera(BindTarget::Tint));
}

void testPack() {
    ScenePack pack;
    pack.doc.objects.push_back(makeDefaultObject(PrimitiveKind::Cube));
    pack.doc.objects[0].id = "a";
    pack.doc.objects[0].material.shading = MaterialShading::Custom;
    pack.doc.objects[0].material.shader = "rim_glow.glsl";
    const std::string text = exampleMaterialShaderText();
    pack.shaders["rim_glow.glsl"] = std::vector<uint8_t>(text.begin(), text.end());
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK(writeScenePack(pack, bytes, error));
    ScenePack back;
    CHECK(readScenePack(bytes.data(), bytes.size(), back, error));
    CHECK(back.shaders.size() == 1 && back.shaders.count("rim_glow.glsl") == 1);
    ScenePack bad = pack;
    bad.shaders["evil.glsl"] = std::vector<uint8_t>{'v', 'o', 'i', 'd'};
    CHECK(!writeScenePack(bad, bytes, error));
    AssetSource source(AssetFolders{}, std::make_shared<ScenePack>(back));
    const DocAssets assets = source.assets();
    std::string loaded;
    CHECK(assets.loadShader && assets.loadShader("rim_glow.glsl", loaded, error) && loaded == text);
    CHECK(!assets.loadShader("../x.glsl", loaded, error));
    CHECK(docShaderNames(pack.doc).size() == 1);
}

void testBuiltin() {
    bool found = false;
    for (const BuiltinDocInfo& info : builtinDocs()) {
        if (std::string(info.name) == "Glass Prism Mesh") {
            found = true;
            const SceneDoc doc = info.make();
            CHECK(doc.background.transparent);
            CHECK(docUsesMaterials(doc));
        }
    }
    CHECK(found);
    const Scene scene = makeGlassPrismScene();
    int glass = 0;
    for (const SceneMaterial& m : scene.materials) {
        glass += m.shading == MaterialShading::Glass ? 1 : 0;
    }
    CHECK(glass == 2);
    std::string error;
    CHECK(validateScene(scene, error));
}

}

int main() {
    testParse();
    testParseErrors();
    testCompileLog();
    testGlass();
    testDocRoundTrip();
    testPresets();
    testBuild();
    testBindings();
    testPack();
    testBuiltin();
    return testing::finish();
}
