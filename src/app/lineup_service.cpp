#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "audio/live_sound.hpp"
#include "core/composition_shape.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/show_schedule.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <utility>

namespace nvj {

namespace {

constexpr double kColumnWaitSeconds = 8.0;
constexpr double kPressGuardSeconds = 1.0;
constexpr double kColorSeconds = 2.0;
constexpr double kStartsSeconds = 0.5;
constexpr double kShownSeconds = 0.25;
constexpr double kCheckSeconds = 0.1;
constexpr double kSourceLeadSeconds = 600.0;

std::int64_t unixNow() {
    return static_cast<std::int64_t>(std::time(nullptr));
}

bool deckHasAnyClip(const Composition& comp, int deck) {
    const std::array<Layer, kLayerCount>& layers = deck == comp.activeDeck ? comp.layers : std::as_const(comp.decks)[static_cast<size_t>(deck)].layers;
    return (deck == comp.activeDeck || comp.deckUsed[static_cast<size_t>(deck)]) && std::any_of(layers.begin(), layers.end(), [](const Layer& layer) { return firstFilledColumn(layer) >= 0; });
}

int streamSlotOf(const std::string& source) {
    const int clip = source.empty() ? -1 : clipIndexByName(source);
    if (clip < 0) {
        return -1;
    }
    const ClipDef& def = clipLibrary()[static_cast<size_t>(clip)];
    return def.kind == ClipKind::StreamSource && def.sceneIndex >= 0 && def.sceneIndex < kLiveSoundSlots ? def.sceneIndex : -1;
}

std::array<float, 3> mixed(const std::array<float, 3>& from, const std::array<float, 3>& to, float share) {
    return {from[0] + (to[0] - from[0]) * share, from[1] + (to[1] - from[1]) * share, from[2] + (to[2] - from[2]) * share};
}

}

void followRun(LineUpRun& run, const ShapeChange& change) {
    for (int* deck : {&run.deck, &run.fromDeck, &run.colors.deck}) {
        *deck = movedIndex(change.decks, *deck);
    }
    run.column = movedIndex(change.columns, run.column);
    run.colors.from = movedItems(run.colors.from, change.layers, {});
    run.colors.last = movedItems(run.colors.last, change.layers, {});
}

int App::playingDj() const {
    return playingLineUpIndex(engine_.comp.lineup, engine_.comp.lineupNow);
}

int App::upcomingDj() const {
    return nextLineUpIndex(engine_.comp.lineup, engine_.comp.lineupNow);
}

std::string App::playingDjName() const {
    const int playing = playingDj();
    return playing >= 0 ? engine_.comp.lineup.entries[static_cast<size_t>(playing)].name : std::string();
}

PlanTiming App::planTiming(const std::string& mode) const {
    PlanTiming timing;
    timing.mode = planModeFromName(mode);
    timing.warnSeconds = static_cast<double>(settings_.planWarnSeconds);
    timing.graceSeconds = static_cast<double>(settings_.planGraceSeconds);
    return timing;
}

bool App::startLineUpEntry(int index) {
    Composition& comp = engine_.comp;
    if (engine_.viewingPreparedDeck() || index < 0 || index >= static_cast<int>(comp.lineup.entries.size())) {
        return false;
    }
    const LineUpEntry& entry = comp.lineup.entries[static_cast<size_t>(index)];
    int deck = deckOfLineUpEntry(entry, comp);
    int column = entry.column;
    if (deck != comp.activeDeck && !deckHasAnyClip(comp, deck)) {
        warn(entry.name + ": " + (comp.deckUsed[static_cast<size_t>(deck)] ? tr("The deck is empty") : tr("The deck is missing")), "lineup");
        deck = comp.activeDeck;
        column = -1;
    }
    lineUpRun_.wanted = entry.id;
    lineUpRun_.deck = deck;
    lineUpRun_.column = column;
    lineUpRun_.fromDeck = comp.activeDeck;
    lineUpRun_.since = steadyNowSeconds();
    if (deck != comp.activeDeck && deck == engine_.preparedDeck()) {
        engine_.takePreparedDeck();
    } else if (deck != comp.activeDeck) {
        prepareStartColumn(comp.decks[static_cast<size_t>(deck)], column);
        engine_.requestSwitchDeck(deck);
    } else if (column >= 0) {
        engine_.requestTriggerColumn(column);
    }
    return true;
}

void App::nextDj() {
    const Composition& comp = engine_.comp;
    if (lineUpRun_.wanted != 0 || steadyNowSeconds() - lineUpRun_.changedAt < kPressGuardSeconds) {
        return;
    }
    const int next = upcomingDj();
    if (next < 0) {
        toast(comp.lineup.entries.empty() ? tr("The line-up is empty") : tr("This was the last DJ of the line-up"));
        return;
    }
    startLineUpEntry(next);
}

void App::previousDj() {
    if (lineUpRun_.wanted != 0 || steadyNowSeconds() - lineUpRun_.changedAt < kPressGuardSeconds) {
        return;
    }
    const int previous = previousLineUpIndex(engine_.comp.lineup, engine_.comp.lineupNow);
    if (previous < 0) {
        return;
    }
    startLineUpEntry(previous);
}

void App::finishLineUpStart() {
    Composition& comp = engine_.comp;
    const int index = comp.lineup.indexOf(std::exchange(lineUpRun_.wanted, 0u));
    if (index < 0) {
        return;
    }
    const LineUpEntry& entry = comp.lineup.entries[static_cast<size_t>(index)];
    const bool deckChanged = lineUpRun_.fromDeck != comp.activeDeck;
    comp.lineupNow = LineUpProgress{entry.id, unixNow()};
    engine_.setLineUpShown(lineUpShownFor(index, true), !deckChanged);
    lineUpRun_.colors = LineUpColorFade{};
    if (entry.ownColors) {
        lineUpRun_.colors.waiting = true;
        lineUpRun_.colors.seconds = deckChanged ? 0.0 : kColorSeconds;
        lineUpRun_.colors.to = {entry.colorA, entry.colorB};
    }
    if (deckChanged) {
        serviceLineUpColors(0.0);
    }
    lineUpRun_.changedAt = steadyNowSeconds();
    lineUpRun_.startsAt = -10.0;
    lineUpRun_.shownAt = -10.0;
    lineUpRun_.issues.erase(entry.id);
    if (settings_.recordPerDj && recorder_.recording()) {
        splitRecording();
    }
    coverRun_.signals.push_back({EventKind::DjChange, entry.name});
    toast(std::string(tr("ON AIR")) + ": " + entry.name);
    logLine("Line-up: " + entry.name + " is on air");
}

void App::serviceLineUpColors(double dt) {
    LineUpColorFade& fade = lineUpRun_.colors;
    Composition& comp = engine_.comp;
    if (std::exchange(fade.waiting, false)) {
        fade.running = true;
        fade.done = 0.0;
        fade.deck = comp.activeDeck;
        for (size_t l = 0; l < comp.layers.size(); ++l) {
            fade.from[l] = {comp.layers[l].colorA, comp.layers[l].colorB};
        }
        fade.last = fade.from;
    }
    if (!fade.running) {
        return;
    }
    if (fade.deck != comp.activeDeck) {
        fade.running = false;
        return;
    }
    fade.done += dt;
    const float share = fade.seconds > 0.01 ? static_cast<float>(std::clamp(fade.done / fade.seconds, 0.0, 1.0)) : 1.0f;
    for (size_t l = 0; l < comp.layers.size(); ++l) {
        Layer& layer = comp.layers[l];
        if (layer.colorA != fade.last[l][0] || layer.colorB != fade.last[l][1]) {
            continue;
        }
        layer.colorA = mixed(fade.from[l][0], fade.to[0], share);
        layer.colorB = mixed(fade.from[l][1], fade.to[1], share);
        fade.last[l] = {layer.colorA, layer.colorB};
    }
    fade.running = share < 1.0f;
}

bool App::lineUpDue(int index) const {
    const LineUp& lineup = engine_.comp.lineup;
    if (index < 0 || index >= static_cast<int>(lineup.entries.size())) {
        return false;
    }
    const int minutes = lineup.entries[static_cast<size_t>(index)].minutes;
    return index == playingDj() || (index == upcomingDj() && (minutes < 0 || planOffsetSeconds(minutes, localDaySeconds()) > -kSourceLeadSeconds));
}

LineUpShown App::lineUpShownFor(int index, bool withWaiting) const {
    const LineUp& lineup = engine_.comp.lineup;
    LineUpShown shown;
    shown.tokens = lineUpTokens(lineup, index);
    const int count = static_cast<int>(lineup.entries.size());
    if (index >= 0 && index < count) {
        shown.clips[0] = lineup.entries[static_cast<size_t>(index)].logo;
        shown.clips[2] = lineup.entries[static_cast<size_t>(index)].source;
    }
    if (index + 1 >= 0 && index + 1 < count) {
        const LineUpEntry& next = lineup.entries[static_cast<size_t>(index + 1)];
        shown.clips[1] = next.logo;
        shown.waitingSource = withWaiting && lineUpDue(index + 1) ? next.source : std::string();
    }
    return shown;
}

LineUpFacts App::lineUpFacts() {
    LineUpFacts facts;
    facts.clipByName = [](const std::string& name) { return clipIndexByName(name); };
    facts.fileMissing = [](int clip) { return clip >= 0 && static_cast<size_t>(clip) < clipLibrary().size() && clipLibrary()[static_cast<size_t>(clip)].missing; };
    facts.loading = [this](int clip) {
        const MediaPlayer* player = engine_.mediaPlayer(clip);
        return player != nullptr && player->state() == MediaState::Loading;
    };
    facts.source = [this](const std::string& name) {
        const int clip = clipIndexByName(name);
        if (clip < 0) {
            return LineUpSourceState::Missing;
        }
        const ClipDef& def = clipLibrary()[static_cast<size_t>(clip)];
        const size_t slot = static_cast<size_t>(std::max(def.sceneIndex, 0));
        if (def.missing) {
            return LineUpSourceState::Missing;
        }
        const bool set = def.kind == ClipKind::StreamSource ? settings_.streamInputEnabled && slot < settings_.streamInputs.size() && !settings_.streamInputs[slot].empty()
                         : def.kind == ClipKind::NdiSource  ? slot < settings_.ndiInputs.size() && !settings_.ndiInputs[slot].empty()
                         : def.kind == ClipKind::CameraSource ? slot < settings_.cameraInputs.size() && !settings_.cameraInputs[slot].empty()
                                                              : true;
        if (!set) {
            return LineUpSourceState::Off;
        }
        return engine_.livePictureArrives(def) ? LineUpSourceState::Live : LineUpSourceState::NoPicture;
    };
    return facts;
}

void App::checkLineUp(double now) {
    const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
    if (entries.empty() || now - lineUpRun_.checkedAt < kCheckSeconds) {
        return;
    }
    lineUpRun_.checkedAt = now;
    const int upcoming = upcomingDj();
    lineUpRun_.checkNext = (lineUpRun_.checkNext + 1) % (entries.size() * 2);
    const size_t index = lineUpRun_.checkNext % 2 == 0 && upcoming >= 0 ? static_cast<size_t>(upcoming) : lineUpRun_.checkNext / 2;
    const LineUpEntry& entry = entries[index];
    std::vector<LineUpIssue> issues = checkLineUpEntry(entry, engine_.comp, lineUpFacts());
    if (!lineUpDue(static_cast<int>(index))) {
        std::erase_if(issues, [](const LineUpIssue& issue) { return issue.problem == LineUpProblem::SourceNoPicture; });
    }
    lineUpRun_.issues[entry.id] = std::move(issues);
    if (lineUpRun_.issues.size() > kMaxLineUpEntries * 2) {
        lineUpRun_.issues.clear();
    }
}

const std::vector<LineUpIssue>& App::lineUpIssues(int index) const {
    static const std::vector<LineUpIssue> kNone;
    const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
    if (index < 0 || index >= static_cast<int>(entries.size())) {
        return kNone;
    }
    const auto found = lineUpRun_.issues.find(entries[static_cast<size_t>(index)].id);
    return found != lineUpRun_.issues.end() ? found->second : kNone;
}

std::string App::lineUpIssueText(const LineUpIssue& issue) const {
    char text[160];
    switch (issue.problem) {
    case LineUpProblem::NoDeck:
        return tr("The deck on air stays");
    case LineUpProblem::DeckMissing:
        return tr("The deck is missing");
    case LineUpProblem::DeckEmpty:
        return tr("The deck is empty");
    case LineUpProblem::ColumnEmpty:
        std::snprintf(text, sizeof(text), tr("Column %d is empty"), issue.count);
        return text;
    case LineUpProblem::NothingStarts:
        return tr("No clip starts in this deck");
    case LineUpProblem::FilesMissing:
        return tr("Missing media files: ") + std::to_string(issue.count);
    case LineUpProblem::LogoMissing:
        return tr("The logo is missing");
    case LineUpProblem::SourceMissing:
        return tr("The live source is not set up");
    case LineUpProblem::SourceOff:
        return tr("The live source is not set up");
    case LineUpProblem::SourceNoPicture:
        return tr("The live source sends no picture");
    case LineUpProblem::Loading:
        return tr("Loading...");
    }
    return std::string();
}

void App::updateLineUp(double dt) {
    serviceLineUpColors(dt);
    const Composition& comp = engine_.comp;
    const double now = steadyNowSeconds();
    const std::int64_t wall = unixNow();
    const double day = localDaySeconds();
    LineUpRun& run = lineUpRun_;
    if (now - run.startsAt >= kStartsSeconds) {
        run.startsAt = now;
        run.starts.clear();
        const int playing = playingDj();
        for (size_t i = 0; i < comp.lineup.entries.size(); ++i) {
            const LineUpEntry& entry = comp.lineup.entries[i];
            if (entry.minutes >= 0) {
                run.starts.push_back({planKey(entry.id, entry.minutes), entry.minutes, static_cast<int>(i) <= playing});
            }
        }
    }
    if (run.planMode != settings_.lineUpMode) {
        run.planMode = settings_.lineUpMode;
        run.plan.forget();
        run.plan.armFromNow(run.starts, day, wall);
    }
    checkLineUp(now);
    if (!netSync_.suppressesAutomation()) {
        if (const std::uint64_t key = run.plan.update(run.starts, planTiming(settings_.lineUpMode), day, wall); key != 0) {
            for (size_t i = 0; i < comp.lineup.entries.size(); ++i) {
                if (planKey(comp.lineup.entries[i].id, comp.lineup.entries[i].minutes) == key) {
                    startLineUpEntry(static_cast<int>(i));
                    break;
                }
            }
        }
    }
    const int upcoming = upcomingDj();
    if (engine_.deckHint < 0 && upcoming >= 0 && lineUpDue(upcoming)) {
        const int deck = deckOfLineUpEntry(comp.lineup.entries[static_cast<size_t>(upcoming)], comp);
        engine_.deckHint = deck != comp.activeDeck ? deck : -1;
    }
}

void App::settleLineUp() {
    Composition& comp = engine_.comp;
    LineUpRun& run = lineUpRun_;
    const double now = steadyNowSeconds();
    if (run.wanted != 0) {
        const bool sameDeck = run.fromDeck == run.deck;
        const bool there = sameDeck ? engine_.quantizer().pending() == 0 || now - run.since > kColumnWaitSeconds : comp.activeDeck == run.deck;
        if (there) {
            finishLineUpStart();
        } else if (!sameDeck && !engine_.takingDeck() && engine_.quantizer().pendingDeck() != run.deck) {
            run.wanted = 0;
        }
    }
    if (now - run.shownAt < kShownSeconds) {
        return;
    }
    run.shownAt = now;
    const int playing = playingDj();
    engine_.setLineUpShown(lineUpShownFor(playing, true), true);
    std::array<bool, kLiveSoundSlots> streams{};
    int playingStream = -1;
    for (int i = 0; i < static_cast<int>(comp.lineup.entries.size()); ++i) {
        if (const int slot = streamSlotOf(comp.lineup.entries[static_cast<size_t>(i)].source); slot >= 0) {
            streams[static_cast<size_t>(slot)] = true;
            playingStream = i == playing ? slot : playingStream;
        }
    }
    liveSound().setDjs(playingStream, streams);
    if (const int prepared = engine_.preparedDeck(); prepared >= 0) {
        const std::vector<LineUpEntry>& entries = comp.lineup.entries;
        int shown = playing;
        for (int step = 1; step <= static_cast<int>(entries.size()); ++step) {
            const int index = (std::max(playing, -1) + step) % static_cast<int>(entries.size());
            if (entries[static_cast<size_t>(index)].deck == prepared) {
                shown = index;
                break;
            }
        }
        engine_.setPreparedLineUp(lineUpShownFor(shown, false));
    }
}

void App::adoptLineUp(const LineUp& before, const LineUpProgress& progress) {
    Composition& comp = engine_.comp;
    if (comp.lineup.entries.empty() && !before.entries.empty()) {
        comp.lineup = before;
        comp.lineupNow = progress;
        for (LineUpEntry& entry : comp.lineup.entries) {
            entry.deck = -1;
            entry.column = -1;
        }
    }
    if (!progressFromThisEvening(comp.lineupNow, unixNow())) {
        comp.lineupNow = LineUpProgress{};
    }
    lineUpRun_ = LineUpRun{};
}

}
