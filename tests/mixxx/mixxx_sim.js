"use strict";

const fs = require("fs");
const vm = require("vm");

const scriptPath = process.argv[2];
const checking = process.argv[3] === "--check";
const target = checking ? process.argv[4] : process.argv[3];
if (!scriptPath || (checking && !target)) {
    console.error("usage: node mixxx_sim.js <bridge script> [output file | --check <fixture>]");
    process.exit(2);
}
const source = fs.readFileSync(scriptPath, "utf8");

const world = {
    ms: 0,
    numDecks: 2,
    crossfader: -1,
    decks: [],
    connections: [],
    timers: [],
    nextTimer: 1,
    messages: [],
    running: false,
    context: null
};

function makeDeck(bpm) {
    return { bpm: bpm, beat: 0, playing: false, loaded: true, leader: false, cue: false, volume: 1, orientation: 1 };
}

function deckOf(group) {
    const match = /^\[Channel(\d)\]$/.exec(group);
    return match ? world.decks[Number(match[1]) - 1] : undefined;
}

function getValue(group, key) {
    if (group === "[App]" && key === "num_decks") {
        return world.numDecks;
    }
    if (group === "[Master]" && key === "crossfader") {
        return world.crossfader;
    }
    const deck = deckOf(group);
    if (!deck) {
        return 0;
    }
    switch (key) {
    case "bpm":
        return deck.loaded ? deck.bpm : 0;
    case "beat_distance":
        return deck.beat - Math.floor(deck.beat);
    case "play":
        return deck.playing ? 1 : 0;
    case "track_loaded":
        return deck.loaded ? 1 : 0;
    case "sync_leader":
        return deck.leader ? 1 : 0;
    case "cue_indicator":
        return deck.cue ? 1 : 0;
    case "volume":
        return deck.volume;
    case "orientation":
        return deck.orientation;
    default:
        return 0;
    }
}

function fire(group, key) {
    for (const connection of world.connections.slice()) {
        if (connection.group === group && connection.key === key && !connection.dead) {
            connection.callback(getValue(group, key), group, key);
        }
    }
}

function set(group, key, value) {
    if (group === "[Master]" && key === "crossfader") {
        world.crossfader = value;
    } else {
        const deck = deckOf(group);
        const map = { bpm: "bpm", play: "playing", track_loaded: "loaded", sync_leader: "leader", cue_indicator: "cue", volume: "volume", orientation: "orientation" };
        if (!deck || !map[key]) {
            throw new Error("unknown control " + group + " " + key);
        }
        const field = map[key];
        deck[field] = typeof deck[field] === "boolean" ? !!value : value;
    }
    if (world.running) {
        fire(group, key);
    }
}

function startMixxx() {
    world.connections = [];
    world.timers = [];
    const engine = {
        getValue: getValue,
        makeConnection: function (group, key, callback) {
            const connection = { group: group, key: key, callback: callback, dead: false };
            connection.disconnect = function () { connection.dead = true; };
            world.connections.push(connection);
            return connection;
        },
        beginTimer: function (ms, callback, oneShot) {
            const id = world.nextTimer++;
            world.timers.push({ id: id, ms: ms, callback: callback, next: world.ms + ms, oneShot: !!oneShot });
            return id;
        },
        stopTimer: function (id) {
            world.timers = world.timers.filter(function (timer) { return timer.id !== id; });
        }
    };
    const midi = {
        sendShortMsg: function (status, data1, data2) {
            world.messages.push({ ms: world.ms, status: status, data1: data1, data2: data2 });
        }
    };
    world.context = vm.createContext({ engine: engine, midi: midi, print: function () {}, Math: Math });
    vm.runInContext(source + "\nthis.NyrexBridgeUnderTest = NyrexBridge;", world.context);
    world.running = true;
    world.context.NyrexBridgeUnderTest.init("NyrexVJ Bridge", false);
}

function stopMixxx() {
    world.context.NyrexBridgeUnderTest.shutdown();
    world.running = false;
    world.timers = [];
}

function resetDecks() {
    world.decks = [makeDeck(124.0), makeDeck(128.0)];
    world.decks[0].orientation = 0;
    world.decks[1].orientation = 2;
    world.crossfader = -1;
}

const events = [];
function at(seconds, action) {
    events.push({ ms: Math.round(seconds * 1000), action: action });
}

at(0.0, function () { resetDecks(); startMixxx(); });
at(1.0, function () { world.decks[0].beat = 0.3; set("[Channel1]", "play", 1); });
at(3.0, function () { set("[Channel1]", "cue_indicator", 1); });
at(3.5, function () { set("[Channel1]", "cue_indicator", 0); });
at(4.0, function () { world.decks[1].beat = 0.6; set("[Channel2]", "sync_leader", 1); set("[Channel2]", "play", 1); });
for (let step = 0; step <= 20; step++) {
    at(4.0 + step * 0.1, function () { set("[Master]", "crossfader", -1 + step * 0.1); });
}
at(7.0, function () { set("[Channel1]", "play", 0); });
at(8.0, function () { set("[Channel2]", "bpm", 130.0); });
at(9.0, function () { set("[Channel2]", "play", 0); });
at(11.0, function () { stopMixxx(); });
at(14.0, function () { startMixxx(); });
at(15.0, function () { world.decks[1].beat = 0.1; set("[Channel2]", "play", 1); });

const endMs = 18000;
events.sort(function (a, b) { return a.ms - b.ms; });
let next = 0;
for (world.ms = 0; world.ms <= endMs; world.ms++) {
    while (next < events.length && events[next].ms === world.ms) {
        events[next].action();
        next++;
    }
    if (world.running) {
        for (const deck of world.decks) {
            if (deck.playing && deck.loaded) {
                deck.beat += deck.bpm / 60 / 1000;
            }
        }
        for (const timer of world.timers.slice()) {
            if (world.ms >= timer.next) {
                timer.next += timer.ms;
                timer.callback();
            }
        }
    } else {
        for (const deck of world.decks) {
            if (deck.playing && deck.loaded) {
                deck.beat += deck.bpm / 60 / 1000;
            }
        }
    }
}

const result = { protocol: 1, durationMs: endMs, messages: world.messages };
const text = JSON.stringify(result) + "\n";
if (checking) {
    const expected = fs.readFileSync(target, "utf8").replace(/\r\n/g, "\n");
    if (expected !== text) {
        console.error("the bridge script no longer produces the recorded session " + target);
        process.exit(1);
    }
    console.log("bridge session matches " + target + " (" + result.messages.length + " messages)");
} else if (target) {
    fs.writeFileSync(target, text);
} else {
    process.stdout.write(text);
}
