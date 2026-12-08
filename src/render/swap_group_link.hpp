#pragma once

#include "core/swap_group.hpp"

#include <string>

struct GLFWwindow;

namespace nvj {

class SwapGroupLink {
public:
    bool join(GLFWwindow* window, bool barrier, SwapGroupStatus& status);
    void leave(GLFWwindow* window);
    bool readCounter(GLFWwindow* window, unsigned long long& count);
    bool joined() const { return joined_; }

private:
    bool load(std::string& reason);
    bool loadFunctions(std::string& reason);

    std::string loadReason_;

    bool loaded_ = false;
    bool joined_ = false;
    bool bound_ = false;
};

}
