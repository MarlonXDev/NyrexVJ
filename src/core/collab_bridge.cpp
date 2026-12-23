#include "core/collab_bridge.hpp"

#include "core/preset.hpp"
#include "core/preset_json.hpp"

#include <algorithm>
#include <memory>
#include <chrono>
#include <cmath>
#include <set>

namespace nvj::collab {

namespace {

bool sameCue(const Cue& a, const Cue& b) {
    return a.seconds == b.seconds && a.target == b.target && a.value == b.value;
}

Json stripMaster(Json master) {
    if (master.is_object()) {
        master.erase("level");
    }
    return master;
}

Json stripLayers(const Json& layers) {
    Json result = Json::array();
    if (!layers.is_array()) {
        return result;
    }
    for (const Json& layer : layers) {
        Json copy = layer;
        if (copy.is_object()) {
            copy.erase("active");
            copy.erase("bypass");
            copy.erase("solo");
        }
        result.push_back(std::move(copy));
    }
    return result;
}

Json cueEntry(const Cue& cue) {
    Json entry = Json::object();
    entry["seconds"] = cue.seconds;
    entry["target"] = cleanText(cue.target, 480, false);
    entry["value"] = static_cast<double>(cue.value);
    return entry;
}

bool hasPath(const std::vector<Path>& list, const Path& path) {
    return std::find(list.begin(), list.end(), path) != list.end();
}

}

std::vector<std::string> matchCueIds(const CueTable& known, const std::vector<Cue>& now, const RandomSource& random) {
    const size_t knownCount = std::min(known.cues.size(), known.ids.size());
    if (knownCount == known.cues.size() && known.cues.size() == now.size()) {
        bool same = true;
        for (size_t i = 0; i < now.size() && same; ++i) {
            same = sameCue(known.cues[i], now[i]);
        }
        if (same) {
            return known.ids;
        }
    }
    std::vector<std::string> ids(now.size());
    std::vector<bool> taken(knownCount, false);
    std::vector<bool> done(now.size(), false);
    auto pass = [&](auto same) {
        for (size_t i = 0; i < now.size(); ++i) {
            if (done[i]) {
                continue;
            }
            for (size_t j = 0; j < knownCount; ++j) {
                if (!taken[j] && same(known.cues[j], now[i])) {
                    ids[i] = known.ids[j];
                    taken[j] = true;
                    done[i] = true;
                    break;
                }
            }
        }
    };
    pass([](const Cue& a, const Cue& b) { return sameCue(a, b); });
    pass([](const Cue& a, const Cue& b) { return a.seconds == b.seconds && a.target == b.target; });
    pass([](const Cue& a, const Cue& b) { return a.target == b.target && a.value == b.value; });
    pass([](const Cue& a, const Cue& b) { return a.seconds == b.seconds; });
    std::set<std::string> used;
    for (const std::string& id : ids) {
        if (!id.empty()) {
            used.insert(id);
        }
    }
    for (size_t j = 0; j < knownCount; ++j) {
        used.insert(known.ids[j]);
    }
    size_t counter = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        if (done[i]) {
            continue;
        }
        std::string id;
        for (int attempt = 0; attempt < 8 && id.empty(); ++attempt) {
            const std::string made = makeUserId(random);
            if (!made.empty() && used.count("c" + made) == 0) {
                id = "c" + made;
            }
        }
        while (id.empty()) {
            const std::string candidate = "k" + std::to_string(counter++);
            if (used.count(candidate) == 0) {
                id = candidate;
            }
        }
        used.insert(id);
        ids[i] = id;
    }
    return ids;
}

bool livePath(const Path& path, int activeDeck) {
    const std::vector<std::string> parts = splitPath(path);
    if (parts.size() < 2 || parts[0] != "decks") {
        return true;
    }
    return parts[1] == std::to_string(activeDeck);
}

Json projectFromShow(const Composition& comp, const CueTable& table, ProjectCache* cache) {
    Json root = Document::emptyRoot();
    root["meta"]["beatsPerBar"] = comp.beatsPerBar;
    root["modulators"]["lfos"] = presetLfosJson(comp.modulators);
    root["deckSettings"] = presetDeckSettingsJson(comp.deckSettings);
    const int active = comp.activeDeck;
    for (int i = 0; i < kDeckCount; ++i) {
        const size_t index = static_cast<size_t>(i);
        if (!comp.deckUsed[index] && i != active) {
            continue;
        }
        Json deck = Json::object();
        deck["name"] = comp.deckNames[index];
        if (i == active) {
            deck["master"] = stripMaster(presetMasterJson(comp.master));
            deck["layers"] = stripLayers(presetLayersJson(hasKeptLayers(comp) ? captureDeck(comp).layers : comp.layers));
        } else if (std::find(comp.keptHome.begin(), comp.keptHome.end(), i) != comp.keptHome.end()) {
            deck["master"] = stripMaster(presetMasterJson(comp.decks[index].master));
            deck["layers"] = stripLayers(presetLayersJson(storedDeck(comp, i).layers));
        } else if (cache != nullptr && cache->valid[index] && cache->source[index] == comp.decks[index]) {
            deck["master"] = cache->master[index];
            deck["layers"] = cache->layers[index];
        } else {
            Json master = stripMaster(presetMasterJson(comp.decks[index].master));
            Json layers = stripLayers(presetLayersJson(comp.decks[index].layers));
            if (cache != nullptr) {
                cache->source[index] = comp.decks[index];
                cache->master[index] = master;
                cache->layers[index] = layers;
                cache->valid[index] = true;
            }
            deck["master"] = std::move(master);
            deck["layers"] = std::move(layers);
        }
        root["decks"][std::to_string(i)] = std::move(deck);
    }
    const size_t count = std::min({table.cues.size(), table.ids.size(), kMaxCueEntries});
    for (size_t i = 0; i < count; ++i) {
        const Cue& cue = table.cues[i];
        if (!std::isfinite(cue.seconds) || !std::isfinite(cue.value)) {
            continue;
        }
        root["cues"][table.ids[i]] = cueEntry(cue);
    }
    return root;
}

bool applyProjectToShow(Composition& comp, CueTable& table, const Json& root, std::vector<std::string>& warnings, std::string& error) {
    Json full = compositionToJsonValue(comp);
    if (!full.is_object() || !full.contains("decks") || !full["decks"].is_object()) {
        error = "The show could not be read";
        return false;
    }
    const Json* beats = findPath(root, "meta/beatsPerBar");
    if (beats != nullptr && beats->is_number()) {
        full["beatsPerBar"] = *beats;
    }
    const Json* lfos = findPath(root, "modulators/lfos");
    if (lfos != nullptr && lfos->is_array()) {
        full["modulators"]["lfos"] = *lfos;
    }
    const Json* settings = findPath(root, "deckSettings");
    if (settings != nullptr && settings->is_object()) {
        full["decks"]["settings"] = *settings;
    }
    const Json* decks = findPath(root, "decks");
    if (decks != nullptr && decks->is_object()) {
        const int active = comp.activeDeck;
        const Json oldSlots = full["decks"].value("slots", Json::array());
        auto previousSlot = [&](int index) -> const Json* {
            for (const Json& slot : oldSlots) {
                if (slot.is_object() && slot.value("slot", -1) == index) {
                    return &slot;
                }
            }
            return nullptr;
        };
        Json slots = Json::array();
        Json newMaster = full.value("master", Json::object());
        Json newLayers = full.value("layers", Json::array());
        for (int i = 0; i < kDeckCount; ++i) {
            const auto found = decks->find(std::to_string(i));
            const bool present = found != decks->end() && found->is_object();
            const bool isActive = i == active;
            const Json* previous = previousSlot(i);
            Json oldMaster = Json::object();
            Json oldLayers = Json::array();
            if (isActive) {
                oldMaster = full.value("master", Json::object());
                oldLayers = full.value("layers", Json::array());
            } else if (previous != nullptr) {
                oldMaster = previous->value("master", Json::object());
                oldLayers = previous->value("layers", Json::array());
            }
            if (!present) {
                if (isActive && previous != nullptr) {
                    slots.push_back(*previous);
                }
                continue;
            }
            const Json& source = *found;
            Json slot = Json::object();
            slot["slot"] = i;
            const auto name = source.find("name");
            if (name != source.end() && name->is_string()) {
                slot["name"] = *name;
            } else if (previous != nullptr) {
                slot["name"] = previous->value("name", std::string());
            } else {
                slot["name"] = std::string();
            }
            Json master = source.contains("master") && source["master"].is_object() ? source["master"] : oldMaster;
            Json layers = source.contains("layers") && source["layers"].is_array() ? source["layers"] : oldLayers;
            if (!master.is_object()) {
                master = Json::object();
            }
            master["level"] = isActive ? static_cast<double>(comp.master.level) : (oldMaster.is_object() ? oldMaster.value("level", 1.0) : 1.0);
            for (size_t l = 0; l < layers.size(); ++l) {
                if (!layers[l].is_object()) {
                    continue;
                }
                const Json* old = oldLayers.is_array() && l < oldLayers.size() && oldLayers[l].is_object() ? &oldLayers[l] : nullptr;
                layers[l]["active"] = old != nullptr && old->contains("active") ? (*old)["active"] : Json(-1);
                layers[l]["bypass"] = old != nullptr && old->contains("bypass") ? (*old)["bypass"] : Json(false);
                layers[l]["solo"] = old != nullptr && old->contains("solo") ? (*old)["solo"] : Json(false);
            }
            if (isActive) {
                newMaster = master;
                newLayers = layers;
            } else {
                slot["master"] = master;
                slot["layers"] = layers;
            }
            slots.push_back(std::move(slot));
        }
        full["decks"]["slots"] = std::move(slots);
        full["master"] = std::move(newMaster);
        full["layers"] = std::move(newLayers);
    }

    const auto parsedStore = std::make_unique<Composition>();
    Composition& parsed = *parsedStore;
    if (!compositionFromJsonValue(full, parsed, error, &warnings)) {
        return false;
    }
    parsed.name = comp.name;
    parsed.bpm = comp.bpm;
    parsed.resolution = comp.resolution;
    parsed.order = comp.order;
    parsed.looks = comp.looks;
    parsed.modulators.macros = comp.modulators.macros;
    parsed.modulators.knobs = comp.modulators.knobs;

    CueTable next;
    const Json* cueNode = findPath(root, "cues");
    if (cueNode != nullptr && cueNode->is_object()) {
        struct Item {
            std::string id;
            Cue cue;
        };
        std::vector<Item> items;
        for (const auto& entry : cueNode->items()) {
            const Json& value = entry.value();
            if (!value.is_object()) {
                continue;
            }
            const auto seconds = value.find("seconds");
            const auto target = value.find("target");
            const auto level = value.find("value");
            if (seconds == value.end() || !seconds->is_number() || target == value.end() || !target->is_string() || level == value.end() || !level->is_number()) {
                continue;
            }
            Item item;
            item.id = entry.key();
            item.cue.seconds = seconds->get<double>();
            item.cue.target = target->get<std::string>();
            item.cue.value = level->get<float>();
            if (!std::isfinite(item.cue.seconds) || !std::isfinite(item.cue.value)) {
                continue;
            }
            items.push_back(std::move(item));
        }
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            if (a.cue.seconds != b.cue.seconds) {
                return a.cue.seconds < b.cue.seconds;
            }
            return a.id < b.id;
        });
        if (items.size() > kMaxCues) {
            items.resize(kMaxCues);
        }
        for (Item& item : items) {
            next.cues.push_back(std::move(item.cue));
            next.ids.push_back(std::move(item.id));
        }
    }
    comp = std::move(parsed);
    table = std::move(next);
    return true;
}

Bridge::Bridge(const RandomSource& random, const BridgeConfig& config) : random_(random), config_(config) {
    reset();
}

void Bridge::reset() {
    base_ = Json::object();
    joined_ = false;
    known_ = CueTable{};
    flight_ = Flight{};
    undo_.clear();
    redo_.clear();
    unmatched_.clear();
    refused_.clear();
    takePaths_.clear();
    mineOverrides_.clear();
    historyPaths_.clear();
    shareRequested_ = false;
    takeLive_ = false;
    wake_ = false;
    lastRun_ = -1.0e9;
    lastSeq_ = ~0ull;
    backoffUntil_ = 0.0;
    haveLast_ = false;
    lastCues_.clear();
    status_ = BridgeStatus{};
    warnings_.clear();
}

Json Bridge::capture(const Composition& comp, const std::vector<Cue>& cues) {
    known_.ids = matchCueIds(known_, cues, random_);
    known_.cues = cues;
    return projectFromShow(comp, known_, &cache_);
}

void Bridge::join(const Composition& comp, const std::vector<Cue>& cues, const Json& theirs, JoinMode mode) {
    CueTable keep = std::move(known_);
    reset();
    known_ = std::move(keep);
    const Json mine = capture(comp, cues);
    base_ = mode == JoinMode::KeepMine && theirs.is_object() ? theirs : mine;
    joined_ = true;
    wake_ = true;
}

void Bridge::takeTheirs(const Path& path) {
    takePaths_.push_back(path);
    wake_ = true;
}

void Bridge::keepMine(const Path& path) {
    mineOverrides_.push_back(path);
    wake_ = true;
}

void Bridge::setBase(const Path& path, const Json& value, bool missing) {
    if (missing) {
        erasePath(base_, path);
    } else {
        setPath(base_, path, value, true);
    }
}

bool Bridge::applyPaths(Composition& comp, std::vector<Cue>& cues, const Json& mine, const Json& theirs, const std::vector<Path>& paths) {
    Json target = mine;
    for (const Path& path : paths) {
        const Json* value = findPath(theirs, path);
        if (value != nullptr) {
            setPath(target, path, *value, true);
        } else {
            erasePath(target, path);
        }
    }
    CueTable table = known_;
    std::string error;
    warnings_.clear();
    if (!applyProjectToShow(comp, table, target, warnings_, error)) {
        warnings_.push_back(error);
        return false;
    }
    cues = table.cues;
    known_ = std::move(table);
    return true;
}

bool Bridge::unchanged(const Composition& comp, const std::vector<Cue>& cues) const {
    if (!haveLast_ || cues.size() != lastCues_.size()) {
        return false;
    }
    for (size_t i = 0; i < cues.size(); ++i) {
        if (!sameCue(cues[i], lastCues_[i])) {
            return false;
        }
    }
    return comp.activeDeck == last_.activeDeck && comp.beatsPerBar == last_.beatsPerBar && comp.modulators.lfos == last_.modulators.lfos && comp.deckSettings == last_.deckSettings && comp.deckUsed == last_.deckUsed && comp.deckNames == last_.deckNames && comp.master == last_.master && comp.layers == last_.layers && comp.decks == last_.decks;
}

void Bridge::pushUndo(Entry entry) {
    if (entry.changes.empty()) {
        return;
    }
    undo_.push_back(std::move(entry));
    if (undo_.size() > kMaxUndoEntries) {
        undo_.erase(undo_.begin());
    }
    redo_.clear();
}

void Bridge::processReport(const SubmitReport& report, const Endpoint&) {
    if (!flight_.active) {
        return;
    }
    flight_.active = false;
    if (!report.error.empty()) {
        backoffUntil_ = now_ + (report.error == "rate" ? 1.0 : 3.0);
        return;
    }
    Entry entry;
    const size_t count = std::min(report.outcomes.size(), flight_.ops.size());
    for (size_t i = 0; i < count; ++i) {
        const Op& op = flight_.ops[i];
        const Outcome outcome = report.outcomes[i];
        if (outcome == Outcome::Applied || outcome == Outcome::Same || outcome == Outcome::Overwrote) {
            setBase(op.path, flight_.values[i], flight_.missing[i]);
            ++status_.shared;
            const auto history = std::find(historyPaths_.begin(), historyPaths_.end(), op.path);
            if (history != historyPaths_.end()) {
                historyPaths_.erase(history);
            } else if (outcome != Outcome::Same) {
                Change change;
                change.path = op.path;
                change.prev = op.was;
                change.prevMissing = op.wasMissing;
                change.next = flight_.values[i];
                change.nextMissing = flight_.missing[i];
                entry.changes.push_back(std::move(change));
            }
        } else if (outcome == Outcome::Conflict) {
            ++status_.conflictOps;
        } else {
            Slot slot;
            slot.value = flight_.values[i];
            slot.missing = flight_.missing[i];
            refused_[op.path] = std::move(slot);
            ++status_.refusedOps;
        }
    }
    pushUndo(std::move(entry));
}

namespace {

bool sameSlotValue(const Json& a, bool aMissing, const Json& b, bool bMissing) {
    return aMissing == bMissing && (aMissing || a == b);
}

}

void Bridge::update(Composition& comp, std::vector<Cue>& cues, Endpoint& endpoint, double now) {
    now_ = now;
    SubmitReport report;
    while (endpoint.takeReport(report)) {
        processReport(report, endpoint);
    }
    if (flight_.active && !endpoint.busy()) {
        flight_.active = false;
    }
    if (!joined_) {
        return;
    }
    if (endpoint.takeResynced()) {
        wake_ = true;
    }
    const bool changed = endpoint.seq() != lastSeq_;
    if (!wake_ && !changed && now - lastRun_ < config_.interval) {
        return;
    }
    const bool idle = status_.outgoing == 0 && !flight_.active && !shareRequested_ && historyPaths_.empty();
    if (!wake_ && !changed && idle && unchanged(comp, cues)) {
        lastRun_ = now;
        return;
    }
    wake_ = false;
    lastRun_ = now;
    lastSeq_ = endpoint.seq();
    const auto started = std::chrono::steady_clock::now();

    Json mine = capture(comp, cues);
    const Json& theirs = endpoint.project().root();
    const std::vector<Difference> diffs = compareThreeWay(base_, mine, theirs);

    struct Outgoing {
        const Difference* diff = nullptr;
        bool force = false;
    };
    std::vector<Path> apply;
    std::vector<Outgoing> outgoing;
    std::set<Path> seenUnmatched;
    std::set<Path> seenRefused;
    size_t held = 0;
    size_t conflicts = 0;
    status_.heldList.clear();
    status_.outgoingList.clear();
    status_.conflictList.clear();
    auto pending = [](const Difference& d) {
        PendingChange change;
        change.path = d.path;
        change.mine = d.mine;
        change.theirs = d.theirs;
        change.mineMissing = d.mineMissing;
        change.theirsMissing = d.theirsMissing;
        return change;
    };
    for (const Difference& d : diffs) {
        switch (d.kind) {
        case Difference::Kind::Same:
            setBase(d.path, d.mine, d.mineMissing);
            break;
        case Difference::Kind::Theirs: {
            const auto bad = unmatched_.find(d.path);
            if (bad != unmatched_.end() && sameSlotValue(bad->second.value, bad->second.missing, d.theirs, d.theirsMissing)) {
                seenUnmatched.insert(d.path);
                break;
            }
            const bool explicitTake = hasPath(takePaths_, d.path);
            if (!explicitTake && config_.protectLive && !takeLive_ && livePath(d.path, comp.activeDeck)) {
                ++held;
                if (status_.heldList.size() < kMaxListedPaths) {
                    status_.heldList.push_back(pending(d));
                }
                break;
            }
            apply.push_back(d.path);
            break;
        }
        case Difference::Kind::Mine: {
            const auto bad = refused_.find(d.path);
            if (bad != refused_.end() && sameSlotValue(bad->second.value, bad->second.missing, d.mine, d.mineMissing)) {
                seenRefused.insert(d.path);
                break;
            }
            outgoing.push_back(Outgoing{&d, false});
            break;
        }
        case Difference::Kind::Conflict:
            if (hasPath(takePaths_, d.path)) {
                apply.push_back(d.path);
            } else if (hasPath(mineOverrides_, d.path)) {
                outgoing.push_back(Outgoing{&d, true});
            } else {
                ++conflicts;
                if (status_.conflictList.size() < kMaxListedPaths) {
                    status_.conflictList.push_back(pending(d));
                }
            }
            break;
        }
    }

    if (!apply.empty()) {
        if (applyPaths(comp, cues, mine, theirs, apply)) {
            const Json after = capture(comp, cues);
            for (const Path& path : apply) {
                const Json* wanted = findPath(theirs, path);
                const Json* got = findPath(after, path);
                const bool equal = (wanted == nullptr) == (got == nullptr) && (wanted == nullptr || *wanted == *got);
                if (equal) {
                    setBase(path, wanted != nullptr ? *wanted : Json(), wanted == nullptr);
                    unmatched_.erase(path);
                } else {
                    Slot slot;
                    slot.value = wanted != nullptr ? *wanted : Json();
                    slot.missing = wanted == nullptr;
                    unmatched_[path] = std::move(slot);
                    seenUnmatched.insert(path);
                    setBase(path, got != nullptr ? *got : Json(), got == nullptr);
                }
            }
            status_.appliedRemote += apply.size();
        } else {
            for (const Path& path : apply) {
                const Json* wanted = findPath(theirs, path);
                Slot slot;
                slot.value = wanted != nullptr ? *wanted : Json();
                slot.missing = wanted == nullptr;
                unmatched_[path] = std::move(slot);
                seenUnmatched.insert(path);
            }
        }
    }
    for (auto it = unmatched_.begin(); it != unmatched_.end();) {
        it = seenUnmatched.count(it->first) != 0 ? std::next(it) : unmatched_.erase(it);
    }

    historyPaths_.erase(std::remove_if(historyPaths_.begin(), historyPaths_.end(), [&](const Path& path) {
        if (flight_.active) {
            for (const Op& op : flight_.ops) {
                if (op.path == path) {
                    return false;
                }
            }
        }
        for (const Outgoing& item : outgoing) {
            if (item.diff->path == path) {
                return false;
            }
        }
        return true;
    }), historyPaths_.end());

    for (const Outgoing& item : outgoing) {
        if (status_.outgoingList.size() < kMaxListedPaths) {
            status_.outgoingList.push_back(pending(*item.diff));
        }
    }

    const bool online = endpoint.online() && endpoint.mayEdit() && !endpoint.busy() && !flight_.active && now >= backoffUntil_;
    const bool all = config_.autoShare || shareRequested_;
    if (online && !outgoing.empty() && (all || !historyPaths_.empty())) {
        std::vector<Op> ops;
        Flight flight;
        for (const Outgoing& item : outgoing) {
            if (ops.size() >= config_.maxOpsPerSubmit) {
                break;
            }
            const Difference& d = *item.diff;
            if (!all && !hasPath(historyPaths_, d.path)) {
                continue;
            }
            Op op;
            op.path = d.path;
            if (d.mineMissing) {
                op.kind = OpKind::Erase;
            } else {
                op.kind = OpKind::Set;
                op.value = d.mine;
            }
            op.was = item.force ? d.theirs : d.base;
            op.wasMissing = item.force ? d.theirsMissing : d.baseMissing;
            std::string reason;
            if (!validOp(op, reason)) {
                Slot slot;
                slot.value = d.mine;
                slot.missing = d.mineMissing;
                refused_[d.path] = std::move(slot);
                seenRefused.insert(d.path);
                ++status_.refusedOps;
                continue;
            }
            ops.push_back(std::move(op));
            flight.values.push_back(d.mine);
            flight.missing.push_back(d.mineMissing);
        }
        if (!ops.empty()) {
            flight.ops = ops;
            if (endpoint.submit(std::move(ops), Policy::Hold, now)) {
                flight.active = true;
                flight_ = std::move(flight);
                SubmitReport immediate;
                if (endpoint.takeReport(immediate)) {
                    processReport(immediate, endpoint);
                }
            } else {
                backoffUntil_ = now + 0.5;
            }
        }
    }
    if (outgoing.empty() && !flight_.active) {
        shareRequested_ = false;
    }

    status_.held = held;
    status_.outgoing = outgoing.size();
    status_.conflicts = conflicts;
    for (auto it = refused_.begin(); it != refused_.end();) {
        it = seenRefused.count(it->first) != 0 ? std::next(it) : refused_.erase(it);
    }
    status_.unmatched = unmatched_.size();
    status_.refused = refused_.size();
    takePaths_.clear();
    mineOverrides_.clear();
    takeLive_ = false;
    last_ = comp;
    lastCues_ = cues;
    haveLast_ = true;
    const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
    status_.lastMicros = micros;
    status_.worstMicros = std::max(status_.worstMicros, micros);
    ++status_.runs;
}

UndoResult Bridge::step(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint, std::vector<Entry>& from, std::vector<Entry>& to) {
    UndoResult result;
    if (from.empty()) {
        return result;
    }
    Entry entry = std::move(from.back());
    from.pop_back();
    const Json mine = capture(comp, cues);
    const Json& theirs = endpoint.project().root();
    Json target = mine;
    Entry inverse;
    std::vector<Path> touched;
    for (const Change& change : entry.changes) {
        const Json* m = findPath(mine, change.path);
        const Json* t = findPath(theirs, change.path);
        const bool mineSame = (m == nullptr) == change.nextMissing && (m == nullptr || *m == change.next);
        const bool theirsSame = (t == nullptr) == change.nextMissing && (t == nullptr || *t == change.next);
        if (!mineSame || !theirsSame) {
            ++result.skipped;
            continue;
        }
        if (change.prevMissing) {
            erasePath(target, change.path);
        } else {
            setPath(target, change.path, change.prev, true);
        }
        Change reverse;
        reverse.path = change.path;
        reverse.prev = change.next;
        reverse.prevMissing = change.nextMissing;
        reverse.next = change.prev;
        reverse.nextMissing = change.prevMissing;
        inverse.changes.push_back(std::move(reverse));
        touched.push_back(change.path);
        ++result.changed;
    }
    if (result.changed == 0) {
        return result;
    }
    CueTable table = known_;
    std::string error;
    warnings_.clear();
    if (!applyProjectToShow(comp, table, target, warnings_, error)) {
        warnings_.push_back(error);
        result.skipped += result.changed;
        result.changed = 0;
        return result;
    }
    cues = table.cues;
    known_ = std::move(table);
    for (const Path& path : touched) {
        historyPaths_.push_back(path);
    }
    to.push_back(std::move(inverse));
    wake_ = true;
    return result;
}

UndoResult Bridge::undo(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint) {
    return step(comp, cues, endpoint, undo_, redo_);
}

UndoResult Bridge::redo(Composition& comp, std::vector<Cue>& cues, const Endpoint& endpoint) {
    return step(comp, cues, endpoint, redo_, undo_);
}

}
