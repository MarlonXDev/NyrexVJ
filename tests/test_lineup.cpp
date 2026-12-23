#include "check.hpp"

#include "control/event_graph.hpp"
#include "control/event_runner.hpp"
#include "core/composition_shape.hpp"
#include "core/deck_view.hpp"
#include "core/edit_history.hpp"
#include "core/lineup.hpp"
#include "core/lineup_check.hpp"
#include "core/lineup_json.hpp"
#include "core/plan_clock.hpp"
#include "core/preset.hpp"
#include "core/record_name.hpp"
#include "core/settings.hpp"
#include "core/show_schedule.hpp"
#include "core/signal_guard.hpp"
#include "core/show_workflow.hpp"
#include "core/text_tokens.hpp"
#include "core/visible_layers.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace nvj;

LineUpEntry named(const std::string& name, int minutes = -1, int deck = -1) {
    LineUpEntry entry;
    entry.name = name;
    entry.minutes = minutes;
    entry.deck = deck;
    return entry;
}

void testReadingATextList() {
    const LineUpText plain = parseLineUpText("22:00 DJ Fox\n23:00 Luna\r\n00:30 K-Nox\n");
    CHECK(plain.entries.size() == 3 && plain.skipped == 0);
    CHECK(plain.entries[0].name == "DJ Fox" && plain.entries[0].minutes == 22 * 60);
    CHECK(plain.entries[1].name == "Luna" && plain.entries[1].minutes == 23 * 60);
    CHECK(plain.entries[2].name == "K-Nox" && plain.entries[2].minutes == 30);

    const LineUpText mixed = parseLineUpText(
        "**Line-up Friday**\n"
        "\xE2\x80\xA2 22:00 - 23:00 | DJ Fox (Hardstyle)\n"
        "\xE2\x80\xA2 23:00 \xE2\x80\x93 00:00: **Luna**\n"
        "1. DJ Three 00:00-01:00\n"
        "K-Nox (01:00 - 02:00)\n"
        "2 am: Night Owl\n"
        "03.30 Uhr Caf\xC3\xA9 del Mar\n");
    CHECK(mixed.entries.size() == 6 && mixed.skipped == 1);
    CHECK(mixed.entries[0].name == "DJ Fox (Hardstyle)" && mixed.entries[0].minutes == 22 * 60);
    CHECK(mixed.entries[1].name == "Luna" && mixed.entries[1].minutes == 23 * 60);
    CHECK(mixed.entries[2].name == "DJ Three" && mixed.entries[2].minutes == 0);
    CHECK(mixed.entries[3].name == "K-Nox" && mixed.entries[3].minutes == 60);
    CHECK(mixed.entries[4].name == "Night Owl" && mixed.entries[4].minutes == 120);
    CHECK(mixed.entries[5].name == "Caf\xC3\xA9 del Mar" && mixed.entries[5].minutes == 3 * 60 + 30);

    const LineUpText names = parseLineUpText("DJ Fox\n\n  - Luna\n3) K-Nox\n");
    CHECK(names.entries.size() == 3);
    CHECK(names.entries[1].name == "Luna" && names.entries[1].minutes == -1);
    CHECK(names.entries[2].name == "K-Nox");

    const LineUpText apart = parseLineUpText("22:00 - 23:00\nDJ Fox\n10:30 PM\nLuna\n");
    CHECK(apart.entries.size() == 2);
    CHECK(apart.entries[0].name == "DJ Fox" && apart.entries[0].minutes == 22 * 60);
    CHECK(apart.entries[1].name == "Luna" && apart.entries[1].minutes == 22 * 60 + 30);

    const LineUpText closing = parseLineUpText("Friday\n21:00 Opening\n22:00 DJ Fox\nClosing\nLuna\n\nSee you there!\n");
    CHECK(closing.entries.size() == 4 && closing.skipped == 2);
    CHECK(closing.entries[2].name == "Closing" && closing.entries[2].minutes == -1 && closing.entries[3].name == "Luna");
    const LineUpText described = parseLineUpText("22:00 DJ Fox\nHardstyle\n23:00 Luna\nTechno\n");
    CHECK(described.entries.size() == 2 && described.skipped == 2 && described.entries[1].name == "Luna");
    const LineUpText described2 = parseLineUpText("22:00\nDJ Fox\n23:00\nLuna\nTechno\n");
    CHECK(described2.entries.size() == 2 && described2.skipped == 1);
    const LineUpText links = parseLineUpText("22:00 DJ Fox https://twitch.tv/fox\n23:00 Luna (<https://example.org/22:00>)\nhttps://example.org\n");
    CHECK(links.entries.size() == 2 && links.skipped == 0 && links.entries[0].name == "DJ Fox" && links.entries[1].name == "Luna" && links.entries[1].minutes == 23 * 60);

    const LineUpText stamps = parseLineUpText("<t:1766520000:t> - <t:1766523600:t> DJ Fox\n<t:1766523600> Luna\n");
    CHECK(stamps.entries.size() == 2);
    CHECK(stamps.entries[0].name == "DJ Fox" && stamps.entries[0].minutes == localMinutesOf(1766520000));
    CHECK(stamps.entries[1].name == "Luna" && stamps.entries[1].minutes == localMinutesOf(1766523600));

    CHECK(parseLineUpText("").entries.empty());
    CHECK(parseLineUpText("----\n\n***\n").entries.empty());
    CHECK(parseLineUpText("DJ 2000 22:15\n").entries.at(0).name == "DJ 2000");
    CHECK(parseLineUpText("25:99 Nobody\n").entries.at(0).minutes == -1);
    std::string long_;
    for (int i = 0; i < 200; ++i) {
        long_ += "22:00 DJ " + std::to_string(i) + "\n";
    }
    const LineUpText many = parseLineUpText(long_);
    CHECK(many.entries.size() == kMaxLineUpEntries && many.skipped == 200 - static_cast<int>(kMaxLineUpEntries));
    const LineUpText wide = parseLineUpText("22:00 " + std::string(500, 'x'));
    CHECK(wide.entries.at(0).name.size() == kMaxLineUpName);
}

void testTakingATextList() {
    LineUp lineup;
    addLineUpEntry(lineup, named("DJ Fox", 22 * 60, 2));
    addLineUpEntry(lineup, named("Luna", 23 * 60, 3));
    const std::uint32_t luna = lineup.entries[1].id;
    CHECK(takeLineUpText(lineup, parseLineUpText("23:30 Luna\n22:30 DJ Fox\n00:30 Neu\n"), false) == 3);
    CHECK(lineup.entries.size() == 3);
    CHECK(lineup.entries[0].name == "DJ Fox" && lineup.entries[0].minutes == 22 * 60 + 30 && lineup.entries[0].deck == 2);
    CHECK(lineup.entries[1].minutes == 23 * 60 + 30 && lineup.entries[2].name == "Neu");

    CHECK(takeLineUpText(lineup, parseLineUpText("21:00 Opening\n22:00 Luna\n"), true) == 2);
    CHECK(lineup.entries.size() == 2);
    CHECK(lineup.entries[0].name == "Opening" && lineup.entries[0].deck == -1);
    CHECK(lineup.entries[1].name == "Luna" && lineup.entries[1].id == luna && lineup.entries[1].deck == 3 && lineup.entries[1].minutes == 22 * 60);
    CHECK(lineup.entries[0].id != luna && lineup.entries[0].id != 0);
    CHECK(lineUpAsText(lineup) == "21:00 Opening\n22:00 Luna\n");
}

void testOrderAndProgress() {
    LineUp lineup;
    for (const char* name : {"A", "B", "C"}) {
        CHECK(addLineUpEntry(lineup, named(name)) >= 0);
    }
    LineUpProgress progress;
    CHECK(playingLineUpIndex(lineup, progress) == -1 && nextLineUpIndex(lineup, progress) == 0 && previousLineUpIndex(lineup, progress) == -1);
    progress.playing = lineup.entries[1].id;
    CHECK(playingLineUpIndex(lineup, progress) == 1 && nextLineUpIndex(lineup, progress) == 2 && previousLineUpIndex(lineup, progress) == 0);
    CHECK(moveLineUpEntry(lineup, 1, 2));
    CHECK(playingLineUpIndex(lineup, progress) == 2 && nextLineUpIndex(lineup, progress) == -1);
    CHECK(!moveLineUpEntry(lineup, 1, 1) && !moveLineUpEntry(lineup, 0, 9));
    const int copy = duplicateLineUpEntry(lineup, 0);
    CHECK(copy == 1 && lineup.entries[1].name == "A" && lineup.entries[1].id != lineup.entries[0].id);
    CHECK(removeLineUpEntry(lineup, 1) && lineup.entries.size() == 3 && !removeLineUpEntry(lineup, 7));

    progress.since = 100000;
    CHECK(progressFromThisEvening(progress, 100000 + 3600));
    CHECK(!progressFromThisEvening(progress, 100000 + 13 * 3600));
    CHECK(!progressFromThisEvening(progress, 1000));
    CHECK(!progressFromThisEvening(LineUpProgress{}, 100000));

    lineup.entries[0].minutes = 22 * 60;
    lineup.entries[1].minutes = 23 * 60;
    const LineUpTokens tokens = lineUpTokens(lineup, 0);
    CHECK(tokens.dj == "A" && tokens.time == "22:00" && tokens.next == "C" && tokens.nextTime == "23:00");
    const LineUpTokens before = lineUpTokens(lineup, -1);
    CHECK(before.dj.empty() && before.next == "A" && before.nextTime == "22:00");
    CHECK(lineUpTokens(lineup, 2).next.empty());

    TokenValues values;
    values.lineup = tokens;
    CHECK(textHasTokens("Now {dj}") && textHasTokens("{nexttime}") && textHasTokens("{djtime}") && textHasTokens("{next}"));
    CHECK(expandTextTokens("{dj} {djtime} > {next} {nexttime}", values, 0) == "A 22:00 > C 23:00");
    CHECK(expandTextTokens("{djs}", values, 0) == "{djs}");
}

void testSavingTheLineUp() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[3] = true;
    LineUpEntry entry = named("DJ \xE2\x9C\xA8 Fox", 22 * 60 + 15, 3);
    entry.column = 4;
    entry.logo = "Image: fox";
    entry.source = "Stream input 1";
    entry.note = "bring cable";
    entry.ownColors = true;
    entry.colorA = {0.25f, 0.5f, 0.75f};
    entry.colorB = {1.0f, 0.0f, 0.125f};
    addLineUpEntry(comp->lineup, entry);
    addLineUpEntry(comp->lineup, named("Luna"));
    comp->lineup.title = "Friday";
    comp->lineupNow = {comp->lineup.entries[1].id, 1766520000};

    auto back = std::make_unique<Composition>();
    std::string error;
    CHECK(compositionFromJson(compositionToJson(*comp), *back, error));
    CHECK(back->lineup == comp->lineup);
    CHECK(back->lineupNow.playing == comp->lineupNow.playing && back->lineupNow.since == comp->lineupNow.since);

    auto old = std::make_unique<Composition>();
    CHECK(compositionToJson(*old).find("lineup") == std::string::npos);

    const auto deckName = [](int deck) { return deck == 3 ? std::string("Main") : std::string(); };
    const std::string file = lineUpFileText(comp->lineup, deckName);
    LineUp loaded;
    CHECK(lineUpFromFileText(file, [](const std::string& name) { return name == "Main" ? 5 : -1; }, kDeckCount, kColumnCount, loaded, error));
    CHECK(loaded.entries.size() == 2 && loaded.entries[0].deck == 5 && loaded.entries[0].column == 4 && loaded.title == "Friday");
    CHECK(lineUpFromFileText(file, {}, kDeckCount, kColumnCount, loaded, error) && loaded.entries[0].deck == 3);
    CHECK(!lineUpFromFileText("{}", {}, kDeckCount, kColumnCount, loaded, error) && !error.empty());
    CHECK(!lineUpFromFileText("nonsense", {}, kDeckCount, kColumnCount, loaded, error));
    CHECK(!lineUpFromFileText("{\"format\":\"nyrexvj-lineup\",\"version\":9}", {}, kDeckCount, kColumnCount, loaded, error));
    CHECK(loaded.entries.size() == 2);

    LineUp damaged;
    LineUpProgress progress;
    lineUpFromJson(nlohmann::json::parse(R"({"djs":[{"id":4,"name":5,"deck":99,"column":-3,"time":"77:00","colors":[1,2]},{"id":4,"name":"B","colors":[[2,-1,0.5],[0,0,"x"]]},7,null],"playing":77,"since":5})"), damaged, progress, kDeckCount, kColumnCount);
    CHECK(damaged.entries.size() == 2 && progress.playing == 0);
    CHECK(damaged.entries[0].name.empty() && damaged.entries[0].deck == -1 && damaged.entries[0].column == -1 && damaged.entries[0].minutes == -1);
    CHECK(damaged.entries[1].id != damaged.entries[0].id && damaged.entries[1].colorA[0] == 1.0f && damaged.entries[1].colorA[1] == 0.0f);

    show::References references;
    CHECK(show::collectReferences(compositionToJson(*comp), references, error));
    CHECK(references.clips.count("Image: fox") == 1 && references.clips.count("Stream input 1") == 1);
    std::string renamed;
    CHECK(show::renameReferences(compositionToJson(*comp), {{"Image: fox", "Image: fox 2"}}, {}, renamed, error));
    CHECK(compositionFromJson(renamed, *back, error) && back->lineup.entries[0].logo == "Image: fox 2");
}

void testDecksAndColumnsThatMove() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->deckUsed[2] = true;
    LineUpEntry entry = named("A", -1, 1);
    entry.column = 2;
    addLineUpEntry(comp->lineup, entry);
    CHECK(insertColumn(*comp, 0) && comp->lineup.entries[0].column == 3);
    CHECK(moveColumn(*comp, 3, 1) && comp->lineup.entries[0].column == 1);
    CHECK(insertDeck(*comp, 0) && comp->lineup.entries[0].deck == 2);
    CHECK(moveDeck(*comp, 2, 0) && comp->lineup.entries[0].deck == 0);
    CHECK(removeColumn(*comp, 1) && comp->lineup.entries[0].column == -1);
}

void testReadiness() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->decks[1].layers[0].cells[2] = 7;
    comp->decks[1].layers[1].cells[0] = 8;
    LineUpFacts facts;
    facts.clipByName = [](const std::string& name) { return name == "logo" ? 9 : -1; };
    facts.fileMissing = [](int clip) { return clip == 8; };
    facts.loading = [](int clip) { return clip == 7; };
    LineUpSourceState live = LineUpSourceState::NoPicture;
    facts.source = [&live](const std::string&) { return live; };
    const auto has = [](const std::vector<LineUpIssue>& issues, LineUpProblem problem) {
        return std::any_of(issues.begin(), issues.end(), [problem](const LineUpIssue& issue) { return issue.problem == problem; });
    };

    LineUpEntry entry = named("A", -1, 1);
    std::vector<LineUpIssue> issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(has(issues, LineUpProblem::NothingStarts) && has(issues, LineUpProblem::FilesMissing) && !has(issues, LineUpProblem::NoDeck));
    entry.column = 2;
    issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(!has(issues, LineUpProblem::NothingStarts) && has(issues, LineUpProblem::Loading));
    entry.column = 5;
    CHECK(has(checkLineUpEntry(entry, *comp, facts), LineUpProblem::ColumnEmpty));
    entry.column = 2;
    entry.logo = "logo";
    entry.source = "Stream input 1";
    issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(!has(issues, LineUpProblem::LogoMissing) && has(issues, LineUpProblem::SourceNoPicture));
    live = LineUpSourceState::Live;
    entry.logo = "gone";
    issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(has(issues, LineUpProblem::LogoMissing) && !has(issues, LineUpProblem::SourceNoPicture));
    entry.deck = 4;
    issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(has(issues, LineUpProblem::DeckMissing) && !has(issues, LineUpProblem::DeckEmpty) && lineUpIssueBlocks(LineUpProblem::DeckMissing));
    comp->deckUsed[4] = true;
    issues = checkLineUpEntry(entry, *comp, facts);
    CHECK(has(issues, LineUpProblem::DeckEmpty) && !has(issues, LineUpProblem::DeckMissing));
    entry.deck = -1;
    CHECK(has(checkLineUpEntry(entry, *comp, facts), LineUpProblem::NoDeck));
    CHECK(!lineUpIssueBlocks(LineUpProblem::Loading) && !lineUpIssueBlocks(LineUpProblem::NoDeck) && lineUpIssueBlocks(LineUpProblem::SourceNoPicture));

    CHECK(prepareStartColumn(comp->decks[1], 2) && comp->decks[1].layers[0].activeColumn == 2 && comp->decks[1].layers[1].activeColumn == -1);
    CHECK(!prepareStartColumn(comp->decks[1], 9));
    comp->decks[1].layers[1].ignoreColumn = true;
    CHECK(!prepareStartColumn(comp->decks[1], 0));
}

void testPlannedStarts() {
    const std::int64_t base = 1766520000;
    const auto at = [](int hour, int minute, int second = 0) { return hour * 3600.0 + minute * 60.0 + second; };
    std::vector<PlannedStart> starts = {{planKey(1, 22 * 60), 22 * 60, false}, {planKey(2, 23 * 60), 23 * 60, false}};
    PlanTiming timing;
    PlanClock clock;
    CHECK(clock.update(starts, timing, at(22, 0), base) == 0 && clock.notice().step == PlanStep::None);

    timing.mode = PlanMode::Auto;
    timing.warnSeconds = 60.0;
    timing.graceSeconds = 120.0;
    CHECK(clock.update(starts, timing, at(21, 58), base) == 0 && clock.notice().step == PlanStep::None);
    CHECK(clock.update(starts, timing, at(21, 59, 30), base + 90) == 0 && clock.notice().step == PlanStep::Soon);
    CHECK(clock.notice().key == starts[0].key && std::llround(clock.notice().secondsLeft) == 30);
    CHECK(clock.update(starts, timing, at(22, 0, 1), base + 121) == starts[0].key);
    CHECK(clock.update(starts, timing, at(22, 0, 2), base + 122) == 0 && clock.notice().step == PlanStep::None);

    PlanClock late;
    CHECK(late.update(starts, timing, at(22, 1, 30), base) == starts[0].key);
    PlanClock tooLate;
    CHECK(tooLate.update(starts, timing, at(22, 5), base) == 0);
    PlanClock switchedOn;
    switchedOn.armFromNow(starts, at(22, 1), base);
    CHECK(switchedOn.update(starts, timing, at(22, 1), base) == 0);
    CHECK(switchedOn.update(starts, timing, at(23, 0), base + 3540) == starts[1].key);

    PlanClock skipped;
    skipped.update(starts, timing, at(21, 59, 30), base);
    skipped.skip(base);
    CHECK(skipped.update(starts, timing, at(22, 0, 5), base + 35) == 0);
    CHECK(skipped.update(starts, timing, at(22, 0, 5), base + 86400) == starts[0].key);

    PlanClock moved;
    moved.update(starts, timing, at(21, 59, 30), base);
    moved.postpone(300.0, base);
    CHECK(moved.update(starts, timing, at(22, 0, 5), base + 35) == 0);
    CHECK(moved.update(starts, timing, at(22, 4, 50), base + 320) == 0 && moved.notice().step == PlanStep::Soon);
    CHECK(moved.update(starts, timing, at(22, 5, 1), base + 331) == starts[0].key);

    timing.mode = PlanMode::Ask;
    PlanClock asking;
    CHECK(asking.update(starts, timing, at(22, 0, 10), base) == 0 && asking.notice().step == PlanStep::Asking);
    asking.accept();
    CHECK(asking.update(starts, timing, at(22, 0, 11), base + 1) == starts[0].key);
    CHECK(asking.update(starts, timing, at(22, 0, 12), base + 2) == 0 && asking.notice().step == PlanStep::None);
    PlanClock early;
    early.update(starts, timing, at(21, 59, 20), base);
    early.accept();
    CHECK(early.update(starts, timing, at(21, 59, 21), base + 1) == starts[0].key);
    CHECK(early.update(starts, timing, at(22, 0, 1), base + 41) == 0);
    PlanClock gone;
    gone.update(starts, timing, at(22, 0, 10), base);
    CHECK(gone.update(starts, timing, at(22, 3), base + 170) == 0 && gone.notice().step == PlanStep::None);

    timing.mode = PlanMode::Auto;
    starts[0].running = true;
    PlanClock byHand;
    CHECK(byHand.update(starts, timing, at(21, 59, 30), base) == 0 && byHand.notice().step == PlanStep::None);
    starts[0].running = false;
    CHECK(byHand.update(starts, timing, at(22, 0, 5), base + 35) == 0);

    std::vector<PlannedStart> midnight = {{planKey(3, 0), 0, false}};
    PlanClock night;
    CHECK(night.update(midnight, timing, at(23, 59, 30), base) == 0 && night.notice().step == PlanStep::Soon);
    CHECK(night.update(midnight, timing, 2.0, base + 32) == planKey(3, 0));
    CHECK(planModeFromName(planModeName(PlanMode::Ask)) == PlanMode::Ask && planModeFromName("x") == PlanMode::Off);
}

void testRecordingNames() {
    RecordNameParts parts{2026, 12, 23, 22, 5, 9, "", ""};
    CHECK(recordNameFromPattern("", parts, "mp4") == "NyrexVJ_2026-12-23_22-05-09.mp4");
    parts.dj = "DJ Fox";
    CHECK(recordNameFromPattern("", parts, "mp4") == "NyrexVJ_2026-12-23_22-05-09_DJ Fox.mp4");
    CHECK(recordNameFromPattern("{date} {dj}", parts, "mkv") == "2026-12-23 DJ Fox.mkv");
    parts.dj = "a/b\\c:d*e?\"<x>|..";
    const std::string name = recordNameFromPattern("{dj}", parts, "mov");
    CHECK(name.find_first_of("/\\:*?\"<>|") == std::string::npos && name == "a b c d e x.mov");
    parts.dj = "";
    CHECK(recordNameFromPattern("{dj}_{date}", parts, "mp4") == "2026-12-23.mp4");
    CHECK(recordNameFromPattern("{dj}", parts, "mp4") == "NyrexVJ_2026-12-23_22-05-09.mp4");
    CHECK(recordNameFromPattern("{unknown}", parts, "mp4") == "{unknown}.mp4");
    parts.dj = "con";
    CHECK(recordNameFromPattern("{dj}", parts, "mp4") == "_con.mp4");
    parts.dj = "AUX -";
    CHECK(recordNameFromPattern("{dj}", parts, "mp4") == "_AUX.mp4");
    std::string wide;
    for (int i = 0; i < 100; ++i) {
        wide += "\xE3\x81\x82";
    }
    parts.dj = wide;
    CHECK(recordNameFromPattern("{date}_{dj}", parts, "mp4").size() <= kMaxRecordNameBytes + 4);
}

void fillDeck(DeckData& deck, int clip) {
    deck.layers[0].cells[0] = clip;
    deck.layers[0].activeColumn = 0;
    deck.layers[1].cells[1] = clip + 1;
    deck.master.level = 0.5f;
}

void testViewingADeckThatIsNotOnAir() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->deckUsed[2] = true;
    comp->layers[0].cells[0] = 10;
    comp->layers[0].activeColumn = 0;
    comp->layers[0].opacity = 0.7f;
    comp->master.level = 0.9f;
    fillDeck(comp->decks[1], 20);
    fillDeck(comp->decks[2], 30);
    auto before = std::make_unique<Composition>(*comp);

    DeckView view;
    CHECK(!openDeckView(*comp, 0, view) && !openDeckView(*comp, 5, view) && !view.on());
    CHECK(openDeckView(*comp, 1, view) && comp->activeDeck == 1 && view.air == 0);
    CHECK(comp->layers[0].cells[0] == 20 && std::as_const(comp->decks)[0].layers[0].cells[0] == 10);
    CHECK(captureDeck(*comp) == std::as_const(before->decks)[1]);
    CHECK(storedDeck(*comp, 0) == captureDeck(*before));
    comp->layers[0].cells[3] = 21;
    comp->layers[0].activeColumn = 3;
    closeDeckView(*comp, view);
    CHECK(!view.on() && comp->activeDeck == 0);
    CHECK(captureDeck(*comp) == captureDeck(*before) && comp->layers[0].opacity == 0.7f && comp->layers[0].activeColumn == 0 && comp->master.level == 0.9f);
    CHECK(std::as_const(comp->decks)[1].layers[0].cells[3] == 21 && std::as_const(comp->decks)[1].layers[0].activeColumn == 3);
    CHECK(std::as_const(comp->decks)[2] == std::as_const(before->decks)[2]);

    CHECK(openDeckView(*comp, 1, view));
    CHECK(insertColumn(*comp, 0) && insertLayer(*comp, 0));
    closeDeckView(*comp, view);
    CHECK(comp->layers[1].cells[1] == 10 && comp->layers[1].activeColumn == 1);
    CHECK(std::as_const(comp->decks)[1].layers[1].cells[4] == 21);
}

void testViewWithAKeptLayer() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->deckUsed[2] = true;
    fillDeck(comp->decks[1], 20);
    fillDeck(comp->decks[2], 30);
    comp->layers[2].cells[0] = 12;
    comp->layers[2].activeColumn = 0;
    comp->layers[2].keepOnDeckSwitch = true;
    CHECK(selectDeck(*comp, 1) && comp->keptHome[2] == 0 && comp->layers[2].cells[0] == 12);
    auto before = std::make_unique<Composition>(*comp);

    DeckView view;
    CHECK(openDeckView(*comp, 2, view) && comp->layers[2].cells[0] == -1);
    closeDeckView(*comp, view);
    CHECK(comp->keptHome == before->keptHome && comp->layers[2] == before->layers[2] && captureDeck(*comp) == captureDeck(*before));

    CHECK(openDeckView(*comp, 0, view) && view.guarded.size() == 1 && comp->layers[2].cells[0] == 12);
    comp->layers[2].opacity = 0.1f;
    comp->layers[2].activeColumn = -1;
    comp->layers[3].opacity = 0.2f;
    closeDeckView(*comp, view);
    CHECK(comp->layers[2] == before->layers[2] && comp->layers[2].activeColumn == 0);
    CHECK(storedDeck(*comp, 0).layers[3].opacity == 0.2f);
}

void testUndoOfThePreparedDeck() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->layers[0].cells[0] = 1;
    comp->decks[1].layers[0].cells[0] = 2;
    EditHistory history;
    history.reset(*comp);
    comp->decks[1].layers[0].opacity = 0.4f;
    history.checkpoint(*comp);
    comp->layers[0].opacity = 0.6f;
    history.checkpoint(*comp);
    comp->decks[1].layers[0].opacity = 0.3f;
    comp->layers[0].opacity = 0.5f;
    history.checkpoint(*comp);
    CHECK(history.undoCount() == 3);

    DeckView view;
    CHECK(openDeckView(*comp, 1, view));
    CHECK(history.undo(*comp, 100, 1) && comp->layers[0].opacity == 0.4f && history.lastResult().deck == 1);
    CHECK(history.undo(*comp, 100, 1) && comp->layers[0].opacity == 1.0f);
    CHECK(!history.undo(*comp, 100, 1));
    CHECK(history.redo(*comp, 100, 1) && comp->layers[0].opacity == 0.4f);
    closeDeckView(*comp, view);
    CHECK(comp->layers[0].opacity == 0.5f && history.undoCount() == 3);
    CHECK(history.undo(*comp, 100) && std::as_const(comp->decks)[1].layers[0].opacity == 1.0f && comp->layers[0].opacity == 0.5f);
    CHECK(history.undo(*comp, 100) && comp->layers[0].opacity == 0.6f);
    CHECK(history.undo(*comp, 100) && comp->layers[0].opacity == 1.0f);

    history.reset(*comp);
    addLineUpEntry(comp->lineup, named("A"));
    history.checkpoint(*comp);
    comp->lineup.entries[0].name = "B";
    history.checkpoint(*comp);
    CHECK(history.undo(*comp, 100) && comp->lineup.entries.at(0).name == "A" && history.lastResult().lineup);
    CHECK(history.undo(*comp, 100) && comp->lineup.entries.empty());
    CHECK(history.redo(*comp, 100) && history.redo(*comp, 100) && comp->lineup.entries.at(0).name == "B");
    comp->lineupNow.playing = comp->lineup.entries[0].id;
    history.checkpoint(*comp);
    CHECK(history.undoCount() == 2);
}

void testUndoOfThePreparedDeckStaysInItsShow() {
    auto comp = std::make_unique<Composition>();
    comp->deckUsed[1] = true;
    comp->layers[0].cells[0] = 1;
    restartShapeOrder(comp->order);
    const std::uint32_t before = comp->order.epoch;
    EditHistory history;
    history.reset(*comp);
    auto next = std::make_unique<Composition>();
    next->deckUsed[1] = true;
    next->layers[0].cells[0] = 5;
    next->layers[0].activeColumn = 0;
    next->decks[1].layers[0].cells[0] = 6;
    restartShapeOrder(next->order);
    const std::uint32_t loaded = next->order.epoch;
    *comp = *next;
    history.checkpoint(*comp);

    const auto edit = [&](const auto& change) {
        const EditHistory::Transaction batch(history, *comp);
        change();
    };
    DeckView view;
    CHECK(openDeckView(*comp, 1, view));
    edit([&]() { comp->layers[0].opacity = 0.4f; });
    edit([&]() { insertColumn(*comp, 0); });
    CHECK(comp->layers[0].cells[1] == 6);
    CHECK(history.undo(*comp, 100, 1) && comp->layers[0].cells[0] == 6);
    CHECK(history.undo(*comp, 100, 1) && comp->layers[0].opacity == 1.0f);
    CHECK(!history.undo(*comp, 100, 1) && comp->order.epoch == loaded);
    CHECK(history.redo(*comp, 100, 1) && history.redo(*comp, 100, 1) && comp->layers[0].cells[1] == 6);
    closeDeckView(*comp, view);
    CHECK(comp->layers[0].cells[1] == 5 && comp->layers[0].activeColumn == 1);

    comp->layers[0].setCell(3, 9);
    history.checkpoint(*comp);
    CHECK(openDeckView(*comp, 1, view));
    CHECK(!history.undo(*comp, 100, 1) && comp->layers[0].cells[1] == 6);
    closeDeckView(*comp, view);
    CHECK(comp->layers[0].cells[1] == 5 && comp->layers[0].cells[3] == 9);
    CHECK(history.undo(*comp, 100) && comp->layers[0].cells[3] < 0);
    CHECK(history.undo(*comp, 100) && comp->layers[0].cells[0] == 5);
    CHECK(history.undo(*comp, 100) && history.undo(*comp, 100) && comp->order.epoch == before);

    CHECK(openDeckView(*comp, 1, view));
    CHECK(!history.redo(*comp, 100, 1) && comp->order.epoch == before);
    closeDeckView(*comp, view);
    CHECK(history.redo(*comp, 100) && comp->order.epoch == loaded);
}

class QuietHost final : public EventHost {
public:
    bool read(int, float& value) const override {
        value = 0.0f;
        return true;
    }
    bool write(int, float) override {
        ++writes;
        return true;
    }
    bool timelineHolds(int) const override { return false; }
    int writes = 0;
};

struct RuleRun {
    EventGraph graph;
    EventRunner runner;
    QuietHost host;
    EventFrame frame;

    explicit RuleRun(EventKind kind) {
        const int id = addEventRule(graph, kind);
        graph.nodes[1].target = "column/1";
        CHECK(id == 1 && simpleRuleAction(graph, 0) == 1);
    }
    void start() {
        runner.setGraph(graph);
        runner.setMode(EventMode::Live);
        frame.dt = 0.1;
        step();
        host.writes = 0;
    }
    void step(double seconds = 0.1) {
        frame.dt = seconds;
        frame.time += seconds;
        runner.update(frame, host);
    }
};

void testRulesByClockAndSound() {
    RuleRun clock(EventKind::ClockTime);
    clock.graph.nodes[0].clock = 22 * 60;
    clock.frame.daySeconds = 21 * 3600.0 + 59 * 60.0 + 59.0;
    clock.start();
    clock.step();
    CHECK(clock.host.writes == 0);
    clock.frame.daySeconds += 1.0;
    clock.step();
    CHECK(clock.host.writes == 1);
    clock.frame.daySeconds -= 2.0;
    clock.step();
    clock.frame.daySeconds += 3.0;
    clock.step();
    CHECK(clock.host.writes == 1);

    RuleRun midnight(EventKind::ClockTime);
    midnight.graph.nodes[0].clock = 0;
    midnight.frame.daySeconds = 86399.0;
    midnight.start();
    midnight.frame.daySeconds = 0.5;
    midnight.step();
    CHECK(midnight.host.writes == 1);

    RuleRun late(EventKind::ClockTime);
    late.graph.nodes[0].clock = 22 * 60;
    late.frame.daySeconds = 20 * 3600.0;
    late.start();
    late.frame.daySeconds = 23 * 3600.0;
    late.step();
    CHECK(late.host.writes == 0);

    RuleRun every(EventKind::Interval);
    every.graph.nodes[0].span = 2.0f;
    every.start();
    for (int i = 0; i < 119; ++i) {
        every.step(1.0);
    }
    CHECK(every.host.writes == 0);
    for (int i = 0; i < 121; ++i) {
        every.step(1.0);
    }
    CHECK(every.host.writes == 2);

    RuleRun silence(EventKind::Silence);
    silence.graph.nodes[0].span = 5.0f;
    silence.start();
    silence.frame.silentSeconds = 4.0;
    silence.step();
    CHECK(silence.host.writes == 0);
    silence.frame.silentSeconds = 5.5;
    silence.step();
    silence.frame.silentSeconds = 60.0;
    silence.step();
    CHECK(silence.host.writes == 1);

    RuleRun back(EventKind::SoundBack);
    back.graph.nodes[0].span = 5.0f;
    back.start();
    back.frame.silentSeconds = 3.0;
    back.step();
    back.frame.silentSeconds = 0.0;
    back.step();
    CHECK(back.host.writes == 0);
    back.frame.silentSeconds = 8.0;
    back.step();
    back.frame.silentSeconds = 0.0;
    back.step();
    CHECK(back.host.writes == 1);
}

void testRulesByProgramEvents() {
    RuleRun any(EventKind::InputLost);
    any.start();
    any.frame.signals = {{EventKind::InputLost, "Stream input 1"}};
    any.step();
    any.frame.signals = {{EventKind::InputBack, "Stream input 1"}, {EventKind::StreamFailed, ""}};
    any.step();
    CHECK(any.host.writes == 1);

    RuleRun one(EventKind::InputBack);
    one.graph.nodes[0].input = "Stream input 2";
    one.start();
    one.frame.signals = {{EventKind::InputBack, "Stream input 1"}};
    one.step();
    CHECK(one.host.writes == 0);
    one.frame.signals = {{EventKind::InputBack, "Stream input 2"}};
    one.step();
    one.frame.signals.clear();
    one.step();
    CHECK(one.host.writes == 1);

    EventGraph graph;
    for (int kind = 0; kind < kEventKindCount; ++kind) {
        EventNode node = defaultEventNode(EventNodeType::Event, kind + 1);
        node.kind = static_cast<EventKind>(kind);
        node.target = node.kind == EventKind::Target ? "master/level" : "";
        node.clock = node.kind == EventKind::ClockTime ? 65 : node.clock;
        node.span = eventKindHasSpan(node.kind) ? 12.5f : node.span;
        node.input = eventKindHasInput(node.kind) ? "NDI input 1" : "";
        graph.nodes.push_back(node);
        bool known = false;
        CHECK(eventKindFromName(eventKindName(node.kind), known) == node.kind && known);
    }
    EventGraph loaded;
    CHECK(eventGraphFromJson(eventGraphToJson(graph), loaded));
    CHECK(loaded == graph);
    CHECK(!eventGraphFromJson(R"({"version":1,"nodes":[{"id":1,"type":"event","kind":"clock-time","clock":"22:00"}]})", loaded));
    CHECK(eventGraphFromJson(R"({"version":1,"nodes":[{"id":1,"type":"event","kind":"interval","span":99999}]})", loaded) && loaded.nodes[0].span == kEventMaxSpan);
}

void testLiveSourcesThatDropOut() {
    SignalGuard guard;
    const auto run = [&guard](bool picture, double seconds, double coverAfter) {
        int lost = 0;
        int back = 0;
        for (double t = 0.0; t < seconds - 0.001; t += 0.1) {
            guard.update({{"Stream 1", picture}, {"Camera", true}}, coverAfter, 0.1);
            lost += static_cast<int>(guard.lost().size());
            back += static_cast<int>(guard.back().size());
        }
        return std::pair<int, int>{lost, back};
    };
    CHECK((run(false, 19.0, 3.0) == std::pair<int, int>{0, 0}));
    CHECK(!guard.anyCovered());
    CHECK((run(false, 2.0, 3.0) == std::pair<int, int>{1, 0}));
    CHECK(guard.anyCovered() && guard.coveredInput() == "Stream 1");
    guard.update({}, 3.0, 0.1);
    CHECK((run(false, 5.0, 3.0) == std::pair<int, int>{0, 0}));
    CHECK(!guard.anyCovered());
    CHECK((run(true, 1.0, -1.0) == std::pair<int, int>{0, 0}));
    CHECK((run(false, 1.5, 3.0) == std::pair<int, int>{0, 0}));
    CHECK((run(false, 1.0, 3.0) == std::pair<int, int>{1, 0}));
    CHECK(!guard.anyCovered());
    CHECK((run(false, 1.0, 3.0) == std::pair<int, int>{0, 0}));
    CHECK(guard.anyCovered() && guard.coveredInput() == "Stream 1" && guard.secondsWithout("Stream 1") > 3.0);
    CHECK((run(true, 1.0, 3.0) == std::pair<int, int>{0, 0}));
    CHECK(guard.anyCovered());
    CHECK((run(true, 1.0, 3.0) == std::pair<int, int>{0, 1}));
    CHECK(!guard.anyCovered());
    CHECK((run(false, 4.0, 3.0) == std::pair<int, int>{1, 0}));
    guard.update({}, 3.0, 0.1);
    CHECK(!guard.anyCovered() && guard.secondsWithout("Stream 1") == 0.0 && guard.lost().empty() && guard.back().empty());

    const auto wait = [&guard](const GuardedInput& input, double seconds) {
        int lost = 0;
        for (double t = 0.0; t < seconds - 0.001; t += 0.1) {
            guard.update({input}, 3.0, 0.1);
            lost += static_cast<int>(guard.lost().size());
        }
        return lost;
    };
    CHECK(wait({"Stream 2", false, false, false}, 30.0) == 0 && !guard.anyCovered() && guard.secondsWithout("Stream 2") == 0.0);
    CHECK(wait({"Stream 2", false, false, true}, 2.5) == 1 && !guard.anyCovered());
    CHECK(wait({"Stream 2", false, false, true}, 1.0) == 0 && guard.anyCovered());
    CHECK(wait({"Stream 2", false, false, false}, 0.1) == 0 && !guard.anyCovered());
    CHECK(wait({"Stream 3", true, true, false}, 1.0) == 0);
    CHECK(wait({"Stream 3", false, true, true}, 3.5) == 1 && guard.anyCovered());
    CHECK(wait({"Stream 4", false, true, true}, 3.5) == 1 && guard.anyCovered());
}

void testWhichLayersReachTheOutput() {
    auto comp = std::make_unique<Composition>();
    Layer& layer = comp->layers[1];
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    layer.cells[0] = 3;
    layer.activeColumn = 0;
    CHECK(layerReachesOutput(*comp, 1, 1.0f) && !layerReachesOutput(*comp, 1, 0.0f));
    layer.transport[0].hideVideo = true;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    layer.transport[0].hideVideo = false;
    comp->layers[0].solo = true;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    layer.solo = true;
    CHECK(layerReachesOutput(*comp, 1, 1.0f));

    layer.bus = MixBus::A;
    comp->crossfader.position = 0.5f;
    CHECK(layerReachesOutput(*comp, 1, 1.0f));
    comp->crossfader.position = 1.0f;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    layer.bus = MixBus::B;
    CHECK(layerReachesOutput(*comp, 1, 1.0f));

    LayerGroup& group = comp->groups[1];
    layer.group = 2;
    group.bus = MixBus::A;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    group.bus = MixBus::Neutral;
    CHECK(layerReachesOutput(*comp, 1, 1.0f));
    group.opacity = 0.0f;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    group.opacity = 1.0f;
    group.bypass = true;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    group.bypass = false;
    comp->groups[0].solo = true;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));
    group.solo = true;
    CHECK(layerReachesOutput(*comp, 1, 1.0f));
    layer.bypass = true;
    CHECK(!layerReachesOutput(*comp, 1, 1.0f));

    CHECK(masterReachesOutput(comp->master));
    comp->master.mix = 0.0f;
    CHECK(!masterReachesOutput(comp->master));
    comp->master.mix = 1.0f;
    comp->master.level = 0.0f;
    CHECK(!masterReachesOutput(comp->master));
}

void testEmergencyPictureByItself() {
    AutoCover cover;
    CHECK(cover.update(true, false, false) == AutoCoverStep::None);
    CHECK(cover.update(false, true, false) == AutoCoverStep::None);
    CHECK(cover.update(true, true, false) == AutoCoverStep::Cover && cover.engaged());
    CHECK(cover.update(true, true, true) == AutoCoverStep::None);
    CHECK(cover.update(true, false, true) == AutoCoverStep::Release && !cover.engaged());
    CHECK(cover.update(true, false, false) == AutoCoverStep::None);

    CHECK(cover.update(true, true, false) == AutoCoverStep::Cover);
    CHECK(cover.update(true, true, false) == AutoCoverStep::None && !cover.engaged());
    CHECK(cover.update(true, true, false) == AutoCoverStep::None);
    CHECK(cover.update(true, false, false) == AutoCoverStep::None);
    CHECK(cover.update(true, true, false) == AutoCoverStep::Cover);
    CHECK(cover.update(false, true, true) == AutoCoverStep::Release);

    CHECK(cover.update(true, true, true) == AutoCoverStep::None && !cover.engaged());
    CHECK(cover.update(true, false, true) == AutoCoverStep::None);
}

void testSettingsOfTheEvening() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "nvj_lineup_settings";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
#if defined(_WIN32)
    _putenv_s("NYREXVJ_DATA_DIR", folder.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", folder.string().c_str(), 1);
#endif
    const auto saved = [&folder]() {
        std::ifstream file(folder / "settings.json", std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    };
    Settings plain;
    CHECK(saveSettings(plain));
    for (const char* key : {"scheduleMode", "lineUpMode", "planWarnSeconds", "planGraceSeconds", "\"cover\"", "softShowLoad", "recordName", "recordPerDj"}) {
        CHECK(saved().find(key) == std::string::npos);
    }
    Settings wanted;
    wanted.scheduleMode = "ask";
    wanted.lineUpMode = "auto";
    wanted.planWarnSeconds = 30;
    wanted.planGraceSeconds = 300;
    wanted.cover.clip = "Image: Notfall";
    wanted.cover.color = {0.25f, 0.5f, 0.75f};
    wanted.cover.fade = 1.5f;
    wanted.cover.byItself = true;
    wanted.cover.afterSeconds = 8.0f;
    wanted.cover.stillFade = 2.0f;
    wanted.cover.inRecording = false;
    wanted.softShowLoad = false;
    wanted.recordName = "{dj} {date}";
    wanted.recordPerDj = true;
    CHECK(saveSettings(wanted));
    Settings read;
    CHECK(loadSettings(read));
    CHECK(read.scheduleMode == "ask" && read.lineUpMode == "auto" && read.planWarnSeconds == 30 && read.planGraceSeconds == 300);
    CHECK(read.cover == wanted.cover);
    CHECK(!read.softShowLoad && read.recordName == wanted.recordName && read.recordPerDj);
    {
        std::ofstream file(folder / "settings.json", std::ios::binary | std::ios::trunc);
        file << R"({"scheduleMode":"always","lineUpMode":7,"planWarnSeconds":-5,"planGraceSeconds":1e9,"cover":{"clip":3,"color":[2,"x",-1],"fade":99,"byItself":"yes","afterSeconds":0},"softShowLoad":"no","recordPerDj":1})";
    }
    Settings odd;
    CHECK(loadSettings(odd));
    CHECK(odd.scheduleMode == "off" && odd.lineUpMode == "off" && odd.planWarnSeconds == 0 && odd.planGraceSeconds == 1800);
    CHECK(odd.cover.clip.empty() && odd.cover.color == (std::array<float, 3>{1.0f, 0.0f, 0.0f}) && odd.cover.fade == kMaxCoverFade && !odd.cover.byItself && odd.cover.afterSeconds == kMinCoverWait);
    CHECK(odd.softShowLoad && !odd.recordPerDj && odd.recordName == kDefaultRecordName);
    fs::remove_all(folder, ec);
}

}

int main() {
    testReadingATextList();
    testTakingATextList();
    testOrderAndProgress();
    testSavingTheLineUp();
    testDecksAndColumnsThatMove();
    testReadiness();
    testPlannedStarts();
    testRecordingNames();
    testViewingADeckThatIsNotOnAir();
    testViewWithAKeptLayer();
    testUndoOfThePreparedDeck();
    testUndoOfThePreparedDeckStaysInItsShow();
    testRulesByClockAndSound();
    testRulesByProgramEvents();
    testLiveSourcesThatDropOut();
    testWhichLayersReachTheOutput();
    testEmergencyPictureByItself();
    testSettingsOfTheEvening();
    return testing::finish();
}
