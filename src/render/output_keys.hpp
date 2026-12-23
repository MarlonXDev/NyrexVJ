#pragma once

struct GLFWwindow;

namespace nvj {

using OutputKeyReceiver = void (*)(int key, int scancode, bool down, int mods);

void setOutputKeyReceiver(OutputKeyReceiver receiver);
void outputKeyEvent(GLFWwindow* window, int key, int scancode, int action, int mods);
void releaseOutputKeys(GLFWwindow* window);

}
