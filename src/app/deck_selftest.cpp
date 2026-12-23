#include "app/deck_selftest.hpp"

#include "core/composition.hpp"
#include "core/composition_shape.hpp"
#include "core/launch_quantizer.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"

#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr double kFrame = 1.0 / 60.0;

struct Color {
    int r = 0;
    int g = 0;
    int b = 0;
};

std::string show(const Color& color) {
    return std::to_string(color.r) + "," + std::to_string(color.g) + "," + std::to_string(color.b);
}

bool sameColor(const Color& a, const Color& b) {
    return std::abs(a.r - b.r) <= 6 && std::abs(a.g - b.g) <= 6 && std::abs(a.b - b.b) <= 6;
}

constexpr Color kRed{220, 0, 0};
constexpr Color kGreen{0, 200, 0};
constexpr Color kBlue{0, 0, 210};

class Rig {
public:
    Rig(Engine& engine, const DeckCheck& check) : engine_(engine), check_(check), saved_(std::make_unique<Composition>(engine.comp)) {
        const char* folder = std::getenv("NYREXVJ_DATA_DIR");
        previousFolder_ = folder != nullptr ? folder : "";
        root_ = fs::temp_directory_path() / "nyrexvj_deck_selftest";
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "media", ec);
        useFolder(utf::fromPath(root_));
        red = picture("Deck Red", kRed, 64);
        green = picture("Deck Green", kGreen, 64);
        blue = picture("Deck Blue", kBlue, 64);
    }

    ~Rig() {
        engine_.setQuantizeGrid(QuantizeGrid::Off);
        engine_.applyComposition(*saved_);
        useFolder(previousFolder_);
        std::error_code ec;
        fs::remove_all(root_, ec);
    }

    Rig(const Rig&) = delete;
    Rig& operator=(const Rig&) = delete;

    Engine& engine() { return engine_; }
    Composition& comp() { return engine_.comp; }
    fs::path media(const std::string& name) const { return root_ / "media" / utf::toPath(name); }
    void check(bool ok, const std::string& name, const std::string& detail = std::string()) const { check_(ok, "decks: " + name, detail); }

    static void paint(const fs::path& file, const Color& color, int width) {
        const int height = width * 9 / 16;
        std::vector<unsigned char> pixels;
        for (int i = 0; i < width * height; ++i) {
            pixels.push_back(static_cast<unsigned char>(color.r));
            pixels.push_back(static_cast<unsigned char>(color.g));
            pixels.push_back(static_cast<unsigned char>(color.b));
        }
        stbi_write_png(utf::fromPath(file).c_str(), width, height, 3, pixels.data(), width * 3);
    }

    int picture(const std::string& stem, const Color& color, int width) {
        paint(media(stem + ".png"), color, width);
        return find(imageClipName(stem));
    }

    int find(const std::string& clip) {
        rescanLibrary();
        engine_.syncLibrary();
        return clipIndexByName(clip);
    }

    void frame() {
        engine_.update(kFrame);
        engine_.render();
    }

    void run(double seconds) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kFrame)); ++i) {
            frame();
        }
    }

    bool wait(const std::function<bool()>& done, double seconds = 8.0) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (!done()) {
            if (std::chrono::steady_clock::now() > until) {
                return false;
            }
            frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return true;
    }

    Color centre() {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (!engine_.readOutput(pixels, width, height) || width <= 0 || height <= 0) {
            return {};
        }
        const size_t at = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4u;
        return {pixels[at], pixels[at + 1], pixels[at + 2]};
    }

    bool shows(const Color& color) {
        return wait([this, &color]() { return sameColor(centre(), color); });
    }

    std::vector<unsigned char> output() {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (!engine_.readOutput(pixels, width, height)) {
            pixels.clear();
        }
        return pixels;
    }

    void settle(int frames = 60) {
        for (int i = 0; i < frames; ++i) {
            frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    std::unique_ptr<Composition> emptyShow() {
        auto comp = std::make_unique<Composition>();
        comp->resolution = 0;
        comp->deckSettings.seconds = 0.0f;
        return comp;
    }

    bool lookAtFiles() {
        std::vector<MediaPresence> found;
        for (const MediaFileRef& ref : mediaFileRefs()) {
            found.push_back(readMediaPresence(ref));
        }
        const bool changed = applyMediaPresence(found).changed > 0;
        if (changed) {
            engine_.syncLibrary();
        }
        return changed;
    }

    int red = -1;
    int green = -1;
    int blue = -1;

private:
    static void useFolder(const std::string& path) {
#ifdef _WIN32
        _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
        if (path.empty()) {
            unsetenv("NYREXVJ_DATA_DIR");
        } else {
            setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
        }
#endif
    }

    Engine& engine_;
    const DeckCheck& check_;
    std::unique_ptr<Composition> saved_;
    std::string previousFolder_;
    fs::path root_;
};

void testLoadingAShow(Rig& rig) {
    Engine& engine = rig.engine();
    const auto first = rig.emptyShow();
    first->bpm = 120.0f;
    for (int c = 0; c < 4; ++c) {
        first->layers[0].setCell(static_cast<size_t>(c), c % 2 == 0 ? rig.red : rig.green);
        first->layers[0].transport[static_cast<size_t>(c)].start = StartMode::PickUp;
    }
    engine.setQuantizeGrid(QuantizeGrid::Off);
    engine.applyComposition(*first);
    engine.requestTrigger(0, 0);
    rig.run(1.0);
    engine.requestTrigger(0, 1);
    rig.run(0.2);
    engine.requestTrigger(0, 0);
    rig.frame();
    const double pickedUp = engine.layerClock(0);
    engine.startBeatLoop(0, 1.0f, false);
    engine.comp.layers[0].autopilot.kind = FollowKind::Next;
    engine.comp.layers[0].autopilot.amount = 4;
    engine.setQuantizeGrid(QuantizeGrid::Bar);
    engine.requestTrigger(0, 3);
    rig.check(engine.beatLoopBeats(0) > 0.0f && engine.quantizer().pending() == 1, "a beat loop and a waiting start are set up", std::to_string(engine.quantizer().pending()));
    engine.applyComposition(*first);
    rig.check(engine.beatLoopBeats(0) == 0.0f, "loading a show ends the beat loop");
    rig.check(engine.quantizer().pending() == 0, "loading a show drops starts that wait for the beat");
    rig.run(3.0);
    rig.check(engine.comp.layers[0].activeColumn < 0, "nothing starts by itself after loading a show", std::to_string(engine.comp.layers[0].activeColumn));
    engine.setQuantizeGrid(QuantizeGrid::Off);
    engine.requestTrigger(0, 0);
    rig.frame();
    rig.check(pickedUp > 0.8 && engine.layerClock(0) < 0.2, "a clip starts at its beginning after loading a show", std::to_string(pickedUp) + " before, " + std::to_string(engine.layerClock(0)) + " after");
}

void testDecksThatWaitForTheBeat(Rig& rig) {
    Engine& engine = rig.engine();
    const auto show = rig.emptyShow();
    show->bpm = 120.0f;
    show->layers[0].setCell(0, rig.red);
    show->layers[0].activeColumn = 0;
    show->deckUsed[1] = true;
    show->decks[1].layers[0].setCell(0, rig.green);
    show->decks[1].layers[0].activeColumn = 0;
    engine.setQuantizeGrid(QuantizeGrid::Off);
    engine.applyComposition(*show);
    rig.run(0.2);
    engine.setQuantizeGrid(QuantizeGrid::Bar);
    const bool waits = engine.requestSwitchDeck(1) && engine.quantizer().pendingDeck() == 1;
    engine.removeDeck(1);
    rig.run(3.0);
    rig.check(waits && engine.quantizer().pending() == 0 && rig.comp().activeDeck == 0 && !rig.comp().deckUsed[1], "a deck that is removed while it waits for the beat does not come on air empty", "deck " + std::to_string(rig.comp().activeDeck + 1));
    const bool asked = engine.requestSwitchDeck(2) && engine.quantizer().pendingDeck() == 2;
    rig.run(3.0);
    rig.check(asked && rig.comp().activeDeck == 2 && rig.comp().deckUsed[2], "a new deck that is asked for opens on the beat", "deck " + std::to_string(rig.comp().activeDeck + 1));
    engine.setQuantizeGrid(QuantizeGrid::Off);
}

void testTempoOfASync(Rig& rig) {
    Engine& engine = rig.engine();
    const auto first = rig.emptyShow();
    first->bpm = 100.0f;
    const SyncMode before = engine.beatClock().mode();
    engine.beatClock().setMode(SyncMode::Link);
    double beat = 0.0;
    const auto follow = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            beat += kFrame * 140.0 / 60.0;
            SyncObservation seen;
            seen.source = SyncSource::Link;
            seen.hasPhase = true;
            seen.beat = beat;
            seen.hasTempo = true;
            seen.bpm = 140.0;
            engine.beatClock().report(seen);
            rig.frame();
        }
    };
    follow(120);
    const bool synced = std::fabs(engine.comp.bpm - 140.0f) < 0.5f;
    engine.applyComposition(*first);
    const float right = engine.comp.bpm;
    follow(30);
    rig.check(synced && std::fabs(right - 140.0f) < 0.5f && std::fabs(engine.comp.bpm - 140.0f) < 0.5f, "loading a show keeps the tempo of a running sync", std::to_string(right) + ", " + std::to_string(engine.comp.bpm));
    engine.beatClock().setMode(SyncMode::Manual);
    rig.run(0.1);
    engine.applyComposition(*first);
    rig.run(0.1);
    rig.check(std::fabs(engine.comp.bpm - 100.0f) < 0.1f, "without a sync the show brings its own tempo", std::to_string(engine.comp.bpm));
    engine.beatClock().setMode(before);
}

void testKeptLayer(Rig& rig) {
    Engine& engine = rig.engine();
    const auto show = rig.emptyShow();
    show->deckUsed[1] = true;
    show->layers[0].setCell(0, rig.red);
    show->layers[1].setCell(0, rig.green);
    show->layers[1].keepOnDeckSwitch = true;
    show->decks[1].layers[0].setCell(0, rig.red);
    show->decks[1].layers[1].setCell(0, rig.blue);
    show->decks[1].layers[1].activeColumn = 0;
    engine.applyComposition(*show);
    engine.trigger(1, 0);
    rig.check(rig.shows(kGreen), "the layer that stays is on the output");
    engine.switchDeck(1);
    rig.run(0.3);
    rig.check(rig.comp().activeDeck == 1 && sameColor(rig.centre(), kGreen), "it stays on the output after the deck switch", ::nvj::show(rig.centre()));
    rig.check(storedDeck(rig.comp(), 1).layers[1].cells[0] == rig.blue, "the other deck still has its own layer at this place");
    engine.switchDeck(0);
    rig.run(0.3);
    rig.check(rig.comp().layers[1].cells[0] == rig.green && rig.comp().decks[1].layers[1].cells[0] == rig.blue, "going back keeps both layers in their decks");
    rig.comp().layers[1].keepOnDeckSwitch = false;
    engine.switchDeck(1);
    rig.check(rig.shows(kBlue), "without the switch the other deck shows its own layer", ::nvj::show(rig.centre()));
}

void testKeptLayerInATransition(Rig& rig) {
    Engine& engine = rig.engine();
    const auto show = rig.emptyShow();
    show->deckSettings.transition = TransitionFade;
    show->deckSettings.seconds = 2.0f;
    show->deckUsed[1] = true;
    show->layers[0].setCell(0, rig.red);
    show->layers[0].activeColumn = 0;
    show->layers[1].setCell(0, rig.green);
    show->layers[1].activeColumn = 0;
    show->layers[1].keepOnDeckSwitch = true;
    show->decks[1].layers[0].setCell(0, rig.blue);
    show->decks[1].layers[0].activeColumn = 0;
    engine.applyComposition(*show);
    const bool started = rig.shows(kGreen);
    engine.switchDeck(1);
    const bool moving = engine.transitioning();
    std::string gone;
    for (int i = 0; i < 4; ++i) {
        rig.run(i == 0 ? 0.05 : 0.5);
        const Color now = rig.centre();
        gone += sameColor(now, kGreen) ? "" : ::nvj::show(now) + " ";
    }
    rig.check(started && moving && gone.empty(), "a layer that stays does not disappear while the deck changes", gone);
}

std::unique_ptr<Composition> showWith(Rig& rig, int clip) {
    auto show = rig.emptyShow();
    show->layers[0].setCell(0, clip);
    show->layers[0].activeColumn = 0;
    return show;
}

void testShowsBehindTheHeldPicture(Rig& rig) {
    Engine& engine = rig.engine();
    const auto load = [&engine](const Composition& show) {
        const bool held = engine.holdForNewShow();
        engine.applyComposition(show);
        return held;
    };
    const auto ready = [&engine](int clip) {
        MediaPlayer* player = engine.mediaPlayer(clip);
        return engine.layerLive(0) && player != nullptr && player->ready();
    };
    engine.applyComposition(*showWith(rig, rig.red));
    const bool started = rig.shows(kRed);
    const bool held = load(*rig.emptyShow()) && load(*showWith(rig, rig.green)) && load(*showWith(rig, rig.blue));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    rig.frame();
    rig.check(!engine.restingUnderCover(), "a slow load does not keep the first clips of the new show waiting");
    rig.run(0.1);
    rig.check(started && held && engine.holdingForNewShow() && sameColor(rig.centre(), kRed), "three shows in a row keep the last picture on the output", ::nvj::show(rig.centre()));
    const bool blueReady = rig.wait([&]() { return ready(rig.blue); });
    engine.showNewShow(TransitionFade, 0.2);
    rig.check(blueReady && rig.wait([&engine]() { return !engine.pictureCovered(); }) && rig.shows(kBlue), "then the last of them comes with the transition", ::nvj::show(rig.centre()));

    load(*showWith(rig, rig.green));
    rig.wait([&]() { return ready(rig.green); });
    engine.showNewShow(TransitionFade, 1.0);
    rig.run(0.5);
    const Color mixed = rig.centre();
    const bool heldAgain = load(*showWith(rig, rig.red));
    rig.frame();
    rig.check(heldAgain && !sameColor(mixed, kGreen) && !sameColor(mixed, kBlue) && sameColor(rig.centre(), mixed), "a show that loads in the middle of the transition starts from the picture on the output", ::nvj::show(mixed) + " and " + ::nvj::show(rig.centre()));
    engine.setStillPicture(true);
    engine.showNewShow(TransitionFade, 0.1);
    rig.run(0.3);
    rig.check(engine.stillPicture() && !engine.holdingForNewShow() && sameColor(rig.centre(), mixed), "the still picture that is asked for during the load stays", ::nvj::show(rig.centre()));
    engine.setStillPicture(false);
    rig.check(rig.wait([&engine]() { return !engine.pictureCovered(); }) && rig.shows(kRed), "and lets the new show through when it is taken away", ::nvj::show(rig.centre()));
}

void testDeckChangesUnderTheEmergencyPicture(Rig& rig) {
    Engine& engine = rig.engine();
    const auto show = showWith(rig, rig.red);
    show->deckSettings.seconds = 0.8f;
    show->deckUsed[1] = true;
    show->deckUsed[2] = true;
    show->decks[1].layers[0].setCell(0, rig.green);
    show->decks[1].layers[0].activeColumn = 0;
    show->decks[2].layers[0].setCell(0, rig.red);
    show->decks[2].layers[0].activeColumn = 0;
    engine.applyComposition(*show);
    CoverSettings cover;
    cover.color = {0.0f, 0.0f, 1.0f};
    cover.fade = 0.0f;
    engine.setCover(cover);
    const bool started = rig.shows(kRed);
    engine.setEmergencyPicture(true);
    rig.run(0.1);
    const bool covered = rig.centre().b > 240;
    engine.switchDeck(1);
    rig.run(0.2);
    engine.switchDeck(2);
    rig.run(0.1);
    engine.setEmergencyPicture(false);
    rig.run(0.05);
    const Color now = rig.centre();
    rig.check(started && covered && engine.transitioning() && !engine.pictureCovered() && now.b < 40, "two deck changes under the emergency picture do not bring it back", ::nvj::show(now));
    rig.check(rig.shows(kRed), "the deck that was chosen last is on the output", ::nvj::show(rig.centre()));
    engine.setCover(CoverSettings{});
}

void testClipsOnAirBehindTheView(Rig& rig) {
    Engine& engine = rig.engine();
    const auto show = showWith(rig, rig.red);
    show->deckUsed[1] = true;
    show->deckUsed[2] = true;
    show->layers[1].setCell(0, rig.green);
    show->layers[1].activeColumn = 0;
    show->layers[1].keepOnDeckSwitch = true;
    show->decks[1].layers[0].setCell(0, rig.blue);
    show->decks[1].layers[0].activeColumn = 0;
    engine.applyComposition(*show);
    engine.switchDeck(1);
    rig.run(0.1);
    for (const int deck : {2, 0}) {
        const bool opened = engine.prepareDeck(deck) && engine.enterPreparedDeck();
        const bool right = engine.clipOnAir(rig.blue) && engine.clipOnAir(rig.green) && !engine.clipOnAir(rig.red);
        engine.leavePreparedDeck();
        rig.check(opened && right, "behind the view of deck " + std::to_string(deck + 1) + " the clips on air are known, also the ones that stay");
    }
    engine.prepareDeck(-1);
}

void testDeckFromAnotherShow(Rig& rig) {
    Engine& engine = rig.engine();
    const auto other = rig.emptyShow();
    other->layers[0].setCell(3, rig.green);
    other->deckNames[0] = "Guest";
    engine.applyComposition(*rig.emptyShow());
    const bool taken = importDeck(rig.comp(), *other, 0, 2);
    engine.switchDeck(2);
    rig.check(taken && rig.shows(kGreen), "a deck from another show starts with a picture", ::nvj::show(rig.centre()));
}

void testChangedPicture(Rig& rig) {
    Engine& engine = rig.engine();
    const int clip = rig.picture("Deck Export", kRed, 96);
    engine.applyComposition(*rig.emptyShow());
    rig.comp().layers[0].setCell(0, clip);
    engine.trigger(0, 0);
    const bool started = rig.shows(kRed);
    rig.lookAtFiles();
    Rig::paint(rig.media("Deck Export.png"), kBlue, 160);
    const bool early = rig.lookAtFiles();
    const bool later = rig.lookAtFiles();
    bool dark = false;
    const bool changed = rig.wait([&]() {
        const Color now = rig.centre();
        dark = dark || (now.r < 40 && now.b < 40);
        return sameColor(now, kBlue);
    });
    rig.check(started && !early && later && changed && !dark, "a picture that is exported again changes on the output without a gap", std::string(early ? "too early, " : "") + (dark ? "dark in between, " : "") + ::nvj::show(rig.centre()));
}

void testPictureFolder(Rig& rig) {
    for (int i = 1; i <= 8; ++i) {
        fs::create_directories(rig.media("Deck Flight"));
        Rig::paint(rig.media("Deck Flight/frame_000" + std::to_string(i) + ".png"), kGreen, 64);
    }
    const int clip = rig.find(videoClipName("Deck Flight"));
    takeResolvedClips();
    bool steady = clip >= 0;
    for (int i = 0; i < 4 && steady; ++i) {
        steady = !rig.lookAtFiles() && !clipLibrary()[static_cast<size_t>(clip)].missing;
    }
    rig.check(steady, "a folder of numbered pictures is not reported as missing");
}

bool videoWorks(Rig& rig, int clip) {
    MediaPlayer* player = rig.engine().mediaPlayer(clip);
    return player != nullptr && rig.wait([player]() { player->touch(); return player->poll() != MediaState::Loading; }) && player->state() == MediaState::Ready;
}

double difference(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b) {
    if (a.empty() || a.size() != b.size()) {
        return 255.0;
    }
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        sum += std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]));
    }
    return sum / static_cast<double>(a.size());
}

int videoJumps(Rig& rig, int video, int frames) {
    const MediaPlayer* player = rig.engine().mediaPlayer(video);
    const double length = player->playhead().length();
    double last = player->position();
    int jumps = 0;
    for (int i = 0; i < frames; ++i) {
        rig.frame();
        const double now = rig.engine().mediaPlayer(video)->position();
        const double step = now >= last ? now - last : now + length - last;
        jumps += step > 0.0 && step < 0.1 ? 0 : 1;
        last = now;
    }
    return jumps;
}

void testOneVideoInTwoPlaces(Rig& rig, int video) {
    Engine& engine = rig.engine();
    const auto show = rig.emptyShow();
    show->deckSettings.transition = TransitionFade;
    show->deckSettings.seconds = 4.0f;
    show->deckUsed[1] = true;
    show->layers[0].setCell(0, video);
    show->decks[1].layers[2].setCell(0, video);
    show->decks[1].layers[2].activeColumn = 0;
    const auto play = [&]() {
        engine.applyComposition(*show);
        engine.trigger(0, 0);
        const MediaPlayer* player = engine.mediaPlayer(video);
        return rig.wait([player]() { return player->ready(); });
    };
    const bool looping = play();
    rig.run(0.7);
    engine.switchDeck(1);
    const int jumps = videoJumps(rig, video, 60);
    rig.check(looping && engine.transitioning() && jumps == 0, "a video that is in both decks runs on while the deck changes", std::to_string(jumps) + " jumps");

    show->layers[0].playback[0].loop = LoopMode::OnceHold;
    show->decks[1].layers[2].playback[0].loop = LoopMode::OnceHold;
    const bool once = play();
    engine.trigger(0, 0);
    rig.settle(6);
    const auto early = rig.output();
    rig.run(1.5);
    rig.settle();
    const auto held = rig.output();
    engine.switchDeck(1);
    rig.frame();
    const double moved = difference(early, held);
    const double left = difference(held, rig.output());
    const double position = engine.mediaPlayer(video)->position();
    rig.check(once && moved > 4.0 && left < moved * 0.25 && position < 0.2, "a video that plays once starts over in the new deck while the old deck keeps its last picture",
              std::to_string(moved) + " before, " + std::to_string(left) + " at the change, position " + std::to_string(position));

    show->layers[0].playback[0].loop = LoopMode::Loop;
    show->layers[3].setCell(0, video);
    const bool twice = play();
    rig.run(0.4);
    engine.trigger(3, 0);
    rig.run(0.1);
    const int pulls = videoJumps(rig, video, 60);
    rig.check(twice && pulls == 0, "one video on two layers is not pulled to two places", std::to_string(pulls) + " jumps");
}

void testVideos(Rig& rig) {
    std::error_code ec;
    const fs::path first = "tests/data/test_flow_30.mp4";
    const fs::path second = "tests/data/test_h264.mp4";
    if (!fs::exists(first, ec) || !fs::exists(second, ec)) {
        rig.check(true, "videos: skipped, the test videos are not in this folder");
        return;
    }
    fs::copy_file(first, rig.media("Deck Video.mp4"), ec);
    fs::copy_file(second, rig.media("Deck Next.mp4"), ec);
    const int video = rig.find(videoClipName("Deck Video"));
    const int next = rig.find(videoClipName("Deck Next"));
    if (video < 0 || next < 0 || !videoWorks(rig, video)) {
        rig.check(true, "videos: skipped, no video libraries on this computer");
        return;
    }
    testOneVideoInTwoPlaces(rig, video);
    Engine& engine = rig.engine();
    const auto show = rig.emptyShow();
    show->deckUsed[1] = true;
    show->decks[1].layers[0].setCell(0, next);
    show->decks[1].layers[0].activeColumn = 0;
    show->layers[0].setCell(0, video);
    engine.applyComposition(*show);
    engine.trigger(0, 0);
    engine.prewarmNext = true;
    MediaPlayer* waiting = engine.mediaPlayer(next);
    const bool prepared = rig.wait([waiting]() { return waiting->ready(); });
    engine.switchDeck(1);
    rig.frame();
    rig.check(prepared && waiting->ready() && engine.layerLive(0), "the video of the next deck is ready before the switch");
    engine.switchDeck(0);
    rig.wait([&]() { return engine.mediaPlayer(video)->ready(); });

    rig.lookAtFiles();
    const MediaPlayer* old = engine.mediaPlayer(video);
    fs::copy_file(second, rig.media("Deck Video.mp4"), fs::copy_options::overwrite_existing, ec);
    rig.lookAtFiles();
    const bool noticed = rig.lookAtFiles();
    bool gap = false;
    const bool swapped = rig.wait([&]() {
        gap = gap || !engine.mediaPlayer(video)->ready();
        return engine.mediaPlayer(video) != old;
    });
    rig.check(noticed && swapped && !gap && engine.mediaPlayer(video)->ready(), "a video that is exported again changes without a gap", std::string(noticed ? "" : "not noticed, ") + (gap ? "gap" : "no gap"));
}

}

void runDeckChecks(Engine& engine, const DeckCheck& check) {
    Rig rig(engine, check);
    if (rig.red < 0 || rig.green < 0 || rig.blue < 0) {
        rig.check(false, "the test pictures are in the library");
        return;
    }
    testLoadingAShow(rig);
    testDecksThatWaitForTheBeat(rig);
    testTempoOfASync(rig);
    testKeptLayer(rig);
    testKeptLayerInATransition(rig);
    testShowsBehindTheHeldPicture(rig);
    testDeckChangesUnderTheEmergencyPicture(rig);
    testClipsOnAirBehindTheView(rig);
    testDeckFromAnotherShow(rig);
    testChangedPicture(rig);
    testPictureFolder(rig);
    testVideos(rig);
}

}
