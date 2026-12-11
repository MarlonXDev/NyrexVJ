#include "app/collab_selftest.hpp"

#include "app/app.hpp"
#include "app/collab_system.hpp"
#include "control/collab_net.hpp"
#include "control/sync_system.hpp"
#include "core/collab_bridge.hpp"
#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/settings.hpp"
#include "render/clip_library.hpp"
#include "render/engine.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kPort = 19040;
constexpr int kDecks = 16;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool near(double a, double b, double tolerance = 0.01) {
    return std::fabs(a - b) <= tolerance;
}

struct Report {
    json items = json::array();
    int passed = 0;
    int failed = 0;

    void check(bool ok, const std::string& name, const std::string& detail = std::string()) {
        json item;
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items.push_back(item);
        if (ok) {
            ++passed;
        } else {
            ++failed;
            logLine("Collaboration self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }
};

Layer& deckLayer(Composition& comp, int deck, int layer) {
    if (deck == comp.activeDeck) {
        return comp.layers[static_cast<size_t>(layer)];
    }
    return comp.decks[static_cast<size_t>(deck)].layers[static_cast<size_t>(layer)];
}

std::unique_ptr<Composition> populated(int variant, int decks, bool heavy) {
    std::unique_ptr<Composition> owned = std::make_unique<Composition>();
    Composition& comp = *owned;
    comp.name = "Show " + std::to_string(variant);
    comp.bpm = 120.0f + static_cast<float>(variant);
    comp.beatsPerBar = 4;
    const int clips = static_cast<int>(clipLibrary().size());
    for (int d = 0; d < decks; ++d) {
        const size_t index = static_cast<size_t>(d);
        comp.deckUsed[index] = true;
        comp.deckNames[index] = "Deck " + std::to_string(d);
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
    comp.master.level = 0.8f;
    return owned;
}

std::vector<Cue> sampleCues() {
    return {Cue{1.5, "layer1", 1.0f}, Cue{4.0, "layer2", 0.5f}, Cue{9.0, "master", 0.25f}};
}

struct Guest {
    collab::Net net;
    std::unique_ptr<collab::Client> client;
    collab::Bridge bridge;
    Composition comp;
    std::vector<Cue> cues;
    collab::JoinMode mode = collab::JoinMode::TakeShared;
    bool joinPending = false;
    int port = kPort;
    double joinedAt = -1.0;
    double startedAt = 0.0;
    double updateSum = 0.0;
    double updateWorst = 0.0;
    long updates = 0;

    static collab::BridgeConfig config() {
        collab::BridgeConfig value;
        value.interval = 0.05;
        return value;
    }

    Guest() : bridge(collab::systemRandom(), config()) {}

    std::shared_ptr<tls::Context> tlsContext;

    bool open(const std::string& invite, collab::JoinMode joinMode, double now) {
        std::string id;
        collab::Key key{};
        std::string pin;
        if (!collab::UserTable::parseInvite(invite, id, key, pin)) {
            return false;
        }
        tlsContext.reset();
        if (!pin.empty()) {
            std::string error;
            tlsContext = tls::clientContext(pin, error);
            if (!tlsContext) {
                return false;
            }
        }
        collab::ClientConfig clientConfig;
        clientConfig.userId = id;
        clientConfig.key = key;
        client = std::make_unique<collab::Client>(clientConfig, collab::systemRandom());
        bridge.reset();
        mode = joinMode;
        joinPending = true;
        joinedAt = -1.0;
        startedAt = now;
        client->connect(net.connect("127.0.0.1", port, tlsContext), now);
        return true;
    }

    void close(double now) {
        if (client) {
            client->disconnect(now);
        }
    }

    void reconnect(double now) {
        if (client) {
            client->connect(net.connect("127.0.0.1", port, tlsContext), now);
        }
    }

    void update(double now) {
        if (!client) {
            return;
        }
        client->update(now);
        if (joinPending && client->online()) {
            bridge.join(comp, cues, client->project().root(), mode);
            joinPending = false;
            joinedAt = now;
        }
        if (!joinPending) {
            const double begin = nowSeconds();
            bridge.update(comp, cues, *client, now);
            const double spent = nowSeconds() - begin;
            updateSum += spent;
            updateWorst = std::max(updateWorst, spent);
            ++updates;
        }
    }

    bool ready() const { return client && client->online() && !joinPending; }
};

struct Rig {
    App& app;
    Engine& engine;
    SyncSystem& sync;
    CollabSystem& host;
    std::vector<Guest*> guests;
    double updateSum = 0.0;
    double updateWorst = 0.0;
    long updates = 0;

    explicit Rig(App& target) : app(target), engine(target.engine()), sync(target.syncSystem()), host(target.collab()) {}

    template <typename Done>
    bool run(double seconds, Done done) {
        const double end = nowSeconds() + seconds;
        while (nowSeconds() < end) {
            const double now = nowSeconds();
            host.update(now, false);
            const double spent = nowSeconds() - now;
            updateSum += spent;
            updateWorst = std::max(updateWorst, spent);
            ++updates;
            for (Guest* guest : guests) {
                guest->update(now);
            }
            if (done()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return done();
    }

    void settle(double seconds) {
        run(seconds, [] { return false; });
    }

    void resetCost() {
        updateSum = 0.0;
        updateWorst = 0.0;
        updates = 0;
    }
};

struct Stat {
    std::vector<double> values;

    void add(double value) { values.push_back(value); }
    json summary() const {
        if (values.empty()) {
            return json::object();
        }
        std::vector<double> sorted = values;
        std::sort(sorted.begin(), sorted.end());
        double sum = 0.0;
        for (double value : sorted) {
            sum += value;
        }
        return {{"count", sorted.size()}, {"meanMs", sum / static_cast<double>(sorted.size())}, {"medianMs", sorted[sorted.size() / 2]}, {"worstMs", sorted.back()}};
    }
};

const collab::Member* findMember(const std::vector<collab::Member>& members, const std::string& name) {
    for (const collab::Member& member : members) {
        if (member.name == name) {
            return &member;
        }
    }
    return nullptr;
}

std::string pathWith(const std::vector<collab::PendingChange>& list, const std::string& part) {
    for (const collab::PendingChange& change : list) {
        if (change.path.find(part) != std::string::npos) {
            return change.path;
        }
    }
    return std::string();
}

void testDefaults(App& app, Rig& rig, Report& report, json& out) {
    CollabSettings defaults;
    report.check(!defaults.enabled && !defaults.allowRemote && !defaults.autoShare && defaults.protectLive && defaults.port == 9040, "collaboration is off by default and safe when switched on");
    Settings settings;
    report.check(!settings.collabEnabled && !settings.collabAllowRemote && !settings.collabAutoShare && settings.collabProtectLive && settings.collabPort == 9040, "the program settings start with collaboration off");
    rig.host.configure(defaults);
    std::string error;
    report.check(!rig.host.startHost(nowSeconds(), error) && !error.empty(), "hosting is refused while the feature is off");
    report.check(!rig.host.join("127.0.0.1", kPort, "nvjc1-aaaaaaaa-0000000000000000000000000000000000000000000000000000000000000000", true, nowSeconds(), error), "joining is refused while the feature is off");
    const std::string before = compositionToJson(rig.engine.comp);
    const std::vector<Cue> cuesBefore = rig.sync.cues();
    const double begin = nowSeconds();
    for (int i = 0; i < 500; ++i) {
        rig.host.update(nowSeconds(), false);
    }
    const double spent = nowSeconds() - begin;
    report.check(!rig.host.active() && !rig.host.listening() && rig.host.netStats().bytesOut == 0 && rig.host.netStats().bytesIn == 0, "nothing is opened on the network while the feature is off");
    report.check(compositionToJson(rig.engine.comp) == before && rig.sync.cues().size() == cuesBefore.size(), "the live show is untouched while the feature is off");
    out["offCostMicrosecondsPerFrame"] = spent / 500.0 * 1.0e6;
    (void)app;
}

}

int runCollabSelfTest(App& app, const std::string& outputPath) {
    Report report;
    json out;
    out["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    Rig rig(app);
    Engine& engine = rig.engine;
    CollabSystem& host = rig.host;
    const std::unique_ptr<Composition> savedCopy = std::make_unique<Composition>(engine.comp);
    const Composition& savedComp = *savedCopy;
    const std::vector<Cue> savedCues = rig.sync.cues();
    const CollabSettings savedSettings = host.settings();

    const fs::path folder = fs::temp_directory_path() / "nyrexvj_collab_selftest";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    host.setUsersPath((folder / "collab_users.json").string());

    engine.applyComposition(*populated(0, kDecks, true));
    rig.sync.cues() = sampleCues();

    testDefaults(app, rig, report, out);

    CollabSettings on;
    on.enabled = true;
    on.port = kPort;
    on.name = "Host";
    host.configure(on);
    host.load();
    collab::UserRecord ben;
    collab::UserRecord vera;
    std::string error;
    report.check(host.addUser("Ben", collab::Role::Editor, ben, error) && host.addUser("Vera", collab::Role::Viewer, vera, error), "two people can be invited with their own invitations");
    const std::string benInvite = host.inviteFor(ben.id);
    const std::string veraInvite = host.inviteFor(vera.id);
    report.check(benInvite != veraInvite && benInvite.rfind("nvjc1-", 0) == 0, "every invitation is different");
    {
        std::ifstream file(host.usersPath());
        std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        report.check(!text.empty() && fs::exists(host.usersPath()), "the invitations are stored in a private file");
    }
    const bool started = host.startHost(nowSeconds(), error);
    report.check(started && host.listening() && host.port() == kPort && host.mode() == CollabMode::Host, "hosting starts on the chosen port", error);
    report.check(started && !host.listeningForOthers(), "hosting listens on this computer only while other computers are not allowed");
    if (!started) {
        host.shutdown(nowSeconds());
        engine.applyComposition(savedComp);
        rig.sync.cues() = savedCues;
        host.configure(savedSettings);
        out["items"] = report.items;
        out["passed"] = report.passed;
        out["failed"] = report.failed;
        if (!outputPath.empty()) {
            std::ofstream file(outputPath);
            file << out.dump(2) << '\n';
        }
        return 1;
    }
    rig.settle(0.3);

    std::unique_ptr<Guest> guest1 = std::make_unique<Guest>();
    std::unique_ptr<Guest> guest2 = std::make_unique<Guest>();
    std::unique_ptr<Guest> guest3 = std::make_unique<Guest>();
    Guest& g1 = *guest1;
    Guest& g2 = *guest2;
    Guest& g3 = *guest3;
    rig.guests = {&g1, &g2, &g3};

    const double joinBegin = nowSeconds();
    report.check(g1.open(benInvite, collab::JoinMode::TakeShared, nowSeconds()), "the first guest uses its invitation");
    const bool g1Ready = rig.run(6.0, [&] { return g1.ready(); });
    const double joinSeconds = nowSeconds() - joinBegin;
    report.check(g1Ready && g1.client->role() == collab::Role::Editor && g1.client->mayEdit(), "an editor joins and may change the project");
    if (tls::available()) {
        const collab::Security security = g1.net.clientSecurity();
        report.check(host.hostEncrypted() && benInvite.find("-tls-" + host.tlsFingerprint()) != std::string::npos, "with TLS on the host listens with TLS and the invitation carries the certificate fingerprint");
        report.check(security.tls && security.established && tls::fingerprintsEqual(security.fingerprint, host.tlsFingerprint()), "the guest joins encrypted and the certificate matches the invitation");
    }
    out["join"] = {{"secondsToOnline", joinSeconds}, {"projectBytes", host.host() != nullptr ? host.host()->project().bytes() : 0}, {"decks", kDecks}};

    rig.run(3.0, [&] { return g1.bridge.status().held > 0 || g1.comp.deckNames[9] == "Deck 9"; });
    report.check(g1.comp.deckNames[9] == "Deck 9" && g1.comp.decks[9].layers[0].opacity > 0.0f, "decks that are not live arrive in the guest right away");
    report.check(g1.bridge.status().held > 0, "the live deck and the cues of the host wait until the guest takes them");
    g1.bridge.requestTakeLive();
    const bool tookLive = rig.run(4.0, [&] { return g1.bridge.status().held == 0 && g1.cues.size() == 3; });
    report.check(tookLive && near(g1.comp.layers[0].opacity, engine.comp.layers[0].opacity, 0.001) && g1.bridge.status().conflicts == 0, "taking the live parts gives the guest the same show as the host");
    report.check(g1.bridge.status().outgoing == 0 && host.bridge().status().outgoing == 0, "joining does not create changes on either side");

    const std::string showBefore = compositionToJson(engine.comp);
    Stat shareLatency;
    {
        Layer& layer = deckLayer(g1.comp, 3, 1);
        layer.opacity = 0.9f;
        const double begin = nowSeconds();
        g1.bridge.requestShare();
        const bool arrived = rig.run(4.0, [&] { return near(deckLayer(engine.comp, 3, 1).opacity, 0.9f); });
        shareLatency.add((nowSeconds() - begin) * 1000.0);
        report.check(arrived, "a change to a deck that is not live reaches the host show");
    }
    {
        deckLayer(g1.comp, 0, 0).opacity = 0.33f;
        g1.bridge.requestShare();
        const float live = engine.comp.layers[0].opacity;
        rig.run(2.0, [&] { return host.bridge().status().held > 0; });
        report.check(host.bridge().status().held > 0 && near(engine.comp.layers[0].opacity, live, 0.0001), "a change to the live deck waits on the host and the picture stays as it is");
        report.check(compositionToJson(engine.comp) != showBefore, "only the non-live change is part of the show");
        host.takeIntoShow();
        const bool took = rig.run(3.0, [&] { return near(engine.comp.layers[0].opacity, 0.33f); });
        report.check(took && host.bridge().status().held == 0, "the host takes the waiting change into the show on request");
    }

    {
        deckLayer(engine.comp, 9, 0).opacity = 0.6f;
        deckLayer(g1.comp, 9, 1).opacity = 0.4f;
        host.shareNow();
        g1.bridge.requestShare();
        const bool both = rig.run(5.0, [&] { return near(deckLayer(engine.comp, 9, 1).opacity, 0.4f) && near(deckLayer(g1.comp, 9, 0).opacity, 0.6f); });
        report.check(both && host.bridge().status().conflicts == 0 && g1.bridge.status().conflicts == 0, "changes to different values at the same time both survive");
    }
    {
        deckLayer(engine.comp, 7, 2).speed = 1.7f;
        deckLayer(g1.comp, 7, 2).speed = 0.4f;
        g1.bridge.requestShare();
        const bool clash = rig.run(4.0, [&] { return host.bridge().status().conflicts > 0; });
        const std::string path = pathWith(host.bridge().status().conflictList, "decks/7/");
        report.check(clash && !path.empty() && near(deckLayer(engine.comp, 7, 2).speed, 1.7f), "two changes to the same value are listed and nothing is overwritten");
        host.bridge().takeTheirs(path);
        const bool theirs = rig.run(3.0, [&] { return near(deckLayer(engine.comp, 7, 2).speed, 0.4f); });
        report.check(theirs && host.bridge().status().conflicts == 0, "taking the other change settles the clash");
    }
    {
        deckLayer(engine.comp, 8, 2).speed = 1.5f;
        deckLayer(g1.comp, 8, 2).speed = 0.3f;
        g1.bridge.requestShare();
        rig.run(4.0, [&] { return host.bridge().status().conflicts > 0; });
        const std::string path = pathWith(host.bridge().status().conflictList, "decks/8/");
        host.bridge().keepMine(path);
        host.shareNow();
        const bool mine = rig.run(5.0, [&] { return near(deckLayer(g1.comp, 8, 2).speed, 1.5f) && host.bridge().status().conflicts == 0; });
        report.check(!path.empty() && mine && near(deckLayer(engine.comp, 8, 2).speed, 1.5f), "keeping the own change shares it and settles the clash");
    }

    report.check(g2.open(veraInvite, collab::JoinMode::TakeShared, nowSeconds()), "the second guest uses a viewer invitation");
    const bool g2Ready = rig.run(6.0, [&] { return g2.ready(); });
    report.check(g2Ready && g2.client->role() == collab::Role::Viewer && !g2.client->mayEdit(), "a viewer joins but may not edit");
    {
        const float before = deckLayer(engine.comp, 4, 0).opacity;
        deckLayer(g2.comp, 4, 0).opacity = 0.05f;
        g2.bridge.requestShare();
        std::vector<collab::Op> ops;
        collab::Op op;
        op.kind = collab::OpKind::Set;
        op.path = "decks/4/layers/0/opacity";
        op.value = 0.05;
        op.wasMissing = false;
        op.was = before;
        ops.push_back(op);
        const bool accepted = g2.client->submit(ops, collab::Policy::Force, nowSeconds());
        rig.settle(1.5);
        report.check(near(deckLayer(engine.comp, 4, 0).opacity, before, 0.0001) && (!accepted || host.stats().opsRefused > 0), "a viewer cannot change the project");
    }
    {
        std::string bad = benInvite;
        const size_t tlsMark = bad.find("-tls-");
        char& keyChar = bad[(tlsMark == std::string::npos ? bad.size() : tlsMark) - 1];
        keyChar = keyChar == '0' ? '1' : '0';
        g3.open(bad, collab::JoinMode::TakeShared, nowSeconds());
        const bool refused = rig.run(5.0, [&] { return g3.client->state() == collab::Client::State::Rejected; });
        report.check(refused && !g3.client->online() && host.stats().authFailures >= 1, "a wrong invitation is refused");
        report.check(g3.client->state() == collab::Client::State::Rejected && !g3.client->mayEdit(), "a refused guest gets no access");
    }

    {
        g1.close(nowSeconds());
        rig.settle(0.8);
        const collab::Member* member = findMember(host.members(), "Ben");
        report.check(member != nullptr && !member->online, "the host sees that the guest went away");
        deckLayer(g1.comp, 11, 0).opacity = 0.8f;
        deckLayer(engine.comp, 11, 1).opacity = 0.2f;
        host.shareNow();
        rig.settle(0.6);
        g1.reconnect(nowSeconds());
        const bool back = rig.run(8.0, [&] { return g1.client->online(); });
        g1.bridge.requestShare();
        const bool merged = rig.run(6.0, [&] { return near(deckLayer(engine.comp, 11, 0).opacity, 0.8f) && near(deckLayer(g1.comp, 11, 1).opacity, 0.2f); });
        report.check(back && merged, "work done during a network outage is merged after the guest reconnects");
    }

    {
        const float original = deckLayer(g1.comp, 12, 0).opacity;
        const std::uint64_t sharedBefore = g1.bridge.status().shared;
        deckLayer(g1.comp, 12, 0).opacity = 0.55f;
        g1.bridge.requestShare();
        const bool confirmed = rig.run(4.0, [&] { return near(deckLayer(engine.comp, 12, 0).opacity, 0.55f) && g1.bridge.status().shared > sharedBefore && g1.bridge.status().outgoing == 0; });
        const bool canUndo = g1.bridge.canUndo();
        const collab::UndoResult result = g1.bridge.undo(g1.comp, g1.cues, *g1.client);
        const bool undone = rig.run(5.0, [&] { return near(deckLayer(engine.comp, 12, 0).opacity, original); });
        report.check(confirmed && canUndo && result.changed > 0 && undone && near(deckLayer(g1.comp, 12, 0).opacity, original), "an undo takes back only the own shared change and the host follows");
    }

    {
        Stat guestToHost;
        Stat hostToGuest;
        for (int i = 0; i < 20; ++i) {
            const float value = 0.3f + 0.03f * static_cast<float>(i);
            deckLayer(g1.comp, 5, 3).opacity = value;
            const double begin = nowSeconds();
            g1.bridge.requestShare();
            if (rig.run(3.0, [&] { return near(deckLayer(engine.comp, 5, 3).opacity, value, 0.001); })) {
                guestToHost.add((nowSeconds() - begin) * 1000.0);
            }
        }
        for (int i = 0; i < 20; ++i) {
            const float value = 0.9f - 0.03f * static_cast<float>(i);
            deckLayer(engine.comp, 6, 2).opacity = value;
            const double begin = nowSeconds();
            host.shareNow();
            if (rig.run(3.0, [&] { return near(deckLayer(g1.comp, 6, 2).opacity, value, 0.001); })) {
                hostToGuest.add((nowSeconds() - begin) * 1000.0);
            }
        }
        report.check(guestToHost.values.size() == 20 && hostToGuest.values.size() == 20, "twenty changes in each direction all arrive");
        out["latency"] = {{"guestToHost", guestToHost.summary()}, {"hostToGuest", hostToGuest.summary()}, {"note", "includes the check interval of the host (0.25 s) and the guest (0.05 s)"}};
    }

    {
        rig.resetCost();
        for (int d = 1; d < kDecks; ++d) {
            for (int l = 0; l < kLayerCount; ++l) {
                deckLayer(g1.comp, d, l).opacity = 0.1f + 0.05f * static_cast<float>((d + l) % 10);
            }
        }
        const double begin = nowSeconds();
        g1.bridge.requestShare();
        const bool bulk = rig.run(12.0, [&] {
            for (int d = 1; d < kDecks; ++d) {
                for (int l = 0; l < kLayerCount; ++l) {
                    if (!near(deckLayer(engine.comp, d, l).opacity, 0.1f + 0.05f * static_cast<float>((d + l) % 10), 0.001)) {
                        return false;
                    }
                }
            }
            return true;
        });
        const double seconds = nowSeconds() - begin;
        report.check(bulk, "a bulk change of every layer in fifteen decks arrives complete");
        out["bulk"] = {{"values", (kDecks - 1) * kLayerCount}, {"seconds", seconds}, {"hostFrameMeanMicroseconds", rig.updates > 0 ? rig.updateSum / static_cast<double>(rig.updates) * 1.0e6 : 0.0}, {"hostFrameWorstMicroseconds", rig.updateWorst * 1.0e6}};
    }

    {
        const collab::BridgeStatus& hostBridge = host.bridge().status();
        const collab::BridgeStatus& guestBridge = g1.bridge.status();
        out["reconcile"] = {{"hostLastMicroseconds", hostBridge.lastMicros}, {"hostWorstMicroseconds", hostBridge.worstMicros}, {"hostRuns", hostBridge.runs}, {"guestLastMicroseconds", guestBridge.lastMicros}, {"guestWorstMicroseconds", guestBridge.worstMicros}, {"guestRuns", guestBridge.runs}, {"guestFrameMeanMicroseconds", g1.updates > 0 ? g1.updateSum / static_cast<double>(g1.updates) * 1.0e6 : 0.0}};
        report.check(hostBridge.worstMicros < 100000.0 && guestBridge.worstMicros < 100000.0, "a full comparison of a sixteen deck show stays below 100 ms");
    }

    {
        host.kickUser(ben.id, nowSeconds());
        const bool dropped = rig.run(5.0, [&] { return !g1.client->online(); });
        report.check(dropped, "the host can remove a person from the session");
        out["session"] = host.report();
    }

    for (Guest* guest : rig.guests) {
        guest->close(nowSeconds());
    }
    rig.guests.clear();
    host.leave(nowSeconds());
    report.check(!host.listening() && host.mode() == CollabMode::Off, "leaving closes the port again");

    {
        CollabSettings remote = on;
        remote.allowRemote = true;
        host.configure(remote);
        std::string remoteError;
        const bool again = host.startHost(nowSeconds(), remoteError);
        report.check(again && host.listeningForOthers(), "hosting listens for other computers only after that setting is on", remoteError);
        host.leave(nowSeconds());
        host.configure(on);
    }

    {
        const std::string keyText = collab::hexEncode(ben.key.data(), ben.key.size());
        logLine("Self test line with the invitation " + benInvite + " and the key " + keyText);
        std::ifstream logFile(fs::path(userDataDir()) / "nyrexvj.log");
        const std::string logText((std::istreambuf_iterator<char>(logFile)), std::istreambuf_iterator<char>());
        const bool hidden = logText.find(keyText) == std::string::npos && logText.find(benInvite) == std::string::npos;
        report.check(logText.find("Self test line with the invitation nvjc1-" + ben.id) != std::string::npos && hidden, "an invitation and its key are hidden in the log file");
    }

    host.shutdown(nowSeconds());
    engine.applyComposition(savedComp);
    rig.sync.cues() = savedCues;
    host.configure(savedSettings);
    fs::remove_all(folder, ec);

    out["items"] = report.items;
    out["passed"] = report.passed;
    out["failed"] = report.failed;
    const std::string text = out.dump(2);
    logLine("Collaboration self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << text << '\n';
    }
    return report.failed == 0 ? 0 : 1;
}

}
