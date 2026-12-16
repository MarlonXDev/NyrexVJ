#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {
namespace streamdeck {

constexpr std::uint16_t kVendor = 0x0FD9;

enum class Family { V2, Mini, Plus };

struct Model {
    std::uint16_t product = 0;
    const char* name = "";
    Family family = Family::V2;
    int keys = 0;
    int columns = 0;
    int rows = 0;
    int keyPixels = 0;
    bool jpeg = true;
    bool flipX = false;
    bool flipY = false;
    int rotation = 0;
    int reportLength = 1024;
    int headerLength = 8;
    int inputLength = 0;
    int inputOffset = 0;
    int dials = 0;
};

const Model* modelFor(std::uint16_t product);
const std::vector<Model>& models();

std::vector<std::vector<std::uint8_t>> keyImageReports(const Model& model, int key, const std::vector<std::uint8_t>& image);
std::vector<std::uint8_t> brightnessReport(const Model& model, int percent);
std::vector<std::uint8_t> resetReport(const Model& model);
std::vector<std::uint8_t> resetStreamReport(const Model& model);

struct InputEvent {
    enum class Kind { Key, DialTurn, DialPress };
    Kind kind = Kind::Key;
    int index = 0;
    bool down = false;
    int delta = 0;
};

struct InputState {
    std::vector<bool> keys;
    std::vector<bool> dials;
};

std::vector<InputEvent> parseInput(const Model& model, const std::uint8_t* report, size_t size, InputState& state);

std::vector<std::uint8_t> nativeKeyImage(const Model& model, const std::vector<std::uint8_t>& rgba, int width, int height);
std::vector<std::uint8_t> transformedKey(const Model& model, const std::vector<std::uint8_t>& rgba);
std::vector<std::uint8_t> encodeBmp(const std::vector<std::uint8_t>& rgb, int width, int height);

}

enum class StreamDeckMode { ClipGrid, Buttons };

struct StreamDeckKey {
    std::string label;
    std::string target;
    float value = 1.0f;
};

struct StreamDeckDial {
    std::string target;
    float step = 0.02f;
    std::string press;
};

constexpr int kStreamDeckMaxKeys = 32;
constexpr int kStreamDeckMaxDials = 4;

struct StreamDeckSettings {
    bool enabled = false;
    std::string serial;
    int brightness = 60;
    StreamDeckMode mode = StreamDeckMode::ClipGrid;
    int firstLayer = 0;
    std::vector<StreamDeckKey> keys;
    std::vector<StreamDeckDial> dials;
};

StreamDeckSettings sanitisedStreamDeck(StreamDeckSettings settings);
const char* streamDeckModeName(StreamDeckMode mode);
StreamDeckMode streamDeckModeFromName(const std::string& name);
bool defaultStreamDeck(const StreamDeckSettings& settings);

struct StreamDeckGridKey {
    int layer = -1;
    int column = -1;
    int pageStep = 0;
    int clearLayer = -1;
};

int streamDeckGridColumns(const streamdeck::Model& model);
StreamDeckGridKey streamDeckGridKey(const streamdeck::Model& model, int key, int firstLayer, int page);

}
