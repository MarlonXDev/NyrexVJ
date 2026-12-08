#include "check.hpp"

#include "core/collab_doc.hpp"
#include "core/collab_session.hpp"
#include "core/collab_wire.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {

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

Json sampleRoot() {
    Json root = Document::emptyRoot();
    root["meta"] = Json{{"beatsPerBar", 4}};
    root["decks"] = Json::object();
    root["decks"]["0"] = Json{{"name", "Main"}, {"layers", Json::array({Json{{"opacity", 1.0}, {"cells", Json::array({"a", nullptr, "b"})}}, Json{{"opacity", 0.5}, {"cells", Json::array({nullptr, nullptr, nullptr})}}})}};
    root["cues"] = Json::object();
    root["cues"]["c1"] = Json{{"seconds", 1.5}, {"target", "layer1"}, {"value", 1.0}};
    return root;
}

Op setOp(const std::string& path, const Json& value, const Json* was = nullptr) {
    Op op;
    op.path = path;
    op.value = value;
    if (was != nullptr) {
        op.was = *was;
        op.wasMissing = false;
    }
    return op;
}

Op eraseOp(const std::string& path, const Json* was = nullptr) {
    Op op;
    op.kind = OpKind::Erase;
    op.path = path;
    if (was != nullptr) {
        op.was = *was;
        op.wasMissing = false;
    }
    return op;
}

Op setWas(const std::string& path, const Json& value, const Json& was) {
    return setOp(path, value, &was);
}

Op eraseWas(const std::string& path, const Json& was) {
    return eraseOp(path, &was);
}

void testPaths() {
    CHECK(validPath("decks/0/layers/1/opacity"));
    CHECK(!validPath(""));
    CHECK(!validPath("/decks"));
    CHECK(!validPath("decks//0"));
    CHECK(!validPath("decks/../x"));
    CHECK(!validPath("decks/a b"));
    CHECK(!validPath(std::string(300, 'a')));
    CHECK(!validPath("a/b/c/d/e/f/g/h/i/j/k"));
    CHECK(validPath("a/b/c/d/e/f/g/h/i/j"));
    CHECK(validSegment("c-12_x"));
    CHECK(!validSegment("c.12"));
    CHECK(!validSegment(std::string(49, 'a')));
    CHECK(pathCovers("decks/0", "decks/0/layers"));
    CHECK(pathCovers("decks/0", "decks/0"));
    CHECK(!pathCovers("decks/0", "decks/01"));
    CHECK(parentPath("a/b/c") == "a/b");
    CHECK(parentPath("a").empty());
    CHECK(childPath("", "a") == "a");
    CHECK(childPath("a", "b") == "a/b");
    CHECK(splitPath("a/b/c").size() == 3);
    CHECK(rootAllowed("decks"));
    CHECK(!rootAllowed("venue"));
}

void testFindAndSet() {
    Json root = sampleRoot();
    CHECK(findPath(root, "decks/0/layers/0/opacity") != nullptr);
    CHECK(*findPath(root, "decks/0/layers/1/opacity") == 0.5);
    CHECK(findPath(root, "decks/0/layers/2") == nullptr);
    CHECK(findPath(root, "decks/0/layers/01") == nullptr);
    CHECK(findPath(root, "decks/0/name/x") == nullptr);
    CHECK(setPath(root, "decks/0/layers/1/opacity", 0.9, false));
    CHECK(*findPath(root, "decks/0/layers/1/opacity") == 0.9);
    CHECK(!setPath(root, "decks/0/layers/5/opacity", 0.9, false));
    CHECK(!setPath(root, "decks/7/name", "x", false));
    CHECK(setPath(root, "decks/7/name", "x", true));
    CHECK(*findPath(root, "decks/7/name") == "x");
    CHECK(!setPath(root, "decks/0/name/deeper", 1, true));
    CHECK(erasePath(root, "decks/7/name"));
    CHECK(!erasePath(root, "decks/7/name"));
    CHECK(!erasePath(root, "decks/0/layers/0"));
}

void testValueLimits() {
    std::string reason;
    CHECK(validValue(Json(1.5), reason));
    CHECK(validValue(Json(nullptr), reason));
    CHECK(!validValue(Json(std::string(600, 'x')), reason));
    Json deep = 1;
    for (int i = 0; i < 20; ++i) {
        deep = Json::array({deep});
    }
    CHECK(!validValue(deep, reason));
    Json wide = Json::array();
    for (int i = 0; i < 5000; ++i) {
        wide.push_back(i);
    }
    CHECK(!validValue(wide, reason));
    Json badKey = Json::object();
    badKey["bad key"] = 1;
    CHECK(!validValue(badKey, reason));
    CHECK(!validValue(Json(std::numeric_limits<double>::infinity()), reason));
}

void testOpJson() {
    const Json was = 0.5;
    const Op op = setOp("decks/0/layers/1/opacity", 0.9, &was);
    const Json node = opToJson(op);
    Op back;
    std::string reason;
    CHECK(opFromJson(node, back, reason));
    CHECK(back.path == op.path && back.value == op.value && !back.wasMissing && back.was == was);
    const Op erase = eraseOp("decks/0/name");
    Op backErase;
    CHECK(opFromJson(opToJson(erase), backErase, reason));
    CHECK(backErase.kind == OpKind::Erase && backErase.wasMissing);
    CHECK(!opFromJson(Json{{"p", "decks/0"}, {"k", "x"}}, back, reason));
    CHECK(!opFromJson(Json{{"p", "decks/0"}, {"k", "s"}}, back, reason));
    CHECK(!opFromJson(Json{{"p", 5}, {"k", "s"}, {"v", 1}}, back, reason));
    CHECK(!opFromJson(Json{{"p", "venue/x"}, {"k", "s"}, {"v", 1}}, back, reason));
    CHECK(!opFromJson(Json{{"p", "decks"}, {"k", "e"}}, back, reason));
    CHECK(!opFromJson(Json::array(), back, reason));
}

void testApply() {
    Document doc(sampleRoot());
    ApplyInfo info;
    const Json half = 0.5;
    CHECK(doc.apply(setOp("decks/0/layers/1/opacity", 0.8, &half), Policy::Hold, info) == Outcome::Applied);
    CHECK(info.hadReplaced && info.replaced == 0.5);
    CHECK(*doc.find("decks/0/layers/1/opacity") == 0.8);
    CHECK(doc.apply(setOp("decks/0/layers/1/opacity", 0.8, &half), Policy::Hold, info) == Outcome::Same);
    CHECK(doc.apply(setOp("decks/0/layers/1/opacity", 0.3, &half), Policy::Hold, info) == Outcome::Conflict);
    CHECK(*doc.find("decks/0/layers/1/opacity") == 0.8);
    CHECK(doc.apply(setOp("decks/0/layers/1/opacity", 0.3, &half), Policy::Force, info) == Outcome::Overwrote);
    CHECK(*doc.find("decks/0/layers/1/opacity") == 0.3);
    CHECK(doc.apply(setOp("decks/0/layers/9/opacity", 0.3), Policy::Force, info) == Outcome::Stale);
    CHECK(doc.apply(setOp("decks/4/name", "x"), Policy::Force, info) == Outcome::Stale);
    CHECK(doc.apply(setOp("decks/4", Json{{"name", "x"}}), Policy::Hold, info) == Outcome::Applied);
    CHECK(doc.apply(setWas("decks/4/name", "y", Json("x")), Policy::Hold, info) == Outcome::Applied);
    CHECK(doc.apply(eraseWas("decks/4/name", Json("y")), Policy::Hold, info) == Outcome::Applied);
    CHECK(doc.apply(eraseOp("decks/4/name"), Policy::Hold, info) == Outcome::Same);
    CHECK(doc.apply(setOp("venue/x", 1), Policy::Force, info) == Outcome::Invalid);
    CHECK(doc.apply(setWas("decks/0/layers/0/cells/1", "x", Json(nullptr)), Policy::Hold, info) == Outcome::Applied);
    CHECK(*doc.find("decks/0/layers/0/cells/1") == "x");
    CHECK(doc.apply(setWas("decks/0/layers/0/cells/1", nullptr, Json(nullptr)), Policy::Hold, info) == Outcome::Conflict);
}

void testCues() {
    Document doc(sampleRoot());
    ApplyInfo info;
    CHECK(doc.apply(setOp("cues/c2", Json{{"seconds", 2.0}, {"target", "x"}, {"value", 0.5}}), Policy::Hold, info) == Outcome::Applied);
    CHECK(doc.cueCount() == 2);
    CHECK(doc.apply(setOp("cues/c3", Json{{"seconds", -1.0}, {"target", "x"}, {"value", 0.5}}), Policy::Hold, info) == Outcome::Invalid);
    CHECK(doc.apply(setOp("cues/c3", Json{{"seconds", 1.0}, {"target", 5}, {"value", 0.5}}), Policy::Hold, info) == Outcome::Invalid);
    CHECK(doc.apply(setOp("cues/c3", Json{{"seconds", 1.0}, {"target", "x"}}), Policy::Hold, info) == Outcome::Invalid);
    CHECK(doc.apply(setOp("cues/c3", Json{{"seconds", 1.0}, {"target", "x"}, {"value", 1}, {"extra", 1}}), Policy::Hold, info) == Outcome::Invalid);
    CHECK(doc.apply(setOp("cues", Json::object()), Policy::Force, info) == Outcome::Invalid);
    CHECK(doc.apply(setWas("cues/c2/value", 0.75, Json(0.5)), Policy::Hold, info) == Outcome::Applied);
    CHECK(doc.apply(setOp("cues/c2/bogus", 1), Policy::Hold, info) == Outcome::Invalid);
    CHECK(doc.apply(eraseOp("cues/c2"), Policy::Force, info) == Outcome::Overwrote);
    CHECK(doc.cueCount() == 1);
    for (size_t i = 0; i < kMaxCueEntries + 5; ++i) {
        Json entry{{"seconds", static_cast<double>(i)}, {"target", "t"}, {"value", 1.0}};
        const bool full = doc.cueCount() >= kMaxCueEntries;
        const Outcome outcome = doc.apply(setOp("cues/n" + std::to_string(i), entry), Policy::Hold, info);
        CHECK(full ? outcome == Outcome::Invalid : outcome == Outcome::Applied);
    }
    CHECK(doc.cueCount() == kMaxCueEntries);
}

void testRootValidation() {
    std::string reason;
    CHECK(Document::validRoot(sampleRoot(), reason));
    Json bad = sampleRoot();
    bad["venue"] = Json::object();
    CHECK(!Document::validRoot(bad, reason));
    bad = sampleRoot();
    bad["decks"] = 5;
    CHECK(!Document::validRoot(bad, reason));
    bad = sampleRoot();
    bad["cues"]["c9"] = Json{{"seconds", "x"}, {"target", "t"}, {"value", 1}};
    CHECK(!Document::validRoot(bad, reason));
    CHECK(!Document::validRoot(Json::array(), reason));
    Document broken(Json::array());
    CHECK(broken.root().is_object() && broken.root().contains("decks"));
    Document doc(sampleRoot());
    CHECK(!doc.replaceRoot(Json::object({{"venue", Json::object()}}), reason));
    CHECK(doc.replaceRoot(Json::object(), reason));
    CHECK(doc.root().contains("cues"));
}

void testDocumentSize() {
    Document doc;
    ApplyInfo info;
    int applied = 0;
    Outcome last = Outcome::Applied;
    for (int i = 0; i < 80 && last == Outcome::Applied; ++i) {
        Json big = Json::array();
        for (int j = 0; j < 2000; ++j) {
            big.push_back(1.23456789 + j);
        }
        last = doc.apply(setOp("modulators/k" + std::to_string(i), big), Policy::Force, info);
        if (last == Outcome::Applied) {
            ++applied;
        }
    }
    CHECK(last == Outcome::Invalid);
    CHECK(applied > 10 && applied < 80);
    CHECK(info.reason == "The project is too large");
}

void testDiff() {
    Json a = sampleRoot();
    Json b = sampleRoot();
    CHECK(diffDocuments(a, b).empty());
    b["decks"]["0"]["layers"][1]["opacity"] = 0.9;
    b["decks"]["0"]["layers"][0]["cells"][1] = "z";
    b["decks"]["1"] = Json{{"name", "Second"}};
    b["cues"].erase("c1");
    b["cues"]["c2"] = Json{{"seconds", 3.0}, {"target", "x"}, {"value", 1.0}};
    const std::vector<Op> ops = diffDocuments(a, b);
    CHECK(ops.size() == 5);
    Json replay = a;
    Document doc(a);
    ApplyInfo info;
    for (const Op& op : ops) {
        CHECK(outcomeApplied(doc.apply(op, Policy::Hold, info)));
    }
    CHECK(doc.root() == b);
    b["decks"]["0"]["layers"][0]["cells"] = Json::array({"a", "b"});
    const std::vector<Op> resize = diffDocuments(a, b);
    bool whole = false;
    for (const Op& op : resize) {
        whole = whole || op.path == "decks/0/layers/0/cells";
    }
    CHECK(whole);
    CHECK(diffDocuments(Json::array(), b).empty());
}

void testDiffSplitsLargeNewObjects() {
    Json a = Document::emptyRoot();
    Json b = Document::emptyRoot();
    b["decks"]["5"] = Json::object();
    for (int i = 0; i < 12; ++i) {
        Json list = Json::array();
        for (int j = 0; j < 400; ++j) {
            list.push_back(0.123456 + j);
        }
        b["decks"]["5"]["part" + std::to_string(i)] = list;
    }
    const std::vector<Op> ops = diffDocuments(a, b);
    CHECK(ops.size() > 1);
    Document doc(a);
    ApplyInfo info;
    bool ok = true;
    for (const Op& op : ops) {
        ok = ok && outcomeApplied(doc.apply(op, Policy::Hold, info));
    }
    CHECK(ok);
    CHECK(doc.root() == b);
}

void testThreeWay() {
    const Json base = sampleRoot();
    Json mine = base;
    Json theirs = base;
    mine["decks"]["0"]["layers"][0]["opacity"] = 0.2;
    theirs["decks"]["0"]["layers"][1]["opacity"] = 0.7;
    std::vector<Difference> list = compareThreeWay(base, mine, theirs);
    CHECK(list.size() == 2);
    int mineCount = 0;
    int theirCount = 0;
    for (const Difference& item : list) {
        mineCount += item.kind == Difference::Kind::Mine ? 1 : 0;
        theirCount += item.kind == Difference::Kind::Theirs ? 1 : 0;
    }
    CHECK(mineCount == 1 && theirCount == 1);

    mine["decks"]["0"]["layers"][1]["opacity"] = 0.1;
    list = compareThreeWay(base, mine, theirs);
    int conflicts = 0;
    for (const Difference& item : list) {
        if (item.kind == Difference::Kind::Conflict) {
            ++conflicts;
            CHECK(item.path == "decks/0/layers/1/opacity");
            CHECK(item.base == 0.5 && item.mine == 0.1 && item.theirs == 0.7);
        }
    }
    CHECK(conflicts == 1);

    theirs["decks"]["0"]["layers"][1]["opacity"] = 0.1;
    list = compareThreeWay(base, mine, theirs);
    int same = 0;
    for (const Difference& item : list) {
        same += item.kind == Difference::Kind::Same ? 1 : 0;
    }
    CHECK(same == 1);

    Json removed = base;
    removed["cues"].erase("c1");
    Json changed = base;
    changed["cues"]["c1"]["value"] = 0.25;
    list = compareThreeWay(base, changed, removed);
    CHECK(list.size() == 1 && list[0].kind == Difference::Kind::Conflict && list[0].path == "cues/c1");
    CHECK(list[0].theirsMissing && !list[0].mineMissing);

    Json replacedList = base;
    replacedList["decks"]["0"]["layers"][0]["cells"] = Json::array({"a", "b"});
    Json tweaked = base;
    tweaked["decks"]["0"]["layers"][0]["cells"][1] = "q";
    list = compareThreeWay(base, tweaked, replacedList);
    CHECK(list.size() == 1 && list[0].kind == Difference::Kind::Conflict && list[0].path == "decks/0/layers/0/cells");
    list = compareThreeWay(base, replacedList, tweaked);
    CHECK(list.size() == 1 && list[0].kind == Difference::Kind::Conflict && list[0].path == "decks/0/layers/0/cells");
    CHECK(list[0].mine == Json::array({"a", "b"}) && list[0].theirs == tweaked["decks"]["0"]["layers"][0]["cells"]);
    list = compareThreeWay(base, removed, changed);
    CHECK(list.size() == 1 && list[0].kind == Difference::Kind::Conflict && list[0].path == "cues/c1");
    CHECK(list[0].mineMissing && !list[0].theirsMissing);

    CHECK(compareThreeWay(base, base, base).empty());
}


struct Rig {
    UserTable users;
    HostConfig config;
    std::unique_ptr<Host> host;
    UserRecord ada;
    UserRecord bo;
    UserRecord cy;
    double now = 100.0;
    std::vector<std::unique_ptr<Client>> clients;
    std::vector<std::shared_ptr<MemoryLink::Shared>> shared;

    explicit Rig(std::uint64_t seed = 1, const HostConfig& custom = HostConfig()) : config(custom) {
        std::string error;
        const RandomSource random = seeded(seed);
        users.add("Ada", Role::Editor, random, ada, error);
        users.add("Bo", Role::Viewer, random, bo, error);
        users.add("Cy", Role::Editor, random, cy, error);
        host = std::make_unique<Host>(config, users, seeded(seed + 1000));
        host->start(sampleRoot(), error);
    }

    Client& connect(const UserRecord& user, std::uint32_t address, std::uint64_t seed = 7) {
        ClientConfig cfg;
        cfg.userId = user.id;
        cfg.key = user.key;
        clients.push_back(std::make_unique<Client>(cfg, seeded(seed + clients.size())));
        attach(*clients.back(), address);
        return *clients.back();
    }

    void attach(Client& client, std::uint32_t address) {
        std::shared_ptr<MemoryLink::Shared> link;
        auto pair = MemoryLink::pair(link, address);
        shared.push_back(link);
        client.connect(std::move(pair.first), now);
        host->addLink(std::move(pair.second), now);
    }

    void step(int count = 1, double dt = 0.05) {
        for (int i = 0; i < count; ++i) {
            now += dt;
            host->update(now);
            for (auto& client : clients) {
                client->update(now);
            }
            host->update(now);
            for (auto& client : clients) {
                client->update(now);
            }
        }
    }

    void settle() {
        step(6);
    }
};

bool waitReport(Rig& rig, Client& client, SubmitReport& report) {
    for (int i = 0; i < 40; ++i) {
        rig.step();
        if (client.takeReport(report)) {
            return true;
        }
    }
    return false;
}

void testHandshakeAndSnapshot() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    CHECK(ada.state() == Client::State::Handshake);
    rig.settle();
    CHECK(ada.online());
    CHECK(ada.role() == Role::Editor);
    CHECK(ada.mayEdit());
    CHECK(ada.project().root() == rig.host->project().root());
    CHECK(ada.seq() == 0);
    CHECK(ada.sessionId() == rig.host->sessionId());
    CHECK(rig.host->onlineCount() == 1);
    const std::vector<Member> members = ada.members();
    CHECK(members.size() == 2);
    CHECK(members[0].site == kOwnerSite && members[0].online);
    CHECK(members[1].name == "Ada" && members[1].online && members[1].site != kOwnerSite);
    bool joined = false;
    for (const Event& event : rig.host->takeEvents()) {
        joined = joined || (event.kind == Event::Kind::Joined && event.name == "Ada");
    }
    CHECK(joined);
    CHECK(rig.host->stats().accepted == 1);
}

void testSubmitAndBroadcast() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    Client& cy = rig.connect(rig.cy, 0x7f000002u);
    Client& bo = rig.connect(rig.bo, 0x7f000003u);
    rig.settle();
    CHECK(ada.online() && cy.online() && bo.online());
    CHECK(!bo.mayEdit());
    CHECK(!bo.submit({setOp("decks/0/layers/1/opacity", 0.2)}, Policy::Force, rig.now));
    CHECK(ada.submit({setWas("decks/0/layers/1/opacity", 0.8, Json(0.5))}, Policy::Hold, rig.now));
    CHECK(ada.busy());
    CHECK(!ada.submit({setOp("decks/0/layers/1/opacity", 0.1)}, Policy::Hold, rig.now));
    SubmitReport report;
    CHECK(waitReport(rig, ada, report));
    CHECK(!ada.busy());
    CHECK(report.outcomes.size() == 1 && report.outcomes[0] == Outcome::Applied && report.seq == 1);
    rig.settle();
    CHECK(*rig.host->project().find("decks/0/layers/1/opacity") == 0.8);
    CHECK(cy.project().root() == rig.host->project().root());
    CHECK(bo.project().root() == rig.host->project().root());
    CHECK(ada.project().root() == rig.host->project().root());
    CHECK(ada.seq() == 1 && cy.seq() == 1 && bo.seq() == 1);
    const std::vector<RemoteChange> seen = cy.takeChanges();
    CHECK(seen.size() == 1 && seen[0].name == "Ada" && seen[0].ops.size() == 1 && seen[0].seq == 1);
    CHECK(ada.takeChanges().empty());
    const std::vector<RemoteChange> ownerSaw = rig.host->takeChanges();
    CHECK(ownerSaw.size() == 1 && ownerSaw[0].name == "Ada");
    CHECK(rig.host->log().size() == 1 && rig.host->log()[0].site != kOwnerSite);

    CHECK(rig.host->submit({setWas("cues/c1/value", 0.25, Json(1.0))}, Policy::Hold, rig.now));
    SubmitReport ownerReport;
    CHECK(rig.host->takeReport(ownerReport) && ownerReport.outcomes[0] == Outcome::Applied);
    rig.settle();
    CHECK(ada.project().root() == rig.host->project().root() && bo.project().root() == rig.host->project().root());
    CHECK(rig.host->seq() == 2 && ada.seq() == 2);
}

void testConflictPolicies() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    Client& cy = rig.connect(rig.cy, 0x7f000002u);
    rig.settle();
    const Json base = 0.5;
    CHECK(ada.submit({setWas("decks/0/layers/1/opacity", 0.8, base)}, Policy::Hold, rig.now));
    CHECK(cy.submit({setWas("decks/0/layers/1/opacity", 0.2, base)}, Policy::Hold, rig.now));
    SubmitReport first;
    SubmitReport second;
    CHECK(waitReport(rig, ada, first));
    CHECK(waitReport(rig, cy, second));
    CHECK(first.outcomes[0] == Outcome::Applied);
    CHECK(second.outcomes[0] == Outcome::Conflict && second.seq == 0 && second.anyRefused());
    CHECK(*rig.host->project().find("decks/0/layers/1/opacity") == 0.8);
    rig.settle();
    CHECK(*cy.project().find("decks/0/layers/1/opacity") == 0.8);

    CHECK(cy.submit({setWas("decks/0/layers/1/opacity", 0.2, base)}, Policy::Force, rig.now));
    CHECK(waitReport(rig, cy, second));
    CHECK(second.outcomes[0] == Outcome::Overwrote);
    rig.settle();
    CHECK(*rig.host->project().find("decks/0/layers/1/opacity") == 0.2);
    CHECK(*ada.project().find("decks/0/layers/1/opacity") == 0.2);
    const std::vector<RemoteChange> seen = ada.takeChanges();
    CHECK(seen.size() == 1 && seen[0].overwrote && seen[0].name == "Cy");
    CHECK(rig.host->stats().conflicts >= 2);
    bool conflictEvent = false;
    for (const Event& event : rig.host->takeEvents()) {
        conflictEvent = conflictEvent || event.kind == Event::Kind::Conflict;
    }
    CHECK(conflictEvent);
}

void testPartialBatch() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    rig.settle();
    std::vector<Op> ops;
    ops.push_back(setWas("decks/0/layers/0/opacity", 0.4, Json(1.0)));
    ops.push_back(setWas("decks/0/layers/1/opacity", 0.9, Json(0.123)));
    ops.push_back(setOp("venue/x", 1));
    ops.push_back(setOp("decks/0/layers/0/cells/1", "q"));
    CHECK(ada.submit(ops, Policy::Hold, rig.now));
    SubmitReport report;
    CHECK(waitReport(rig, ada, report));
    CHECK(report.outcomes.size() == 4);
    CHECK(report.outcomes[0] == Outcome::Applied);
    CHECK(report.outcomes[1] == Outcome::Conflict);
    CHECK(report.outcomes[2] == Outcome::Invalid);
    CHECK(report.outcomes[3] == Outcome::Conflict);
    CHECK(report.seq == 1 && ada.seq() == 1);
    CHECK(ada.project().root() == rig.host->project().root());
    CHECK(*ada.project().find("decks/0/layers/0/opacity") == 0.4);
    CHECK(*ada.project().find("decks/0/layers/1/opacity") == 0.5);
}


struct RawPeer {
    std::shared_ptr<MemoryLink::Shared> shared;
    std::unique_ptr<MemoryLink> link;
    Channel channel{false};
    std::string clientNonce = "00112233445566778899aabbccddeeff";
    std::string hostNonce;
    Json lastReply;
    bool lastPlain = false;

    RawPeer(Rig& rig, std::uint32_t address) {
        auto pair = MemoryLink::pair(shared, address);
        link = std::move(pair.first);
        rig.host->addLink(std::move(pair.second), rig.now);
    }

    void sendPlain(const Json& node) {
        link->send(channel.sealPlain(node.dump()));
    }

    void sendSecure(const Json& node) {
        link->send(channel.seal(node.dump()));
    }

    bool read(Json& out, bool& plain) {
        std::string payload;
        if (!link->receive(payload)) {
            return false;
        }
        std::string body;
        std::string error;
        if (!channel.open(payload, body, plain, error)) {
            return false;
        }
        out = Json::parse(body, nullptr, false);
        return !out.is_discarded();
    }

    Json hello(const std::string& user, int version = 1, int minVersion = 1) {
        Json node = message("hello");
        node["v"] = version;
        node["minV"] = minVersion;
        node["user"] = user;
        node["cn"] = clientNonce;
        return node;
    }

    bool login(Rig& rig, const UserRecord& user, const Key* wrongKey = nullptr) {
        sendPlain(hello(user.id));
        rig.step(2);
        Json challenge;
        bool plain = false;
        if (!read(challenge, plain)) {
            return false;
        }
        lastReply = challenge;
        lastPlain = plain;
        if (!plain || challenge["t"] != "challenge") {
            return false;
        }
        hostNonce = challenge["hn"].get<std::string>();
        const Key key = wrongKey != nullptr ? *wrongKey : user.key;
        const nvj::netsync::Bytes proof = authProof(key, user.id, clientNonce, hostNonce);
        Json auth = message("auth");
        auth["proof"] = hexEncode(proof.data(), proof.size());
        channel.secure(sessionKey(key, user.id, clientNonce, hostNonce));
        sendPlain(auth);
        rig.step(2);
        Json welcome;
        if (!read(welcome, plain)) {
            return false;
        }
        lastReply = welcome;
        lastPlain = plain;
        return !plain && welcome["t"] == "welcome";
    }

    bool readType(const char* type, Json& out) {
        bool plain = false;
        while (read(out, plain)) {
            if (out["t"] == type) {
                return true;
            }
        }
        return false;
    }

    bool closedByHost() const {
        return !link->open();
    }
};

Json submitMessage(std::uint64_t id, const std::vector<Op>& ops, const char* policy = "force") {
    Json node = message("submit");
    node["id"] = id;
    node["pol"] = policy;
    Json list = Json::array();
    for (const Op& op : ops) {
        list.push_back(opToJson(op));
    }
    node["ops"] = list;
    return node;
}

bool hasEvent(Host& host, Event::Kind kind) {
    bool found = false;
    for (const Event& event : host.takeEvents()) {
        found = found || event.kind == kind;
    }
    return found;
}

void testWrongKeyAndUnknownUser() {
    Rig rig;
    Key wrong = rig.ada.key;
    wrong[0] ^= 0x55;
    RawPeer badKey(rig, 0x0a000001u);
    CHECK(!badKey.login(rig, rig.ada, &wrong));
    const Json reject = badKey.lastReply;
    CHECK(badKey.lastPlain && reject["t"] == "reject" && reject["code"] == "auth");
    CHECK(badKey.closedByHost());

    UserRecord stranger = rig.ada;
    stranger.id = "deadbeef";
    RawPeer unknown(rig, 0x0a000002u);
    CHECK(!unknown.login(rig, stranger));
    const Json reject2 = unknown.lastReply;
    CHECK(reject2["t"] == "reject" && reject2["code"] == "auth" && reject2["text"] == reject["text"]);
    CHECK(rig.host->stats().authFailures == 2);
    CHECK(rig.host->onlineCount() == 0);
    CHECK(hasEvent(*rig.host, Event::Kind::AuthFailed));

    ClientConfig config;
    config.userId = rig.ada.id;
    config.key = wrong;
    Client impostor(config, seeded(3));
    std::shared_ptr<MemoryLink::Shared> link;
    auto pair = MemoryLink::pair(link, 0x0a000003u);
    impostor.connect(std::move(pair.first), rig.now);
    rig.host->addLink(std::move(pair.second), rig.now);
    for (int i = 0; i < 10; ++i) {
        rig.step();
        impostor.update(rig.now);
    }
    CHECK(impostor.state() == Client::State::Rejected);
    CHECK(impostor.rejection().valid && impostor.rejection().code == RejectCode::Auth);
    CHECK(!impostor.online() && impostor.project().root() == Document().root());
}

void testLockout() {
    Rig rig;
    Key wrong = rig.ada.key;
    wrong[3] ^= 1;
    const std::uint32_t attacker = 0xc0a80001u;
    for (int i = 0; i < 5; ++i) {
        RawPeer peer(rig, attacker);
        CHECK(!peer.login(rig, rig.ada, &wrong));
    }
    RawPeer locked(rig, attacker);
    locked.sendPlain(locked.hello(rig.ada.id));
    rig.step(2);
    Json reply;
    bool plain = false;
    CHECK(locked.read(reply, plain) && reply["t"] == "reject" && reply["code"] == "locked");
    CHECK(hasEvent(*rig.host, Event::Kind::Locked));
    RawPeer other(rig, 0xc0a80002u);
    CHECK(other.login(rig, rig.ada));
    rig.now += 61.0;
    RawPeer later(rig, attacker);
    CHECK(later.login(rig, rig.cy));
}

void testVersionMismatch() {
    Rig rig;
    RawPeer old(rig, 0x0a000010u);
    old.sendPlain(old.hello(rig.ada.id, 0, 0));
    rig.step(2);
    Json reply;
    bool plain = false;
    CHECK(old.read(reply, plain) && reply["code"] == "version" && reply["min"] == kMinProtocolVersion && reply["max"] == kProtocolVersion);
    RawPeer future(rig, 0x0a000011u);
    future.sendPlain(future.hello(rig.ada.id, 9, 5));
    rig.step(2);
    CHECK(future.read(reply, plain) && reply["code"] == "version");
    RawPeer wider(rig, 0x0a000012u);
    wider.sendPlain(wider.hello(rig.ada.id, 9, 1));
    rig.step(2);
    CHECK(wider.read(reply, plain) && reply["t"] == "challenge");
    CHECK(hasEvent(*rig.host, Event::Kind::VersionMismatch));
    CHECK(rig.host->onlineCount() == 0);
}

struct FakeHost {
    std::shared_ptr<MemoryLink::Shared> shared;
    std::unique_ptr<MemoryLink> link;
    Channel channel{true};
    UserRecord user;
    std::string hostNonce = "ffeeddccbbaa99887766554433221100";

    FakeHost(Client& client, const UserRecord& who, double now) : user(who) {
        auto pair = MemoryLink::pair(shared);
        client.connect(std::move(pair.first), now);
        link = std::move(pair.second);
    }

    bool read(Json& out, bool& plain) {
        std::string payload;
        if (!link->receive(payload)) {
            return false;
        }
        std::string body;
        std::string error;
        if (!channel.open(payload, body, plain, error)) {
            return false;
        }
        out = Json::parse(body, nullptr, false);
        return !out.is_discarded();
    }

    void sendPlain(const Json& node) {
        link->send(channel.sealPlain(node.dump()));
    }

    void sendSecure(const Json& node) {
        link->send(channel.seal(node.dump()));
    }

    Json welcomeNode(const Json& doc, std::uint64_t seq, const std::string& session) {
        Json node = message("welcome");
        node["site"] = 2;
        node["role"] = "editor";
        node["name"] = user.name;
        node["host"] = "Fake";
        node["session"] = session;
        node["seq"] = seq;
        node["mode"] = "snapshot";
        node["doc"] = doc;
        Json members = Json::array();
        members.push_back(Json{{"s", 1}, {"n", "Fake"}, {"r", "owner"}, {"c", 1}, {"o", true}, {"f", ""}, {"e", false}});
        members.push_back(Json{{"s", 2}, {"n", user.name}, {"r", "editor"}, {"c", 2}, {"o", true}, {"f", ""}, {"e", false}});
        node["members"] = members;
        return node;
    }

    bool accept(Client& client, double& now, const Json& doc, std::uint64_t seq, const std::string& session) {
        Json hello;
        bool plain = false;
        if (!read(hello, plain) || hello["t"] != "hello") {
            return false;
        }
        Json challenge = message("challenge");
        challenge["hn"] = hostNonce;
        challenge["session"] = session;
        sendPlain(challenge);
        now += 0.05;
        client.update(now);
        Json auth;
        if (!read(auth, plain) || auth["t"] != "auth") {
            return false;
        }
        channel.secure(sessionKey(user.key, user.id, hello["cn"].get<std::string>(), hostNonce));
        sendSecure(welcomeNode(doc, seq, session));
        now += 0.05;
        client.update(now);
        return client.online();
    }
};

void testClientGapDuplicateAndResync() {
    UserRecord user;
    user.id = "0a0b0c0d";
    user.name = "Ada";
    user.key.fill(7);
    ClientConfig config;
    config.userId = user.id;
    config.key = user.key;
    Client client(config, seeded(11));
    double now = 10.0;
    FakeHost fake(client, user, now);
    CHECK(fake.accept(client, now, sampleRoot(), 0, "sess1"));
    CHECK(client.seq() == 0 && client.role() == Role::Editor && client.hostName() == "Fake");

    auto change = [&](std::uint64_t seq, const Op& op) {
        Json entry;
        entry["q"] = seq;
        entry["s"] = 1;
        entry["o"] = Json::array({opToJson(op)});
        entry["x"] = Json::array({0});
        Json node = message("change");
        node["e"] = entry;
        fake.sendSecure(node);
        now += 0.05;
        client.update(now);
    };
    change(1, setOp("decks/0/layers/1/opacity", 0.7));
    CHECK(client.seq() == 1 && *client.project().find("decks/0/layers/1/opacity") == 0.7);
    change(1, setOp("decks/0/layers/1/opacity", 0.1));
    CHECK(client.seq() == 1 && *client.project().find("decks/0/layers/1/opacity") == 0.7);
    CHECK(client.stats().duplicates == 1);
    change(3, setOp("decks/0/layers/1/opacity", 0.3));
    CHECK(client.seq() == 1);
    Json request;
    bool plain = false;
    bool asked = false;
    while (fake.read(request, plain)) {
        asked = asked || request["t"] == "resync";
    }
    CHECK(asked);
    change(2, setOp("decks/0/layers/1/opacity", 0.9));
    CHECK(client.seq() == 1);
    Json fresh = sampleRoot();
    fresh["decks"]["0"]["name"] = "Reloaded";
    Json snapshot = message("snapshot");
    snapshot["session"] = "sess1";
    snapshot["seq"] = 5;
    snapshot["doc"] = fresh;
    fake.sendSecure(snapshot);
    now += 0.05;
    client.update(now);
    CHECK(client.seq() == 5 && *client.project().find("decks/0/name") == "Reloaded");
    CHECK(client.takeResynced() && !client.takeResynced());
    change(6, setOp("decks/0/layers/1/opacity", 0.4));
    CHECK(client.seq() == 6);
    change(7, setOp("venue/x", 1));
    CHECK(client.seq() == 6);
    bool again = false;
    while (fake.read(request, plain)) {
        again = again || request["t"] == "resync";
    }
    CHECK(again);
    CHECK(client.online());
}

void testClientRejectsBadFrames() {
    UserRecord user;
    user.id = "0a0b0c0d";
    user.name = "Ada";
    user.key.fill(9);
    ClientConfig config;
    config.userId = user.id;
    config.key = user.key;
    {
        Client client(config, seeded(1));
        double now = 1.0;
        FakeHost fake(client, user, now);
        Json hello;
        bool plain = false;
        CHECK(fake.read(hello, plain));
        Json reject = message("reject");
        reject["code"] = "version";
        reject["text"] = "no";
        reject["min"] = 2;
        reject["max"] = 3;
        fake.sendPlain(reject);
        client.update(now + 0.1);
        CHECK(client.state() == Client::State::Rejected);
        CHECK(client.rejection().valid && client.rejection().code == RejectCode::Version && client.rejection().minVersion == 2 && client.rejection().maxVersion == 3);
        CHECK(!client.submit({setOp("decks/0/name", "x")}, Policy::Force, now));
    }
    {
        Client client(config, seeded(2));
        double now = 1.0;
        FakeHost fake(client, user, now);
        CHECK(fake.accept(client, now, sampleRoot(), 0, "s"));
        fake.sendPlain(message("change"));
        client.update(now + 0.1);
        CHECK(client.state() == Client::State::Lost);
    }
    {
        Client client(config, seeded(3));
        double now = 1.0;
        FakeHost fake(client, user, now);
        CHECK(fake.accept(client, now, sampleRoot(), 0, "s"));
        std::string payload = fake.channel.seal(message("pong").dump());
        payload[3] ^= 0x20;
        fake.link->send(payload);
        client.update(now + 0.1);
        CHECK(client.state() == Client::State::Lost);
        CHECK(client.stats().malformed == 1);
    }
    {
        Client client(config, seeded(4));
        double now = 1.0;
        FakeHost fake(client, user, now);
        CHECK(fake.accept(client, now, sampleRoot(), 0, "s"));
        fake.sendSecure(message("somethingnew"));
        client.update(now + 0.1);
        CHECK(client.online());
        CHECK(fake.channel.isSecure());
    }
    {
        Client client(config, seeded(5));
        double now = 1.0;
        FakeHost fake(client, user, now);
        Json hello;
        bool plain = false;
        CHECK(fake.read(hello, plain));
        Json challenge = message("challenge");
        challenge["hn"] = "short";
        fake.sendPlain(challenge);
        client.update(now + 0.1);
        CHECK(client.state() == Client::State::Lost);
    }
    {
        Client client(config, seeded(6));
        double now = 1.0;
        FakeHost fake(client, user, now);
        client.update(now + 6.0);
        CHECK(client.state() == Client::State::Lost);
    }
}

void testHostRejectsAbuse() {
    Rig rig;
    {
        RawPeer peer(rig, 0x0a000020u);
        CHECK(peer.login(rig, rig.ada));
        std::string payload = peer.channel.seal(message("ping").dump());
        payload[2] ^= 1;
        peer.link->send(payload);
        rig.step(2);
        CHECK(peer.closedByHost());
        CHECK(rig.host->stats().malformed >= 1);
        CHECK(rig.host->onlineCount() == 0);
        CHECK(hasEvent(*rig.host, Event::Kind::Malformed));
    }
    {
        RawPeer peer(rig, 0x0a000021u);
        CHECK(peer.login(rig, rig.ada));
        const std::string payload = peer.channel.seal(message("ping").dump());
        peer.link->send(payload);
        rig.step(2);
        CHECK(!peer.closedByHost());
        peer.link->send(payload);
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000022u);
        CHECK(peer.login(rig, rig.ada));
        peer.sendPlain(submitMessage(1, {setOp("decks/0/name", "plain")}));
        rig.step(2);
        CHECK(peer.closedByHost());
        CHECK(*rig.host->project().find("decks/0/name") == "Main");
    }
    {
        RawPeer peer(rig, 0x0a000023u);
        peer.link->send(std::string("\x01", 1) + "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000024u);
        peer.link->send(std::string("\0{not json", 10));
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000025u);
        CHECK(peer.login(rig, rig.ada));
        peer.link->send(std::string(kMaxFrameBytes + 10, 'x'));
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000026u);
        CHECK(peer.login(rig, rig.ada));
        for (int i = 0; i < 25; ++i) {
            peer.sendSecure(message("setrole"));
        }
        rig.step(2);
        CHECK(peer.closedByHost());
        CHECK(rig.users.find(rig.ada.id)->role == Role::Editor);
    }
    {
        RawPeer peer(rig, 0x0a000027u);
        peer.sendPlain(peer.hello("nothex!!"));
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000028u);
        Json bad = peer.hello(rig.ada.id);
        bad["cn"] = "abcd";
        peer.sendPlain(bad);
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000029u);
        peer.sendPlain(peer.hello(rig.ada.id));
        peer.sendPlain(peer.hello(rig.ada.id));
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer silent(rig, 0x0a00002au);
        rig.step(1);
        CHECK(!silent.closedByHost());
        rig.step(130);
        CHECK(silent.closedByHost());
        CHECK(rig.host->linkCount() == 0);
    }
    CHECK(*rig.host->project().find("decks/0/name") == "Main");
    CHECK(rig.host->seq() == 0);
}

void testViewerAndLimits() {
    Rig rig;
    {
        RawPeer viewer(rig, 0x0a000030u);
        CHECK(viewer.login(rig, rig.bo));
        viewer.sendSecure(submitMessage(1, {setOp("decks/0/name", "hacked")}));
        rig.step(2);
        Json reply;
        CHECK(viewer.readType("result", reply) && reply["err"] == "role");
        CHECK(*rig.host->project().find("decks/0/name") == "Main");
        CHECK(hasEvent(*rig.host, Event::Kind::Denied));
        Json presence = message("presence");
        presence["focus"] = "decks/0";
        presence["editing"] = true;
        viewer.sendSecure(presence);
        rig.step(6);
        bool shown = false;
        for (const Member& member : rig.host->members()) {
            if (member.name == "Bo") {
                shown = member.editing;
                CHECK(member.focus == "decks/0");
            }
        }
        CHECK(!shown);
    }
    {
        RawPeer editor(rig, 0x0a000031u);
        CHECK(editor.login(rig, rig.ada));
        editor.sendSecure(submitMessage(2, {setOp("venue/x", 1), setOp("decks/0/layers/0/opacity", 0.1), setOp("cues", Json::object()), eraseOp("decks")}));
        rig.step(2);
        Json reply;
        CHECK(editor.readType("result", reply) && reply["id"] == 2);
        CHECK(reply["r"][0] == "invalid" && reply["r"][1] == "overwrote" && reply["r"][2] == "invalid" && reply["r"][3] == "invalid");
        CHECK(!editor.closedByHost());
        Json badBatch = submitMessage(3, {});
        editor.sendSecure(badBatch);
        rig.step(2);
        CHECK(editor.closedByHost());
    }
    {
        RawPeer editor(rig, 0x0a000032u);
        CHECK(editor.login(rig, rig.cy));
        std::vector<Op> many;
        for (size_t i = 0; i < kMaxOpsPerBatch + 1; ++i) {
            many.push_back(setOp("decks/0/layers/0/opacity", 0.3));
        }
        editor.sendSecure(submitMessage(4, many));
        rig.step(2);
        CHECK(editor.closedByHost());
    }
    {
        RawPeer editor(rig, 0x0a000033u);
        CHECK(editor.login(rig, rig.cy));
        Json node = submitMessage(5, {setOp("decks/0/name", "x")}, "maybe");
        editor.sendSecure(node);
        rig.step(2);
        CHECK(editor.closedByHost());
    }
    {
        RawPeer editor(rig, 0x0a000034u);
        CHECK(editor.login(rig, rig.cy));
        int limited = 0;
        for (int round = 0; round < 12; ++round) {
            std::vector<Op> batch;
            for (size_t i = 0; i < kMaxOpsPerBatch; ++i) {
                batch.push_back(setOp("cues/c1/value", static_cast<double>((round * 200 + static_cast<int>(i)) % 7)));
            }
            editor.sendSecure(submitMessage(static_cast<std::uint64_t>(10 + round), batch));
            rig.step(1, 0.001);
            Json reply;
            bool plain = false;
            while (editor.read(reply, plain)) {
                if (reply["t"] == "result" && reply.contains("err") && reply["err"] == "rate") {
                    ++limited;
                }
            }
        }
        CHECK(limited > 0);
        CHECK(rig.host->stats().rateLimited == static_cast<std::uint64_t>(limited));
        CHECK(!editor.closedByHost());
    }
}

void testHostLimits() {
    HostConfig config;
    config.maxLinks = 2;
    Rig rig(1, config);
    RawPeer a(rig, 1);
    RawPeer b(rig, 2);
    RawPeer c(rig, 3);
    CHECK(c.closedByHost());
    CHECK(!a.closedByHost() && !b.closedByHost());
    CHECK(rig.host->stats().rejected >= 1);
    rig.host->stop();
    CHECK(a.closedByHost() && b.closedByHost());
    CHECK(!rig.host->started());
    RawPeer late(rig, 4);
    CHECK(late.closedByHost());
}

void testUnfinishedConnectionsOfOneAddress() {
    Rig rig;
    std::vector<std::unique_ptr<RawPeer>> flood;
    for (int i = 0; i < 12; ++i) {
        flood.push_back(std::make_unique<RawPeer>(rig, 0x0a000005u));
    }
    int closed = 0;
    for (const auto& peer : flood) {
        closed += peer->closedByHost() ? 1 : 0;
    }
    CHECK(closed == 12 - static_cast<int>(rig.config.maxUnfinishedPerAddress));
    CHECK(rig.host->linkCount() == rig.config.maxUnfinishedPerAddress);
    CHECK(rig.host->stats().rejected >= 8);
    const auto events = rig.host->takeEvents();
    size_t limitEvents = 0;
    for (const Event& event : events) {
        if (event.kind == Event::Kind::Rejected && event.detail == "connections") {
            ++limitEvents;
        }
    }
    CHECK(limitEvents == 1);

    RawPeer other(rig, 0x0a000006u);
    CHECK(!other.closedByHost());
    CHECK(other.login(rig, rig.ada));
    CHECK(other.lastReply["t"] == "welcome");

    rig.step(120);
    CHECK(rig.host->linkCount() <= 1);
    RawPeer again(rig, 0x0a000005u);
    CHECK(!again.closedByHost());
    CHECK(again.login(rig, rig.bo));

    HostConfig tight;
    tight.maxUnfinishedPerAddress = 1;
    Rig strict(2, tight);
    RawPeer first(strict, 0x0a000007u);
    RawPeer second(strict, 0x0a000007u);
    CHECK(!first.closedByHost() && second.closedByHost());
    CHECK(first.login(strict, strict.cy));
    RawPeer third(strict, 0x0a000007u);
    CHECK(!third.closedByHost());
    CHECK(third.login(strict, strict.bo));
    CHECK(strict.host->onlineCount() == 2);
}

void testOutageAndResume() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    Client& cy = rig.connect(rig.cy, 0x7f000002u);
    rig.settle();
    CHECK(ada.online() && cy.online());
    rig.shared[0]->blockAB = true;
    rig.shared[0]->blockBA = true;
    CHECK(rig.host->submit({setWas("cues/c1/value", 0.25, Json(1.0))}, Policy::Hold, rig.now));
    SubmitReport ignored;
    rig.host->takeReport(ignored);
    CHECK(cy.submit({setWas("decks/0/layers/1/opacity", 0.9, Json(0.5))}, Policy::Hold, rig.now));
    SubmitReport report;
    CHECK(waitReport(rig, cy, report));
    CHECK(ada.submit({setWas("decks/0/layers/0/opacity", 0.3, Json(1.0))}, Policy::Hold, rig.now));
    CHECK(ada.busy());
    rig.step(240);
    CHECK(ada.state() == Client::State::Lost);
    CHECK(!ada.busy() && !ada.online());
    CHECK(rig.host->onlineCount() == 1);
    CHECK(*ada.project().find("cues/c1/value") == 1.0);
    CHECK(rig.host->seq() == 2);
    CHECK(hasEvent(*rig.host, Event::Kind::Left));
    CHECK(ada.sessionId() == rig.host->sessionId());
    rig.attach(ada, 0x7f000001u);
    rig.step(10);
    CHECK(ada.online());
    CHECK(ada.seq() == 2);
    CHECK(ada.project().root() == rig.host->project().root());
    CHECK(!ada.takeResynced());
    CHECK(*ada.project().find("decks/0/layers/0/opacity") == 1.0);
    CHECK(ada.submit({setWas("decks/0/layers/0/opacity", 0.3, Json(1.0))}, Policy::Hold, rig.now));
    CHECK(waitReport(rig, ada, report));
    CHECK(report.outcomes[0] == Outcome::Applied && report.seq == 3);
    rig.settle();
    CHECK(cy.project().root() == rig.host->project().root());
}

void testResultLostThenResume() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    rig.settle();
    CHECK(ada.submit({setWas("decks/0/layers/0/opacity", 0.3, Json(1.0))}, Policy::Hold, rig.now));
    rig.shared[0]->blockBA = true;
    rig.step(2);
    CHECK(rig.host->seq() == 1 && ada.busy());
    rig.step(240);
    CHECK(ada.state() == Client::State::Lost && !ada.busy());
    CHECK(ada.seq() == 0 && *ada.project().find("decks/0/layers/0/opacity") == 1.0);
    rig.attach(ada, 0x7f000001u);
    rig.step(10);
    CHECK(ada.online() && ada.seq() == 1);
    CHECK(ada.project().root() == rig.host->project().root());
    CHECK(*ada.project().find("decks/0/layers/0/opacity") == 0.3);
    const std::vector<RemoteChange> seen = ada.takeChanges();
    CHECK(seen.size() == 1 && seen[0].seq == 1);
}

void testResumeTrimmedLogAndNewSession() {
    HostConfig config;
    config.maxLog = 3;
    Rig rig(1, config);
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    rig.settle();
    rig.shared[0]->blockAB = true;
    rig.shared[0]->blockBA = true;
    for (int i = 0; i < 6; ++i) {
        CHECK(rig.host->submit({setOp("cues/c1/value", 0.1 * (i + 1))}, Policy::Force, rig.now));
        SubmitReport ignored;
        rig.host->takeReport(ignored);
    }
    rig.step(240);
    CHECK(ada.state() == Client::State::Lost);
    CHECK(rig.host->log().size() == 3 && rig.host->log().front().seq == 4);
    rig.attach(ada, 0x7f000001u);
    rig.step(10);
    CHECK(ada.online() && ada.seq() == 6);
    CHECK(ada.takeResynced());
    CHECK(ada.project().root() == rig.host->project().root());

    ada.disconnect(rig.now);
    rig.step(2);
    Json other = sampleRoot();
    other["decks"]["0"]["name"] = "Other";
    std::string error;
    CHECK(rig.host->start(other, error));
    CHECK(rig.host->seq() == 0 && rig.host->sessionId() != ada.sessionId());
    rig.attach(ada, 0x7f000001u);
    rig.step(10);
    CHECK(ada.online() && ada.seq() == 0);
    CHECK(ada.takeResynced());
    CHECK(*ada.project().find("decks/0/name") == "Other");
    CHECK(ada.sessionId() == rig.host->sessionId());

    Json third = sampleRoot();
    third["decks"]["0"]["name"] = "Third";
    CHECK(rig.host->replaceDocument(third, error));
    rig.step(6);
    CHECK(ada.takeResynced() && *ada.project().find("decks/0/name") == "Third");
    CHECK(!rig.host->replaceDocument(Json::array(), error));
}

void testReplacedKickAndRoles() {
    Rig rig;
    Client& first = rig.connect(rig.ada, 0x7f000001u);
    rig.settle();
    Client& second = rig.connect(rig.ada, 0x7f000009u);
    rig.settle();
    CHECK(second.online());
    CHECK(first.state() == Client::State::Lost);
    CHECK(rig.host->onlineCount() == 1);
    size_t adaOnline = 0;
    for (const Member& member : second.members()) {
        adaOnline += member.name == "Ada" && member.online ? 1 : 0;
    }
    CHECK(adaOnline == 1);
    CHECK(hasEvent(*rig.host, Event::Kind::Replaced));

    rig.host->setRole(rig.ada.id, Role::Viewer);
    rig.settle();
    CHECK(second.role() == Role::Viewer && !second.mayEdit());
    CHECK(!second.submit({setOp("decks/0/name", "x")}, Policy::Force, rig.now));
    rig.host->setRole(rig.ada.id, Role::Editor);
    rig.settle();
    CHECK(second.mayEdit());
    rig.host->setRole("00000000", Role::Owner);
    CHECK(rig.users.find(rig.ada.id)->role == Role::Editor);

    rig.host->kick(rig.ada.id, rig.now);
    rig.step(4);
    CHECK(second.state() == Client::State::Lost);
    CHECK(rig.host->onlineCount() == 0);
    CHECK(hasEvent(*rig.host, Event::Kind::Kicked));
    rig.attach(second, 0x7f000009u);
    rig.step(10);
    CHECK(second.online());
    rig.users.remove(rig.ada.id);
    rig.host->kick(rig.ada.id, rig.now);
    rig.step(4);
    rig.attach(second, 0x7f000009u);
    rig.step(10);
    CHECK(second.state() == Client::State::Rejected && second.rejection().code == RejectCode::Auth);
}

void testPresence() {
    Rig rig;
    Client& ada = rig.connect(rig.ada, 0x7f000001u);
    Client& cy = rig.connect(rig.cy, 0x7f000002u);
    Client& bo = rig.connect(rig.bo, 0x7f000003u);
    rig.settle();
    ada.setPresence("decks/0/layers/1", true, rig.now);
    bo.setPresence("decks/0", true, rig.now);
    rig.host->setOwnerPresence("cues", false);
    rig.step(10);
    bool sawAda = false;
    bool sawBo = false;
    bool sawOwner = false;
    for (const Member& member : cy.members()) {
        if (member.name == "Ada") {
            sawAda = member.focus == "decks/0/layers/1" && member.editing && member.colour >= 0 && member.colour < 8;
        }
        if (member.name == "Bo") {
            sawBo = member.focus == "decks/0" && !member.editing;
        }
        if (member.site == kOwnerSite) {
            sawOwner = member.focus == "cues";
        }
    }
    CHECK(sawAda && sawBo && sawOwner);
    const std::uint64_t before = ada.stats().framesOut;
    for (int i = 0; i < 50; ++i) {
        ada.setPresence("decks/0/layers/" + std::to_string(i), true, rig.now);
    }
    CHECK(ada.stats().framesOut - before <= 2);
    rig.step(10);
    ada.disconnect(rig.now);
    rig.step(6);
    bool offline = false;
    for (const Member& member : cy.members()) {
        offline = offline || (member.name == "Ada" && !member.online && !member.editing);
    }
    CHECK(offline);
}

void testConvergenceUnderRandomEdits() {
    const char* paths[] = {"decks/0/layers/0/opacity", "decks/0/layers/1/opacity", "decks/0/layers/0/cells/1", "decks/0/name", "cues/c1/value", "cues/c1/seconds", "meta/beatsPerBar"};
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Rig rig(seed);
        Client& ada = rig.connect(rig.ada, 0x7f000001u, seed);
        Client& cy = rig.connect(rig.cy, 0x7f000002u, seed);
        Client& bo = rig.connect(rig.bo, 0x7f000003u, seed);
        rig.settle();
        std::uint64_t state = seed * 7919;
        auto next = [&]() {
            state = state * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<unsigned>(state >> 33);
        };
        for (int round = 0; round < 300; ++round) {
            Client* who = next() % 2 == 0 ? &ada : &cy;
            const std::string path = paths[next() % 7];
            Json value;
            if (path == "decks/0/name") {
                value = "n" + std::to_string(next() % 5);
            } else if (path == "decks/0/layers/0/cells/1") {
                value = next() % 3 == 0 ? Json(nullptr) : Json("clip" + std::to_string(next() % 4));
            } else if (path == "meta/beatsPerBar") {
                value = 2 + static_cast<int>(next() % 6);
            } else {
                value = static_cast<double>(next() % 10) / 10.0;
            }
            const Policy policy = next() % 3 == 0 ? Policy::Force : Policy::Hold;
            const Json* known = who->project().find(path);
            Op op = setOp(path, value);
            if (known != nullptr && next() % 4 != 0) {
                op.was = *known;
                op.wasMissing = false;
            }
            if (next() % 5 == 0) {
                SubmitReport ignored;
                rig.host->submit({op}, policy, rig.now);
                rig.host->takeReport(ignored);
            } else {
                who->submit({op}, policy, rig.now);
            }
            const unsigned pause = next() % 4;
            for (unsigned i = 0; i < pause; ++i) {
                rig.now += 0.05;
                rig.host->update(rig.now);
                if (next() % 3 != 0) {
                    ada.update(rig.now);
                }
                if (next() % 3 != 0) {
                    cy.update(rig.now);
                }
                bo.update(rig.now);
            }
            SubmitReport report;
            ada.takeReport(report);
            cy.takeReport(report);
        }
        rig.step(30);
        std::string reason;
        CHECK(ada.project().root() == rig.host->project().root());
        CHECK(cy.project().root() == rig.host->project().root());
        CHECK(bo.project().root() == rig.host->project().root());
        CHECK(Document::validRoot(rig.host->project().root(), reason));
        CHECK(ada.seq() == rig.host->seq() && cy.seq() == rig.host->seq() && bo.seq() == rig.host->seq());
        CHECK(rig.host->seq() > 50);
        CHECK(ada.online() && cy.online() && bo.online());
        CHECK(ada.stats().resyncs == 0 && cy.stats().resyncs == 0);
    }
}

void testUserTable() {
    UserTable table;
    UserRecord made;
    std::string error;
    const RandomSource random = seeded(5);
    CHECK(table.add("  Ada Lovelace ", Role::Editor, random, made, error));
    CHECK(made.name == "Ada Lovelace" && validUserId(made.id) && made.role == Role::Editor);
    CHECK(!table.add("ada lovelace", Role::Editor, random, made, error));
    CHECK(!table.add("   ", Role::Editor, random, made, error));
    CHECK(!table.add("Boss", Role::Owner, random, made, error));
    CHECK(table.add("Tab\tName\n", Role::Viewer, random, made, error) && made.name == "TabName");
    std::string accents = "K";
    for (int i = 0; i < 60; ++i) {
        accents += "\xC3\xA4";
    }
    CHECK(table.add(accents, Role::Viewer, random, made, error));
    CHECK(made.name.size() <= kMaxNameBytes && made.name.size() % 2 == 1);
    for (int i = 0; i < 10; ++i) {
        table.add("P" + std::to_string(i), Role::Viewer, random, made, error);
    }
    CHECK(table.all().size() == kMaxUsers);
    CHECK(!table.add("One more", Role::Viewer, random, made, error));

    const std::string text = table.toJson();
    UserTable loaded;
    CHECK(loaded.fromJson(text, error));
    CHECK(loaded.all().size() == table.all().size());
    CHECK(loaded.all()[0].key == table.all()[0].key && loaded.all()[0].name == "Ada Lovelace");
    CHECK(!loaded.fromJson("nonsense", error));
    CHECK(!loaded.fromJson(std::string(70000, ' '), error));
    Json doc = Json::parse(text);
    Json broken = doc;
    broken["version"] = 2;
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][0]["key"] = "00";
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][0]["key"] = std::string(64, '0');
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][1]["id"] = broken["users"][0]["id"];
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][1]["name"] = broken["users"][0]["name"];
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][0]["role"] = "owner";
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["users"][0]["name"] = " padded ";
    CHECK(!loaded.fromJson(broken.dump(), error));
    broken = doc;
    broken["format"] = "other";
    CHECK(!loaded.fromJson(broken.dump(), error));
    CHECK(loaded.all().size() == table.all().size());

    CHECK(table.setRole(table.all()[0].id, Role::Viewer) && table.all()[0].role == Role::Viewer);
    CHECK(!table.setRole(table.all()[0].id, Role::Owner));
    CHECK(!table.setRole("00000000", Role::Viewer));
    const std::string id = table.all()[0].id;
    CHECK(table.remove(id) && table.find(id) == nullptr && !table.remove(id));

    UserRecord user = loaded.all()[0];
    std::string parsedId;
    Key parsedKey{};
    const std::string invite = UserTable::inviteText(user);
    CHECK(UserTable::parseInvite(invite, parsedId, parsedKey) && parsedId == user.id && parsedKey == user.key);
    CHECK(UserTable::parseInvite("  " + invite + " \n", parsedId, parsedKey));
    CHECK(!UserTable::parseInvite(invite.substr(1), parsedId, parsedKey));
    CHECK(!UserTable::parseInvite("nvjc2" + invite.substr(5), parsedId, parsedKey));
    CHECK(!UserTable::parseInvite(invite + "0", parsedId, parsedKey));
    const std::string pin(64, 'e');
    const std::string tlsInvite = UserTable::inviteText(user, pin);
    CHECK(tlsInvite == invite + "-tls-" + pin);
    CHECK(UserTable::inviteText(user, std::string("short")) == invite);
    std::string parsedPin;
    CHECK(UserTable::parseInvite(tlsInvite, parsedId, parsedKey, parsedPin) && parsedId == user.id && parsedKey == user.key && parsedPin == pin);
    CHECK(UserTable::parseInvite(invite, parsedId, parsedKey, parsedPin) && parsedPin.empty());
    CHECK(UserTable::parseInvite(invite + "-tls-" + std::string(64, 'E'), parsedId, parsedKey, parsedPin) && parsedPin == std::string(64, 'e'));
    CHECK(!UserTable::parseInvite(invite + "-tls-" + std::string(63, 'e'), parsedId, parsedKey, parsedPin));
    CHECK(!UserTable::parseInvite(invite + "-tls-" + std::string(64, 'g'), parsedId, parsedKey, parsedPin));
    CHECK(UserTable::parseInvite(tlsInvite, parsedId, parsedKey) && parsedId == user.id);
    std::string badHex = invite;
    badHex[badHex.size() - 1] = 'z';
    CHECK(!UserTable::parseInvite(badHex, parsedId, parsedKey));
    std::string zero = invite.substr(0, 6 + kUserIdChars + 1) + std::string(64, '0');
    CHECK(!UserTable::parseInvite(zero, parsedId, parsedKey));
    CHECK(!UserTable::parseInvite(std::string(), parsedId, parsedKey));
}

void testCleanText() {
    CHECK(cleanText("  Ada\t \x01Lovelace  ", 40, true) == "Ada Lovelace");
    CHECK(cleanText("  keep  ", 40, false) == "  keep  ");
    CHECK(cleanText(std::string("a\xC3", 2), 10, false) == "a");
    CHECK(cleanText("a\xFFz", 10, false) == "az");
    CHECK(cleanText("\xED\xA0\x80x", 10, false) == "x");
    CHECK(cleanText("\xC0\xAFx", 10, false) == "x");
    CHECK(cleanText("\xF4\x90\x80\x80x", 10, false) == "x");
    CHECK(cleanText("\xE2\x82\xAC", 10, false) == "\xE2\x82\xAC");
    CHECK(cleanText("\xF0\x9F\x98\x80", 10, false) == "\xF0\x9F\x98\x80");
    CHECK(cleanText("\xE2\x82\xAC\xE2\x82\xAC", 5, false) == "\xE2\x82\xAC");
    CHECK(cleanText("abcdef", 3, false) == "abc");
    CHECK(cleanText("   ", 10, true).empty());
    CHECK(cleanText(std::string(), 10, true).empty());
    Json text;
    text["x"] = std::string("bad\xFF");
    CHECK(!jsonText(text).empty());
}

void testWireBasics() {
    Key key{};
    key.fill(3);
    Channel host(true);
    Channel client(false);
    host.secure(key);
    client.secure(key);
    std::string body;
    bool plain = true;
    std::string error;
    for (int i = 0; i < 5; ++i) {
        const std::string payload = client.seal("hello " + std::to_string(i));
        CHECK(host.open(payload, body, plain, error) && !plain && body == "hello " + std::to_string(i));
    }
    const std::string first = client.seal("a");
    const std::string second = client.seal("b");
    CHECK(!host.open(second, body, plain, error));
    CHECK(host.open(first, body, plain, error));
    CHECK(!host.open(first, body, plain, error));
    const std::string fromHost = host.seal("x");
    CHECK(!host.open(fromHost, body, plain, error));
    CHECK(client.open(fromHost, body, plain, error) && body == "x");
    CHECK(!host.open(std::string(), body, plain, error));
    CHECK(!host.open(std::string("\x01", 1) + "short", body, plain, error));
    CHECK(!host.open(std::string("\x07", 1) + "xxxxxxxxxxxxxxxxxxxxxxxx", body, plain, error));
    CHECK(host.open(host.sealPlain("plain"), body, plain, error) && plain && body == "plain");
    Channel unsecured(true);
    CHECK(!unsecured.open(client.seal("z"), body, plain, error));
    Key other = key;
    other[5] ^= 1;
    Channel mismatched(true);
    mismatched.secure(other);
    Channel sender(false);
    sender.secure(key);
    CHECK(!mismatched.open(sender.seal("z"), body, plain, error));

    const RandomSource random = seeded(2);
    const std::string id = makeUserId(random);
    CHECK(validUserId(id) && !validUserId("ABCDEF12") && !validUserId("abc") && !validUserId("abcdefgh"));
    CHECK(makeUserId(nullptr).empty());
    std::vector<unsigned char> raw;
    CHECK(hexDecode("00ff10", raw) && raw.size() == 3 && raw[1] == 255);
    CHECK(!hexDecode("0", raw) && !hexDecode("zz", raw));
    CHECK(hexEncode(raw.data(), raw.size()) == "00ff10");

    const auto proofA = authProof(key, "0a0b0c0d", "n1", "n2");
    CHECK(proofA == authProof(key, "0a0b0c0d", "n1", "n2"));
    CHECK(proofA != authProof(key, "0a0b0c0d", "n1", "n3"));
    CHECK(proofA != authProof(key, "0a0b0c0e", "n1", "n2"));
    CHECK(proofA != authProof(other, "0a0b0c0d", "n1", "n2"));
    CHECK(sessionKey(key, "0a0b0c0d", "n1", "n2") != sessionKey(key, "0a0b0c0d", "n1", "n3"));
    CHECK(sessionKey(key, "0a0b0c0d", "n1", "n2") != Key{});

    Role role = Role::Viewer;
    CHECK(roleFromName("editor", role) && role == Role::Editor && !roleFromName("root", role));
    CHECK(roleMayEdit(Role::Editor) && roleMayEdit(Role::Owner) && !roleMayEdit(Role::Viewer));
    RejectCode code = RejectCode::Closed;
    CHECK(rejectFromName("locked", code) && code == RejectCode::Locked && !rejectFromName("nope", code));
    Outcome outcome = Outcome::Applied;
    CHECK(outcomeFromName("stale", outcome) && outcome == Outcome::Stale && !outcomeFromName("x", outcome));
}

void testEveryTagByteMatters() {
    Key key{};
    key.fill(9);
    std::string body;
    bool plain = true;
    std::string error;
    for (size_t i = 0; i < 16; ++i) {
        Channel host(true);
        Channel client(false);
        host.secure(key);
        client.secure(key);
        std::string payload = client.seal("tag byte " + std::to_string(i));
        payload[payload.size() - 1 - i] = static_cast<char>(payload[payload.size() - 1 - i] ^ 1);
        CHECK(!host.open(payload, body, plain, error));
    }
    Channel host(true);
    Channel client(false);
    host.secure(key);
    client.secure(key);
    CHECK(host.open(client.seal("intact"), body, plain, error) && body == "intact");
}

void testMessageTypeLength() {
    std::string type;
    Json node = Json::object();
    node["t"] = std::string(24, 'a');
    CHECK(messageType(node, type) && type.size() == 24);
    node["t"] = std::string(25, 'a');
    CHECK(!messageType(node, type));
    node["t"] = "";
    CHECK(!messageType(node, type));
    node["t"] = 5;
    CHECK(!messageType(node, type));
    CHECK(!messageType(Json::array(), type));
    CHECK(!messageType(Json::object(), type));
}

void testGuessedKeyOfUnknownUser() {
    Rig rig;
    std::string error;
    rig.host = std::make_unique<Host>(rig.config, rig.users, [](unsigned char* out, size_t size) {
        std::fill(out, out + size, static_cast<unsigned char>(0));
        return true;
    });
    CHECK(rig.host->start(sampleRoot(), error));
    UserRecord stranger = rig.ada;
    stranger.id = "deadbeef";
    Key zero{};
    RawPeer peer(rig, 0x0a000030u);
    CHECK(!peer.login(rig, stranger, &zero));
    CHECK(peer.lastReply["t"] == "reject" && peer.lastReply["code"] == "auth");
    CHECK(rig.host->onlineCount() == 0);
    CHECK(rig.host->stats().authFailures == 1);
    RawPeer known(rig, 0x0a000031u);
    CHECK(known.login(rig, rig.ada));
}

void testSuccessfulLoginClearsFailures() {
    Rig rig;
    Key wrongAda = rig.ada.key;
    wrongAda[3] ^= 1;
    Key wrongCy = rig.cy.key;
    wrongCy[4] ^= 1;
    const std::uint32_t address = 0xc0a80010u;
    for (int i = 0; i < 4; ++i) {
        RawPeer peer(rig, address);
        CHECK(!peer.login(rig, rig.ada, &wrongAda));
    }
    RawPeer good(rig, address);
    CHECK(good.login(rig, rig.ada));
    for (int i = 0; i < 4; ++i) {
        RawPeer peer(rig, address);
        CHECK(!peer.login(rig, rig.cy, &wrongCy));
        CHECK(peer.lastReply["code"] == "auth");
    }
    RawPeer again(rig, address);
    CHECK(again.login(rig, rig.cy));
}

void testSessionRemembersEveryPerson() {
    Rig rig;
    const RandomSource random = seeded(77);
    std::vector<UserRecord> people = {rig.ada, rig.bo, rig.cy};
    std::string error;
    while (people.size() < kMaxUsers) {
        UserRecord created;
        CHECK(rig.users.add("Guest " + std::to_string(people.size()), Role::Editor, random, created, error));
        people.push_back(created);
    }
    CHECK(people.size() == kMaxUsers);
    std::vector<std::unique_ptr<RawPeer>> peers;
    for (size_t i = 0; i < people.size(); ++i) {
        peers.push_back(std::make_unique<RawPeer>(rig, 0x0a000100u + static_cast<std::uint32_t>(i)));
        CHECK(peers.back()->login(rig, people[i]));
    }
    CHECK(rig.host->members().size() == kMaxUsers + 1);
    CHECK(rig.users.remove(people[0].id));
    UserRecord newcomer;
    CHECK(rig.users.add("Newcomer", Role::Editor, random, newcomer, error));
    RawPeer late(rig, 0x0a000200u);
    CHECK(!late.login(rig, newcomer));
    CHECK(late.lastReply["t"] == "reject" && late.lastReply["code"] == "full");
    CHECK(rig.host->members().size() == kMaxUsers + 1);
}

}

int main() {
    testPaths();
    testFindAndSet();
    testValueLimits();
    testOpJson();
    testApply();
    testCues();
    testRootValidation();
    testDocumentSize();
    testDiff();
    testDiffSplitsLargeNewObjects();
    testThreeWay();
    testHandshakeAndSnapshot();
    testSubmitAndBroadcast();
    testConflictPolicies();
    testPartialBatch();
    testCleanText();
    testWireBasics();
    testEveryTagByteMatters();
    testMessageTypeLength();
    testGuessedKeyOfUnknownUser();
    testSuccessfulLoginClearsFailures();
    testSessionRemembersEveryPerson();
    testUserTable();
    testWrongKeyAndUnknownUser();
    testLockout();
    testVersionMismatch();
    testClientGapDuplicateAndResync();
    testClientRejectsBadFrames();
    testHostRejectsAbuse();
    testViewerAndLimits();
    testHostLimits();
    testUnfinishedConnectionsOfOneAddress();
    testOutageAndResume();
    testResultLostThenResume();
    testResumeTrimmedLogAndNewSession();
    testReplacedKickAndRoles();
    testPresence();
    testConvergenceUnderRandomEdits();
    return testing::finish();
}
