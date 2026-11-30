#pragma once

#include "core/display_path.hpp"

struct GLFWwindow;

namespace nvj {

DisplayPath readDisplayPath();

struct DisplayDepthRequest {
    bool windowCreated = false;
    DisplayPath path;
};

DisplayDepthRequest requestDisplayDepth(GLFWwindow* share, int bitsPerChannel);

}
