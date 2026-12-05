#include "render/window_icon.hpp"

#include "scene3d/image_decode.hpp"

#include <GLFW/glfw3.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

extern const unsigned char nvjWindowIcon16[];
extern const unsigned long long nvjWindowIcon16Size;
extern const unsigned char nvjWindowIcon24[];
extern const unsigned long long nvjWindowIcon24Size;
extern const unsigned char nvjWindowIcon32[];
extern const unsigned long long nvjWindowIcon32Size;
extern const unsigned char nvjWindowIcon48[];
extern const unsigned long long nvjWindowIcon48Size;
extern const unsigned char nvjWindowIcon64[];
extern const unsigned long long nvjWindowIcon64Size;
extern const unsigned char nvjWindowIcon128[];
extern const unsigned long long nvjWindowIcon128Size;
extern const unsigned char nvjWindowIcon256[];
extern const unsigned long long nvjWindowIcon256Size;

namespace nvj {

namespace {

struct IconSource {
    const unsigned char* data;
    unsigned long long size;
};

const IconSource kIcons[] = {
    {nvjWindowIcon16, nvjWindowIcon16Size},
    {nvjWindowIcon24, nvjWindowIcon24Size},
    {nvjWindowIcon32, nvjWindowIcon32Size},
    {nvjWindowIcon48, nvjWindowIcon48Size},
    {nvjWindowIcon64, nvjWindowIcon64Size},
    {nvjWindowIcon128, nvjWindowIcon128Size},
    {nvjWindowIcon256, nvjWindowIcon256Size},
};

const std::vector<SceneImage>& decodedIcons() {
    static const std::vector<SceneImage> icons = [] {
        std::vector<SceneImage> out;
        for (const IconSource& source : kIcons) {
            SceneImage image;
            std::string error;
            if (decodeSceneImage(source.data, static_cast<size_t>(source.size), 512, 4u * 1024u * 1024u, image, error)) {
                out.push_back(std::move(image));
            }
        }
        return out;
    }();
    return icons;
}

}

void applyWindowIcon(GLFWwindow* window) {
    if (window == nullptr) {
        return;
    }
    const std::vector<SceneImage>& icons = decodedIcons();
    if (icons.empty()) {
        return;
    }
    std::vector<GLFWimage> images;
    images.reserve(icons.size());
    for (const SceneImage& icon : icons) {
        GLFWimage image;
        image.width = icon.width;
        image.height = icon.height;
        image.pixels = const_cast<unsigned char*>(icon.rgba.data());
        images.push_back(image);
    }
    glfwSetWindowIcon(window, static_cast<int>(images.size()), images.data());
}

}
