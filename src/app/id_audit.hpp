#pragma once

#include <string>
#include <vector>

struct ImGuiContext;

namespace nvj::idaudit {

struct Duplicate {
    std::string window;
    unsigned int id = 0;
    std::string first;
    std::string second;
    int extraItems = 0;
    int frames = 0;
    long long firstFrame = 0;
    int firstX = 0;
    int firstY = 0;
    int secondX = 0;
    int secondY = 0;
};

struct Place {
    std::string window;
    float x = 0.0f;
    float y = 0.0f;
};

bool compiledIn();
void attach(ImGuiContext* context, bool on);
void setActive(bool on);
bool active();
using LabelObserver = void (*)(const char* label);
void observeLabels(LabelObserver observer);
void reset();
const std::vector<Duplicate>& duplicates();
unsigned long long itemsSeen();
unsigned long long framesSeen();
std::vector<Place> placesOf(const std::string& label, const std::string& window = std::string());
std::vector<std::string> labelsPast(unsigned int window, float right);
std::string describe(const Duplicate& duplicate);
std::string summary(size_t limit);

}
