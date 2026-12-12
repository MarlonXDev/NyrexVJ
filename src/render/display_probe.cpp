#include "render/display_probe.hpp"

#include "render/color_gpu.hpp"
#include "render/gpu_health.hpp"

#include <glad/gl.h>

#include <GLFW/glfw3.h>

namespace nvj {

namespace {

bool listed(const char* name) {
    return glfwExtensionSupported(name) == GLFW_TRUE;
}

bool anyListed(std::initializer_list<const char*> names) {
    for (const char* name : names) {
        if (listed(name)) {
            return true;
        }
    }
    return false;
}

}

DisplayPath readDisplayPath() {
    DisplayPath path;
    if (glfwGetCurrentContext() == nullptr) {
        return path;
    }
    path.contextKnown = true;
    const GLubyte* renderer = glGetString(GL_RENDERER);
    if (renderer != nullptr) {
        path.renderer = reinterpret_cast<const char*>(renderer);
    }
    const FramebufferDepth depth = measureDefaultFramebuffer();
    path.depthMeasured = depth.ok;
    path.red = depth.red;
    path.green = depth.green;
    path.blue = depth.blue;
    path.alpha = depth.alpha;
    path.floating = depth.floating;
    path.pixelFormatExtension = anyListed({"WGL_ARB_pixel_format", "GLX_ARB_fbconfig_float", "GLX_SGIX_fbconfig", "EGL_KHR_config_attribs"});
    path.floatFormatExtension = anyListed({"WGL_ARB_pixel_format_float", "GLX_ARB_fbconfig_float", "GL_ARB_color_buffer_float"});
    path.srgbFramebufferExtension = anyListed({"WGL_ARB_framebuffer_sRGB", "WGL_EXT_framebuffer_sRGB", "GLX_ARB_framebuffer_sRGB", "GLX_EXT_framebuffer_sRGB", "GL_ARB_framebuffer_sRGB", "GL_EXT_framebuffer_sRGB"});
    path.colorspaceExtension = anyListed({"WGL_EXT_colorspace", "GLX_EXT_colorspace", "EGL_KHR_gl_colorspace"});
    return path;
}

DisplayDepthRequest requestDisplayDepth(GLFWwindow* share, int bitsPerChannel) {
    DisplayDepthRequest result;
    GLFWwindow* previous = glfwGetCurrentContext();
    glfwDefaultWindowHints();
    applySharedContextHints();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_RED_BITS, bitsPerChannel);
    glfwWindowHint(GLFW_GREEN_BITS, bitsPerChannel);
    glfwWindowHint(GLFW_BLUE_BITS, bitsPerChannel);
    glfwWindowHint(GLFW_ALPHA_BITS, bitsPerChannel >= 10 ? 2 : 8);
    GLFWwindow* window = glfwCreateWindow(64, 64, "NyrexVJ depth request", nullptr, share);
    glfwDefaultWindowHints();
    applySharedContextHints();
    if (window == nullptr) {
        return result;
    }
    result.windowCreated = true;
    glfwMakeContextCurrent(window);
    result.path = readDisplayPath();
    glfwMakeContextCurrent(previous);
    glfwDestroyWindow(window);
    return result;
}

}
