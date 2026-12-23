#include "check.hpp"

#include "scene3d/doc_build.hpp"
#include "scene3d/primitives.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/text_mesh.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace nvj;
using text::OutlineContour;
using text::OutlinePoint;

namespace {

std::filesystem::path fontPath(const char* name) {
    return std::filesystem::path(NVJ_TEST_FONT_DIR) / name;
}

double contourArea(const OutlineContour& contour) {
    double sum = 0.0;
    for (size_t i = 0; i < contour.size(); ++i) {
        const OutlinePoint a = contour[i];
        const OutlinePoint b = contour[(i + 1) % contour.size()];
        sum += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
    }
    return sum * 0.5;
}

double filledArea(const FlatShape& shape, bool& forward) {
    double sum = 0.0;
    for (size_t i = 0; i + 2 < shape.triangles.size(); i += 3) {
        const OutlinePoint a = shape.points[shape.triangles[i]];
        const OutlinePoint b = shape.points[shape.triangles[i + 1]];
        const OutlinePoint c = shape.points[shape.triangles[i + 2]];
        const double area = 0.5 * ((static_cast<double>(b.x) - a.x) * (static_cast<double>(c.y) - a.y) - (static_cast<double>(b.y) - a.y) * (static_cast<double>(c.x) - a.x));
        forward = forward && area > -1e-9;
        sum += area;
    }
    return sum;
}

OutlineContour box(float x0, float y0, float x1, float y1, bool forward) {
    OutlineContour out = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    if (!forward) {
        std::reverse(out.begin(), out.end());
    }
    return out;
}

void testFill() {
    const std::vector<OutlineContour> frame = cleanContours({box(0, 0, 4, 4, true), box(1, 1, 2, 2, false), box(2.5f, 1, 3.5f, 3, false)});
    CHECK(frame.size() == 3);
    bool forward = true;
    CHECK(std::fabs(filledArea(fillContours(frame), forward) - 13.0) < 1e-4 && forward);

    const std::vector<OutlineContour> turned = cleanContours({box(0, 0, 4, 4, false), box(1, 1, 2, 2, true)});
    CHECK(turned.size() == 2 && contourArea(turned[0]) > 0.0 && contourArea(turned[1]) < 0.0);
    forward = true;
    CHECK(std::fabs(filledArea(fillContours(turned), forward) - 15.0) < 1e-4 && forward);

    const std::vector<OutlineContour> island = cleanContours({box(0, 0, 6, 6, true), box(1, 1, 5, 5, false), box(2, 2, 4, 4, true)});
    forward = true;
    CHECK(std::fabs(filledArea(fillContours(island), forward) - 24.0) < 1e-4 && forward);

    const std::vector<OutlineContour> apart = cleanContours({box(0, 0, 2, 2, true), box(3, 0, 4, 1, false)});
    forward = true;
    CHECK(std::fabs(filledArea(fillContours(apart), forward) - 5.0) < 1e-4 && forward);

    OutlineContour noisy = {{0, 0}, {0, 0}, {1, 0}, {2, 0}, {2, 2}, {2, 2}, {0, 2}, {0, 0}};
    CHECK(cleanContours({noisy}).size() == 1 && cleanContours({noisy})[0].size() == 4);
    CHECK(cleanContours({{{0, 0}, {1, 1}}}).empty());
    CHECK(cleanContours({}).empty());
    CHECK(fillContours({}).triangles.empty());

    OutlineContour star;
    for (int i = 0; i < 40; ++i) {
        const float a = static_cast<float>(i) / 40.0f * 6.2831853f;
        const float r = i % 2 == 0 ? 2.0f : 0.9f;
        star.push_back({r * std::cos(a), r * std::sin(a)});
    }
    const std::vector<OutlineContour> pierced = cleanContours({star, box(-0.3f, -0.3f, 0.3f, 0.3f, false)});
    forward = true;
    const double wanted = contourArea(pierced[0]) + contourArea(pierced[1]);
    CHECK(std::fabs(filledArea(fillContours(pierced), forward) - wanted) < 1e-4 && forward);
}

void testLetters() {
    text::FontFace face;
    std::string error;
    CHECK(text::loadFontFile(fontPath("Roboto-Medium.ttf"), face, error));
    if (!face.loaded()) {
        return;
    }
    text::GlyphOutline outline;
    CHECK(face.outline(U'O', 0.002f, outline) && outline.contours.size() == 2 && outline.advance > 0.3f);
    CHECK(face.outline(U' ', 0.002f, outline) && outline.contours.empty() && outline.advance > 0.05f);
    CHECK(!face.outline(U'\u4E2D', 0.002f, outline) && outline.contours.empty());
    CHECK(face.outline(U'B', 0.02f, outline));
    const size_t rough = outline.contours[0].size();
    CHECK(face.outline(U'B', 0.0005f, outline) && outline.contours[0].size() > rough);
    int letters = 0;
    for (const char32_t c : std::u32string(U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789%&@#$?!()[]{}<>+-*/=~^_|;:,.\"'\u00C4\u00D6\u00DC\u00E4\u00F6\u00FC\u00DF\u00E9\u00F1\u00E7\u0416\u0424\u0436\u0444\u03A9\u03B1")) {
        if (!face.outline(c, 0.002f, outline)) {
            continue;
        }
        const std::vector<OutlineContour> contours = cleanContours(outline.contours);
        double wanted = 0.0;
        for (const OutlineContour& contour : contours) {
            wanted += contourArea(contour);
        }
        bool forward = true;
        const FlatShape shape = fillContours(contours);
        const double filled = filledArea(shape, forward);
        CHECK(!contours.empty() && wanted > 0.0);
        CHECK(std::fabs(filled - wanted) < 1e-4 * std::max(wanted, 1.0));
        CHECK(forward);
        ++letters;
    }
    CHECK(letters > 85);
}

void testFontFiles() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "nvj_font_file_test";
    const fs::path file = folder / "font.ttf";
    fs::create_directories(folder);
    fs::copy_file(fontPath("Roboto-Medium.ttf"), file, fs::copy_options::overwrite_existing);
    const auto advance = [](const text::FontFace& face) {
        text::GlyphOutline outline;
        return face.outline(U'R', 0.002f, outline) ? outline.advance : 0.0f;
    };
    text::FontFace first;
    text::FontFace second;
    std::string error;
    CHECK(text::loadFontFile(file, first, error) && text::loadFontFile(file, second, error));
    const float wide = advance(first);
    CHECK(wide > 0.0f && advance(second) == wide);
    first = text::FontFace();
    CHECK(advance(second) == wide);
    fs::copy_file(fontPath("DroidSans.ttf"), file, fs::copy_options::overwrite_existing);
    CHECK(text::loadFontFile(file, first, error) && advance(first) > 0.0f && advance(first) != wide);
    CHECK(advance(second) == wide);
    fs::remove(file);
    text::FontFace gone;
    CHECK(!text::loadFontFile(file, gone, error) && !gone.loaded() && !error.empty());
    fs::remove_all(folder);
}

void checkClosed(const SceneMesh& mesh, bool strict) {
    std::map<std::array<long, 3>, int> places;
    std::vector<int> place(mesh.positions.size());
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        const std::array<long, 3> key{std::lround(mesh.positions[i].x * 40000.0f), std::lround(mesh.positions[i].y * 40000.0f), std::lround(mesh.positions[i].z * 40000.0f)};
        place[i] = places.emplace(key, static_cast<int>(places.size())).first->second;
    }
    std::map<std::pair<int, int>, int> edges;
    double volume = 0.0;
    int wrongSide = 0;
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const uint32_t v[3] = {mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]};
        const Vec3 a = mesh.positions[v[0]];
        const Vec3 b = mesh.positions[v[1]];
        const Vec3 c = mesh.positions[v[2]];
        const Vec3 face = cross(b - a, c - a);
        volume += static_cast<double>(dot(a, cross(b, c))) / 6.0;
        const Vec3 normal = mesh.normals[v[0]] + mesh.normals[v[1]] + mesh.normals[v[2]];
        wrongSide += length(face) > 1e-7f && dot(face, normal) < 0.0f ? 1 : 0;
        for (int k = 0; k < 3; ++k) {
            const int from = place[v[k]];
            const int to = place[v[(k + 1) % 3]];
            if (from != to) {
                ++edges[{from, to}];
                --edges[{to, from}];
            }
        }
    }
    int open = 0;
    for (const auto& [edge, count] : edges) {
        open += count != 0 ? 1 : 0;
    }
    CHECK(volume > 0.0);
    CHECK(wrongSide == 0);
    CHECK(!strict || open == 0);
}

void testBlocks() {
    Text3dBuilder builder;
    Text3dStyle style;
    std::string error;
    CHECK(builder.openFile(style, fontPath("Roboto-Medium.ttf"), error));
    const Text3dMesh one = builder.build(U"B8%");
    CHECK(one.letters == 3 && one.lines == 1 && !one.shortened && !one.missing);
    CHECK(one.mesh.positions.size() == one.mesh.normals.size() && one.mesh.uvs.size() == one.mesh.positions.size() * 2);
    float left = 1e9f;
    float right = -1e9f;
    float front = -1e9f;
    for (const Vec3& p : one.mesh.positions) {
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        front = std::max(front, p.z);
    }
    CHECK(std::fabs(left + right) < 0.12f && std::fabs(front - style.depth * 0.5f) < 1e-4f);
    for (const float uv : one.mesh.uvs) {
        CHECK(uv > -0.2f && uv < 1.2f);
    }
    for (const Vec3& n : one.mesh.normals) {
        CHECK(std::fabs(length(n) - 1.0f) < 1e-3f);
    }
    checkClosed(one.mesh, true);

    Text3dStyle square = style;
    square.bevel = 0.0f;
    CHECK(builder.openFile(square, fontPath("Roboto-Medium.ttf"), error));
    const Text3dMesh plain = builder.build(U"B8%");
    CHECK(plain.mesh.indices.size() < one.mesh.indices.size() / 2);
    checkClosed(plain.mesh, true);
    square.depth = 0.0f;
    CHECK(builder.openFile(square, fontPath("Roboto-Medium.ttf"), error));
    CHECK(builder.build(U"B8%").mesh.indices.size() < plain.mesh.indices.size());

    style.align = TextAlign::Left;
    CHECK(builder.openFile(style, fontPath("Roboto-Medium.ttf"), error));
    const Text3dMesh rows = builder.build(U"Long line\nab\n\nx");
    CHECK(rows.lines == 4 && rows.height > 3.5f && rows.letters == 11);
    left = 1e9f;
    for (const Vec3& p : rows.mesh.positions) {
        left = std::min(left, p.x);
    }
    CHECK(left > -0.1f && left < 0.2f);
    checkClosed(rows.mesh, true);

    CHECK(builder.build(U"").mesh.positions.empty());
    CHECK(builder.build(U"  \n ").mesh.indices.empty());
    const Text3dMesh odd = builder.build(U"a\U0010FFFFb\u0001");
    CHECK(odd.missing && odd.letters == 3);
    const Text3dMesh many = builder.build(std::u32string(5000, U'8'));
    CHECK(many.shortened && many.letters <= kText3dMaxLetters && many.mesh.indices.size() / 3 <= kText3dMaxTriangles);
    const Text3dMesh small = builder.build(std::u32string(60, U'&'), 5000);
    CHECK(small.shortened && small.mesh.indices.size() / 3 <= 5000);
    CHECK(builder.build(std::u32string(200, U'\n')).lines <= kText3dMaxLines);
    CHECK(!Text3dBuilder().build(U"x").letters);
}

void testDocument() {
    SceneDoc doc = makeDefaultDoc();
    DocObject object = makeDefaultObject(PrimitiveKind::Text);
    object.text.text = "Hello \xC3\xA4\n{time}";
    object.text.style.font = "Mono";
    object.text.style.depth = 0.75f;
    object.text.style.bevel = 0.05f;
    object.text.style.align = TextAlign::Right;
    object.text.style.lineSpacing = 1.5f;
    object.text.style.spacing = 0.1f;
    doc.objects.push_back(object);
    CHECK(docRequiredVersion(doc) == kDocStageVersion);
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(docToJson(doc), back, error));
    CHECK(back.objects.size() == 2 && back.objects[1].kind == PrimitiveKind::Text);
    CHECK(back.objects[1].text.text == object.text.text && back.objects[1].text.style == object.text.style);

    doc.objects[1].text.text = std::string(3000, 'a') + "\xC3\xA4";
    doc.objects[1].text.style.depth = std::numeric_limits<float>::infinity();
    doc.objects[1].text.style.bevel = 5.0f;
    doc.objects[1].text.style.font.clear();
    sanitizeDoc(doc);
    CHECK(doc.objects[1].text.text.size() == kText3dMaxBytes && doc.objects[1].text.style.depth == Text3dStyle{}.depth);
    CHECK(doc.objects[1].text.style.bevel == kText3dMaxBevel && doc.objects[1].text.style.font == "Sans");
    doc.objects[1].text.text = std::string(kText3dMaxBytes - 1, 'a') + "\xC3\xA4";
    sanitizeDoc(doc);
    CHECK(doc.objects[1].text.text.size() == kText3dMaxBytes - 1);

    TextAlign align = TextAlign::Center;
    CHECK(textAlignFromKey("right", align) && align == TextAlign::Right && !textAlignFromKey("middle", align));

    SceneDoc shown = makeDefaultDoc();
    object.text = DocText{};
    object.text.text = "{time}";
    shown.objects.push_back(object);
    object.text.text = "still";
    shown.objects.push_back(object);
    object.text.text = "   ";
    shown.objects.push_back(object);
    const GltfResult built = buildSceneFromDoc(shown, DocAssets{});
    CHECK(built.ok);
    if (built.scene.meshes.size() == 3) {
        CHECK(built.scene.texts.size() == 1 && built.scene.texts[0].mesh == 1 && built.scene.texts[0].text == "{time}" && built.scene.texts[0].shown.size() == 5);
        CHECK(!built.warnings.empty());
    }
}

void testPictures() {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    const auto add = [&doc](PrimitiveKind kind, PictureKind picture, const std::string& clip) {
        DocObject object = makeDefaultObject(kind);
        object.material.picture.kind = picture;
        object.material.picture.clip = clip;
        doc.objects.push_back(object);
    };
    add(PrimitiveKind::Cube, PictureKind::Below, "");
    add(PrimitiveKind::Plane, PictureKind::Clip, "Show.mp4");
    add(PrimitiveKind::Sphere, PictureKind::Clip, "Show.mp4");
    doc.objects[1].material.picture.use = PictureUse::Both;
    doc.objects[1].material.picture.fit = PictureFit::Whole;
    doc.objects[1].material.picture.light = 2.5f;
    doc.objects[1].material.picture.mirror = true;
    CHECK(docRequiredVersion(doc) == kDocStageVersion);
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(docToJson(doc), back, error));
    const DocPicture& picture = back.objects[1].material.picture;
    CHECK(picture.kind == PictureKind::Clip && picture.clip == "Show.mp4" && picture.use == PictureUse::Both && picture.fit == PictureFit::Whole && picture.light == 2.5f && picture.mirror && !picture.upsideDown);
    CHECK(!nlohmann::json::parse(docToJson(makeDefaultDoc()))["objects"][0]["material"].contains("picture"));

    const GltfResult built = buildSceneFromDoc(doc, DocAssets{});
    CHECK(built.ok && built.scene.pictures.size() == 2);
    CHECK(built.scene.materials[0].picture.source == 0 && built.scene.materials[1].picture.source == 1 && built.scene.materials[2].picture.source == 1);
    CHECK(built.scene.materials[1].picture.flip == (kPictureUpsideDown | kPictureMirrored));

    for (int i = 0; i < 4; ++i) {
        add(PrimitiveKind::Cube, PictureKind::Clip, "Clip " + std::to_string(i));
    }
    const GltfResult full = buildSceneFromDoc(doc, DocAssets{});
    CHECK(full.ok && full.scene.pictures.size() == kSceneMaxPictures && !full.warnings.empty());

    for (int i = 0; i < kPrimitiveKindCount; ++i) {
        const PrimitiveKind kind = static_cast<PrimitiveKind>(i);
        SceneMesh mesh = primitiveMesh(kind);
        const size_t before = mesh.uvs.size();
        fitPictureUvs(mesh, kind);
        CHECK(mesh.uvs.size() == before || mesh.uvs.size() == mesh.positions.size() * 2);
        for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
            const float a = mesh.uvs[mesh.indices[t] * 2];
            const float b = mesh.uvs[mesh.indices[t + 1] * 2];
            const float c = mesh.uvs[mesh.indices[t + 2] * 2];
            const float span = std::max({a, b, c}) - std::min({a, b, c});
            CHECK(kind == PrimitiveKind::Cube || kind == PrimitiveKind::Plane || kind == PrimitiveKind::Pyramid || kind == PrimitiveKind::Prism || span < 0.51f);
        }
    }
    for (const PrimitiveKind kind : {PrimitiveKind::Sphere, PrimitiveKind::Icosphere, PrimitiveKind::Cylinder, PrimitiveKind::Cone, PrimitiveKind::Torus, PrimitiveKind::Capsule, PrimitiveKind::Ring, PrimitiveKind::Tube, PrimitiveKind::Cube}) {
        SceneMesh mesh = primitiveMesh(kind);
        fitPictureUvs(mesh, kind);
        const int flip = pictureOn(kind).flip;
        size_t seen = 0;
        size_t wrong = 0;
        for (size_t i = 0; i < mesh.positions.size(); ++i) {
            const Vec3 p = mesh.positions[i];
            if (mesh.normals[i].z < 0.7f || p.z <= 0.0f) {
                continue;
            }
            const float u = (flip & kPictureMirrored) != 0 ? 1.0f - mesh.uvs[i * 2] : mesh.uvs[i * 2];
            const float v = (flip & kPictureUpsideDown) != 0 ? 1.0f - mesh.uvs[i * 2 + 1] : mesh.uvs[i * 2 + 1];
            const float across = (flip & kPictureWrapsAcross) != 0 ? u - std::floor(u) : u;
            const float up = (flip & kPictureWrapsUp) != 0 ? v - std::floor(v) : v;
            ++seen;
            wrong += std::fabs(p.x) > 0.02f && (across > 0.5f) != (p.x > 0.0f) ? 1 : 0;
            wrong += std::fabs(p.y) > 0.02f && (up > 0.5f) != (p.y > 0.0f) ? 1 : 0;
        }
        CHECK(seen > 2);
        CHECK(wrong == 0);
    }
    SceneMesh bare = primitiveMesh(PrimitiveKind::Cube);
    bare.uvs.clear();
    fitPictureUvs(bare, PrimitiveKind::Model);
    CHECK(bare.uvs.size() == bare.positions.size() * 2);
    for (const float uv : bare.uvs) {
        CHECK(uv >= 0.0f && uv <= 1.0f);
    }
}

}

int main() {
    testFill();
    testLetters();
    testFontFiles();
    testBlocks();
    testDocument();
    testPictures();
    return testing::finish();
}
