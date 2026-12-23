#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/transform_control.hpp"
#include "media/video_recorder.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr double kBpm = 128.0;

struct TimelineTestState {
    std::unique_ptr<Composition> saved;
    DmxConfig dmx;
    bool offline = false;
    float doubleClickTime = 0.0f;
};

struct StripTest {
    std::vector<unsigned char> live;
    int width = 0;
    int height = 0;
    std::mutex mutex;
    std::vector<std::uint8_t> written;
    std::string problem;
};

void keepWritten(void* user, const uint8_t* rgba, int width, int height, int64_t) {
    StripTest* test = static_cast<StripTest*>(user);
    std::lock_guard<std::mutex> lock(test->mutex);
    test->written.assign(rgba, rgba + static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
}

int largestDifference(const std::vector<unsigned char>& bottomFirst, const std::vector<std::uint8_t>& topFirst, int width, int height) {
    const size_t line = static_cast<size_t>(width) * 4u;
    if (bottomFirst.empty() || bottomFirst.size() != topFirst.size() || bottomFirst.size() != line * static_cast<size_t>(height)) {
        return 255;
    }
    int largest = 0;
    for (size_t i = 0; i < topFirst.size(); ++i) {
        const size_t from = (static_cast<size_t>(height) - 1u - i / line) * line + i % line;
        largest = i % 4u == 3u ? largest : std::max(largest, std::abs(static_cast<int>(topFirst[i]) - static_cast<int>(bottomFirst[from])));
    }
    return largest;
}

size_t litPixels(const std::vector<std::uint8_t>& rgba) {
    size_t count = 0;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
        count += std::max({rgba[i], rgba[i + 1], rgba[i + 2]}) > 40 ? 1u : 0u;
    }
    return count;
}

bool onGrid(double seconds, double step) {
    return std::fabs(seconds / step - std::round(seconds / step)) * step < 0.0011;
}

std::string digits(double value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.3f", value);
    return buffer;
}

const ImGuiWindow* topPopup() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    return g.OpenPopupStack.Size > 0 ? g.OpenPopupStack.back().Window : nullptr;
}

const EffectSlot* looseEffect(const EffectChain& chain) {
    for (const EffectSlot& slot : chain) {
        if (slot.loose) {
            return &slot;
        }
    }
    return nullptr;
}

TimelineDoc sampleDoc() {
    TimelineDoc doc;
    ShowTimeline& timeline = doc.timeline;
    timeline.grid.unit = GridUnit::Beats;
    timeline.grid.bpm = kBpm;
    const int clips = addTrack(timeline, TrackKind::Clip, "Background", 1);
    const int effects = addTrack(timeline, TrackKind::Effect, "", 0);
    addTrack(timeline, TrackKind::Column, "", 1);
    TimelineBlock block;
    block.start = 1.875;
    block.length = 7.5;
    block.source = clipLibrary().front().name;
    block.color = {0.20f, 0.55f, 0.52f};
    placeBlock(timeline, static_cast<size_t>(clips), block);
    block.start = 11.25;
    block.length = 3.75;
    block.source = clipLibrary()[1].name;
    placeBlock(timeline, static_cast<size_t>(clips), block);
    TimelineBlock effect;
    effect.start = 3.75;
    effect.length = 5.625;
    effect.fadeIn = 0.938;
    effect.source = "Glow";
    effect.color = {0.62f, 0.26f, 0.45f};
    placeBlock(timeline, static_cast<size_t>(effects), effect);
    TimelineBlock column = effect;
    column.start = 9.375;
    column.length = 5.625;
    column.fadeIn = 0.0;
    column.source = "2";
    placeBlock(timeline, 2, column);
    const int lane = addLane(timeline, "layer/1/transform/rotation");
    insertKey(timeline, static_cast<size_t>(lane), Keyframe{1.875, 0.5f, KeyShape::Smooth});
    insertKey(timeline, static_cast<size_t>(lane), Keyframe{7.5, 0.8f, KeyShape::Linear});
    setShowLength(timeline, 60.0);
    Cue cue;
    cue.seconds = 5.625;
    cue.target = "layer/2/clip/1";
    doc.cues.push_back(cue);
    return doc;
}

}

void App::addTimelineUiSteps(const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto state = std::make_shared<TimelineTestState>();
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({"timeline: " + name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test timeline: " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) {
        t.steps.push_back(Step{std::move(act), std::move(until), frames, std::move(check)});
    };
    const auto picture = [&add, shot](const std::string& name) {
        add([shot, name]() { shot(name); }, 1);
    };
    const auto place = [this](double seconds, size_t track, float down) {
        const TimelineView& view = timelineView_;
        return ImVec2(view.geoX0 + static_cast<float>((seconds - view.geoStart) * view.geoPps), view.geoTracksTop + (static_cast<float>(track) + down) * view.geoTrackHeight);
    };
    const auto drag = [&add](std::function<ImVec2()> from, std::function<ImVec2()> to, bool alt) {
        add([from, alt]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Alt, alt);
            const ImVec2 p = from();
            io.AddMousePosEvent(p.x, p.y);
        }, 2);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
        const auto held = std::make_shared<ImVec2>();
        const auto goal = std::make_shared<ImVec2>();
        add([from, to, held, goal]() {
            *held = from();
            *goal = to();
        }, 1);
        for (int i = 1; i <= 6; ++i) {
            add([held, goal, i]() {
                const float along = static_cast<float>(i) / 6.0f;
                ImGui::GetIO().AddMousePosEvent(held->x + (goal->x - held->x) * along, held->y + (goal->y - held->y) * along);
            }, 2);
        }
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 2);
        add([]() { ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, false); }, 2);
    };
    const auto click = [&add](std::function<ImVec2()> where, int button) {
        add([where]() {
            const ImVec2 p = where();
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }, 2);
        add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, true); }, 2);
        add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, false); }, 3);
    };
    const auto press = [&add](ImGuiKey key) {
        add([key]() { ImGui::GetIO().AddKeyEvent(key, true); }, 2);
        add([key]() { ImGui::GetIO().AddKeyEvent(key, false); }, 2);
    };
    const auto block = [this](size_t track, size_t index) {
        const ShowTimeline& timeline = timeline_.timeline();
        return track < timeline.tracks.size() && index < timeline.tracks[track].blocks.size() ? timeline.tracks[track].blocks[index] : TimelineBlock{};
    };
    const double beat = 60.0 / kBpm;

    add([this, state]() {
        state->saved = std::make_unique<Composition>(engine_.comp);
        state->offline = settings_.offlineEnabled;
        state->doubleClickTime = std::exchange(ImGui::GetIO().MouseDoubleClickTime, 0.0f);
        settings_.timelineEnabled = false;
        timeline_.apply(sampleDoc(), sync_);
        timelineView_ = TimelineView{};
        timelineView_.fitRequest = false;
        timelineView_.pixelsPerSecond = 50.0f;
        timelineOpen_ = true;
        timelineFocus_ = true;
    }, 6);
    add([]() {
        const ImGuiViewport* main = ImGui::GetMainViewport();
        ImGui::SetWindowPos("###timeline", ImVec2(main->Pos.x + 20.0f, main->Pos.y + 40.0f));
        ImGui::SetWindowSize("###timeline", ImVec2(std::min(1320.0f * ui::scale(), main->Size.x - 40.0f), std::min(640.0f * ui::scale(), main->Size.y - 80.0f)));
        ImGui::SetWindowFocus("###timeline");
    }, 10, nullptr, [this, record, beat]() {
        int bars = 0;
        int labels = 0;
        bool even = !timelineView_.gridLines.empty();
        for (const GridLine& line : timelineView_.gridLines) {
            bars += line.rank == 2 ? 1 : 0;
            labels += line.label.empty() ? 0 : 1;
            even = even && onGrid(line.seconds, beat);
        }
        record("the ruler counts bars and the lines lie on the beats", even && bars >= 4 && labels >= 4, std::to_string(timelineView_.gridLines.size()) + " lines, " + std::to_string(bars) + " bars, " + std::to_string(labels) + " numbers");
    });
    picture("timeline-beats");

    click([place]() { return place(5.0, 0, 0.62f); }, 0);
    picture("timeline-clip-block");
    drag([place]() { return place(5.0, 0, 0.62f); }, [place]() { return place(5.0 + 0.9, 0, 0.62f); }, false);
    add(nullptr, 2, nullptr, [record, block, beat]() {
        const TimelineBlock moved = block(0, 0);
        record("a dragged block lands on a beat", onGrid(moved.start, beat) && std::fabs(moved.start - 2.8125) < beat * 0.6, digits(moved.start));
    });
    drag([place]() { return place(5.0, 0, 0.62f); }, [place]() { return place(5.0 - 0.83, 0, 0.62f); }, true);
    add(nullptr, 2, nullptr, [record, block, beat]() {
        const TimelineBlock moved = block(0, 0);
        record("with Alt a block moves freely", !onGrid(moved.start, beat), digits(moved.start));
    });
    add([this]() { timelineUndo(); }, 4);
    const auto fadeHandle = [this, block, place](bool in) {
        const TimelineBlock shown = block(0, 0);
        const TimelineView& view = timelineView_;
        const float strip = std::min(view.geoStrip, (view.geoTrackHeight - 8.0f) * 0.5f);
        const ImVec2 edge = place(in ? shown.start : shown.end(), 0, 0.0f);
        const float fade = std::max(static_cast<float>((in ? shown.fadeIn : shown.fadeOut) * view.geoPps), 5.0f);
        return ImVec2(edge.x + (in ? fade : -fade), edge.y + 4.0f + strip);
    };
    drag([fadeHandle]() { return fadeHandle(true); }, [fadeHandle, this]() {
        const ImVec2 from = fadeHandle(true);
        return ImVec2(from.x + timelineView_.geoPps * 0.95f, from.y);
    }, false);
    drag([fadeHandle]() { return fadeHandle(false); }, [fadeHandle, this]() {
        const ImVec2 from = fadeHandle(false);
        return ImVec2(from.x - timelineView_.geoPps * 1.5f, from.y);
    }, false);
    add(nullptr, 2, nullptr, [record, block, beat]() {
        const TimelineBlock faded = block(0, 0);
        record("the handles of a clip block set its fades", faded.fadeIn > 0.4 && faded.fadeOut > 0.9, digits(faded.fadeIn) + " and " + digits(faded.fadeOut));
        record("a fade ends on a beat", onGrid(faded.start + faded.fadeIn, beat) && onGrid(faded.end() - faded.fadeOut, beat), digits(faded.start + faded.fadeIn) + " and " + digits(faded.end() - faded.fadeOut));
    });
    drag([place, block]() { return place(block(0, 0).start + 0.03, 0, 0.75f); }, [place, block]() { return place(block(0, 0).start + 1.0, 0, 0.75f); }, false);
    add(nullptr, 2, nullptr, [record, block]() {
        const TimelineBlock trimmed = block(0, 0);
        record("the left edge keeps the content of a clip in place", trimmed.offset > 0.3 && std::fabs((trimmed.start - trimmed.offset) - 2.813) < 0.003, "start " + digits(trimmed.start) + ", clip start " + digits(trimmed.offset));
    });
    picture("timeline-fades-and-clip-start");
    press(ImGuiKey_Period);
    add(nullptr, 2, nullptr, [this, record, block, beat]() {
        record("a key moves a block by one beat", onGrid(block(0, 0).start, beat) && timelineView_.picked.size() == 1, digits(block(0, 0).start));
    });

    const auto keyPoint = [this](double seconds, float value) {
        const TimelineView& view = timelineView_;
        return ImVec2(view.geoX0 + static_cast<float>((seconds - view.geoStart) * view.geoPps), view.geoLanesTop + view.geoLaneHeight - 8.0f - value * (view.geoLaneHeight - 16.0f));
    };
    drag([keyPoint]() { return keyPoint(7.5, 0.8f); }, [keyPoint]() { return keyPoint(8.6, 0.6f); }, false);
    add(nullptr, 2, nullptr, [this, record, beat]() {
        const std::vector<Lane>& lanes = timeline_.timeline().lanes;
        const Keyframe key = lanes.empty() || lanes[0].keys.empty() ? Keyframe{} : lanes[0].keys.back();
        record("a dragged keyframe lands on a beat", onGrid(key.seconds, beat) && key.seconds > 7.6 && key.value < 0.75f, digits(key.seconds) + ", value " + digits(key.value));
    });

    click([this, place]() {
        const ImVec2 track = place(6.6, 0, 0.0f);
        return ImVec2(track.x, track.y - ImGui::GetFrameHeight() * 2.2f);
    }, 1);
    add(nullptr, 3, nullptr, [record]() {
        const ImGuiWindow* popup = topPopup();
        record("a right click on the ruler opens its menu", popup != nullptr, popup != nullptr ? popup->Name : "none");
    });
    picture("timeline-ruler-menu");
    press(ImGuiKey_Escape);
    add([this]() { timelineView_.settingsOpen = true; }, 8);
    picture("timeline-settings-grid");
    add([this]() {
        timelineView_.settingsOpen = false;
        timeline_.timeline().grid.unit = GridUnit::Seconds;
    }, 6);
    picture("timeline-seconds");
    add([this]() {
        timeline_.timeline().grid.unit = GridUnit::QuarterBeats;
        timelineView_.pixelsPerSecond = 160.0f;
    }, 6);
    picture("timeline-quarter-beats");
    add([this, beat]() {
        TimelineDoc doc = sampleDoc();
        ShowTimeline& timeline = doc.timeline;
        setShowLength(timeline, 1800.0);
        timeline.tracks[0].blocks.resize(1);
        timeline.tracks[0].blocks[0].length = 1500.0;
        timeline.tracks[0].blocks[0].offset = beat * 2.0;
        timeline.tracks[1].blocks[0].length = 1500.0;
        timeline.tracks[2].blocks[0].start = 1700.0;
        timeline_.apply(doc, sync_);
        timelineView_.pixelsPerSecond = 50.0f;
        settings_.timelineEnabled = true;
    }, 4);
    add([this]() {
        timeline_.runner().seek(5.0);
        timeline_.runner().play();
    }, 12, nullptr, [this, record]() {
        const Layer& layer = engine_.comp.layers[0];
        const double expected = blockSeconds(timeline_.timeline().tracks[0].blocks[0], timeline_.runner().position());
        const bool plays = layer.activeColumn >= 0 && layer.guestOf[static_cast<size_t>(layer.activeColumn)] == Engine::kLooseGuest;
        record("a clip block plays from its clip start", plays && std::fabs(engine_.layerClock(0) - expected) < 0.05, digits(engine_.layerClock(0)) + " of " + digits(expected));
        const EffectSlot* added = looseEffect(engine_.comp.master.fx);
        record("an effect block puts its effect on the master", added != nullptr && added->effect == effectIndexByName("Glow") && added->opacity > 0.9f, added != nullptr ? digits(added->opacity) : "none");
        record("a keyframe turns the layer", std::fabs(engine_.comp.layers[0].transform.rotation) > 5.0f, digits(engine_.comp.layers[0].transform.rotation));
    });
    picture("timeline-playing");
    add([this]() { timeline_.runner().seek(900.0); }, 6, nullptr, [this, record]() {
        const double expected = blockSeconds(timeline_.timeline().tracks[0].blocks[0], timeline_.runner().position());
        record("a jump moves the clip of a block", std::fabs(engine_.layerClock(0) - expected) < 0.05, digits(engine_.layerClock(0)) + " of " + digits(expected));
    });
    add([this]() { timeline_.runner().pause(); }, 6, nullptr, [this, record]() { record("a pause holds the clip of a block", engine_.layerHeld(0), digits(engine_.layerClock(0))); });
    add([this]() {
        timeline_.runner().stop();
        settings_.timelineEnabled = false;
        timelineOpen_ = false;
        timeline_.apply(TimelineDoc{}, sync_);
    }, 8, nullptr, [this, record]() { record("switching the timeline off takes its effect away", looseEffect(engine_.comp.master.fx) == nullptr, ""); });

    add([this]() {
        engine_.comp.layers[0].setCell(0, 0);
        engine_.trigger(0, 0);
        selectedLayer_ = 0;
        const int effect = effectIndexByName("Transform");
        setEffect(engine_.comp.layers[0].fx[0], effect);
        setEffectControl(engine_.comp.layers[0].fx[0], 0, 0.6f);
        setEffectControl(engine_.comp.layers[0].fx[0], 3, 0.55f);
        ImGui::SetWindowFocus("###layer");
    }, 14, nullptr, [this, record]() {
        const EffectSlot& slot = engine_.comp.layers[0].fx[0];
        record("the Transform effect keeps the values of its controls", std::fabs(slot.transform.x - 0.2f) < 0.001f && std::fabs(slot.transform.rotation - 18.0f) < 0.01f, digits(slot.transform.x) + ", " + digits(slot.transform.rotation));
    });
    picture("transform-effect");
    add([this]() {
        engine_.comp.layers[0].fx[0] = EffectSlot{};
        engine_.comp.layers[0].transform.scaleX = 0.8f;
        engine_.comp.layers[0].transform.scaleY = 0.4f;
        if (ImGuiWindow* window = ImGui::FindWindowByName("###layer")) {
            window->StateStorage.SetInt(ui::sectionId(window, trId("Transform", "hdrTransform")), 1);
        }
    }, 6);
    add([]() {
        if (ImGuiWindow* window = ImGui::FindWindowByName("###layer")) {
            ImGui::SetScrollY(window, window->ScrollMax.y);
        }
    }, 6, nullptr, [this, record]() {
        const Transform& shown = engine_.comp.layers[0].transform;
        record("drawing the layer panel keeps a stretched picture", std::fabs(shown.scaleX - 0.8f) < 0.0001f && std::fabs(shown.scaleY - 0.4f) < 0.0001f, digits(shown.scaleX) + " x " + digits(shown.scaleY));
    });
    picture("transform-layer");

    add([this]() {
        setOfflineEnabled(true);
        offlineOpen_ = true;
    }, 30);
    picture("offline-new-job");
    const auto strip = std::make_shared<StripTest>();
    add([this, state]() {
        offlineOpen_ = false;
        state->dmx = settings_.dmx;
        settings_.dmx = DmxConfig{};
        settings_.dmx.stripEnabled = true;
        for (const int channel : {1, 3, 14}) {
            DmxLane lane;
            lane.channel = channel;
            lane.binding.fixed = 0.25f + 0.05f * static_cast<float>(channel);
            settings_.dmx.lanes.push_back(lane);
        }
        const auto plain = std::make_unique<Composition>(engine_.comp);
        plain->layers.fill(Layer{});
        plain->master = Master{};
        engine_.applyComposition(*plain);
    }, 6, nullptr, [this, strip]() { engine_.readOutput(strip->live, strip->width, strip->height); });
    for (const bool wanted : {true, false}) {
        add([this, strip, wanted]() {
            RecorderTestHooks hooks;
            hooks.frameTap = &keepWritten;
            hooks.tapUser = strip.get();
            strip->written.clear();
            strip->problem.clear();
            offline_.recorder().setTestHooks(hooks);
            offline::JobSpec spec = offlineSpecFromShow();
            spec.name = wanted ? "strip" : "no strip";
            spec.profile = RecordProfile::Ffv1;
            spec.width = strip->width;
            spec.height = strip->height;
            spec.startSeconds = 0.0;
            spec.durationSeconds = 0.1;
            spec.timeline = false;
            spec.clipSound = false;
            spec.vrslStrip = wanted;
            std::uint32_t id = 0;
            if (offline_.enqueue(spec, offlineContext(), strip->problem, &id)) {
                offline_.start(id, strip->problem);
            }
        }, 200, [this]() { return !offline_.active(); }, [this, record, strip, wanted]() {
            offline_.recorder().setTestHooks(RecorderTestHooks());
            const size_t lit = litPixels(strip->written);
            const int largest = largestDifference(strip->live, strip->written, strip->width, strip->height);
            const std::string detail = "largest difference " + std::to_string(largest) + ", " + std::to_string(lit) + " bright pixels" + (strip->problem.empty() ? "" : ", " + strip->problem);
            if (wanted) {
                record("an offline render draws the VRSL strip as the live output does", largest <= 1 && lit > 0, detail);
            } else {
                record("an offline render without the option has no VRSL strip", !strip->written.empty() && lit == 0, detail);
            }
        });
    }
    add([this, state]() {
        settings_.dmx = state->dmx;
        ImGui::GetIO().MouseDoubleClickTime = state->doubleClickTime;
        setOfflineEnabled(state->offline);
        engine_.applyComposition(*state->saved);
        state->saved.reset();
    }, 10);
}

}
