#include "app/node_selftest.hpp"

#include "control/node_signals.hpp"
#include "core/log.hpp"
#include "core/node_compile.hpp"
#include "core/node_files.hpp"
#include "core/node_graph.hpp"
#include "core/node_transition.hpp"
#include "core/node_values.hpp"
#include "core/wall_clock.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/transition_library.hpp"

#include <glad/gl.h>
#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <thread>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

using Rgb = std::array<int, 3>;

std::string text(const Rgb& c) {
    return "(" + std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2]) + ")";
}

int byteOf(float value) {
    return static_cast<int>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

class NodeRun {
public:
    NodeRun(Engine& engine, const fs::path& root, const NodeTestRecord& record) : engine_(engine), root_(root), record_(record) { engine_.setNodeSignals(&signals_); }
    ~NodeRun() { engine_.setNodeSignals(nullptr); }

    Engine& engine() { return engine_; }
    NodeSignals& signals() { return signals_; }

    void check(const std::string& name, bool passed, const std::string& detail) { record_("nodes: " + name, passed, detail); }

    void expect(const std::string& name, const Rgb& seen, const Rgb& wanted, int slack) {
        bool good = true;
        for (size_t c = 0; c < 3; ++c) {
            good = good && std::abs(seen[c] - wanted[c]) <= slack;
        }
        check(name, good, "got " + text(seen) + " expected " + text(wanted) + " +-" + std::to_string(slack));
    }

    void clear() {
        engine_.comp = Composition{};
        engine_.setResolutionIndex(0);
        engine_.paused = false;
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
        sound = AudioFeatures{};
        sound.active = true;
    }

    void step(int count, double dt = 1.0 / 60.0) {
        for (int i = 0; i < count; ++i) {
            clock_ += dt;
            signals_.advance(clock_);
            engine_.setAudio(sound);
            engine_.update(dt);
            engine_.render();
            glFinish();
        }
    }

    int addShader(const std::string& file, const std::string& source) {
        std::ofstream(root_ / "shaders" / file, std::ios::binary | std::ios::trunc) << source;
        rescanLibrary();
        refreshShaderClips();
        engine_.syncLibrary();
        return clipIndexByName(shaderClipName(fs::path(file).stem().string()));
    }

    int addEffect(const std::string& name, const GraphDocument& graph) {
        std::string error;
        if (!saveGraph(graphsFolder(), name, graph, error)) {
            check(name + " is saved", false, error);
            return -1;
        }
        const NodeScan scan = refreshNodeEffects(graphEffectName(name));
        engine_.syncEffects();
        engine_.reloadNodeEffects(scan.changed);
        const int index = effectIndexByName(graphEffectName(name));
        const std::string problem = index >= 0 ? engine_.effectError(index) : std::string("not in the library");
        if (!problem.empty()) {
            check(name + " works on the graphics card", false, problem.substr(0, 400));
        }
        return index;
    }

    void useTransition(const std::string& name, float seconds) {
        DeckSettings& settings = engine_.comp.deckSettings;
        settings = DeckSettings{};
        settings.customTransition = name;
        settings.seconds = seconds;
        settings.syncBeats = false;
    }

    void place(int layer, int clip) {
        engine_.comp.layers[static_cast<size_t>(layer)].cells[0] = clip;
        engine_.trigger(layer, 0);
    }

    Rgb pixel(double x = 0.5, double y = 0.5) {
        std::vector<unsigned char> bytes;
        int width = 0;
        int height = 0;
        if (!engine_.readOutput(bytes, width, height) || width <= 0 || height <= 0) {
            return {-1, -1, -1};
        }
        const size_t px = static_cast<size_t>(std::clamp(static_cast<int>(x * width), 0, width - 1));
        const size_t py = static_cast<size_t>(std::clamp(static_cast<int>(y * height), 0, height - 1));
        const size_t at = (py * static_cast<size_t>(width) + px) * 4;
        return {bytes[at], bytes[at + 1], bytes[at + 2]};
    }

    void writePicture(const fs::path& file) {
        std::vector<unsigned char> bytes;
        int width = 0;
        int height = 0;
        if (engine_.readOutput(bytes, width, height) && width > 0 && height > 0) {
            stbi_flip_vertically_on_write(1);
            stbi_write_png(file.string().c_str(), width, height, 4, bytes.data(), width * 4);
            stbi_flip_vertically_on_write(0);
        }
    }

    AudioFeatures sound;
    const fs::path& root() const { return root_; }

private:
    Engine& engine_;
    fs::path root_;
    const NodeTestRecord& record_;
    NodeSignals signals_;
    double clock_ = 100.0;
};

int outputNode(GraphDocument& graph) {
    for (const GraphNode& node : graph.nodes) {
        if (node.type == "output") {
            return node.id;
        }
    }
    return graph.addNode("output", 900.0f, 0.0f);
}

void setConstant(GraphDocument& graph, int node, size_t index, float value) {
    const NodeSpec* spec = findNodeSpec(graph.find(node)->type);
    graph.setValue(node, spec->inputs.size() + index, value);
}

void showNumbers(GraphDocument& graph, const std::vector<std::pair<int, int>>& numbers) {
    const int colour = graph.addNode("makecolour", 700.0f, 0.0f);
    for (size_t i = 0; i < numbers.size() && i < 3; ++i) {
        graph.connect(numbers[i].first, numbers[i].second, colour, static_cast<int>(i));
    }
    graph.connect(colour, 0, outputNode(graph), 0);
}

const char* kSoundShader =
    "/*{\"INPUTS\":[{\"NAME\":\"sound\",\"TYPE\":\"audio\"},{\"NAME\":\"bars\",\"TYPE\":\"audioFFT\",\"MAX\":4}]}*/\n"
    "void main() {\n"
    "    vec2 p = isf_FragNormCoord;\n"
    "    gl_FragColor = vec4(IMG_NORM_PIXEL(sound, vec2(p.x, 0.0)).r, IMG_NORM_PIXEL(bars, vec2(p.x, 0.5)).r, float(IMG_SIZE(bars).x) / 255.0, 1.0);\n"
    "}\n";

const char* kEventShader =
    "/*{\"INPUTS\":[{\"NAME\":\"hit\",\"TYPE\":\"event\"}],\"PASSES\":[{\"TARGET\":\"count\",\"PERSISTENT\":true,\"FLOAT\":true},{}]}*/\n"
    "void main() {\n"
    "    if (PASSINDEX == 0) { gl_FragColor = vec4(IMG_THIS_NORM_PIXEL(count).r + (hit ? 0.1 : 0.0), 0.0, 0.0, 1.0); }\n"
    "    else { gl_FragColor = vec4(IMG_THIS_NORM_PIXEL(count).r, 0.0, 0.0, 1.0); }\n"
    "}\n";

const char* kDateShader =
    "/*{\"INPUTS\":[]}*/\n"
    "void main() { gl_FragColor = vec4(DATE.y / 12.0, DATE.z / 31.0, DATE.w / 86400.0, 1.0); }\n";

const char* kToyDate = "void mainImage(out vec4 c, in vec2 p) { c = vec4((iDate.y + 1.0) / 12.0, iDate.z / 31.0, iDate.w / 86400.0, 1.0); }\n";
const char* kToyDatePasses =
    "#pragma nyrexvj buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4((iDate.y + 1.0) / 12.0, iDate.z / 31.0, iDate.w / 86400.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = texture(iChannel0, p / iResolution.xy); }\n";

void testShaderSoundAndClock(NodeRun& run) {
    const int sound = run.addShader("nt_sound.fs", kSoundShader);
    run.clear();
    for (int i = 0; i < kSpectrumBins; ++i) {
        run.sound.wave[static_cast<size_t>(i)] = i < 64 ? 0.25f : 0.75f;
        run.sound.spectrum[static_cast<size_t>(i)] = i < 32 ? 0.2f : (i < 64 ? 0.4f : (i < 96 ? 0.6f : 0.8f));
    }
    run.place(0, sound);
    run.step(3);
    run.expect("ISF audio shows the wave and audioFFT the bands, left", run.pixel(0.125), {64, 51, 4}, 3);
    run.expect("ISF audio shows the wave and audioFFT the bands, right", run.pixel(0.875), {191, 204, 4}, 3);

    const int event = run.addShader("nt_event.fs", kEventShader);
    run.clear();
    run.place(0, event);
    run.step(3);
    const int before = run.pixel()[0];
    ClipPlayback& playback = run.engine().comp.layers[0].playback[0];
    playback.values[0] = 1.0f;
    run.step(12);
    const int held = run.pixel()[0];
    playback.values[0] = 0.0f;
    run.step(2);
    playback.values[0] = 1.0f;
    run.step(5);
    const int again = run.pixel()[0];
    run.check("an ISF event is one pulse for each press", before == 0 && std::abs(held - 26) <= 2 && std::abs(again - 51) <= 2, "before " + std::to_string(before) + ", held for 12 frames " + std::to_string(held) + ", second press " + std::to_string(again));

    const WallClock now = wallClockAt(std::chrono::system_clock::now());
    const std::array<float, 4> date = wallClockDate(now);
    const Rgb wanted{byteOf(date[1] / 12.0f), byteOf(date[2] / 31.0f), byteOf(date[3] / 86400.0f)};
    for (const auto& item : std::vector<std::pair<std::string, const char*>>{{"nt_date.fs", kDateShader}, {"nt_toydate.glsl", kToyDate}, {"nt_toydate2.glsl", kToyDatePasses}}) {
        const int clip = run.addShader(item.first, item.second);
        run.clear();
        run.place(0, clip);
        run.step(3);
        run.expect("the date and time of " + item.first + " are the real ones", run.pixel(), wanted, 2);
    }
}

const char* kRedClip = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kBlackClip = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 0.0, 1.0); }\n";

void testDatamosh(NodeRun& run, int red, int black) {
    const int effect = effectIndexByName("Datamosh");
    std::array<int, 3> left{};
    const std::array<int, 3> rates{30, 60, 144};
    for (size_t i = 0; i < rates.size(); ++i) {
        run.clear();
        run.engine().resetFeedback();
        EffectSlot& slot = run.engine().comp.layers[0].fx[0];
        setEffect(slot, effect);
        slot.params[0] = 1.0f;
        slot.params[3] = 0.0f;
        run.place(0, red);
        run.step(rates[i] / 2, 1.0 / rates[i]);
        run.place(0, black);
        run.step(rates[i], 1.0 / rates[i]);
        int sum = 0;
        for (int x = 1; x < 8; ++x) {
            sum += run.pixel(static_cast<double>(x) / 8.0, 0.5)[0];
        }
        left[i] = sum / 7;
    }
    const int spread = *std::max_element(left.begin(), left.end()) - *std::min_element(left.begin(), left.end());
    run.check("Datamosh holds for a time and not for a number of frames", spread <= 12 && left[1] > 15 && left[1] < 140, "one second after the cut: " + std::to_string(left[0]) + " at 30 fps, " + std::to_string(left[1]) + " at 60 fps, " + std::to_string(left[2]) + " at 144 fps");
}

void testFreeAnimation(NodeRun& run, int red) {
    GraphDocument graph = newGraph("nt free");
    const int control = graph.addNode("control", 0.0f, 0.0f);
    graph.controls[0].label = "Level";
    showNumbers(graph, {{control, 0}, {control, 0}, {control, 0}});
    const int effect = run.addEffect("nt free", graph);
    run.clear();
    EffectSlot& slot = run.engine().comp.layers[0].fx[0];
    setEffect(slot, effect);
    ParamAnimation& anim = slot.animations[0];
    anim.source = AnimTime;
    anim.seconds = 1.0f;
    run.engine().comp.layers[0].speed = 0.0f;
    run.place(0, red);
    run.step(2);
    std::array<int, 3> seen{};
    for (int& value : seen) {
        value = run.pixel()[0];
        run.step(13);
    }
    run.check("an animation that runs all the time goes on while the clip stands still", std::abs(seen[0] - seen[1]) > 15 && std::abs(seen[1] - seen[2]) > 15, std::to_string(seen[0]) + ", " + std::to_string(seen[1]) + ", " + std::to_string(seen[2]));
}

GraphDocument signalGraph(GraphMode mode, const std::string& picture) {
    GraphDocument graph = mode == GraphMode::Transition ? newTransitionGraph("nt") : (mode == GraphMode::Mixer ? newMixerGraph("nt") : (mode == GraphMode::Source ? newSourceGraph("nt") : newGraph("nt")));
    const int macro = graph.addNode("macro", 0.0f, 0.0f);
    setConstant(graph, macro, 0, 9.0f);
    const int note = graph.addNode("midi_note", 0.0f, 0.0f);
    setConstant(graph, note, 0, 62.0f);
    setConstant(graph, note, 1, 4.0f);
    const int image = graph.addNode("image", 0.0f, 0.0f);
    graph.find(image)->code = picture;
    const int parts = graph.addNode("split", 0.0f, 0.0f);
    graph.connect(image, 0, parts, 0);
    const int colour = graph.addNode("makecolour", 0.0f, 0.0f);
    graph.connect(macro, 0, colour, 0);
    graph.connect(note, 1, colour, 1);
    graph.connect(parts, 2, colour, 2);
    const int output = outputNode(graph);
    const GraphLink before = *graph.linkInto(output, 0);
    const int nothing = graph.addNode("multiply", 0.0f, 0.0f);
    graph.connect(before.fromNode, before.fromPort, nothing, 0);
    graph.setValue(nothing, 1, 0.0f);
    const int sum = graph.addNode("add", 0.0f, 0.0f);
    graph.connect(colour, 0, sum, 0);
    graph.connect(nothing, 0, sum, 1);
    const int solid = graph.addNode("makecoloura", 0.0f, 0.0f);
    graph.connect(sum, 0, solid, 0);
    graph.connect(solid, 0, output, 0);
    return graph;
}

void testLiveInputsInEveryKind(NodeRun& run, int red, int black) {
    const fs::path picture = run.root() / "media" / "nt_blue.png";
    std::vector<unsigned char> blue(16 * 16 * 4, 0);
    for (size_t i = 0; i < blue.size(); i += 4) {
        blue[i + 2] = 200;
        blue[i + 3] = 255;
    }
    stbi_write_png(picture.string().c_str(), 16, 16, 4, blue.data(), 64);
    const std::string path = picture.string();
    const Rgb wanted{byteOf(0.4f), 100, 200};
    const auto feed = [&]() {
        run.engine().comp.modulators.macros[8] = 0.4f;
        run.signals().midi(MidiMessage{0x93, 62, 100, 0.0});
    };
    const Rgb seenWanted{wanted[0], byteOf(100.0f / 127.0f), wanted[2]};
    const auto settle = [&]() {
        for (int i = 0; i < 60; ++i) {
            run.step(1);
            if (run.pixel()[2] > 150) {
                break;
            }
        }
        run.step(2);
    };

    GraphDocument plain = signalGraph(GraphMode::Effect, path);
    run.clear();
    feed();
    setEffect(run.engine().comp.layers[0].fx[0], run.addEffect("nt plain", plain));
    run.place(0, red);
    settle();
    run.expect("macro, MIDI note and picture file in an effect", run.pixel(), seenWanted, 2);

    GraphDocument passes = signalGraph(GraphMode::Effect, path);
    const int output = outputNode(passes);
    const GraphLink before = *passes.linkInto(output, 0);
    const int pass = passes.addNode("pass", 0.0f, 0.0f);
    passes.connect(before.fromNode, before.fromPort, pass, 0);
    passes.connect(pass, 0, output, 0);
    run.clear();
    feed();
    setEffect(run.engine().comp.layers[0].fx[0], run.addEffect("nt passes", passes));
    run.place(0, red);
    settle();
    run.expect("macro, MIDI note and picture file in an effect with passes", run.pixel(), seenWanted, 2);

    const CompiledGraph source = compileGraph(signalGraph(GraphMode::Source, path));
    run.clear();
    feed();
    run.place(0, run.addShader("nt_source.glsl", source.shaderFile));
    settle();
    run.expect("macro, MIDI note and picture file in a source", run.pixel(), seenWanted, 2);

    const CompiledGraph mixer = compileGraph(signalGraph(GraphMode::Mixer, path));
    std::array<float, kParamCount> controls{};
    run.engine().setMixer("nt mixer", mixer.glsl, controls, mixer.firstError(), mixer.inputs);
    run.clear();
    feed();
    run.place(0, red);
    run.place(1, black);
    run.engine().comp.layers[1].mixer = "nt mixer";
    settle();
    run.expect("macro, MIDI note and picture file in a mixer", run.pixel(), seenWanted, 2);
    run.check("the mixer has no error", run.engine().mixerError("nt mixer").empty(), run.engine().mixerError("nt mixer"));

    const CompiledTransition transition = compileTransitionGraph(signalGraph(GraphMode::Transition, path), "nt_transition");
    run.addShader("nt_transition.glsl", transition.source);
    refreshCustomTransitions();
    run.clear();
    feed();
    run.useTransition(transitionClipName("nt_transition"), 4.0f);
    run.place(0, red);
    run.step(30);
    run.engine().switchDeck(1);
    run.place(0, black);
    feed();
    settle();
    run.expect("macro, MIDI note and picture file in a transition", run.pixel(), seenWanted, 2);
    run.check("the transition has no error", run.engine().customTransitionError(transitionClipName("nt_transition")).empty(), run.engine().customTransitionError(transitionClipName("nt_transition")));
    run.step(300);
    run.engine().switchDeck(0);
    run.step(300);
}

void testTextNode(NodeRun& run, int black) {
    GraphDocument graph = newGraph("nt text");
    const int text = graph.addNode("text_picture", 0.0f, 0.0f);
    graph.find(text)->code = "MMMMM";
    setConstant(graph, text, 0, 0.5f);
    setConstant(graph, text, 2, 0.0f);
    setConstant(graph, text, 3, 1.0f);
    setConstant(graph, text, 4, 0.25f);
    const int second = graph.addNode("text_picture", 0.0f, 0.0f);
    graph.find(second)->code = "IIIII";
    setConstant(graph, second, 1, 0.0f);
    setConstant(graph, second, 3, 0.0f);
    setConstant(graph, second, 4, 0.0f);
    const int sum = graph.addNode("add", 0.0f, 0.0f);
    graph.connect(text, 0, sum, 0);
    graph.connect(second, 0, sum, 1);
    const int pass = graph.addNode("pass", 0.0f, 0.0f);
    graph.connect(sum, 0, pass, 0);
    graph.connect(pass, 0, outputNode(graph), 0);
    run.clear();
    setEffect(run.engine().comp.layers[0].fx[0], run.addEffect("nt text", graph));
    run.place(0, black);
    int green = 0;
    int red = 0;
    int redLeft = 0;
    int other = 0;
    for (int tries = 0; tries < 200 && (green == 0 || red == 0); ++tries) {
        run.step(1);
        if (tries % 10 != 9) {
            continue;
        }
        std::vector<unsigned char> bytes;
        int width = 0;
        int height = 0;
        run.engine().readOutput(bytes, width, height);
        green = red = redLeft = other = 0;
        for (size_t i = 0; i + 3 < bytes.size(); i += 4) {
            const int x = static_cast<int>((i / 4) % static_cast<size_t>(std::max(width, 1)));
            if (bytes[i + 1] > 200 && bytes[i] < 60) {
                ++green;
                other += std::abs(static_cast<int>(bytes[i + 2]) - 64) > 12 && bytes[i + 1] > 250 ? 1 : 0;
            }
            if (bytes[i] > 200 && bytes[i + 1] < 60) {
                ++red;
                redLeft += x < width / 2 ? 1 : 0;
            }
        }
    }
    run.check("two text nodes with their own colour, size and alignment in one effect with a pass", green > 2000 && red > 100 && redLeft == red && other == 0, std::to_string(green) + " green pixels, " + std::to_string(red) + " red pixels, " + std::to_string(redLeft) + " of them on the left, " + std::to_string(other) + " of another colour");
}

struct Macros final : NodeSignalSource {
    Engine* engine = nullptr;
    NodeSignalValue nodeSignal(const NodeSignal& signal) override { return engine->nodeSignal(signal); }
};

float wavelike(int frame) {
    const float x = static_cast<float>(frame) * 0.37f;
    return std::clamp(0.5f + 0.5f * std::sin(x) * std::cos(x * 0.31f), 0.0f, 1.0f);
}

void compareMemory(NodeRun& run, int black, const std::string& name, const std::string& type, const std::vector<std::pair<size_t, float>>& values, const std::array<int, 3>& ports, float scale) {
    GraphDocument graph = newGraph("nt " + name);
    const int macro = graph.addNode("macro", 0.0f, 0.0f);
    const int other = graph.addNode("macro", 0.0f, 0.0f);
    setConstant(graph, other, 0, 2.0f);
    const int node = graph.addNode(type, 0.0f, 0.0f);
    for (const auto& value : values) {
        graph.setValue(node, value.first, value.second);
    }
    graph.connect(macro, 0, node, 0);
    if (type == "sample_hold") {
        graph.connect(other, 0, node, 1);
    }
    std::vector<std::pair<int, int>> shown;
    for (const int port : ports) {
        const int small = graph.addNode("multiply", 0.0f, 0.0f);
        graph.connect(node, port, small, 0);
        graph.setValue(small, 1, scale);
        shown.push_back({small, 0});
    }
    showNumbers(graph, shown);
    const int effect = run.addEffect("nt " + name, graph);
    run.clear();
    setEffect(run.engine().comp.layers[0].fx[0], effect);
    run.place(0, black);
    NodeValues values2;
    values2.prepare(graph, "");
    Macros source;
    source.engine = &run.engine();
    int worst = 0;
    std::string where;
    for (int frame = 0; frame < 48; ++frame) {
        run.engine().comp.modulators.macros[0] = wavelike(frame);
        run.engine().comp.modulators.macros[1] = frame % 11 < 5 ? 0.0f : 1.0f;
        run.step(1, 1.0 / 30.0);
        NodeValueInput input;
        input.delta = 1.0f / 30.0f;
        input.signals = &source;
        values2.step(input);
        const Rgb seen = run.pixel();
        for (size_t c = 0; c < 3; ++c) {
            const NodeValue* wanted = values2.output(node, ports[c]);
            const int off = wanted == nullptr ? 999 : std::abs(seen[c] - byteOf(wanted->v[0] * scale));
            if (off > worst) {
                worst = off;
                where = "frame " + std::to_string(frame) + " got " + std::to_string(seen[c]) + " expected " + (wanted == nullptr ? std::string("nothing") : std::to_string(byteOf(wanted->v[0] * scale)));
            }
        }
    }
    run.check(name + " gives the same numbers on the graphics card and in the editor", worst <= 2, worst == 0 ? std::string("48 frames equal") : "largest difference " + std::to_string(worst) + " of 255, " + where);
}

void testMemory(NodeRun& run, int red, int black) {
    compareMemory(run, black, "Smooth", "smooth_value", {{1, 0.3f}, {2, 0.9f}}, {0, 0, 0}, 1.0f);
    compareMemory(run, black, "Envelope Follower", "envelope", {{1, 0.05f}, {2, 0.8f}, {3, 0.1f}}, {0, 0, 0}, 1.0f);
    compareMemory(run, black, "Sample and Hold", "sample_hold", {}, {0, 0, 0}, 1.0f);
    compareMemory(run, black, "Counter", "counter", {{2, 5.0f}}, {0, 1, 1}, 0.2f);
    compareMemory(run, black, "Trigger", "trigger", {{1, 0.6f}, {3, 0.1f}, {4, 0.2f}}, {0, 1, 2}, 0.5f);

    GraphDocument graph = newGraph("nt uses");
    const int control = graph.addNode("control", 0.0f, 0.0f);
    graph.controls[0].label = "Pulse";
    graph.controls[0].value = 0.0f;
    const int keep = graph.addNode("counter", 0.0f, 0.0f);
    setConstant(graph, keep, 0, 0.0f);
    const int fresh = graph.addNode("counter", 0.0f, 0.0f);
    setConstant(graph, fresh, 0, 0.0f);
    setConstant(graph, fresh, 1, 1.0f);
    std::vector<std::pair<int, int>> shown;
    for (const int counter : {keep, fresh}) {
        graph.connect(control, 0, counter, 0);
        const int small = graph.addNode("multiply", 0.0f, 0.0f);
        graph.connect(counter, 0, small, 0);
        graph.setValue(small, 1, 0.1f);
        shown.push_back({small, 0});
    }
    showNumbers(graph, shown);
    const int effect = run.addEffect("nt uses", graph);
    run.clear();
    Composition& comp = run.engine().comp;
    for (int l = 0; l < 2; ++l) {
        setEffect(comp.layers[static_cast<size_t>(l)].fx[0], effect);
        run.place(l, l == 0 ? red : black);
    }
    run.step(2);
    const auto pulse = [&](int layer) {
        comp.layers[static_cast<size_t>(layer)].fx[0].params[0] = 1.0f;
        run.step(2);
        comp.layers[static_cast<size_t>(layer)].fx[0].params[0] = 0.0f;
        run.step(2);
    };
    for (int i = 0; i < 3; ++i) {
        pulse(0);
    }
    pulse(1);
    comp.layers[1].bypass = true;
    run.step(1);
    const Rgb first = run.pixel();
    comp.layers[1].bypass = false;
    run.step(1);
    const Rgb second = run.pixel();
    run.check("the same effect on two layers counts on its own", std::abs(first[0] - 77) <= 2 && std::abs(second[0] - 26) <= 2, "layer 1 shows " + text(first) + ", layer 2 shows " + text(second));
    comp.layers[1].bypass = true;
    comp.layers[0].cells[1] = black;
    run.engine().trigger(0, 1);
    run.step(2);
    const Rgb after = run.pixel();
    run.check("Reset on clip start goes back to 0 and Keep running does not", std::abs(after[0] - 77) <= 2 && after[1] <= 1, "after the next clip " + text(after));
    const Composition loaded = comp;
    run.engine().applyComposition(loaded);
    run.step(3);
    const Rgb opened = run.pixel();
    run.check("loading a show starts every memory again", opened[0] <= 1 && opened[1] <= 1, "after loading " + text(opened));
}

int litPixels(NodeRun& run) {
    std::vector<unsigned char> bytes;
    int width = 0;
    int height = 0;
    run.engine().readOutput(bytes, width, height);
    int lit = 0;
    for (size_t i = 0; i + 3 < bytes.size(); i += 4) {
        lit += std::max({bytes[i], bytes[i + 1], bytes[i + 2]}) > 200 ? 1 : 0;
    }
    return lit;
}

void testChangesWhileRunning(NodeRun& run, int red, int black) {
    constexpr int kPatience = 600;
    const auto wait = [&run]() {
        run.step(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    };
    GraphDocument counting = newGraph("nt kept");
    const int control = counting.addNode("control", 0.0f, 0.0f);
    counting.controls[0].label = "Pulse";
    counting.controls[0].value = 0.0f;
    const int counter = counting.addNode("counter", 0.0f, 0.0f);
    setConstant(counting, counter, 0, 0.0f);
    counting.connect(control, 0, counter, 0);
    const int small = counting.addNode("multiply", 0.0f, 0.0f);
    counting.connect(counter, 0, small, 0);
    counting.setValue(small, 1, 0.1f);
    showNumbers(counting, {{small, 0}});
    run.clear();
    const auto slot = [&run]() -> EffectSlot& { return run.engine().comp.layers[0].fx[0]; };
    setEffect(slot(), run.addEffect("nt kept", counting));
    run.place(0, black);
    run.step(2);
    for (int i = 0; i < 3; ++i) {
        slot().params[0] = 1.0f;
        run.step(2);
        slot().params[0] = 0.0f;
        run.step(2);
    }
    const Rgb before = run.pixel();
    counting.find(counter)->x += 64.0f;
    run.addEffect("nt kept", counting);
    run.step(2);
    const Rgb after = run.pixel();
    run.check("moving a node of a running effect keeps its memory", std::abs(before[0] - 77) <= 2 && std::abs(after[0] - before[0]) <= 1, "before " + text(before) + ", after " + text(after));

    const auto paint = [](float green) {
        GraphDocument graph = newGraph("nt live");
        const int colour = graph.addNode("colour", 0.0f, 0.0f);
        setConstant(graph, colour, 0, 0.0f);
        setConstant(graph, colour, 1, green);
        setConstant(graph, colour, 2, 0.0f);
        graph.connect(colour, 0, outputNode(graph), 0);
        return graph;
    };
    run.clear();
    run.engine().setAsyncPrograms(true);
    setEffect(slot(), run.addEffect("nt live", paint(0.4f)));
    run.place(0, red);
    Rgb now{255, 0, 0};
    for (int i = 0; i < kPatience && now[0] > 1; ++i) {
        wait();
        now = run.pixel();
    }
    run.check("an effect that is compiled in the background comes in", now[0] <= 1 && std::abs(now[1] - 102) <= 2, text(now));
    run.addEffect("nt live", paint(0.8f));
    int bare = 0;
    for (int i = 0; i < kPatience && now[1] < 200; ++i) {
        wait();
        now = run.pixel();
        bare += now[0] > 1 ? 1 : 0;
    }
    run.check("a changed effect never shows the layer without it", now[1] >= 200 && bare == 0, text(now) + ", " + std::to_string(bare) + " bare frames");

    const auto title = [](float blue) {
        GraphDocument graph = newGraph("nt title");
        const int node = graph.addNode("text_picture", 0.0f, 0.0f);
        graph.find(node)->code = "MMMMM";
        setConstant(graph, node, 0, 0.5f);
        setConstant(graph, node, 2, 1.0f - blue);
        setConstant(graph, node, 3, 0.0f);
        setConstant(graph, node, 4, blue);
        graph.connect(node, 0, outputNode(graph), 0);
        return graph;
    };
    run.clear();
    setEffect(slot(), run.addEffect("nt title", title(0.0f)));
    run.place(0, black);
    int lit = 0;
    for (int i = 0; i < kPatience && lit < 1000; ++i) {
        wait();
        lit = litPixels(run);
    }
    run.addEffect("nt title", title(1.0f));
    int empty = 0;
    for (int i = 0; i < 60; ++i) {
        wait();
        empty += litPixels(run) < lit / 2 ? 1 : 0;
    }
    run.check("a changed text never leaves a gap", lit >= 1000 && empty == 0, std::to_string(lit) + " lit pixels, " + std::to_string(empty) + " empty frames");
    run.engine().setAsyncPrograms(false);
    run.clear();
}

void testPicturesInTurns(NodeRun& run, int black) {
    constexpr int kTitles = 10;
    constexpr int kPatience = 40;
    run.clear();
    run.place(0, black);
    const auto slot = [&run]() -> EffectSlot& { return run.engine().comp.layers[0].fx[0]; };
    std::vector<int> effects;
    for (int i = 0; i < kTitles; ++i) {
        const std::string name = "nt turn " + std::to_string(i);
        GraphDocument graph = newGraph(name);
        const int node = graph.addNode("text_picture", 0.0f, 0.0f);
        graph.find(node)->code = "MM" + std::to_string(i) + "MM";
        setConstant(graph, node, 0, 0.5f);
        graph.connect(node, 0, outputNode(graph), 0);
        effects.push_back(run.addEffect(name, graph));
    }
    int shown = 0;
    for (const int effect : effects) {
        setEffect(slot(), effect);
        int lit = 0;
        for (int i = 0; i < kPatience && lit < 1000; ++i) {
            run.step(1);
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            lit = litPixels(run);
        }
        shown += lit >= 1000 ? 1 : 0;
    }
    slot() = EffectSlot{};
    run.step(45);
    setEffect(slot(), effects.front());
    run.step(1);
    const int back = litPixels(run);
    run.check("a text that takes turns with nine others is there at once when it comes back", shown == kTitles && back >= 1000, std::to_string(shown) + " texts shown, " + std::to_string(back) + " lit pixels in the first frame");
    run.clear();
}

void testMonitor(NodeRun& run, int red) {
    int looked = 0;
    std::string broken;
    std::vector<std::pair<std::string, GraphDocument>> graphs;
    for (const ExampleGraph& example : exampleGraphs()) {
        graphs.push_back({example.name, example.build()});
    }
    run.clear();
    run.place(0, red);
    run.step(2);
    for (const auto& entry : graphs) {
        std::vector<MonitorPlace> places;
        for (const GraphNode& node : entry.second.nodes) {
            MonitorPlace place;
            place.node = node.id;
            places.push_back(place);
        }
        for (const GraphDocument& body : entry.second.subgraphs) {
            for (const GraphNode& node : body.nodes) {
                MonitorPlace place;
                place.node = node.id;
                place.body = body.name;
                places.push_back(place);
            }
        }
        for (const MonitorPlace& place : places) {
            const CompiledGraph made = compileMonitorFile(entry.second, place);
            std::string error = made.firstError();
            const int effect = made.ok ? setMonitorEffect(made.shaderFile, made.hash, error) : -1;
            if (effect >= 0) {
                run.engine().syncEffects();
                run.engine().reloadNodeEffects({static_cast<size_t>(effect)});
                error = run.engine().effectError(effect);
            }
            ++looked;
            if (effect < 0 || !error.empty()) {
                broken += entry.first + " node " + std::to_string(place.node) + ": " + error.substr(0, 160) + "; ";
            }
        }
    }
    run.check("the monitor can show every node of every example, also inside groups", broken.empty() && looked > 120, std::to_string(looked) + " nodes" + (broken.empty() ? std::string() : ", broken: " + broken.substr(0, 1200)));
}

bool sampleNode(NodeRun& run, const GraphDocument& graph, const MonitorPlace& place, NodeMonitorRequest request, std::array<float, 4>& value, std::string& error) {
    const CompiledGraph made = compileMonitorFile(graph, place);
    if (!made.ok) {
        error = made.firstError();
        return false;
    }
    request.effect = setMonitorEffect(made.shaderFile, made.hash, error);
    if (request.effect < 0) {
        return false;
    }
    run.engine().syncEffects();
    run.engine().reloadNodeEffects({static_cast<size_t>(request.effect)});
    request.hash = made.hash;
    request.mode = graph.mode;
    request.type = made.shown;
    for (int frame = 0; frame < 6; ++frame) {
        run.engine().requestNodeMonitor(request);
        run.step(1, 0.0);
    }
    run.engine().requestNodeMonitor(request);
    const NodeMonitorState& monitor = run.engine().nodeMonitor();
    error = monitor.error;
    value = monitor.sample;
    return monitor.ready && monitor.sampled && monitor.sampleHash == made.hash;
}

void testNumbersAgainstTheCard(NodeRun& run, int red) {
    run.clear();
    run.place(0, red);
    for (int i = 0; i < kSpectrumBins; ++i) {
        run.sound.spectrum[static_cast<size_t>(i)] = 0.5f + 0.4f * std::sin(static_cast<float>(i) * 0.2f);
        run.sound.wave[static_cast<size_t>(i)] = 0.5f + 0.3f * std::cos(static_cast<float>(i) * 0.11f);
    }
    run.sound.bass = 0.62f;
    run.sound.mid = 0.31f;
    run.sound.high = 0.17f;
    run.sound.level = 0.44f;
    run.sound.kick = 0.9f;
    run.signals().midi(MidiMessage{0xE0, 0, 0x60, 0.0});
    run.step(2);
    int compared = 0;
    std::string wrong;
    for (const NodeSpec& spec : nodeCatalogue()) {
        if (!nodeScopeAllowed(spec, GraphMode::Effect) || spec.outputs.empty() || spec.isOutput || spec.memory || isBoundaryInType(spec.id) || spec.scope == 3) {
            continue;
        }
        GraphDocument graph = newGraph("nt value");
        const int node = graph.addNode(spec.id, 0.0f, 0.0f);
        const int audio = graph.addNode("audio", 0.0f, 0.0f);
        const int colour = graph.addNode("colour", 0.0f, 0.0f);
        setConstant(graph, colour, 0, 0.2f);
        setConstant(graph, colour, 1, 0.7f);
        setConstant(graph, colour, 2, 0.45f);
        const int vector = graph.addNode("vector2", 0.0f, 0.0f);
        setConstant(graph, vector, 0, 0.3f);
        setConstant(graph, vector, 1, -0.6f);
        for (size_t k = 0; k < spec.inputs.size(); ++k) {
            const PortSpec& port = spec.inputs[k];
            if (port.type == PortType::Vec2) {
                graph.connect(vector, 0, node, static_cast<int>(k));
            } else if (port.type == PortType::Vec3 || port.type == PortType::Vec4 || port.generic) {
                graph.connect(colour, 0, node, static_cast<int>(k));
            } else {
                graph.connect(audio, static_cast<int>(k % 5), node, static_cast<int>(k));
            }
        }
        for (size_t o = 0; o < spec.outputs.size(); ++o) {
            NodeValues editor;
            editor.prepare(graph, "");
            Macros source;
            source.engine = &run.engine();
            NodeValueInput input;
            input.time = run.engine().time();
            input.beat = run.engine().beat();
            input.audio = &run.engine().audio();
            input.flux = run.engine().spectralFlux();
            input.signals = &source;
            editor.step(input);
            const NodeValue* shown = editor.output(node, static_cast<int>(o));
            if (shown == nullptr) {
                continue;
            }
            const NodeValue wanted = *shown;
            MonitorPlace place;
            place.node = node;
            place.port = static_cast<int>(o);
            std::array<float, 4> value{};
            std::string error;
            if (!sampleNode(run, graph, place, NodeMonitorRequest{}, value, error)) {
                wrong += std::string(spec.id) + " (no value " + error.substr(0, 100) + ") ";
                continue;
            }
            ++compared;
            const float slack = std::string(spec.id) == "clock" ? 2.0f : 0.004f;
            for (int c = 0; c < wanted.components; ++c) {
                const float expected = wanted.v[static_cast<size_t>(c)];
                const float seen = value[static_cast<size_t>(c)];
                if (std::fabs(expected - seen) > slack * std::max(1.0f, std::fabs(expected))) {
                    wrong += std::string(spec.id) + "." + std::to_string(o) + " editor " + std::to_string(expected) + " card " + std::to_string(seen) + "; ";
                    break;
                }
            }
        }
    }
    run.check("the live numbers of the editor are the ones of the graphics card", wrong.empty() && compared > 70, std::to_string(compared) + " outputs compared" + (wrong.empty() ? std::string() : ", different: " + wrong.substr(0, 1500)));

    std::array<float, 4> value{};
    std::string error;
    GraphDocument uv = newGraph("nt probe");
    MonitorPlace place;
    place.node = uv.addNode("uv", 0.0f, 0.0f);
    NodeMonitorRequest request;
    request.probeX = 0.25f;
    request.probeY = 0.75f;
    const bool read = sampleNode(run, uv, place, request, value, error);
    run.check("the monitor gives the value of the point that was clicked", read && std::fabs(value[0] - 0.25f) < 0.01f && std::fabs(value[1] - 0.75f) < 0.01f, std::to_string(value[0]) + ", " + std::to_string(value[1]) + " " + error);

    GraphDocument picture = newGraph("nt picture");
    place.node = picture.nodes.front().type == "picture" ? picture.nodes.front().id : picture.addNode("picture", 0.0f, 0.0f);
    request = NodeMonitorRequest{};
    request.layer = 0;
    const bool own = sampleNode(run, picture, place, request, value, error);
    run.check("the monitor shows the clip of the selected layer", own && value[0] > 0.98f && value[1] < 0.02f && value[2] < 0.02f, std::to_string(value[0]) + ", " + std::to_string(value[1]) + ", " + std::to_string(value[2]) + " " + error);

    GraphDocument fade = newTransitionGraph("nt fade");
    place = MonitorPlace{};
    for (const GraphNode& node : fade.nodes) {
        place.node = node.type == "output" ? node.id : place.node;
    }
    request.progress = 0.0f;
    const bool start = sampleNode(run, fade, place, request, value, error);
    run.check("the monitor of a transition starts with the layer", start && value[0] > 0.98f && value[1] < 0.02f, std::to_string(value[0]) + ", " + std::to_string(value[1]) + " " + error);
    for (int i = 0; i < static_cast<int>(kNodeMonitorIdleFrames) + 5; ++i) {
        run.step(1);
    }
    run.check("the monitor gives its memory back when it is closed", run.engine().nodeMonitor().raw.fbo == 0 && run.engine().nodeMonitor().view.fbo == 0, "released");
}

void drawExamples(NodeRun& run, const fs::path& folder) {
    std::error_code ec;
    fs::create_directories(folder, ec);
    const int plasma = clipIndexByName("Plasma");
    const int tunnel = clipIndexByName("Tunnel");
    for (const ExampleGraph& example : exampleGraphs()) {
        run.clear();
        run.engine().resetFeedback();
        const GraphDocument graph = example.build();
        const std::string name = std::string("example ") + example.name;
        for (int i = 0; i < kSpectrumBins; ++i) {
            run.sound.spectrum[static_cast<size_t>(i)] = std::clamp(0.95f * std::exp(-static_cast<float>(i) * 0.022f) * (0.65f + 0.35f * std::sin(static_cast<float>(i) * 0.63f)), 0.0f, 1.0f);
        }
        run.sound.bass = 0.8f;
        run.sound.kick = 0.6f;
        run.sound.level = 0.6f;
        run.place(0, plasma);
        if (example.mode == GraphMode::Effect) {
            setEffect(run.engine().comp.layers[0].fx[0], run.addEffect(name, graph));
        } else if (example.mode == GraphMode::Source) {
            run.place(0, run.addShader(name + ".glsl", compileGraph(graph).shaderFile));
        } else if (example.mode == GraphMode::Mixer) {
            const CompiledGraph made = compileGraph(graph);
            std::array<float, kParamCount> controls{};
            for (size_t i = 0; i < controls.size(); ++i) {
                controls[i] = graph.controls[i].value;
            }
            run.engine().setMixer(name, made.glsl, controls, made.firstError(), made.inputs);
            run.place(1, tunnel);
            run.engine().comp.layers[1].mixer = name;
        } else {
            run.addShader("example_transition.glsl", compileTransitionGraph(graph, "example_transition").source);
            refreshCustomTransitions();
            run.useTransition(transitionClipName("example_transition"), 2.0f);
            run.step(10);
            run.engine().switchDeck(1);
            run.place(0, tunnel);
            run.step(60);
            run.writePicture(folder / (std::string(example.name) + ".png"));
            run.step(200);
            run.engine().switchDeck(0);
            run.step(200);
            continue;
        }
        for (int i = 0; i < 100; ++i) {
            if (i == 60 || i == 80) {
                run.signals().midi(MidiMessage{0x90, i == 60 ? 55 : 67, 110, 0.0});
            }
            run.step(1);
        }
        run.writePicture(folder / (std::string(example.name) + ".png"));
        std::vector<unsigned char> bytes;
        int width = 0;
        int height = 0;
        run.engine().readOutput(bytes, width, height);
        size_t lit = 0;
        for (size_t i = 0; i + 3 < bytes.size(); i += 4) {
            lit += bytes[i] + bytes[i + 1] + bytes[i + 2] > 40 ? 1 : 0;
        }
        run.check(name + " shows a picture", lit * 50 > bytes.size() / 4, std::to_string(lit) + " of " + std::to_string(bytes.size() / 4) + " pixels lit");
    }
}

}

void runNodeSelfTest(Engine& engine, const fs::path& root, const NodeTestRecord& record) {
    NodeRun run(engine, root, record);
    const int red = run.addShader("nt_red2.glsl", kRedClip);
    const int black = run.addShader("nt_black2.glsl", kBlackClip);
    testShaderSoundAndClock(run);
    testDatamosh(run, red, black);
    testFreeAnimation(run, red);
    testLiveInputsInEveryKind(run, red, black);
    testTextNode(run, black);
    testMemory(run, red, black);
    testChangesWhileRunning(run, red, black);
    testPicturesInTurns(run, black);
    testMonitor(run, red);
    testNumbersAgainstTheCard(run, red);
    const char* folder = std::getenv("NYREXVJ_NODE_PICTURES");
    drawExamples(run, folder != nullptr ? fs::path(folder) : root / "node_pictures");
    run.clear();
}

}
