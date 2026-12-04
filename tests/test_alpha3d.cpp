#include "check.hpp"

#include "scene3d/doc_build.hpp"
#include "scene3d/gltf.hpp"
#include "scene3d/primitives.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_model.hpp"
#include "scene3d/scene_pack.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace nvj;
using json = nlohmann::json;
namespace fs = std::filesystem;

bool near(float a, float b, float eps = 0.0001f) {
    return std::fabs(a - b) < eps;
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

DocAssets noAssets() {
    DocAssets assets;
    assets.loadModel = [](const std::string&, const GltfLimits&) -> std::shared_ptr<const GltfResult> { return nullptr; };
    assets.loadImage = [](const std::string&, std::string& error) -> std::shared_ptr<const SceneImage> {
        error = "not here";
        return nullptr;
    };
    return assets;
}

SceneDoc twoObjectDoc() {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject ball = makeDefaultObject(PrimitiveKind::Sphere);
    ball.name = "Ball";
    ball.material.color = {0.9f, 0.2f, 0.1f};
    DocObject wall = makeDefaultObject(PrimitiveKind::Plane);
    wall.name = "Wall";
    wall.position = {0.0f, 0.0f, -0.5f};
    doc.objects.push_back(ball);
    doc.objects.push_back(wall);
    return doc;
}

void testOldContentIsUnchanged() {
    const SceneDoc fresh = makeDefaultDoc();
    const std::string text = docToJson(fresh);
    CHECK(text.find("\"background\"") == std::string::npos);
    CHECK(text.find("\"opacity\"") == std::string::npos);
    CHECK(docRequiredVersion(fresh) == 1);
    CHECK(!docUsesTransparency(fresh));
    CHECK(fresh.background.color[0] == 0.0f && fresh.background.color[1] == 0.0f && fresh.background.color[2] == 0.0f);
    CHECK(!fresh.background.transparent && fresh.background.opacity == 1.0f);

    const fs::path fixture = fs::path(NYREXVJ_TEST_DATA) / "compat" / "scene_doc_v0.109.0.json";
    std::string old = readText(fixture);
    while (!old.empty() && old.back() == '\n') {
        old.pop_back();
    }
    CHECK(!old.empty());
    SceneDoc doc;
    std::string error;
    CHECK(docFromJson(old, doc, error));
    CHECK(!docUsesTransparency(doc));
    CHECK(docRequiredVersion(doc) == 1);
    CHECK(docToJson(doc) == old);
    CHECK(doc.objects.size() == 2 && doc.objects[0].material.opacity == 1.0f && doc.objects[1].material.opacity == 1.0f);

    const GltfResult built = buildSceneFromDoc(doc, noAssets());
    CHECK(built.ok);
    CHECK(built.scene.background.isDefault());
    CHECK(built.scene.materials.size() == 2);
    for (const SceneMaterial& material : built.scene.materials) {
        CHECK(material.alphaMode == AlphaMode::Opaque && material.baseColor[3] == 1.0f);
    }
    CHECK(sceneStats(built.scene).blendMaterials == 0);
}

void testRoundTripAndBuild() {
    SceneDoc doc = twoObjectDoc();
    doc.background.transparent = true;
    doc.background.color = {0.25f, 0.5f, 0.75f};
    doc.background.opacity = 0.6f;
    doc.objects[0].material.opacity = 0.4f;
    CHECK(docUsesTransparency(doc));
    CHECK(docRequiredVersion(doc) == 1);

    const std::string text = docToJson(doc);
    CHECK(text.find("\"background\"") != std::string::npos);
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(text, back, error));
    CHECK(back.background.transparent);
    CHECK(near(back.background.color[0], 0.25f) && near(back.background.color[1], 0.5f) && near(back.background.color[2], 0.75f));
    CHECK(near(back.background.opacity, 0.6f));
    CHECK(near(back.objects[0].material.opacity, 0.4f) && back.objects[1].material.opacity == 1.0f);
    CHECK(docToJson(back) == text);

    const GltfResult built = buildSceneFromDoc(back, noAssets());
    CHECK(built.ok);
    CHECK(built.scene.background.transparent && near(built.scene.background.opacity, 0.6f));
    CHECK(near(built.scene.background.color[2], 0.75f));
    CHECK(built.scene.materials.size() == 2);
    CHECK(built.scene.materials[0].alphaMode == AlphaMode::Blend && near(built.scene.materials[0].baseColor[3], 0.4f));
    CHECK(built.scene.materials[1].alphaMode == AlphaMode::Opaque && built.scene.materials[1].baseColor[3] == 1.0f);
    CHECK(sceneStats(built.scene).blendMaterials == 1);

    SceneDoc onlyColor = twoObjectDoc();
    onlyColor.background.color = {0.1f, 0.1f, 0.3f};
    CHECK(!docUsesTransparency(onlyColor));
    const std::string colorText = docToJson(onlyColor);
    CHECK(colorText.find("\"background\"") != std::string::npos);
    SceneDoc colorBack;
    CHECK(docFromJson(colorText, colorBack, error));
    CHECK(!colorBack.background.transparent && near(colorBack.background.color[2], 0.3f) && colorBack.background.opacity == 1.0f);
    CHECK(buildSceneFromDoc(colorBack, noAssets()).scene.background.color[2] > 0.29f);

    SceneDoc zero = twoObjectDoc();
    zero.objects[1].material.opacity = 0.0f;
    SceneDoc zeroBack;
    CHECK(docFromJson(docToJson(zero), zeroBack, error));
    CHECK(zeroBack.objects[1].material.opacity == 0.0f);
}

void testOlderProgramIgnoresTheFields() {
    SceneDoc doc = twoObjectDoc();
    doc.background.transparent = true;
    doc.background.color = {0.4f, 0.4f, 0.4f};
    doc.background.opacity = 0.5f;
    doc.objects[0].material.opacity = 0.3f;
    json root = json::parse(docToJson(doc));
    CHECK(root.contains("background"));
    CHECK(root["version"].get<int>() == docRequiredVersion(twoObjectDoc()));
    root.erase("background");
    for (json& object : root["objects"]) {
        object["material"].erase("opacity");
    }
    SceneDoc stripped;
    std::string error;
    CHECK(docFromJson(root.dump(2), stripped, error));
    CHECK(!docUsesTransparency(stripped));
    CHECK(docToJson(stripped) == docToJson(twoObjectDoc()));

    json future = json::parse(docToJson(doc));
    future["background"]["somethingNew"] = {{"a", 1}};
    future["background"]["mode"] = "gradient";
    future["objects"][0]["material"]["opacityMode"] = "dither";
    SceneDoc kept;
    CHECK(docFromJson(future.dump(), kept, error));
    CHECK(kept.background.transparent && near(kept.background.opacity, 0.5f) && near(kept.objects[0].material.opacity, 0.3f));
}

void testDamagedFields() {
    json base = json::parse(docToJson(twoObjectDoc()));
    std::string error;
    const auto read = [&](const json& root, SceneDoc& doc) { return docFromJson(root.dump(), doc, error); };

    json wrong = base;
    wrong["background"] = 5;
    SceneDoc doc;
    CHECK(read(wrong, doc) && !doc.background.transparent && doc.background.opacity == 1.0f);

    wrong = base;
    wrong["background"] = {{"transparent", "yes"}, {"color", {1, 2}}, {"opacity", "high"}};
    CHECK(read(wrong, doc) && !doc.background.transparent && doc.background.color[0] == 0.0f && doc.background.opacity == 1.0f);

    wrong = base;
    wrong["background"] = {{"transparent", true}, {"color", {2.0, -1.0, 0.5}}, {"opacity", 7.0}};
    CHECK(read(wrong, doc) && doc.background.transparent);
    CHECK(doc.background.color[0] == 1.0f && doc.background.color[1] == 0.0f && near(doc.background.color[2], 0.5f) && doc.background.opacity == 1.0f);

    wrong["background"]["opacity"] = -3.0;
    CHECK(read(wrong, doc) && doc.background.opacity == 0.0f);

    wrong = base;
    wrong["objects"][0]["material"]["opacity"] = 9.0;
    wrong["objects"][1]["material"]["opacity"] = "x";
    CHECK(read(wrong, doc) && doc.objects[0].material.opacity == 1.0f && doc.objects[1].material.opacity == 1.0f);

    SceneDoc direct = twoObjectDoc();
    direct.background.opacity = std::numeric_limits<float>::quiet_NaN();
    direct.background.color = {std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    direct.objects[0].material.opacity = std::numeric_limits<float>::quiet_NaN();
    sanitizeDoc(direct);
    CHECK(direct.background.opacity == 1.0f);
    CHECK(direct.background.color[0] == 0.0f && direct.background.color[1] == 0.0f && direct.background.color[2] == 0.0f);
    CHECK(direct.objects[0].material.opacity == 1.0f);
}

fs::path scratch(const char* name) {
    const fs::path root = fs::temp_directory_path() / (std::string("nyrexvj_alpha3d_") + name);
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    return root;
}

void testPackRoundTrip() {
    const fs::path root = scratch("pack");
    ScenePack pack;
    pack.doc = twoObjectDoc();
    pack.doc.background.transparent = true;
    pack.doc.background.opacity = 0.75f;
    pack.doc.objects[1].material.opacity = 0.5f;
    std::string error;
    const fs::path file = root / "alpha.nyxclip";
    CHECK(writeScenePackFile(file, pack, error));
    ScenePack back;
    CHECK(readScenePackFile(file, back, error));
    CHECK(back.doc.background.transparent && near(back.doc.background.opacity, 0.75f));
    CHECK(near(back.doc.objects[1].material.opacity, 0.5f));
    CHECK(docToJson(back.doc) == docToJson(pack.doc));

    AssetSource source({root / "none", root / "none"}, std::make_shared<ScenePack>(back));
    const GltfResult built = buildSceneFromDoc(back.doc, source.assets());
    CHECK(built.ok && built.scene.background.transparent);

    const fs::path demo = fs::path(NYREXVJ_SOURCE_DIR) / "docs" / "examples" / "shared-3d-world" / "World Demo Cube.nyxclip";
    ScenePack older;
    CHECK(readScenePackFile(demo, older, error));
    CHECK(!docUsesTransparency(older.doc));
    CHECK(docToJson(older.doc).find("\"background\"") == std::string::npos);
    AssetSource olderSource({root / "none", root / "none"}, std::make_shared<ScenePack>(older));
    const GltfResult olderBuilt = buildSceneFromDoc(older.doc, olderSource.assets());
    CHECK(olderBuilt.ok && olderBuilt.scene.background.isDefault());
}

SceneImage patternImage(int width, int height) {
    SceneImage image;
    image.width = width;
    image.height = height;
    image.rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t* p = &image.rgba[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4];
            p[0] = static_cast<uint8_t>(40 + x * 50);
            p[1] = static_cast<uint8_t>(200 - y * 40);
            p[2] = static_cast<uint8_t>(90 + (x + y) * 20);
            p[3] = static_cast<uint8_t>(x == 0 ? 0 : (y == 0 ? 128 : 255));
        }
    }
    return image;
}

Scene materialScene() {
    Scene scene;
    scene.name = "materials";
    scene.shading = Shading::Pbr;
    scene.images.push_back(patternImage(4, 3));
    const auto add = [&](SceneMaterial material, float x) {
        SceneMesh mesh = primitiveMesh(PrimitiveKind::Plane);
        scene.materials.push_back(material);
        mesh.material = static_cast<int>(scene.materials.size()) - 1;
        SceneNode node;
        node.name = "n" + std::to_string(scene.nodes.size());
        node.translation = {x, 0.0f, 0.0f};
        node.meshes = {static_cast<int>(scene.meshes.size())};
        scene.meshes.push_back(std::move(mesh));
        scene.roots.push_back(static_cast<int>(scene.nodes.size()));
        scene.nodes.push_back(std::move(node));
    };
    SceneMaterial opaque;
    add(opaque, 0.0f);
    SceneMaterial mask;
    mask.alphaMode = AlphaMode::Mask;
    mask.alphaCutoff = 0.3f;
    mask.baseColor = {0.9f, 0.8f, 0.7f, 0.8f};
    mask.baseTexture = 0;
    add(mask, 1.0f);
    SceneMaterial blend;
    blend.alphaMode = AlphaMode::Blend;
    blend.baseColor = {0.2f, 0.4f, 0.6f, 0.4f};
    blend.doubleSided = true;
    add(blend, 2.0f);
    return scene;
}

void testGltfMaterialAlphaRoundTrip() {
    const Scene scene = materialScene();
    const std::vector<uint8_t> glb = writeGlb(scene);
    const GltfResult again = loadGltfMemory(glb.data(), glb.size(), fs::path());
    CHECK(again.ok);
    if (!again.ok || again.scene.materials.size() != 3) {
        return;
    }
    const SceneMaterial& opaque = again.scene.materials[0];
    const SceneMaterial& mask = again.scene.materials[1];
    const SceneMaterial& blend = again.scene.materials[2];
    CHECK(opaque.alphaMode == AlphaMode::Opaque && !opaque.doubleSided && near(opaque.baseColor[3], 1.0f));
    CHECK(mask.alphaMode == AlphaMode::Mask && near(mask.alphaCutoff, 0.3f) && near(mask.baseColor[3], 0.8f));
    CHECK(blend.alphaMode == AlphaMode::Blend && blend.doubleSided && near(blend.baseColor[3], 0.4f));
    CHECK(near(blend.baseColor[0], 0.2f) && near(blend.baseColor[1], 0.4f) && near(blend.baseColor[2], 0.6f));
}

void testPremultipliedTextures() {
    const std::vector<uint8_t> source = {200, 100, 50, 128, 255, 255, 255, 255, 90, 90, 90, 0, 10, 20, 30, 1};
    const std::vector<uint8_t> product = premultiplyRgba(source);
    CHECK(product.size() == source.size());
    CHECK(product[0] == 100 && product[1] == 50 && product[2] == 25 && product[3] == 128);
    CHECK(product[4] == 255 && product[5] == 255 && product[6] == 255 && product[7] == 255);
    CHECK(product[8] == 0 && product[9] == 0 && product[10] == 0 && product[11] == 0);
    CHECK(product[12] == 0 && product[13] == 0 && product[14] == 0 && product[15] == 1);
    for (size_t i = 0; i < source.size(); i += 4) {
        CHECK(product[i] <= source[i + 3] && product[i + 1] <= source[i + 3] && product[i + 2] <= source[i + 3]);
    }

    SceneImage opaqueImage = patternImage(2, 2);
    for (size_t i = 3; i < opaqueImage.rgba.size(); i += 4) {
        opaqueImage.rgba[i] = 255;
    }
    CHECK(!imageHasPartialAlpha(opaqueImage));
    CHECK(imageHasPartialAlpha(patternImage(4, 3)));
    SceneImage empty;
    CHECK(!imageHasPartialAlpha(empty));
    SceneImage truncated = patternImage(4, 3);
    truncated.rgba.resize(10);
    CHECK(!imageHasPartialAlpha(truncated));

    Scene scene = materialScene();
    scene.images.push_back(patternImage(2, 2));
    scene.images.push_back(patternImage(2, 2));
    scene.images.push_back(opaqueImage);
    CHECK(premultipliedImages(scene) == std::vector<bool>({true, false, false, false}));

    scene.materials[1].emissiveTexture = 0;
    CHECK(premultipliedImages(scene) == std::vector<bool>({false, false, false, false}));
    scene.materials[1].emissiveTexture = -1;

    scene.materials[0].baseTexture = 0;
    CHECK(premultipliedImages(scene)[0] == false);
    scene.materials[0].baseTexture = -1;

    scene.materials[2].baseTexture = 1;
    scene.materials[2].alphaMode = AlphaMode::Blend;
    SceneMaterial third;
    third.alphaMode = AlphaMode::Mask;
    third.baseTexture = 3;
    scene.materials.push_back(third);
    const std::vector<bool> result = premultipliedImages(scene);
    CHECK(result[0] == true && result[1] == true && result[2] == false && result[3] == false);

    scene.materials[2].baseTexture = 99;
    scene.materials[1].baseTexture = -5;
    const std::vector<bool> bad = premultipliedImages(scene);
    CHECK(bad.size() == 4 && !bad[0]);
}

}

int main() {
    testOldContentIsUnchanged();
    testRoundTripAndBuild();
    testOlderProgramIgnoresTheFields();
    testDamagedFields();
    testPackRoundTrip();
    testGltfMaterialAlphaRoundTrip();
    testPremultipliedTextures();
    return testing::finish();
}
