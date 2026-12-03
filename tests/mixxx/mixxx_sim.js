"use strict";

const fs = require("fs");
const vm = require("vm");

const deckKeys = ["bpm", "beat_distance", "play", "track_loaded", "sync_leader", "cue_indicator", "volume", "orientation"];
const writableFields = { bpm: "bpm", play: "playing", track_loaded: "loaded", sync_leader: "leader", cue_indicator: "cue", volume: "volume", orientation: "orientation" };
const maxDecks = 4;
const minimumTimerMs = 20;
const defaultTruthStepMs = 20;

class EmulatorAbort extends Error {}
class ScenarioError extends Error {}

function usage() {
    console.error("usage: node mixxx_sim.js <bridge script> [output file | --check <recording>] [--scenario <file>] [--out <file>] [--seed <number>]");
    process.exit(2);
}

function parseArguments(argv) {
    const options = { script: null, check: null, scenario: null, out: null, seed: null };
    const rest = argv.slice(2);
    let positional = null;
    for (let i = 0; i < rest.length; i++) {
        const arg = rest[i];
        if (arg === "--check" || arg === "--scenario" || arg === "--out" || arg === "--seed") {
            i++;
            if (i >= rest.length) {
                usage();
            }
            options[arg.slice(2)] = rest[i];
        } else if (arg.indexOf("--") === 0) {
            usage();
        } else if (options.script === null) {
            options.script = arg;
        } else if (positional === null) {
            positional = arg;
        } else {
            usage();
        }
    }
    if (options.script === null || (options.out !== null && positional !== null)) {
        usage();
    }
    if (positional !== null) {
        options.out = positional;
    }
    if (options.check !== null && options.out !== null) {
        usage();
    }
    return options;
}

function mulberry32(seed) {
    let state = seed >>> 0;
    return function () {
        state = (state + 0x6D2B79F5) >>> 0;
        let t = state;
        t = Math.imul(t ^ (t >>> 15), t | 1);
        t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
        return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
}

function makeDeck(spec) {
    const deck = { bpm: 120.0, beat: 0, playing: false, loaded: true, leader: false, cue: false, volume: 1, orientation: 1 };
    const known = ["bpm", "beat", "playing", "loaded", "leader", "cue", "volume", "orientation"];
    for (const key of Object.keys(spec || {})) {
        if (known.indexOf(key) < 0) {
            throw new ScenarioError("unknown deck field " + key);
        }
        deck[key] = spec[key];
    }
    return deck;
}

function readScenario(path, seedOverride) {
    const scenario = JSON.parse(fs.readFileSync(path, "utf8"));
    const allowed = ["name", "description", "seed", "durationMs", "numDecks", "crossfader", "decks", "timerJitterMs", "transport", "events", "truthStepMs"];
    for (const key of Object.keys(scenario)) {
        if (allowed.indexOf(key) < 0) {
            throw new ScenarioError("unknown scenario field " + key);
        }
    }
    if (typeof scenario.name !== "string" || !Array.isArray(scenario.events) || !Array.isArray(scenario.decks)) {
        throw new ScenarioError("a scenario needs name, decks and events");
    }
    if (scenario.decks.length < 1 || scenario.decks.length > maxDecks) {
        throw new ScenarioError("a scenario lists 1 to " + maxDecks + " decks");
    }
    scenario.seed = seedOverride !== null ? Number(seedOverride) : (scenario.seed === undefined ? 1 : scenario.seed);
    scenario.numDecks = scenario.numDecks === undefined ? scenario.decks.length : scenario.numDecks;
    scenario.crossfader = scenario.crossfader === undefined ? -1 : scenario.crossfader;
    scenario.timerJitterMs = scenario.timerJitterMs || 0;
    scenario.truthStepMs = scenario.truthStepMs || defaultTruthStepMs;
    if (scenario.numDecks < 1 || scenario.numDecks > scenario.decks.length) {
        throw new ScenarioError("numDecks must be between 1 and the number of listed decks");
    }
    return scenario;
}

function defaultScenario() {
    return {
        name: "default",
        seed: 1,
        durationMs: 18000,
        numDecks: 2,
        crossfader: -1,
        decks: [{ bpm: 124.0, orientation: 0 }, { bpm: 128.0, orientation: 2 }],
        timerJitterMs: 0,
        transport: null,
        truthStepMs: 0,
        events: null
    };
}

function run(options) {
    const source = fs.readFileSync(options.script, "utf8");
    const scenario = options.scenario === null ? defaultScenario() : readScenario(options.scenario, options.seed);
    const legacy = options.scenario === null;

    const world = {
        ms: 0,
        numDecks: scenario.numDecks,
        crossfader: scenario.crossfader,
        decks: scenario.decks.map(makeDeck),
        connections: [],
        timers: [],
        nextTimer: 1,
        messages: [],
        running: false,
        context: null,
        clamped: 0,
        failure: null
    };
    const timerRandom = mulberry32(scenario.seed * 2 + 1);
    const transportRandom = mulberry32(scenario.seed * 2 + 2);

    function abort(message) {
        const text = "at " + world.ms + " ms: " + message;
        if (world.failure === null) {
            world.failure = text;
        }
        throw new EmulatorAbort(text);
    }

    function deckIndex(group) {
        const match = /^\[Channel(\d)\]$/.exec(group);
        return match ? Number(match[1]) - 1 : -1;
    }

    function requireReadable(group, key, what) {
        if (group === "[App]" && key === "num_decks") {
            return;
        }
        if (group === "[Master]" && key === "crossfader") {
            return;
        }
        const index = deckIndex(group);
        if (index >= 0 && deckKeys.indexOf(key) >= 0) {
            if (index >= world.numDecks) {
                abort("the script used " + what + " " + group + "," + key + " but only " + world.numDecks + " decks exist");
            }
            return;
        }
        abort("the script used " + what + " " + group + "," + key + ", which is not on the list of controls this emulator allows a script to read");
    }

    function getValue(group, key) {
        requireReadable(group, key, "engine.getValue on");
        if (group === "[App]") {
            return world.numDecks;
        }
        if (group === "[Master]") {
            return world.crossfader;
        }
        const deck = world.decks[deckIndex(group)];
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
        default:
            return deck.orientation;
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
        let changed = true;
        if (group === "[Master]" && key === "crossfader") {
            changed = world.crossfader !== value;
            world.crossfader = value;
        } else if (group === "[App]" && key === "num_decks") {
            if (value < 1 || value > world.decks.length) {
                throw new ScenarioError("num_decks outside the decks the scenario lists");
            }
            changed = world.numDecks !== value;
            world.numDecks = value;
        } else {
            const index = deckIndex(group);
            const deck = world.decks[index];
            if (!deck || index >= world.numDecks || !writableFields[key]) {
                throw new ScenarioError("unknown control " + group + " " + key);
            }
            const field = writableFields[key];
            const next = typeof deck[field] === "boolean" ? !!value : value;
            changed = deck[field] !== next;
            deck[field] = next;
        }
        if (world.running && changed) {
            fire(group, key);
        }
    }

    function startMixxx() {
        world.connections = [];
        world.timers = [];
        const engine = {
            getValue: getValue,
            makeConnection: function (group, key, callback) {
                requireReadable(group, key, "engine.makeConnection on");
                const connection = { group: group, key: key, callback: callback, dead: false };
                connection.disconnect = function () { connection.dead = true; };
                connection.trigger = function () { callback(getValue(group, key), group, key); };
                world.connections.push(connection);
                return connection;
            },
            beginTimer: function (ms, callback, oneShot) {
                const id = world.nextTimer++;
                let interval = ms;
                if (!(interval >= minimumTimerMs)) {
                    interval = minimumTimerMs;
                    world.clamped++;
                }
                const timer = { id: id, ms: interval, callback: callback, nominal: world.ms + interval, oneShot: !!oneShot };
                timer.fireAt = timer.nominal;
                world.timers.push(timer);
                return id;
            },
            stopTimer: function (id) {
                world.timers = world.timers.filter(function (timer) { return timer.id !== id; });
            }
        };
        const midi = {
            sendShortMsg: function (status, data1, data2) {
                const integers = Number.isInteger(status) && Number.isInteger(data1) && Number.isInteger(data2);
                if (!integers || status < 0x80 || status > 0xEF || data1 < 0 || data1 > 127 || data2 < 0 || data2 > 127) {
                    abort("midi.sendShortMsg(" + status + ", " + data1 + ", " + data2 + ") is not a valid MIDI short message");
                }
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

    const events = [];
    function at(seconds, action) {
        events.push({ ms: Math.round(seconds * 1000), action: action });
    }

    function buildDefaultEvents() {
        at(0.0, function () { startMixxx(); });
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
    }

    function buildScenarioEvents() {
        for (const spec of scenario.events) {
            if (typeof spec.at !== "number" || typeof spec.op !== "string") {
                throw new ScenarioError("every event needs at (seconds) and op");
            }
            switch (spec.op) {
            case "start":
                at(spec.at, startMixxx);
                break;
            case "stop":
                at(spec.at, stopMixxx);
                break;
            case "set":
                at(spec.at, function () { set(spec.group, spec.key, spec.value); });
                break;
            case "beat":
                at(spec.at, function () { world.decks[spec.deck - 1].beat = spec.value; });
                break;
            case "ramp": {
                const steps = Math.max(1, Math.round(spec.duration * 1000 / spec.stepMs));
                for (let k = 0; k <= steps; k++) {
                    const value = Math.round((spec.from + (spec.to - spec.from) * k / steps) * 1e6) / 1e6;
                    at(spec.at + k * spec.stepMs / 1000, function () { set(spec.group, spec.key, value); });
                }
                break;
            }
            default:
                throw new ScenarioError("unknown event op " + spec.op);
            }
        }
    }

    if (legacy) {
        buildDefaultEvents();
    } else {
        buildScenarioEvents();
    }
    events.sort(function (a, b) { return a.ms - b.ms; });

    const endMs = legacy ? 18000 : scenario.durationMs;
    const truthStep = legacy ? 0 : scenario.truthStepMs;
    const truth = truthStep > 0 ? world.decks.map(function () { return { phase: [], bpm: [], flags: [] }; }) : null;

    function timerLate() {
        return scenario.timerJitterMs > 0 ? Math.floor(timerRandom() * (scenario.timerJitterMs + 1)) : 0;
    }

    let next = 0;
    try {
        for (world.ms = 0; world.ms <= endMs; world.ms++) {
            while (next < events.length && events[next].ms === world.ms) {
                events[next].action();
                next++;
            }
            for (const deck of world.decks) {
                if (deck.playing && deck.loaded) {
                    deck.beat += deck.bpm / 60 / 1000;
                }
            }
            if (world.running) {
                for (const timer of world.timers.slice()) {
                    if (world.ms >= timer.fireAt) {
                        timer.nominal += timer.ms;
                        timer.fireAt = timer.nominal + timerLate();
                        timer.callback();
                    }
                }
            }
            if (truth !== null && world.ms % truthStep === 0) {
                world.decks.forEach(function (deck, index) {
                    const exists = index < world.numDecks;
                    truth[index].phase.push(Math.round((deck.beat - Math.floor(deck.beat)) * 10000) % 10000);
                    truth[index].bpm.push(exists && deck.loaded ? Math.round(deck.bpm * 1000) : 0);
                    truth[index].flags.push(exists ? (deck.playing ? 1 : 0) | (deck.loaded ? 2 : 0) : 0);
                });
            }
        }
    } catch (error) {
        if (error instanceof ScenarioError) {
            throw error;
        }
        if (!(error instanceof EmulatorAbort) && world.failure === null) {
            world.failure = "at " + world.ms + " ms: the script raised an error: " + (error && error.message ? error.message : String(error));
        }
    }
    if (world.failure !== null) {
        console.error("emulated Mixxx aborted " + world.failure);
        process.exit(3);
    }

    const result = { protocol: 1, durationMs: endMs, messages: world.messages };
    let dropped = 0;
    if (!legacy) {
        const transport = scenario.transport || {};
        const delay = transport.delayMs || 0;
        const jitter = transport.jitterMs || 0;
        const loss = (transport.lossPercent || 0) / 100;
        const blackouts = (transport.blackouts || []).map(function (window) { return [Math.round(window[0] * 1000), Math.round(window[1] * 1000)]; });
        const shaped = !!scenario.transport;
        let last = 0;
        const delivered = [];
        for (const message of world.messages) {
            if (blackouts.some(function (window) { return message.ms >= window[0] && message.ms < window[1]; })) {
                dropped++;
                continue;
            }
            if (loss > 0 && transportRandom() < loss) {
                dropped++;
                continue;
            }
            const late = jitter > 0 ? Math.floor(transportRandom() * (jitter + 1)) : 0;
            const arrival = Math.max(message.ms + delay + late, last);
            last = arrival;
            delivered.push(shaped ? [arrival, message.ms, message.status, message.data1, message.data2] : [arrival, message.status, message.data1, message.data2]);
        }
        result.emulated = true;
        result.emulator = "tests/mixxx/mixxx_sim.js";
        result.note = "Written by an emulator of the Mixxx script interface. It is not a Mixxx measurement.";
        result.scenario = scenario.name;
        result.seed = scenario.seed;
        result.numDecks = scenario.numDecks;
        result.sent = world.messages.length;
        result.dropped = dropped;
        result.timerIntervalsRaised = world.clamped;
        result.truth = { stepMs: truthStep, decks: truth };
        result.messageFields = shaped ? ["ms", "sentMs", "status", "data1", "data2"] : ["ms", "status", "data1", "data2"];
        result.messages = delivered;
    }
    return result;
}

const options = parseArguments(process.argv);
let result;
try {
    result = run(options);
} catch (error) {
    if (error instanceof EmulatorAbort) {
        console.error("emulated Mixxx aborted " + error.message);
        process.exit(3);
    }
    console.error(error && error.message ? error.message : String(error));
    process.exit(2);
}

const text = JSON.stringify(result) + "\n";
if (options.check !== null) {
    const expected = fs.readFileSync(options.check, "utf8").replace(/\r\n/g, "\n");
    if (expected !== text) {
        console.error("the bridge script no longer produces the recorded session " + options.check);
        process.exit(1);
    }
    const label = result.emulated ? "emulated scenario " + result.scenario : "emulated bridge session";
    console.log(label + " matches " + options.check + " (" + result.messages.length + " messages, emulator output, not a Mixxx measurement)");
} else if (options.out !== null) {
    fs.writeFileSync(options.out, text);
} else {
    process.stdout.write(text);
}
