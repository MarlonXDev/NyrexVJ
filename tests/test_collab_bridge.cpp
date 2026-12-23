#include "check.hpp"

#include "core/collab_bridge.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace nvj;
using namespace nvj::collab;

RandomSource seeded(std::uint64_t seed) {
    auto state = std::make_shared<std::uint64_t>(seed * 2862933555777941757ull + 3037000493ull);
    return [state](unsigned char* out, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            *state = *state * 6364136223846793005ull + 1442695040888963407ull;
            out[i] = static_cast<unsigned char>((*state >> 33) & 0xff);
        }
        return true;
    };
}

Layer& deckLayer(Composition& comp, int deck, int layer) {
    if (deck == comp.activeDeck) {
        return comp.layers[static_cast<size_t>(layer)];
    }
    return comp.decks[static_cast<size_t>(deck)].layers[static_cast<size_t>(layer)];
}

Composition populated(int variant, int decks = 4, bool heavy = false) {
    Composition comp;
    comp.name = "Show " + std::to_string(variant);
    comp.bpm = 120.0f + static_cast<float>(variant);
    comp.beatsPerBar = 4;
    comp.modulators.macros[2] = 0.25f + 0.1f * static_cast<float>(variant);
    const int clips = static_cast<int>(clipLibrary().size());
    for (int d = 0; d < decks; ++d) {
        const size_t index = static_cast<size_t>(d);
        comp.deckUsed[index] = true;
        comp.deckNames[index] = "Deck " + std::to_string(d) + (variant != 0 ? "b" : "");
        for (int l = 0; l < kLayerCount; ++l) {
            Layer& layer = deckLayer(comp, d, l);
            for (int c = 0; c < 4; ++c) {
                layer.setCell(static_cast<size_t>(c), (d * 7 + l * 3 + c + variant) % clips);
            }
            layer.opacity = 0.25f * static_cast<float>((d + l) % 4 + 1);
            layer.speed = 1.0f + 0.1f * static_cast<float>(l);
            if (heavy) {
                for (size_t f = 0; f < layer.fx.size(); ++f) {
                    layer.fx[f].effect = static_cast<int>(f);
                    layer.fx[f].params = {0.1f * static_cast<float>(f), 0.2f, 0.3f, 0.4f};
                }
                layer.mods[0].band = 1;
                layer.mods[0].amount = 0.7f;
                layer.grade.hue = 0.2f;
            }
        }
    }
    comp.layers[0].activeColumn = 1;
    comp.layers[1].solo = variant != 0;
    comp.layers[3].bypass = variant != 0;
    comp.master.level = 0.8f;
    return comp;
}

std::vector<Cue> sampleCues() {
    return {Cue{1.5, "layer1", 1.0f}, Cue{4.0, "layer2", 0.5f}, Cue{9.0, "master", 0.25f}};
}

struct Seat {
    std::unique_ptr<Composition> store;
    Composition& comp;
    std::vector<Cue> cues;
    Bridge bridge;
    Endpoint* endpoint = nullptr;

    Seat(Composition start, std::vector<Cue> cueList, std::uint64_t seed, bool autoShare)
        : store(std::make_unique<Composition>(std::move(start))), comp(*store), cues(std::move(cueList)), bridge(seeded(seed), makeConfig(autoShare)) {}

    static BridgeConfig makeConfig(bool autoShare) {
        BridgeConfig config;
        config.autoShare = autoShare;
        config.interval = 0.0;
        return config;
    }

    void run(double now) {
        if (endpoint != nullptr) {
            bridge.update(comp, cues, *endpoint, now);
        }
    }

    Json project() {
        return bridge.capture(comp, cues);
    }

    std::string text() const {
        return compositionToJson(comp);
    }
};

struct Net {
    UserTable users;
    HostConfig config;
    std::unique_ptr<Host> host;
    UserRecord ada;
    UserRecord bo;
    UserRecord cy;
    double now = 100.0;
    std::vector<std::unique_ptr<Client>> clients;
    std::vector<std::shared_ptr<MemoryLink::Shared>> shared;
    std::vector<Seat*> seats;

    Net(Seat& owner) {
        std::string error;
        const RandomSource random = seeded(5);
        users.add("Ada", Role::Editor, random, ada, error);
        users.add("Bo", Role::Viewer, random, bo, error);
        users.add("Cy", Role::Editor, random, cy, error);
        host = std::make_unique<Host>(config, users, seeded(77));
        const Json root = owner.project();
        host->start(root, error);
        owner.endpoint = host.get();
        owner.bridge.join(owner.comp, owner.cues, host->project().root(), JoinMode::Host);
        seats.push_back(&owner);
    }

    Client& join(Seat& seat, const UserRecord& user, std::uint32_t address, JoinMode mode = JoinMode::TakeShared, bool take = true) {
        ClientConfig cfg;
        cfg.userId = user.id;
        cfg.key = user.key;
        clients.push_back(std::make_unique<Client>(cfg, seeded(900 + clients.size())));
        Client& client = *clients.back();
        attach(client, address);
        for (int i = 0; i < 20 && !client.online(); ++i) {
            tick();
        }
        seat.endpoint = &client;
        seat.bridge.join(seat.comp, seat.cues, client.project().root(), mode);
        seats.push_back(&seat);
        if (take && mode == JoinMode::TakeShared) {
            seat.bridge.requestTakeLive();
            step(10);
            if (std::getenv("COLLAB_DEBUG") != nullptr) {
                const BridgeStatus& st = seat.bridge.status();
                std::fprintf(stderr, "after join: cues=%zu held=%zu out=%zu conf=%zu unm=%zu applied=%llu runs=%llu warn=%zu\n", seat.cues.size(), st.held, st.outgoing, st.conflicts, st.unmatched, static_cast<unsigned long long>(st.appliedRemote), static_cast<unsigned long long>(st.runs), seat.bridge.warnings().size());
                for (const std::string& w : seat.bridge.warnings()) std::fprintf(stderr, "  warn: %s\n", w.c_str());
            }
        }
        return client;
    }

    void attach(Client& client, std::uint32_t address) {
        std::shared_ptr<MemoryLink::Shared> link;
        auto pair = MemoryLink::pair(link, address);
        shared.push_back(link);
        client.connect(std::move(pair.first), now);
        host->addLink(std::move(pair.second), now);
    }

    void tick() {
        now += 0.05;
        host->update(now);
        for (auto& client : clients) {
            client->update(now);
        }
        host->update(now);
        for (auto& client : clients) {
            client->update(now);
        }
        for (Seat* seat : seats) {
            seat->run(now);
        }
    }

    void step(int count) {
        for (int i = 0; i < count; ++i) {
            tick();
        }
    }
};

bool quiet(const Seat& seat) {
    const BridgeStatus& status = seat.bridge.status();
    const bool result = status.held == 0 && status.outgoing == 0 && status.conflicts == 0;
    if (!result && std::getenv("COLLAB_DEBUG") != nullptr) {
        std::fprintf(stderr, "not quiet: held=%zu outgoing=%zu conflicts=%zu unmatched=%zu refused=%zu\n", status.held, status.outgoing, status.conflicts, status.unmatched, status.refused);
        for (const PendingChange& c : status.heldList) std::fprintf(stderr, "  held %s mine=%s theirs=%s\n", c.path.c_str(), c.mine.dump().c_str(), c.theirs.dump().c_str());
        for (const PendingChange& c : status.outgoingList) std::fprintf(stderr, "  out %s mine=%s theirs=%s\n", c.path.c_str(), c.mine.dump().c_str(), c.theirs.dump().c_str());
        for (const PendingChange& c : status.conflictList) std::fprintf(stderr, "  conf %s mine=%s theirs=%s\n", c.path.c_str(), c.mine.dump().c_str(), c.theirs.dump().c_str());
    }
    return result;
}

bool equalAt(const Json& a, const Json& b, const Path& path) {
    const Json* x = findPath(a, path);
    const Json* y = findPath(b, path);
    return x != nullptr && y != nullptr && *x == *y;
}

void testProjectDocument() {
    const Composition comp = populated(1);
    Bridge bridge(seeded(1), BridgeConfig());
    const Json root = bridge.capture(comp, sampleCues());
    std::string reason;
    CHECK(Document::validRoot(root, reason));
    CHECK(root["decks"].size() == 4);
    CHECK(root["cues"].size() == 3);
    CHECK(root["meta"]["beatsPerBar"] == 4);
    CHECK(root["decks"]["0"]["name"] == "Deck 0b");
    const std::string text = root.dump();
    CHECK(text.find("\"active\"") == std::string::npos);
    CHECK(text.find("\"bypass\"") == std::string::npos);
    CHECK(text.find("\"solo\"") == std::string::npos);
    CHECK(text.find("\"level\"") == std::string::npos);
    CHECK(text.find("\"bpm\"") == std::string::npos);
    CHECK(root["decks"]["0"]["layers"].size() == static_cast<size_t>(kLayerCount));
    CHECK(equalAt(root, root, "decks/2/layers/1/opacity"));
    const Json* opacity = findPath(root, "decks/0/layers/0/opacity");
    CHECK(opacity != nullptr && *opacity == static_cast<double>(comp.layers[0].opacity));
}

void testProjectCache() {
    Composition comp = populated(2, kDeckCount, true);
    CueTable table;
    table.cues = sampleCues();
    table.ids = {"c1", "c2", "c3"};
    ProjectCache cache;
    const Json plain = projectFromShow(comp, table);
    const Json first = projectFromShow(comp, table, &cache);
    const Json again = projectFromShow(comp, table, &cache);
    CHECK(plain == first);
    CHECK(first == again);
    CHECK(cache.valid[5] && !cache.valid[comp.activeDeck]);

    deckLayer(comp, 5, 1).opacity = 0.11f;
    const Json edited = projectFromShow(comp, table, &cache);
    CHECK(edited == projectFromShow(comp, table));
    CHECK(edited != first);
    CHECK(equalAt(edited, first, "decks/6/layers/0/opacity"));
    CHECK(!equalAt(edited, first, "decks/5/layers/1/opacity"));

    deckLayer(comp, 0, 2).speed = 1.9f;
    CHECK(projectFromShow(comp, table, &cache) == projectFromShow(comp, table));

    CHECK(selectDeck(comp, 5));
    deckLayer(comp, 5, 2).opacity = 0.77f;
    CHECK(projectFromShow(comp, table, &cache) == projectFromShow(comp, table));
    CHECK(selectDeck(comp, 0));
    CHECK(projectFromShow(comp, table, &cache) == projectFromShow(comp, table));

    comp.deckUsed[9] = false;
    const Json fewer = projectFromShow(comp, table, &cache);
    CHECK(fewer["decks"].size() == static_cast<size_t>(kDeckCount - 1));
    CHECK(fewer == projectFromShow(comp, table));
}

void testProjectSizeLimits() {
    const Composition comp = populated(0, kDeckCount, true);
    Bridge bridge(seeded(1), BridgeConfig());
    const Json root = bridge.capture(comp, sampleCues());
    std::string reason;
    CHECK(Document::validRoot(root, reason));
    CHECK(jsonText(root).size() < kMaxDocumentBytes);
    CHECK(root["decks"].size() == static_cast<size_t>(kDeckCount));
    for (const auto& deck : root["decks"].items()) {
        Op op;
        op.path = "decks/" + deck.key();
        op.value = deck.value();
        std::string why;
        CHECK(validOp(op, why));
    }
    const std::vector<Op> ops = diffDocuments(Document::emptyRoot(), root);
    CHECK(!ops.empty());
    for (const Op& op : ops) {
        std::string why;
        CHECK(validOp(op, why));
    }
    Document doc;
    std::string error;
    CHECK(doc.replaceRoot(root, error));
}

void testApplyKeepsShowState() {
    const auto sourceStore = std::make_unique<Composition>(populated(0));
    const Composition& source = *sourceStore;
    Bridge bridge(seeded(2), BridgeConfig());
    const Json project = bridge.capture(source, sampleCues());

    const auto targetStore = std::make_unique<Composition>(populated(1));
    Composition& target = *targetStore;
    CHECK(selectDeck(target, 2));
    const std::string nameBefore = target.name;
    const float bpmBefore = target.bpm;
    const auto macrosBefore = target.modulators.macros;
    const float levelBefore = target.master.level;
    CueTable table;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(applyProjectToShow(target, table, project, warnings, error));
    CHECK(target.name == nameBefore && target.bpm == bpmBefore && target.modulators.macros == macrosBefore);
    CHECK(target.master.level == levelBefore);
    CHECK(target.activeDeck == 2);
    CHECK(table.cues.size() == 3 && table.ids.size() == 3);
    CHECK(table.cues[0].target == "layer1" && table.cues[2].seconds == 9.0);
    CHECK(target.decks[0].layers[1].solo == true && target.decks[0].layers[3].bypass == true);
    CHECK(target.decks[0].layers[0].bypass == false);

    Bridge second(seeded(3), BridgeConfig());
    std::vector<Cue> cues = table.cues;
    const Json after = second.capture(target, cues);
    CHECK(after["decks"] == project["decks"]);
    CHECK(after["meta"] == project["meta"] && after["modulators"] == project["modulators"] && after["deckSettings"] == project["deckSettings"]);
    CHECK(after["cues"].size() == 3);
}

void testApplyDeckLifecycle() {
    Composition comp = populated(0);
    Bridge bridge(seeded(4), BridgeConfig());
    Json project = bridge.capture(comp, {});
    erasePath(project, "decks/3");
    setPath(project, "decks/7", Json{{"name", "Seven"}, {"master", Json::object()}, {"layers", Json::array()}}, true);
    setPath(project, "decks/99", Json{{"name", "Bad"}}, true);
    erasePath(project, "decks/0");
    CueTable table;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(applyProjectToShow(comp, table, project, warnings, error));
    CHECK(!comp.deckUsed[3] && comp.deckUsed[7] && comp.deckNames[7] == "Seven");
    CHECK(comp.deckUsed[0] && comp.activeDeck == 0 && comp.deckNames[0] == "Deck 0");
    CHECK(!comp.deckUsed[15] && comp.deckNames[15].empty());
    CHECK(table.cues.empty());
}

void testCueIds() {
    const RandomSource random = seeded(9);
    CueTable known;
    known.cues = sampleCues();
    known.ids = {"ca", "cb", "cc"};
    CHECK(matchCueIds(known, known.cues, random) == known.ids);

    std::vector<Cue> edited = known.cues;
    edited[1].value = 0.9f;
    std::vector<std::string> ids = matchCueIds(known, edited, random);
    CHECK(ids[0] == "ca" && ids[1] == "cb" && ids[2] == "cc");

    std::vector<Cue> moved = known.cues;
    moved[1].seconds = 5.0;
    ids = matchCueIds(known, moved, random);
    CHECK(ids[1] == "cb");

    std::vector<Cue> reordered = {known.cues[2], known.cues[0], known.cues[1]};
    ids = matchCueIds(known, reordered, random);
    CHECK(ids[0] == "cc" && ids[1] == "ca" && ids[2] == "cb");

    std::vector<Cue> stranger = {Cue{99.0, "nowhere", 0.123f}};
    ids = matchCueIds(known, stranger, random);
    CHECK(ids.size() == 1 && ids[0] != "ca" && ids[0] != "cb" && ids[0] != "cc" && validSegment(ids[0]));

    std::vector<Cue> sameTime = {Cue{known.cues[1].seconds, "elsewhere", 0.77f}};
    ids = matchCueIds(known, sameTime, random);
    CHECK(ids.size() == 1 && ids[0] == "cb");

    std::vector<Cue> added = known.cues;
    added.push_back(Cue{12.0, "new", 1.0f});
    ids = matchCueIds(known, added, random);
    CHECK(ids[0] == "ca" && ids[3] != "ca" && ids[3] != "cb" && ids[3] != "cc" && validSegment(ids[3]));

    std::vector<Cue> removed = {known.cues[0], known.cues[2]};
    ids = matchCueIds(known, removed, random);
    CHECK(ids.size() == 2 && ids[0] == "ca" && ids[1] == "cc");

    std::vector<Cue> twins = {Cue{1.0, "x", 1.0f}, Cue{1.0, "x", 1.0f}, Cue{1.0, "x", 1.0f}};
    CueTable empty;
    ids = matchCueIds(empty, twins, random);
    CHECK(ids.size() == 3 && ids[0] != ids[1] && ids[1] != ids[2] && ids[0] != ids[2]);
    CHECK(matchCueIds(empty, twins, nullptr).size() == 3);
    const std::vector<std::string> fallback = matchCueIds(empty, twins, nullptr);
    CHECK(fallback[0] != fallback[1] && validSegment(fallback[0]));
}

void testLivePaths() {
    CHECK(livePath("decks/0/layers/1/opacity", 0));
    CHECK(!livePath("decks/2/layers/1/opacity", 0));
    CHECK(livePath("decks/2/name", 2));
    CHECK(livePath("decks", 0));
    CHECK(livePath("cues/c1/value", 0));
    CHECK(livePath("meta/beatsPerBar", 0));
    CHECK(livePath("modulators/lfos/0/rate", 0));
    CHECK(livePath("deckSettings/seconds", 3));
    CHECK(!livePath("decks/12/name", 1));
    CHECK(!livePath("decks/1", 10));
}

void testJoinAndHold() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(1), {}, 2, true);
    net.join(ada, net.ada, 0x7f000001u, JoinMode::TakeShared, false);
    net.step(12);
    const Json hostRoot = net.host->project().root();
    const Json adaProject = ada.project();
    for (int deck = 1; deck < 4; ++deck) {
        CHECK(equalAt(adaProject, hostRoot, "decks/" + std::to_string(deck)));
    }
    CHECK(!equalAt(adaProject, hostRoot, "decks/0"));
    CHECK(ada.bridge.status().held > 0);
    CHECK(ada.comp.deckNames[0] == "Deck 0b");
    CHECK(ada.cues.empty());
    CHECK(ada.bridge.status().outgoing == 0);
    CHECK(net.host->seq() == 0);

    const std::string before = ada.text();
    net.step(40);
    CHECK(ada.text() == before);

    ada.bridge.requestTakeLive();
    net.step(8);
    CHECK(equalAt(ada.project(), hostRoot, "decks/0"));
    CHECK(ada.cues.size() == 3 && ada.cues[1].target == "layer2");
    CHECK(ada.bridge.status().held == 0);
    CHECK(ada.comp.name == "Show 1" && ada.comp.bpm == 121.0f);
    CHECK(ada.comp.layers[3].bypass && ada.comp.layers[1].solo);
    CHECK(ada.comp.layers[0].activeColumn == 1);
    CHECK(ada.comp.master.level == 0.8f);
    CHECK(quiet(ada));
    CHECK(net.host->seq() == 0);
}

void testEditFlow() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    Client& client = net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    CHECK(quiet(ada) && quiet(owner));

    owner.comp.decks[2].layers[1].opacity = 0.1f;
    net.step(12);
    CHECK(ada.comp.decks[2].layers[1].opacity == 0.1f);
    CHECK(net.host->seq() == 1);

    ada.comp.layers[0].opacity = 0.33f;
    net.step(12);
    CHECK(owner.bridge.status().held == 1);
    CHECK(owner.comp.layers[0].opacity != 0.33f);
    CHECK(net.host->seq() == 2);
    owner.bridge.requestTakeLive();
    net.step(8);
    CHECK(owner.comp.layers[0].opacity == 0.33f);
    CHECK(quiet(owner) && quiet(ada));

    owner.comp.deckNames[3] = "Renamed";
    ada.comp.deckNames[1] = "Other";
    net.step(14);
    CHECK(ada.comp.deckNames[3] == "Renamed" && owner.comp.deckNames[1] == "Other");

    owner.cues[1].value = 0.9f;
    owner.cues.push_back(Cue{20.0, "extra", 1.0f});
    net.step(10);
    ada.bridge.requestTakeLive();
    net.step(8);
    CHECK(ada.cues.size() == 4 && ada.cues[1].value == 0.9f && ada.cues[3].target == "extra");
    ada.cues.erase(ada.cues.begin());
    net.step(10);
    owner.bridge.requestTakeLive();
    net.step(8);
    CHECK(owner.cues.size() == 3 && owner.cues[0].target == "layer2");
    CHECK(ada.project() == owner.project());
    CHECK(client.online());
}

void testViewerCannotShare() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat bo(populated(0), sampleCues(), 3, true);
    net.join(bo, net.bo, 0x7f000003u);
    net.step(12);
    const std::uint64_t before = net.host->seq();
    bo.comp.decks[2].layers[0].opacity = 0.05f;
    net.step(40);
    CHECK(net.host->seq() == before);
    CHECK(bo.bridge.status().outgoing == 1);
    CHECK(bo.bridge.status().shared == 0);
    owner.comp.decks[3].layers[0].opacity = 0.15f;
    net.step(12);
    CHECK(bo.comp.decks[3].layers[0].opacity == 0.15f);
    CHECK(bo.comp.decks[2].layers[0].opacity == 0.05f);
}

void testManualShare() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, false);
    net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    ada.comp.decks[2].layers[0].opacity = 0.05f;
    net.step(30);
    CHECK(net.host->seq() == 0 && ada.bridge.status().outgoing == 1);
    ada.bridge.requestShare();
    net.step(10);
    CHECK(net.host->seq() == 1 && ada.bridge.status().outgoing == 0);
    CHECK(owner.comp.decks[2].layers[0].opacity == 0.05f);
}

void testOfflineMergeAndConflicts() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    Client& client = net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    CHECK(quiet(ada));

    net.shared[0]->blockAB = true;
    net.shared[0]->blockBA = true;
    ada.comp.decks[2].layers[0].opacity = 0.11f;
    ada.comp.decks[3].layers[0].speed = 2.5f;
    owner.comp.decks[2].layers[0].opacity = 0.77f;
    owner.comp.deckNames[1] = "From owner";
    net.step(260);
    CHECK(client.state() == Client::State::Lost);
    CHECK(ada.bridge.status().outgoing == 2);
    CHECK(ada.comp.decks[2].layers[0].opacity == 0.11f);

    net.shared[0]->blockAB = false;
    net.shared[0]->blockBA = false;
    net.attach(client, 0x7f000001u);
    net.step(30);
    CHECK(client.online());
    CHECK(ada.comp.deckNames[1] == "From owner");
    CHECK(owner.comp.decks[3].layers[0].speed == 2.5f);
    CHECK(ada.bridge.status().conflicts == 1);
    CHECK(ada.comp.decks[2].layers[0].opacity == 0.11f);
    CHECK(owner.comp.decks[2].layers[0].opacity == 0.77f);
    CHECK(ada.bridge.status().conflictList.size() == 1 && ada.bridge.status().conflictList[0].path == "decks/2/layers/0/opacity");

    ada.bridge.takeTheirs("decks/2/layers/0/opacity");
    net.step(10);
    CHECK(ada.comp.decks[2].layers[0].opacity == 0.77f);
    CHECK(quiet(ada) && quiet(owner));
    CHECK(ada.project() == owner.project());

    net.shared[0]->blockAB = true;
    net.shared[0]->blockBA = true;
    ada.comp.decks[2].layers[0].opacity = 0.21f;
    owner.comp.decks[2].layers[0].opacity = 0.61f;
    net.step(260);
    net.shared[0]->blockAB = false;
    net.shared[0]->blockBA = false;
    net.attach(client, 0x7f000001u);
    net.step(30);
    CHECK(ada.bridge.status().conflicts == 1);
    ada.bridge.keepMine("decks/2/layers/0/opacity");
    net.step(14);
    CHECK(owner.comp.decks[2].layers[0].opacity == 0.21f);
    CHECK(quiet(ada) && quiet(owner));
    CHECK(ada.project() == owner.project());
}

void testUndoRedo() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    const float original = ada.comp.decks[2].layers[1].opacity;
    ada.comp.decks[2].layers[1].opacity = 0.9f;
    net.step(10);
    CHECK(owner.comp.decks[2].layers[1].opacity == 0.9f);
    CHECK(ada.bridge.canUndo() && !ada.bridge.canRedo());

    UndoResult result = ada.bridge.undo(ada.comp, ada.cues, *ada.endpoint);
    CHECK(result.changed == 1 && result.skipped == 0);
    CHECK(ada.comp.decks[2].layers[1].opacity == original);
    net.step(10);
    CHECK(owner.comp.decks[2].layers[1].opacity == original);
    CHECK(!ada.bridge.canUndo() && ada.bridge.canRedo());
    CHECK(quiet(ada) && quiet(owner));

    result = ada.bridge.redo(ada.comp, ada.cues, *ada.endpoint);
    CHECK(result.changed == 1);
    net.step(10);
    CHECK(owner.comp.decks[2].layers[1].opacity == 0.9f);
    CHECK(ada.bridge.canUndo() && !ada.bridge.canRedo());

    owner.comp.decks[2].layers[1].opacity = 0.2f;
    net.step(10);
    CHECK(ada.comp.decks[2].layers[1].opacity == 0.2f);
    result = ada.bridge.undo(ada.comp, ada.cues, *ada.endpoint);
    CHECK(result.changed == 0 && result.skipped == 1);
    CHECK(ada.comp.decks[2].layers[1].opacity == 0.2f);
    net.step(6);
    CHECK(owner.comp.decks[2].layers[1].opacity == 0.2f);
    CHECK(!ada.bridge.canUndo());
    result = ada.bridge.undo(ada.comp, ada.cues, *ada.endpoint);
    CHECK(result.changed == 0 && result.skipped == 0);
}

void testUndoHistoryLimit() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    const int total = static_cast<int>(kMaxUndoEntries) + 6;
    for (int i = 0; i < total; ++i) {
        ada.comp.decks[2].layers[1].opacity = 0.2f + 0.01f * static_cast<float>(i + 1);
        net.step(6);
    }
    CHECK(owner.comp.decks[2].layers[1].opacity == ada.comp.decks[2].layers[1].opacity);
    int undone = 0;
    while (ada.bridge.canUndo() && undone < total + 10) {
        const UndoResult result = ada.bridge.undo(ada.comp, ada.cues, *ada.endpoint);
        net.step(6);
        if (result.changed != 1) {
            break;
        }
        ++undone;
    }
    CHECK(undone == static_cast<int>(kMaxUndoEntries));
    CHECK(!ada.bridge.canUndo());
}

class ScriptedEndpoint : public Endpoint {
public:
    explicit ScriptedEndpoint(Json root) : document_(std::move(root)) {}

    bool online() const override { return true; }
    bool mayEdit() const override { return true; }
    const Document& project() const override { return document_; }
    std::uint64_t seq() const override { return 0; }
    bool busy() const override { return false; }
    bool submit(std::vector<Op>, Policy, double) override {
        ++submits;
        pending_ = SubmitReport();
        pending_.error = error;
        ready_ = true;
        return true;
    }
    bool takeReport(SubmitReport& report) override {
        if (!ready_) {
            return false;
        }
        report = pending_;
        ready_ = false;
        return true;
    }
    void setPresence(const std::string&, bool, double) override {}
    std::vector<Member> members() const override { return {}; }
    std::vector<RemoteChange> takeChanges() override { return {}; }
    std::vector<Event> takeEvents() override { return {}; }
    bool takeResynced() override { return false; }
    int site() const override { return 2; }

    int submits = 0;
    std::string error;

private:
    Document document_;
    SubmitReport pending_;
    bool ready_ = false;
};

void testBackoffAfterRefusedBatch() {
    struct Case {
        const char* error;
        double waitShort;
        double waitLong;
    };
    const Case cases[] = {{"rate", 0.6, 1.2}, {"role", 2.5, 3.2}};
    for (const Case& item : cases) {
        Seat seat(populated(0), sampleCues(), 3, true);
        ScriptedEndpoint endpoint(seat.project());
        endpoint.error = item.error;
        seat.endpoint = &endpoint;
        seat.bridge.join(seat.comp, seat.cues, endpoint.project().root(), JoinMode::TakeShared);
        double now = 10.0;
        seat.run(now);
        CHECK(endpoint.submits == 0);
        seat.comp.decks[2].layers[0].opacity = 0.11f;
        now += 1.0;
        seat.run(now);
        CHECK(endpoint.submits == 1);
        const double failedAt = now;
        seat.run(failedAt + 0.1);
        seat.run(failedAt + item.waitShort);
        CHECK(endpoint.submits == 1);
        seat.run(failedAt + item.waitLong);
        CHECK(endpoint.submits == 2);
    }
}

void testUnmatchedValues() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    Op op;
    op.path = "decks/2/layers/0/speed";
    op.value = 99.0;
    SubmitReport ignored;
    CHECK(net.host->submit({op}, Policy::Force, net.now));
    net.host->takeReport(ignored);
    net.step(12);
    CHECK(ada.comp.decks[2].layers[0].speed == 4.0f);
    CHECK(ada.bridge.status().unmatched == 1);
    CHECK(ada.bridge.status().outgoing == 0);
    const std::uint64_t applied = ada.bridge.status().appliedRemote;
    const std::uint64_t seq = net.host->seq();
    net.step(40);
    CHECK(ada.bridge.status().appliedRemote == applied);
    CHECK(net.host->seq() == seq);
    CHECK(ada.bridge.status().unmatched == 1);

    Op show;
    show.path = "decks/2/layers/0/active";
    show.value = 3;
    CHECK(net.host->submit({show}, Policy::Force, net.now));
    net.host->takeReport(ignored);
    net.step(12);
    CHECK(ada.comp.decks[2].layers[0].activeColumn == -1);
    CHECK(ada.bridge.status().unmatched == 2);
    CHECK(net.host->seq() == seq + 1);
}

void testShowStateNeverTravels() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(1), sampleCues(), 2, true);
    net.join(ada, net.ada, 0x7f000001u);
    ada.bridge.requestTakeLive();
    net.step(14);
    const std::uint64_t seq = net.host->seq();
    ada.comp.name = "Renamed show";
    ada.comp.bpm = 150.0f;
    ada.comp.modulators.macros[0] = 0.9f;
    ada.comp.layers[2].bypass = !ada.comp.layers[2].bypass;
    ada.comp.layers[2].solo = !ada.comp.layers[2].solo;
    ada.comp.layers[0].activeColumn = 3;
    ada.comp.master.level = 0.1f;
    ada.comp.resolution = 1;
    net.step(30);
    CHECK(net.host->seq() == seq);
    CHECK(owner.comp.name == "Show 0" && owner.comp.bpm == 120.0f);
    CHECK(quiet(ada) && quiet(owner));

    owner.comp.name = "Owner changed";
    owner.comp.bpm = 99.0f;
    owner.comp.layers[1].bypass = true;
    net.step(20);
    CHECK(ada.comp.name == "Renamed show" && ada.comp.bpm == 150.0f);
    CHECK(!ada.comp.layers[1].bypass);
    CHECK(net.host->seq() == seq);
}

void testKeepMineJoin() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(1), {}, 2, false);
    net.join(ada, net.ada, 0x7f000001u, JoinMode::KeepMine);
    net.step(14);
    CHECK(ada.bridge.status().outgoing > 0);
    CHECK(net.host->seq() == 0);
    CHECK(ada.comp.deckNames[2] == "Deck 2b");
    ada.bridge.requestShare();
    net.step(40);
    CHECK(ada.bridge.status().outgoing == 0);
    CHECK(owner.bridge.status().held > 0);
    CHECK(owner.comp.deckNames[2] == "Deck 2b");
}

void testDroppedFlightRecovers() {
    Seat owner(populated(0), sampleCues(), 1, true);
    Net net(owner);
    Seat ada(populated(0), sampleCues(), 2, true);
    Client& client = net.join(ada, net.ada, 0x7f000001u);
    net.step(12);
    ada.comp.decks[2].layers[0].opacity = 0.44f;
    net.shared[0]->blockBA = true;
    net.step(3);
    CHECK(net.host->seq() == 1);
    net.step(260);
    CHECK(client.state() == Client::State::Lost);
    net.shared[0]->blockBA = false;
    net.attach(client, 0x7f000001u);
    net.step(30);
    CHECK(client.online());
    CHECK(quiet(ada) && quiet(owner));
    CHECK(owner.comp.decks[2].layers[0].opacity == 0.44f);
    CHECK(net.host->seq() == 1);
    CHECK(ada.project() == owner.project());
}

void testRandomizedConvergence() {
    double smallestWorst = 1.0e12;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        const auto ownerSeat = std::make_unique<Seat>(populated(0), sampleCues(), seed, true);
        const auto adaSeat = std::make_unique<Seat>(populated(0), sampleCues(), seed + 10, true);
        const auto cySeat = std::make_unique<Seat>(populated(0), sampleCues(), seed + 20, true);
        Seat& owner = *ownerSeat;
        Seat& ada = *adaSeat;
        Seat& cy = *cySeat;
        Net net(owner);
        net.join(ada, net.ada, 0x7f000001u);
        net.join(cy, net.cy, 0x7f000002u);
        net.step(14);
        Seat* people[] = {&owner, &ada, &cy};
        const std::string ownerName = owner.comp.name;
        const std::string adaName = ada.comp.name;
        std::uint64_t state = seed * 104729;
        auto next = [&]() {
            state = state * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<unsigned>(state >> 33);
        };
        for (int round = 0; round < 240; ++round) {
            if (next() % 3 == 0) {
                Seat& seat = *people[next() % 3];
                const int deck = static_cast<int>(next() % 4);
                const int layer = static_cast<int>(next() % kLayerCount);
                switch (next() % 6) {
                case 0:
                    deckLayer(seat.comp, deck, layer).opacity = static_cast<float>(next() % 10) / 10.0f;
                    break;
                case 1:
                    deckLayer(seat.comp, deck, layer).setCell(next() % 6, static_cast<int>(next() % clipLibrary().size()));
                    break;
                case 2:
                    seat.comp.deckNames[static_cast<size_t>(deck)] = "N" + std::to_string(next() % 7);
                    break;
                case 3:
                    if (!seat.cues.empty()) {
                        seat.cues[next() % seat.cues.size()].value = static_cast<float>(next() % 5) / 4.0f;
                    }
                    break;
                case 4:
                    if (seat.cues.size() < 12) {
                        seat.cues.push_back(Cue{static_cast<double>(next() % 100), "t" + std::to_string(next() % 3), 1.0f});
                        sortCues(seat.cues);
                    }
                    break;
                default:
                    if (seat.cues.size() > 1) {
                        seat.cues.erase(seat.cues.begin() + static_cast<long>(next() % seat.cues.size()));
                    }
                    break;
                }
            }
            if (round % 11 == 0) {
                for (Seat* seat : people) {
                    seat->bridge.requestTakeLive();
                }
            }
            if (round % 7 == 0) {
                for (Seat* seat : people) {
                    for (const PendingChange& change : seat->bridge.status().conflictList) {
                        if (next() % 2 == 0) {
                            seat->bridge.takeTheirs(change.path);
                        } else {
                            seat->bridge.keepMine(change.path);
                        }
                    }
                }
            }
            net.step(1 + static_cast<int>(next() % 3));
        }
        bool settled = false;
        for (int i = 0; i < 600 && !settled; ++i) {
            for (Seat* seat : people) {
                seat->bridge.requestTakeLive();
                for (const PendingChange& change : seat->bridge.status().conflictList) {
                    seat->bridge.takeTheirs(change.path);
                }
            }
            net.step(2);
            settled = quiet(owner) && quiet(ada) && quiet(cy);
        }
        CHECK(settled);
        const Json hostRoot = net.host->project().root();
        std::string reason;
        CHECK(Document::validRoot(hostRoot, reason));
        CHECK(owner.project() == hostRoot);
        CHECK(ada.project() == hostRoot);
        CHECK(cy.project() == hostRoot);
        CHECK(owner.comp.name == ownerName && ada.comp.name == adaName);
        if (std::getenv("COLLAB_DEBUG") != nullptr) {
            std::fprintf(stderr, "seed %llu: seq=%llu shared=%llu/%llu/%llu applied=%llu/%llu/%llu conflictOps=%llu worst=%.0fus/%.0fus/%.0fus bytes=%zu\n", static_cast<unsigned long long>(seed), static_cast<unsigned long long>(net.host->seq()), static_cast<unsigned long long>(owner.bridge.status().shared), static_cast<unsigned long long>(ada.bridge.status().shared), static_cast<unsigned long long>(cy.bridge.status().shared), static_cast<unsigned long long>(owner.bridge.status().appliedRemote), static_cast<unsigned long long>(ada.bridge.status().appliedRemote), static_cast<unsigned long long>(cy.bridge.status().appliedRemote), static_cast<unsigned long long>(owner.bridge.status().conflictOps + ada.bridge.status().conflictOps + cy.bridge.status().conflictOps), owner.bridge.status().worstMicros, ada.bridge.status().worstMicros, cy.bridge.status().worstMicros, net.host->project().bytes());
        }
        smallestWorst = std::min(smallestWorst, owner.bridge.status().worstMicros);
        CHECK(net.host->seq() > 5);
    }
    CHECK(smallestWorst < 200000.0);
}

}

int main() {
    testProjectDocument();
    testProjectCache();
    testProjectSizeLimits();
    testApplyKeepsShowState();
    testApplyDeckLifecycle();
    testCueIds();
    testLivePaths();
    testJoinAndHold();
    testEditFlow();
    testViewerCannotShare();
    testManualShare();
    testOfflineMergeAndConflicts();
    testUndoRedo();
    testUndoHistoryLimit();
    testBackoffAfterRefusedBatch();
    testUnmatchedValues();
    testShowStateNeverTravels();
    testKeepMineJoin();
    testDroppedFlightRecovers();
    testRandomizedConvergence();
    return testing::finish();
}
