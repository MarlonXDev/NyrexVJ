#include "app/transition_check.hpp"

#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"
#include "render/engine.hpp"
#include "render/transition_library.hpp"

#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace nvj {

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 180;
constexpr int kCellWidth = 128;
constexpr int kCellHeight = 72;
constexpr int kColumns = 16;
constexpr int kStillQuality = 88;
constexpr int kMomentRows = 12;
constexpr float kMoments[] = {0.05f, 0.25f, 0.5f, 0.75f, 0.95f};
constexpr float kLargestOff = 0.012f;
constexpr float kNearEnd = 0.004f;

using Pixels = std::vector<unsigned char>;

struct Subject {
    std::string name;
    std::string shader;
    int builtin = 0;
    float still = 0.5f;
};

std::vector<Subject> subjects(bool own) {
    std::vector<Subject> list;
    for (int t = 0; t < TransitionTypeCount; ++t) {
        const bool bright = t == TransitionFlash || t == TransitionToWhite;
        list.push_back({std::string(kTransitionPrefix) + "builtin/" + transitionName(t), std::string(), t, bright ? 0.3f : 0.5f});
    }
    for (const TransitionDef& def : transitionLibrary()) {
        if (!def.video && (own || def.origin == TransitionOrigin::Collection)) {
            list.push_back({def.name, def.name, 0, def.about.still});
        }
    }
    return list;
}

Pixels pixelsOf(const RenderTarget& target) {
    Pixels pixels(static_cast<size_t>(target.width) * static_cast<size_t>(target.height) * 4u);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return pixels;
}

float distance(const Pixels& a, const Pixels& b) {
    if (a.size() != b.size() || a.empty()) {
        return 1.0f;
    }
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        sum += std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]));
    }
    return static_cast<float>(sum / (static_cast<double>(a.size()) * 255.0));
}

Pixels drawn(Engine& engine, const Subject& subject, float progress, const RenderTarget& target, std::string& error) {
    if (!engine.drawTransition(subject.shader, subject.builtin, progress, unsetShaderValues(), target, error)) {
        return {};
    }
    return pixelsOf(target);
}

class Sheet {
public:
    Sheet(int columns, int rows, int cellWidth, int cellHeight) : columns_(static_cast<size_t>(columns)), wide_(static_cast<size_t>(cellWidth)), high_(static_cast<size_t>(cellHeight)), rows_(static_cast<size_t>(rows)), pixels_(columns_ * wide_ * rows_ * high_ * 3u, 0) {}

    void place(const Pixels& cell, size_t column, size_t row) {
        for (size_t y = 0; y < high_; ++y) {
            for (size_t x = 0; x < wide_; ++x) {
                const size_t from = ((high_ - 1u - y) * wide_ + x) * 4u;
                std::memcpy(&pixels_[((row * high_ + y) * columns_ * wide_ + column * wide_ + x) * 3u], &cell[from], 3u);
            }
        }
    }

    bool write(const std::filesystem::path& file) const {
        return stbi_write_jpg(utf::fromPath(file).c_str(), static_cast<int>(columns_ * wide_), static_cast<int>(rows_ * high_), 3, pixels_.data(), kStillQuality) != 0;
    }

private:
    size_t columns_;
    size_t wide_;
    size_t high_;
    size_t rows_;
    Pixels pixels_;
};

bool writeMoments(Engine& engine, const std::vector<Subject>& list, const std::filesystem::path& folder) {
    RenderTarget target;
    if (!target.create(kWidth, kHeight)) {
        return false;
    }
    bool written = true;
    for (size_t first = 0; first < list.size(); first += static_cast<size_t>(kMomentRows)) {
        Sheet sheet(static_cast<int>(std::size(kMoments)), kMomentRows, kWidth, kHeight);
        for (size_t row = 0; row < static_cast<size_t>(kMomentRows) && first + row < list.size(); ++row) {
            for (size_t m = 0; m < std::size(kMoments); ++m) {
                std::string error;
                const Pixels cell = drawn(engine, list[first + row], kMoments[m], target, error);
                if (!cell.empty()) {
                    sheet.place(cell, m, row);
                }
            }
        }
        written = sheet.write(folder / ("moments_" + std::to_string(first / static_cast<size_t>(kMomentRows) + 1u) + ".jpg")) && written;
    }
    target.destroy();
    return written;
}

std::string percent(float value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f %%", static_cast<double>(value) * 100.0);
    return text;
}

}

bool TransitionVerdict::startsRight() const {
    return startOff <= kLargestOff;
}

bool TransitionVerdict::endsRight() const {
    return endOff <= kLargestOff;
}

std::vector<TransitionVerdict> checkTransitions(Engine& engine) {
    std::vector<TransitionVerdict> verdicts;
    RenderTarget target;
    if (!target.create(kWidth, kHeight)) {
        return verdicts;
    }
    std::string error;
    const Subject fade{std::string(), std::string(), TransitionFade, 0.5f};
    const Pixels before = drawn(engine, fade, 0.0f, target, error);
    const Pixels after = drawn(engine, fade, 1.0f, target, error);
    for (const Subject& subject : subjects(true)) {
        TransitionVerdict verdict;
        verdict.name = subject.name;
        const Pixels start = drawn(engine, subject, 0.0f, target, verdict.error);
        if (verdict.error.empty()) {
            verdict.startOff = distance(start, before);
            verdict.endOff = distance(drawn(engine, subject, 1.0f, target, verdict.error), after);
            verdict.startJump = distance(drawn(engine, subject, kNearEnd, target, verdict.error), before);
            verdict.endJump = distance(drawn(engine, subject, 1.0f - kNearEnd, target, verdict.error), after);
            glFinish();
            const auto began = std::chrono::steady_clock::now();
            for (const float progress : {0.25f, 0.5f, 0.75f}) {
                engine.drawTransition(subject.shader, subject.builtin, progress, unsetShaderValues(), target, verdict.error);
                glFinish();
            }
            verdict.drawMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / 3.0;
        }
        verdicts.push_back(std::move(verdict));
    }
    target.destroy();
    return verdicts;
}

int reportTransitions(Engine& engine, std::string& report) {
    int failed = 0;
    const std::vector<TransitionVerdict> verdicts = checkTransitions(engine);
    for (const TransitionVerdict& verdict : verdicts) {
        char line[160];
        std::snprintf(line, sizeof(line), "start %.4f end %.4f near start %.4f near end %.4f draw %.2f ms", static_cast<double>(verdict.startOff), static_cast<double>(verdict.endOff), static_cast<double>(verdict.startJump), static_cast<double>(verdict.endJump), verdict.drawMs);
        logLine("Transition check " + verdict.name + ": " + (verdict.error.empty() ? line : verdict.error.c_str()));
        if (verdict.passed()) {
            continue;
        }
        ++failed;
        report += "transition " + verdict.name + ": " + (!verdict.error.empty() ? verdict.error : "starts " + percent(verdict.startOff) + " off the old picture and ends " + percent(verdict.endOff) + " off the new one") + "\n";
    }
    if (verdicts.empty()) {
        ++failed;
        report += "transitions: no picture could be drawn\n";
    }
    return failed;
}

bool writeTransitionStills(Engine& engine, const std::string& folder) {
    const std::vector<Subject> list = subjects(false);
    Sheet sheet(kColumns, (static_cast<int>(list.size()) + kColumns - 1) / kColumns, kCellWidth, kCellHeight);
    std::string names;
    RenderTarget target;
    if (!target.create(kCellWidth, kCellHeight)) {
        return false;
    }
    for (size_t i = 0; i < list.size(); ++i) {
        std::string error;
        const Pixels cell = drawn(engine, list[i], list[i].still, target, error);
        if (cell.empty()) {
            logLine("No picture of " + list[i].name + ": " + error);
            continue;
        }
        sheet.place(cell, i % kColumns, i / kColumns);
    }
    for (const Subject& subject : list) {
        names += subject.name + "\n";
    }
    target.destroy();
    const std::filesystem::path path = utf::toPath(folder);
    std::error_code ec;
    std::filesystem::create_directories(path / "moments", ec);
    std::ofstream text(path / "stills.txt", std::ios::binary);
    text << names;
    text.close();
    return text && sheet.write(path / "stills.jpg") && writeMoments(engine, list, path / "moments");
}

}
