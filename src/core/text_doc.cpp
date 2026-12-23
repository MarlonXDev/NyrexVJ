#include "core/text_doc.hpp"

#include "core/generator_files.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <system_error>

namespace nvj::text {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

float number(const json& node, const char* key, float fallback, float low, float high) {
    auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(static_cast<float>(value), low, high);
}

json colorToJson(const TextColor& color) {
    return json::array({color[0], color[1], color[2]});
}

TextColor colorValue(const json& node, const char* key, const TextColor& fallback) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_array() || it->size() != fallback.size()) {
        return fallback;
    }
    TextColor color = fallback;
    for (size_t i = 0; i < color.size(); ++i) {
        const double part = (*it)[i].is_number() ? (*it)[i].get<double>() : static_cast<double>(fallback[i]);
        color[i] = std::isfinite(part) ? std::clamp(static_cast<float>(part), 0.0f, 1.0f) : fallback[i];
    }
    return color;
}

std::string stringValue(const json& node, const char* key) {
    auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return std::string();
    }
    return it->get<std::string>();
}

}

const char* colorModeName(ColorMode mode) {
    switch (mode) {
        case ColorMode::White: return "white";
        case ColorMode::Rainbow: return "rainbow";
        case ColorMode::Own: return "own";
        case ColorMode::Gradient: return "gradient";
        case ColorMode::Layer: break;
    }
    return "layer";
}

ColorMode colorModeFromName(const std::string& name) {
    for (int i = 0; i < kColorModeCount; ++i) {
        if (name == colorModeName(static_cast<ColorMode>(i))) {
            return static_cast<ColorMode>(i);
        }
    }
    return ColorMode::Layer;
}

const char* hAlignName(HAlign align) {
    switch (align) {
        case HAlign::Left: return "left";
        case HAlign::Right: return "right";
        case HAlign::Center: break;
    }
    return "center";
}

HAlign hAlignFromName(const std::string& name) {
    if (name == "left") {
        return HAlign::Left;
    }
    if (name == "right") {
        return HAlign::Right;
    }
    return HAlign::Center;
}

const char* vAlignName(VAlign align) {
    switch (align) {
        case VAlign::Top: return "top";
        case VAlign::Bottom: return "bottom";
        case VAlign::Middle: break;
    }
    return "middle";
}

VAlign vAlignFromName(const std::string& name) {
    if (name == "top") {
        return VAlign::Top;
    }
    if (name == "bottom") {
        return VAlign::Bottom;
    }
    return VAlign::Middle;
}

void clampDoc(TextDoc& doc) {
    const DecodeResult decoded = decodeUtf8(doc.text);
    doc.text = encodeUtf8(decoded.text);
    utf::clamp(doc.font, 120);
    doc.size = std::clamp(doc.size, 0.02f, 0.9f);
    doc.lineSpacing = std::clamp(doc.lineSpacing, 0.5f, 3.0f);
    doc.tracking = std::clamp(doc.tracking, -0.5f, 2.0f);
    doc.wrap = std::clamp(doc.wrap, 0.0f, 1.0f);
    doc.posX = std::clamp(doc.posX, -1.0f, 1.0f);
    doc.posY = std::clamp(doc.posY, -1.0f, 1.0f);
    doc.shadow = std::clamp(doc.shadow, 0.0f, 1.0f);
    doc.animSpeed = std::clamp(doc.animSpeed, 0.1f, 4.0f);
    doc.animAmount = std::clamp(doc.animAmount, 0.0f, 1.0f);
    doc.animUnit = static_cast<AnimUnit>(std::clamp(static_cast<int>(doc.animUnit), 0, kAnimUnitCount - 1));
    doc.animOrder = static_cast<AnimOrder>(std::clamp(static_cast<int>(doc.animOrder), 0, kAnimOrderCount - 1));
    doc.animDelay = std::isfinite(doc.animDelay) ? std::clamp(doc.animDelay, 0.0f, 2.0f) : 0.0f;
    for (TextColor* color : {&doc.colorA, &doc.colorB, &doc.outlineColor, &doc.glowColor}) {
        for (float& part : *color) {
            part = std::isfinite(part) ? std::clamp(part, 0.0f, 1.0f) : 1.0f;
        }
    }
    doc.gradientAngle = std::isfinite(doc.gradientAngle) ? std::clamp(doc.gradientAngle, 0.0f, 360.0f) : 90.0f;
    doc.outline = std::isfinite(doc.outline) ? std::clamp(doc.outline, 0.0f, 1.0f) : 0.0f;
    doc.glow = std::isfinite(doc.glow) ? std::clamp(doc.glow, 0.0f, 1.0f) : 0.0f;
    doc.rotation = std::isfinite(doc.rotation) ? std::clamp(doc.rotation, -180.0f, 180.0f) : 0.0f;
}

std::string textDocToJson(const TextDoc& source) {
    TextDoc doc = source;
    clampDoc(doc);
    json node;
    node["format"] = kTextFormat;
    node["version"] = kTextVersion;
    node["text"] = doc.text;
    node["font"] = doc.font;
    node["size"] = doc.size;
    node["align"] = hAlignName(doc.hAlign);
    node["vertical"] = vAlignName(doc.vAlign);
    node["lineSpacing"] = doc.lineSpacing;
    node["tracking"] = doc.tracking;
    node["wrap"] = doc.wrap;
    node["x"] = doc.posX;
    node["y"] = doc.posY;
    node["shadow"] = doc.shadow;
    node["kerning"] = doc.kerning;
    node["color"] = colorModeName(doc.color);
    if (doc.color == ColorMode::Own || doc.color == ColorMode::Gradient) {
        node["colorA"] = colorToJson(doc.colorA);
    }
    if (doc.color == ColorMode::Gradient) {
        node["colorB"] = colorToJson(doc.colorB);
        node["gradientAngle"] = doc.gradientAngle;
    }
    if (doc.outline > 0.0f) {
        node["outline"] = doc.outline;
        node["outlineColor"] = colorToJson(doc.outlineColor);
    }
    if (doc.glow > 0.0f) {
        node["glow"] = doc.glow;
        node["glowColor"] = colorToJson(doc.glowColor);
    }
    node["animation"] = animationName(doc.animation);
    node["animationSpeed"] = doc.animSpeed;
    node["animationAmount"] = doc.animAmount;
    static const char* const units[kAnimUnitCount] = {"character", "word", "line", "all"};
    static const char* const orders[kAnimOrderCount] = {"forward", "backward", "random", "centre"};
    if (doc.animUnit != AnimUnit::Character) {
        node["animationUnit"] = units[static_cast<int>(doc.animUnit)];
    }
    if (doc.animOrder != AnimOrder::Forward) {
        node["animationOrder"] = orders[static_cast<int>(doc.animOrder)];
    }
    if (doc.animDelay > 0.0f) {
        node["animationDelay"] = doc.animDelay;
    }
    if (doc.animOnBeat) {
        node["animationOnBeat"] = true;
    }
    if (doc.rotation != 0.0f) {
        node["rotation"] = doc.rotation;
    }
    return node.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool textDocFromJson(const std::string& text, TextDoc& doc, std::string& error, std::vector<std::string>* warnings) {
    if (text.size() > gen::kMaxDocBytes) {
        error = "The file is too large";
        return false;
    }
    json node = json::parse(text, nullptr, false, false);
    if (node.is_discarded() || !node.is_object()) {
        error = "The text file is not valid";
        return false;
    }
    auto format = node.find("format");
    if (format == node.end() || !format->is_string() || format->get<std::string>() != kTextFormat) {
        error = "This is not a NyrexVJ text file";
        return false;
    }
    auto version = node.find("version");
    if (version == node.end() || !version->is_number_integer() || version->get<int>() < 1) {
        error = "The text file has no version";
        return false;
    }
    if (version->get<int>() > kTextVersion) {
        error = "The text file was made by a newer version";
        return false;
    }
    TextDoc result;
    auto body = node.find("text");
    if (body == node.end() || !body->is_string()) {
        error = "The text file has no text";
        return false;
    }
    const DecodeResult decoded = decodeUtf8(body->get<std::string>());
    if (warnings) {
        if (decoded.hadInvalid) {
            warnings->push_back("The text had characters that are not valid and they were left out");
        }
        if (decoded.truncated) {
            warnings->push_back("The text was too long and was shortened");
        }
    }
    result.text = encodeUtf8(decoded.text);
    const std::string font = stringValue(node, "font");
    if (!font.empty()) {
        result.font = font;
    }
    result.size = number(node, "size", result.size, 0.02f, 0.9f);
    result.hAlign = hAlignFromName(stringValue(node, "align"));
    result.vAlign = vAlignFromName(stringValue(node, "vertical"));
    result.lineSpacing = number(node, "lineSpacing", result.lineSpacing, 0.5f, 3.0f);
    result.tracking = number(node, "tracking", result.tracking, -0.5f, 2.0f);
    result.wrap = number(node, "wrap", result.wrap, 0.0f, 1.0f);
    result.posX = number(node, "x", result.posX, -1.0f, 1.0f);
    result.posY = number(node, "y", result.posY, -1.0f, 1.0f);
    result.shadow = number(node, "shadow", result.shadow, 0.0f, 1.0f);
    auto kerning = node.find("kerning");
    if (kerning != node.end() && kerning->is_boolean()) {
        result.kerning = kerning->get<bool>();
    }
    result.color = colorModeFromName(stringValue(node, "color"));
    result.colorA = colorValue(node, "colorA", result.colorA);
    result.colorB = colorValue(node, "colorB", result.colorB);
    result.gradientAngle = number(node, "gradientAngle", result.gradientAngle, 0.0f, 360.0f);
    result.outline = number(node, "outline", 0.0f, 0.0f, 1.0f);
    result.outlineColor = colorValue(node, "outlineColor", result.outlineColor);
    result.glow = number(node, "glow", 0.0f, 0.0f, 1.0f);
    result.glowColor = colorValue(node, "glowColor", result.glowColor);
    const auto onBeat = node.find("animationOnBeat");
    result.animOnBeat = onBeat != node.end() && onBeat->is_boolean() && onBeat->get<bool>();
    result.animation = animationFromName(stringValue(node, "animation"));
    result.animSpeed = number(node, "animationSpeed", result.animSpeed, 0.1f, 4.0f);
    result.animAmount = number(node, "animationAmount", result.animAmount, 0.0f, 1.0f);
    {
        const std::string unit = stringValue(node, "animationUnit");
        result.animUnit = unit == "word" ? AnimUnit::Word : unit == "line" ? AnimUnit::Line : unit == "all" ? AnimUnit::All : AnimUnit::Character;
        const std::string order = stringValue(node, "animationOrder");
        result.animOrder = order == "backward" ? AnimOrder::Backward : order == "random" ? AnimOrder::Random : order == "centre" ? AnimOrder::Centre : AnimOrder::Forward;
        result.animDelay = number(node, "animationDelay", 0.0f, 0.0f, 2.0f);
        result.rotation = number(node, "rotation", 0.0f, -180.0f, 180.0f);
    }
    clampDoc(result);
    doc = result;
    return true;
}

std::string textsDirectory() {
    return gen::folderPath(kTextFolder).string();
}

fs::path textDocPath(const std::string& name) {
    return gen::folderPath(kTextFolder) / (name + kTextExtension);
}

std::vector<std::string> listTextDocs() {
    return gen::listStems(gen::folderPath(kTextFolder), kTextExtension);
}

bool loadTextDoc(const std::string& name, TextDoc& doc, std::string& error) {
    if (!gen::nameIsUsable(name)) {
        error = "The name is not valid";
        return false;
    }
    std::error_code ec;
    if (const TextDoc* ready = readyText(name); ready != nullptr && !fs::exists(textDocPath(name), ec)) {
        doc = *ready;
        return true;
    }
    std::string text;
    if (!gen::readLimited(textDocPath(name), text, error)) {
        return false;
    }
    return textDocFromJson(text, doc, error);
}

bool saveTextDoc(const std::string& name, const TextDoc& doc, std::string& error) {
    if (!gen::nameIsUsable(name)) {
        error = "The name is not valid";
        return false;
    }
    std::error_code ec;
    fs::create_directories(gen::folderPath(kTextFolder), ec);
    if (!writeFileAtomic(textDocPath(name), textDocToJson(doc))) {
        error = "The file could not be saved";
        return false;
    }
    return true;
}

bool deleteTextDoc(const std::string& name) {
    if (!gen::nameIsUsable(name)) {
        return false;
    }
    std::error_code ec;
    return fs::remove(textDocPath(name), ec) && !ec;
}

TextDoc exampleTextDoc() {
    TextDoc doc;
    doc.text = "NyrexVJ";
    doc.animation = Animation::Pulse;
    doc.animAmount = 0.4f;
    return doc;
}

const std::vector<ReadyText>& readyTexts() {
    static const std::vector<ReadyText> kTexts = [] {
        TextDoc playing;
        playing.text = "{dj}";
        playing.size = 0.16f;
        playing.shadow = 0.5f;
        playing.animation = Animation::Fade;
        TextDoc next = playing;
        next.text = "{nexttime}\n{next}";
        next.size = 0.1f;
        return std::vector<ReadyText>{{"Name of the DJ", playing}, {"Next DJ with time", next}};
    }();
    return kTexts;
}

const TextDoc* readyText(const std::string& name) {
    for (const ReadyText& text : readyTexts()) {
        if (text.name == name) {
            return &text.doc;
        }
    }
    return nullptr;
}

}
