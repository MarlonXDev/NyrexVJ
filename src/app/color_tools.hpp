#pragma once

#include <imgui.h>

#include <string>
#include <vector>

namespace nvj::colortools {

void setPaletteStorage(std::vector<std::string>* storage);
void setPaletteSetStorage(std::vector<std::string>* storage);
bool edit3(const char* label, float* rgb, ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoInputs);
bool edit4(const char* label, float* rgba, ImGuiColorEditFlags flags = 0);
void drawOverlay();
void afterRender(int framebufferWidth, int framebufferHeight);
bool picking();
void cancelPick();

bool parseHex(const std::string& hex, float* rgb);
std::string toHex(const float* rgb);

struct Preset {
    const char* name;
    std::vector<std::string> colors;
};
const std::vector<Preset>& presets();

}
