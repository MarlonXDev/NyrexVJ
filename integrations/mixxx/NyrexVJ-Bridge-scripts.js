var NyrexBridge = {};

NyrexBridge.protocol = 1;
NyrexBridge.maxDecks = 4;
NyrexBridge.globalChannel = 15;
NyrexBridge.phaseMs = 33;
NyrexBridge.beatMs = 1000;
NyrexBridge.refreshBeats = 2;

NyrexBridge.cc = {
    crossfaderHigh: 1,
    heartbeat: 3,
    bpmHigh: 20,
    bpmMiddle: 21,
    bpmLow: 22,
    phaseHigh: 23,
    phaseLow: 24,
    flags: 25,
    volume: 26,
    orientation: 27,
    crossfaderLow: 33
};

NyrexBridge.connections = [];
NyrexBridge.timers = [];
NyrexBridge.sent = {};
NyrexBridge.decks = 2;
NyrexBridge.beats = 0;

NyrexBridge.send = function (channel, controller, value) {
    midi.sendShortMsg(0xB0 | channel, controller, value & 0x7F);
};

NyrexBridge.sendOnChange = function (key, values, channel, controllers) {
    var text = values.join(",");
    if (NyrexBridge.sent[key] === text) {
        return;
    }
    NyrexBridge.sent[key] = text;
    for (var i = 0; i < values.length; i++) {
        NyrexBridge.send(channel, controllers[i], values[i]);
    }
};

NyrexBridge.group = function (deck) {
    return "[Channel" + (deck + 1) + "]";
};

NyrexBridge.countDecks = function () {
    var count = engine.getValue("[App]", "num_decks");
    if (!count) {
        count = engine.getValue("[Master]", "num_decks");
    }
    if (!count || count < 1) {
        count = 2;
    }
    return Math.min(Math.floor(count), NyrexBridge.maxDecks);
};

NyrexBridge.sendBpm = function (deck) {
    var bpm = engine.getValue(NyrexBridge.group(deck), "bpm");
    var raw = Math.round(bpm * 1000);
    if (!(raw > 0)) {
        raw = 0;
    }
    if (raw > 2097151) {
        raw = 2097151;
    }
    NyrexBridge.sendOnChange("bpm" + deck, [(raw >> 14) & 0x7F, (raw >> 7) & 0x7F, raw & 0x7F], deck,
        [NyrexBridge.cc.bpmHigh, NyrexBridge.cc.bpmMiddle, NyrexBridge.cc.bpmLow]);
};

NyrexBridge.sendFlags = function (deck) {
    var g = NyrexBridge.group(deck);
    var flags = 0;
    if (engine.getValue(g, "play")) {
        flags |= 1;
    }
    if (engine.getValue(g, "track_loaded")) {
        flags |= 2;
    }
    if (engine.getValue(g, "sync_leader")) {
        flags |= 4;
    }
    if (engine.getValue(g, "cue_indicator")) {
        flags |= 8;
    }
    NyrexBridge.sendOnChange("flags" + deck, [flags], deck, [NyrexBridge.cc.flags]);
};

NyrexBridge.sendVolume = function (deck) {
    var raw = Math.round(engine.getValue(NyrexBridge.group(deck), "volume") * 127);
    raw = Math.max(0, Math.min(127, raw));
    NyrexBridge.sendOnChange("volume" + deck, [raw], deck, [NyrexBridge.cc.volume]);
};

NyrexBridge.sendOrientation = function (deck) {
    var value = engine.getValue(NyrexBridge.group(deck), "orientation");
    var raw = value === 0 ? 0 : (value === 2 ? 127 : 64);
    NyrexBridge.sendOnChange("orientation" + deck, [raw], deck, [NyrexBridge.cc.orientation]);
};

NyrexBridge.sendCrossfader = function () {
    var x = engine.getValue("[Master]", "crossfader");
    var raw = Math.round((x + 1) / 2 * 16383);
    raw = Math.max(0, Math.min(16383, raw));
    NyrexBridge.sendOnChange("crossfader", [(raw >> 7) & 0x7F, raw & 0x7F], NyrexBridge.globalChannel,
        [NyrexBridge.cc.crossfaderHigh, NyrexBridge.cc.crossfaderLow]);
};

NyrexBridge.sendPhase = function (deck) {
    var g = NyrexBridge.group(deck);
    if (!engine.getValue(g, "play") || !engine.getValue(g, "track_loaded")) {
        return;
    }
    var raw = Math.floor(engine.getValue(g, "beat_distance") * 16384);
    raw = Math.max(0, Math.min(16383, raw));
    NyrexBridge.send(deck, NyrexBridge.cc.phaseHigh, (raw >> 7) & 0x7F);
    NyrexBridge.send(deck, NyrexBridge.cc.phaseLow, raw & 0x7F);
};

NyrexBridge.sendDeck = function (deck) {
    NyrexBridge.sendBpm(deck);
    NyrexBridge.sendFlags(deck);
    NyrexBridge.sendVolume(deck);
    NyrexBridge.sendOrientation(deck);
};

NyrexBridge.sendAll = function () {
    for (var deck = 0; deck < NyrexBridge.decks; deck++) {
        NyrexBridge.sendDeck(deck);
    }
    NyrexBridge.sendCrossfader();
};

NyrexBridge.connect = function (group, key, callback) {
    var connection = engine.makeConnection(group, key, callback);
    if (connection) {
        NyrexBridge.connections.push(connection);
    }
};

NyrexBridge.connectDeck = function (deck) {
    var g = NyrexBridge.group(deck);
    var onFlags = function () { NyrexBridge.sendFlags(deck); };
    NyrexBridge.connect(g, "bpm", function () { NyrexBridge.sendBpm(deck); });
    NyrexBridge.connect(g, "play", onFlags);
    NyrexBridge.connect(g, "track_loaded", function () { NyrexBridge.sendFlags(deck); NyrexBridge.sendBpm(deck); });
    NyrexBridge.connect(g, "sync_leader", onFlags);
    NyrexBridge.connect(g, "cue_indicator", onFlags);
    NyrexBridge.connect(g, "volume", function () { NyrexBridge.sendVolume(deck); });
    NyrexBridge.connect(g, "orientation", function () { NyrexBridge.sendOrientation(deck); });
};

NyrexBridge.heartbeat = function () {
    NyrexBridge.send(NyrexBridge.globalChannel, NyrexBridge.cc.heartbeat, 64 + NyrexBridge.protocol);
    NyrexBridge.beats++;
    if (NyrexBridge.beats % NyrexBridge.refreshBeats === 0) {
        NyrexBridge.sent = {};
        NyrexBridge.sendAll();
    }
};

NyrexBridge.init = function () {
    NyrexBridge.decks = NyrexBridge.countDecks();
    NyrexBridge.sent = {};
    NyrexBridge.beats = 0;
    NyrexBridge.send(NyrexBridge.globalChannel, NyrexBridge.cc.heartbeat, 64 + NyrexBridge.protocol);
    NyrexBridge.sendAll();
    for (var deck = 0; deck < NyrexBridge.decks; deck++) {
        NyrexBridge.connectDeck(deck);
    }
    NyrexBridge.connect("[Master]", "crossfader", NyrexBridge.sendCrossfader);
    NyrexBridge.timers.push(engine.beginTimer(NyrexBridge.phaseMs, function () {
        for (var deck = 0; deck < NyrexBridge.decks; deck++) {
            NyrexBridge.sendPhase(deck);
        }
    }));
    NyrexBridge.timers.push(engine.beginTimer(NyrexBridge.beatMs, NyrexBridge.heartbeat));
};

NyrexBridge.shutdown = function () {
    for (var i = 0; i < NyrexBridge.timers.length; i++) {
        engine.stopTimer(NyrexBridge.timers[i]);
    }
    for (var j = 0; j < NyrexBridge.connections.length; j++) {
        NyrexBridge.connections[j].disconnect();
    }
    NyrexBridge.timers = [];
    NyrexBridge.connections = [];
};
