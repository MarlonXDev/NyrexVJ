#include "check.hpp"
#include "core/show_timeline.hpp"
#include "core/timeline_follow.hpp"
#include "core/timeline_grid.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <vector>

namespace {

bool near(double a, double b, double tolerance = 1.0e-6) {
    return std::fabs(a - b) <= tolerance;
}

nvj::TimelineBlock blockOf(double start, double length, const std::string& source, double offset = 0.0) {
    nvj::TimelineBlock block;
    block.start = start;
    block.length = length;
    block.source = source;
    block.offset = offset;
    return block;
}

struct Follow {
    nvj::BlockFollower follower;
    nvj::FollowTick tick;
    double shown = 0.0;
    int jumps = 0;

    void take(const nvj::FollowStep& step) {
        shown = step.jump ? step.seconds : shown + step.step;
        jumps += step.jump ? 1 : 0;
    }
    void start(const nvj::TimelineBlock& block, double position) {
        tick.position = position;
        take(follower.start(block, tick));
    }
    void to(const nvj::TimelineBlock& block, double position, double wall) {
        tick.position = position;
        tick.wall += wall;
        take(follower.follow(block, tick));
    }
};

void testFollowsPlay() {
    const nvj::TimelineBlock block = blockOf(10.0, 60.0, "Loop", 4.0);
    CHECK(near(nvj::blockSeconds(block, 10.0), 4.0));
    CHECK(near(nvj::blockSeconds(block, 9.0), 4.0));
    CHECK(near(nvj::blockSeconds(block, 25.5), 19.5));

    Follow run;
    run.tick.advancing = true;
    run.start(block, 10.004);
    CHECK(run.jumps == 1 && near(run.shown, 4.004));
    double position = 10.004;
    for (int i = 0; i < 600; ++i) {
        position += 1.0 / 60.0;
        run.to(block, position, 1.0 / 60.0);
    }
    CHECK(run.jumps == 1);
    CHECK(near(run.shown, position - 10.0 + 4.0, 1.0e-5));
}

void testFollowsJumps() {
    const nvj::TimelineBlock block = blockOf(0.0, 600.0, "Film");
    Follow run;
    run.tick.advancing = true;
    run.start(block, 0.0);
    run.to(block, 0.4, 0.5);
    CHECK(run.jumps == 1 && near(run.shown, 0.4));
    run.to(block, 60.0, 1.0);
    CHECK(run.jumps == 2 && near(run.shown, 60.0));
    run.to(block, 12.0, 1.0);
    CHECK(run.jumps == 3 && near(run.shown, 12.0));
    run.tick.advancing = false;
    const nvj::FollowStep held = run.follower.follow(block, run.tick);
    CHECK(!held.jump && held.step == 0.0 && held.held);
    run.tick.advancing = true;
    const nvj::FollowStep on = run.follower.follow(block, run.tick);
    CHECK(!on.held);
}

void testScrubIsBounded() {
    const nvj::TimelineBlock block = blockOf(0.0, 600.0, "Film");
    Follow run;
    run.start(block, 0.0);
    double position = 0.0;
    for (int i = 0; i < 60; ++i) {
        position += i % 2 == 0 ? 7.0 : -6.0;
        run.to(block, position, 1.0 / 60.0);
    }
    CHECK(run.jumps >= 6 && run.jumps <= 14);
    for (int i = 0; i < 12; ++i) {
        run.to(block, position, 1.0 / 60.0);
    }
    CHECK(!run.follower.waiting());
    CHECK(near(run.shown, position));
    const int before = run.jumps;
    for (int i = 0; i < 60; ++i) {
        run.to(block, position, 1.0 / 60.0);
    }
    CHECK(run.jumps == before);

    Follow exact;
    exact.tick.exact = true;
    exact.start(block, 0.0);
    for (int i = 0; i < 30; ++i) {
        exact.to(block, i % 2 == 0 ? 100.0 : 50.0, 0.0);
    }
    CHECK(exact.jumps == 31);
}

void testTimecodeJitter() {
    const nvj::TimelineBlock block = blockOf(0.0, 600.0, "Film");
    Follow run;
    run.tick.advancing = true;
    run.tick.external = true;
    run.start(block, 20.0);
    double position = 20.0;
    double highest = 20.0;
    for (int i = 0; i < 300; ++i) {
        position += 1.0 / 60.0;
        const double heard = position + (i % 3 == 0 ? -0.05 : 0.02);
        highest = std::max(highest, heard);
        run.to(block, heard, 1.0 / 60.0);
        CHECK(near(run.shown, highest, 1.0e-5));
    }
    CHECK(run.jumps == 1);
    run.to(block, position - 5.0, 1.0);
    CHECK(run.jumps == 2 && near(run.shown, position - 5.0));
}

void testContinues() {
    nvj::ShowTimeline timeline;
    const size_t track = static_cast<size_t>(nvj::addTrack(timeline, nvj::TrackKind::Clip, "", 1));
    nvj::placeBlock(timeline, track, blockOf(2.0, 8.0, "Film", 1.0));
    CHECK(nvj::splitBlock(timeline, track, 0, 5.0) == 1);
    const std::vector<nvj::TimelineBlock>& blocks = timeline.tracks[track].blocks;
    CHECK(blocks.size() == 2 && near(blocks[1].offset, 4.0) && near(blocks[0].offset, 1.0));

    Follow run;
    run.tick.advancing = true;
    run.start(blocks[0], 2.0);
    run.to(blocks[0], 2.4, 0.4);
    run.tick.position = 5.004;
    CHECK(!run.follower.continues(blocks[1], run.tick));
    run.to(blocks[0], 4.99, 3.0);
    run.tick.position = 5.004;
    CHECK(run.follower.continues(blocks[1], run.tick));
    CHECK(!run.follower.continues(blockOf(5.0, 5.0, "Film"), run.tick));
}

void testBlocksOnOneLayer() {
    using namespace nvj;
    ShowTimeline timeline;
    const size_t low = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 3));
    const size_t sound = static_cast<size_t>(addTrack(timeline, TrackKind::Audio, "", 3));
    const size_t other = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 4));
    const size_t effects = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 0));
    const size_t more = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 0));
    const size_t elsewhere = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 3));
    placeBlock(timeline, low, blockOf(0.0, 10.0, "A"));
    placeBlock(timeline, low, blockOf(10.0, 10.0, "B"));
    placeBlock(timeline, sound, blockOf(4.0, 8.0, "C"));
    placeBlock(timeline, other, blockOf(0.0, 30.0, "D"));
    placeBlock(timeline, effects, blockOf(0.0, 30.0, "E"));

    CHECK(layerBlock(timeline, 2, 1.0).track == static_cast<int>(low));
    CHECK(layerBlock(timeline, 2, 5.0).track == static_cast<int>(sound));
    CHECK(layerBlock(timeline, 2, 11.0).track == static_cast<int>(low) && layerBlock(timeline, 2, 11.0).block == 1);
    CHECK(layerBlock(timeline, 2, 20.0).track < 0);
    CHECK(layerBlock(timeline, 3, 1.0).track == static_cast<int>(other));
    CHECK(layerBlock(timeline, 0, 1.0).track < 0);
    timeline.tracks[sound].muted = true;
    CHECK(layerBlock(timeline, 2, 5.0).track == static_cast<int>(low));
    placeBlock(timeline, other, blockOf(30.0, 5.0, "F"));
    CHECK(playingBlock(timeline.tracks[other], 30.0 - 1.0e-6) == 1);

    CHECK(effectTrackRank(timeline, effects) == 0);
    CHECK(effectTrackRank(timeline, more) == 1);
    CHECK(effectTrackRank(timeline, elsewhere) == 0);

    CHECK(nextBlock(timeline.tracks[low], 8.0, 3.0) != nullptr && nextBlock(timeline.tracks[low], 8.0, 3.0)->source == "B");
    CHECK(nextBlock(timeline.tracks[low], 6.0, 3.0) == nullptr);
    CHECK(nextBlock(timeline.tracks[sound], 3.0, 3.0) == nullptr);
}

void testSteady() {
    nvj::SteadyClock clock;
    nvj::FollowTick tick;
    tick.advancing = true;
    CHECK(!clock.steady(tick));
    for (int i = 0; i < 10; ++i) {
        tick.wall += 1.0 / 60.0;
        tick.position += i % 2 == 0 ? 0.0 : 0.04;
        CHECK(clock.steady(tick));
    }
    tick.position += 3.0;
    tick.wall += 1.0 / 60.0;
    CHECK(!clock.steady(tick));
    tick.advancing = false;
    CHECK(!clock.steady(tick));
    tick.exact = true;
    CHECK(clock.steady(tick));
}

void testOffsets() {
    using namespace nvj;
    ShowTimeline timeline;
    const size_t track = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 1));
    placeBlock(timeline, track, blockOf(4.0, 8.0, "Film"));
    CHECK(timelineToJson(timeline).find("offset") == std::string::npos);
    CHECK(moveBlock(timeline, track, 0, 6.0, 6.0, 2.0) == 0);
    CHECK(near(timeline.tracks[track].blocks[0].offset, 2.0));
    CHECK(moveBlock(timeline, track, 0, 1.0, 6.0) == 0);
    CHECK(near(timeline.tracks[track].blocks[0].offset, 2.0));

    ShowTimeline back;
    CHECK(timelineFromJson(timelineToJson(timeline), back));
    CHECK(back.tracks.size() == 1 && back.tracks[0].blocks == timeline.tracks[track].blocks);

    TimelineDoc a;
    a.timeline = timeline;
    TimelineDoc b = a;
    CHECK(sameDoc(a, b));
    b.timeline.tracks[track].blocks[0].offset = 3.0;
    CHECK(!sameDoc(a, b));

    const size_t effects = static_cast<size_t>(addTrack(timeline, TrackKind::Effect, "", 0));
    placeBlock(timeline, effects, blockOf(0.0, 8.0, "Glow"));
    CHECK(splitBlock(timeline, effects, 0, 3.0) == 1);
    CHECK(timeline.tracks[effects].blocks[1].offset == 0.0);

    ShowTimeline hostile;
    CHECK(timelineFromJson(R"({"version":1,"lanes":[],"tracks":[{"kind":"clip","target":1,"blocks":[{"start":0,"length":1,"source":"a","offset":-5},{"start":1,"length":1,"source":"b","offset":1e12},{"start":2,"length":1,"source":"c","offset":"x"}]}]})", hostile));
    CHECK(hostile.tracks.size() == 1 && hostile.tracks[0].blocks.size() == 3);
    for (const TimelineBlock& block : hostile.tracks[0].blocks) {
        CHECK(block.offset >= 0.0 && block.offset <= kMaxTimelineSeconds);
    }
}

void testLongNames() {
    using namespace nvj;
    ShowTimeline timeline;
    const size_t track = static_cast<size_t>(addTrack(timeline, TrackKind::Clip, "", 1));
    const std::string name = std::string(150, 'n') + ".mp4";
    placeBlock(timeline, track, blockOf(0.0, 4.0, name));
    CHECK(timeline.tracks[track].blocks[0].source == name);
    ShowTimeline back;
    CHECK(timelineFromJson(timelineToJson(timeline), back));
    CHECK(back.tracks.size() == 1 && back.tracks[0].blocks[0].source == name);
    placeBlock(timeline, track, blockOf(10.0, 4.0, std::string(4000, 'x')));
    CHECK(timeline.tracks[track].blocks[1].source.size() == kMaxBlockSource);
}

void testSecondsGrid() {
    using namespace nvj;
    const TimelineGrid grid;
    CHECK(!grid.musical());
    CHECK(near(secondsScale(40.0), 5.0) && near(gridStep(grid, 40.0), 0.5));
    CHECK(near(snapToGrid(grid, 12.31, 40.0), 12.5) && near(snapToGrid(grid, 0.1, 40.0), 0.0) && near(snapToGrid(grid, -3.0, 40.0), 0.0));
    std::vector<GridLine> lines;
    gridLines(grid, 10.0, 31.0, 40.0, lines);
    int majors = 0;
    for (const GridLine& line : lines) {
        CHECK(line.seconds >= 9.5 && line.seconds <= 31.0);
        CHECK(near(line.seconds * 2.0, std::round(line.seconds * 2.0)));
        CHECK((line.rank == 2) == !line.label.empty());
        majors += line.rank == 2 ? 1 : 0;
    }
    CHECK(majors == 5);
    CHECK(!lines.empty() && lines.front().label == "0:10");
    gridLines(grid, 0.0, 86400.0, 0.02, lines);
    CHECK(!lines.empty() && lines.size() < 600);
    gridLines(grid, 5.0, 5.0, 40.0, lines);
    CHECK(lines.empty());
}

void testBeatGrid() {
    using namespace nvj;
    TimelineGrid grid;
    grid.unit = GridUnit::Beats;
    grid.bpm = 120.0;
    CHECK(near(gridStep(grid, 40.0), 0.5));
    CHECK(near(snapToGrid(grid, 7.3, 40.0), 7.5));
    grid.unit = GridUnit::Bars;
    CHECK(near(gridStep(grid, 40.0), 2.0) && near(snapToGrid(grid, 7.3, 40.0), 8.0));
    grid.unit = GridUnit::HalfBeats;
    CHECK(near(gridStep(grid, 40.0), 0.25) && near(snapToGrid(grid, 7.35, 40.0), 7.25));
    grid.unit = GridUnit::QuarterBeats;
    CHECK(near(gridStep(grid, 100.0), 0.125) && near(snapToGrid(grid, 7.32, 100.0), 7.375));
    CHECK(near(gridStep(grid, 4.0), 2.0) && near(snapToGrid(grid, 7.3, 4.0), 8.0));

    grid.unit = GridUnit::Beats;
    grid.first = 0.3;
    CHECK(near(snapToGrid(grid, 7.3, 40.0), 7.3) && near(snapToGrid(grid, 7.0, 40.0), 6.8) && near(snapToGrid(grid, 0.01, 40.0), 0.3));
    grid.first = 10.0;
    CHECK(near(snapToGrid(grid, 0.6, 40.0), 0.5) && near(snapToGrid(grid, 0.0, 40.0), 0.0));

    grid.first = 2.0;
    std::vector<GridLine> lines;
    gridLines(grid, 0.0, 12.0, 40.0, lines);
    std::map<std::string, double> labels;
    int bars = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        CHECK(i == 0 || near(lines[i].seconds - lines[i - 1].seconds, 0.5));
        bars += lines[i].rank == 2 ? 1 : 0;
        if (!lines[i].label.empty()) {
            labels[lines[i].label] = lines[i].seconds;
        }
    }
    CHECK(bars == 7);
    CHECK(near(labels["1"], 2.0) && near(labels["2"], 4.0) && near(labels["6"], 12.0) && near(labels["0"], 0.0));

    gridLines(grid, 0.0, 12.0, 200.0, lines);
    labels.clear();
    for (const GridLine& line : lines) {
        if (!line.label.empty()) {
            labels[line.label] = line.seconds;
        }
    }
    CHECK(near(labels["1.2"], 2.5) && near(labels["3.4"], 7.5) && near(labels["3"], 6.0));

    grid.beatsPerBar = 3;
    CHECK(gridLabel(grid, 3.0) == "2" && gridLabel(grid, 5.0) == "2.3" && gridLabel(grid, -1.0) == "0.3");
    grid.beatsPerBar = 4;

    for (double pixels : {0.001, 0.02, 1.0, 40.0, 3000.0}) {
        const GridScale scale = gridScale(grid, pixels);
        CHECK(scale.label >= scale.line);
        CHECK(scale.line * grid.beatSeconds() * pixels >= 7.9);
        gridLines(grid, 0.0, 1600.0 / pixels, pixels, lines);
        CHECK(lines.size() <= 210);
    }

    CHECK(near(wholeBars(grid, 8.0), 8.0) && near(wholeBars(grid, 0.4), 2.0));
    grid.bpm = 128.0;
    CHECK(near(wholeBars(grid, 8.0), 7.5));
    grid.unit = GridUnit::Seconds;
    CHECK(near(wholeBars(grid, 0.4), 0.4));
}

void testNudge() {
    using namespace nvj;
    TimelineGrid grid;
    grid.unit = GridUnit::QuarterBeats;
    grid.bpm = 128.0;
    double at = 0.0;
    for (int i = 0; i < 1000; ++i) {
        at = std::round(nextOnGrid(grid, at, 1, 400.0) * 1000.0) / 1000.0;
    }
    CHECK(near(at, 1000.0 * 60.0 / 128.0 / 4.0, 0.0006));
    for (int i = 0; i < 1010; ++i) {
        at = std::round(nextOnGrid(grid, at, -1, 400.0) * 1000.0) / 1000.0;
    }
    CHECK(at == 0.0);
    CHECK(near(nextOnGrid(grid, 0.05, 1, 400.0), 0.05 + 60.0 / 128.0 / 4.0));
}

void testGridFile() {
    using namespace nvj;
    ShowTimeline timeline;
    CHECK(timelineToJson(timeline).find("grid") == std::string::npos);
    timeline.grid.unit = GridUnit::HalfBeats;
    timeline.grid.bpm = 174.5;
    timeline.grid.beatsPerBar = 3;
    timeline.grid.first = 1.25;
    ShowTimeline back;
    CHECK(timelineFromJson(timelineToJson(timeline), back) && back.grid == timeline.grid);
    TimelineDoc a;
    a.timeline = timeline;
    TimelineDoc b = a;
    CHECK(sameDoc(a, b));
    b.timeline.grid.bpm = 100.0;
    CHECK(!sameDoc(a, b));

    for (const char* text : {R"({"version":1,"lanes":[],"grid":5})", R"({"version":1,"lanes":[],"grid":{"unit":7,"bpm":"x","beatsPerBar":-4,"first":-1}})", R"({"version":1,"lanes":[],"grid":{"unit":"bars","bpm":1e300,"beatsPerBar":1e300,"first":1e300}})", R"({"version":1,"lanes":[],"grid":{"unit":"nothing","bpm":0}})"}) {
        ShowTimeline hostile;
        CHECK(timelineFromJson(text, hostile));
        CHECK(hostile.grid.bpm >= kMinGridBpm && hostile.grid.bpm <= kMaxGridBpm);
        CHECK(hostile.grid.beatsPerBar >= 1 && hostile.grid.beatsPerBar <= kMaxGridBeats);
        CHECK(hostile.grid.first >= 0.0 && std::isfinite(hostile.grid.first));
    }
    TimelineGrid broken;
    broken.bpm = std::numeric_limits<double>::quiet_NaN();
    broken.first = std::numeric_limits<double>::infinity();
    broken.beatsPerBar = 0;
    broken = cleanGrid(broken);
    CHECK(broken.bpm == 128.0 && broken.first == 0.0 && broken.beatsPerBar == 1);
    for (int i = 0; i < kGridUnitCount; ++i) {
        const GridUnit unit = static_cast<GridUnit>(i);
        CHECK(gridUnitFromName(gridUnitName(unit)) == unit);
    }
}

struct CueHost final : nvj::TimelineHost {
    std::vector<double> late;
    std::map<std::string, float> values{{"clip/x", 0.0f}};
    int clip = 1;
    int writes = 0;

    nvj::LaneKind laneKind(const std::string&) const override { return nvj::LaneKind::Continuous; }
    bool read(const std::string& target, float& value) const override {
        value = values.at(target);
        return true;
    }
    bool write(const std::string& target, float value) override {
        values[target] = value;
        ++writes;
        return true;
    }
    void fire(const nvj::Cue&) override { late.push_back(-1.0); }
    void fireLate(const nvj::Cue&, double seconds) override { late.push_back(seconds); }
    int subject(const std::string&) const override { return clip; }
};

void testCueLateness() {
    using namespace nvj;
    TimelineRunner runner;
    TimelineConfig config;
    config.enabled = true;
    runner.configure(config);
    ShowTimeline timeline;
    CueHost host;
    std::vector<Cue> cues(3);
    cues[0].seconds = 0.0;
    cues[1].seconds = 0.995;
    cues[2].seconds = 1.5;
    TimelineInputs inputs;
    inputs.clock = 10.0;
    runner.play();
    for (int i = 0; i <= 160; ++i) {
        runner.update(inputs, timeline, cues, host);
        inputs.clock = 10.0 + static_cast<double>(i + 1) / 100.0;
    }
    CHECK(host.late.size() == 3);
    CHECK(near(host.late[0], 0.0, 1.0e-5) && near(host.late[1], 0.005, 1.0e-5) && near(host.late[2], 0.0, 1.0e-5));
}

void testLaneFollowsItsClip() {
    using namespace nvj;
    TimelineRunner runner;
    TimelineConfig config;
    config.enabled = true;
    runner.configure(config);
    ShowTimeline timeline;
    const int lane = addLane(timeline, "clip/x");
    Keyframe key;
    key.seconds = 0.0;
    key.value = 0.7f;
    insertKey(timeline, static_cast<size_t>(lane), key);
    CueHost host;
    const std::vector<Cue> cues;
    TimelineInputs inputs;
    runner.play();
    const auto step = [&] {
        inputs.clock += 0.02;
        runner.update(inputs, timeline, cues, host);
    };
    step();
    step();
    CHECK(near(host.values["clip/x"], 0.7, 1.0e-5));
    host.clip = 2;
    host.values["clip/x"] = 0.5f;
    step();
    CHECK(near(host.values["clip/x"], 0.7, 1.0e-5));
    CHECK(runner.laneStatus("clip/x") == LaneStatus::Following);
    host.values["clip/x"] = 0.2f;
    step();
    CHECK(near(host.values["clip/x"], 0.2, 1.0e-5));
    CHECK(runner.laneStatus("clip/x") == LaneStatus::Overridden);
    host.values["clip/x"] = 0.5f;
    host.clip = 3;
    step();
    CHECK(near(host.values["clip/x"], 0.7, 1.0e-5));
    host.values["clip/x"] = 0.5f;
    runner.writeAgain(timeline, host);
    CHECK(near(host.values["clip/x"], 0.7, 1.0e-5));
}

}

int main() {
    testFollowsPlay();
    testFollowsJumps();
    testScrubIsBounded();
    testTimecodeJitter();
    testContinues();
    testBlocksOnOneLayer();
    testSteady();
    testOffsets();
    testLongNames();
    testSecondsGrid();
    testBeatGrid();
    testNudge();
    testGridFile();
    testCueLateness();
    testLaneFollowsItsClip();
    return testing::finish();
}
