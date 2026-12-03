var NyrexBridge = {
    init: function () {
        var g = "[Channel1]";
        var keys = ["bpm", "beat_distance", "play", "track_loaded", "sync_leader", "cue_indicator", "volume", "orientation"];
        for (var i = 0; i < keys.length; i++) {
            engine.getValue(g, keys[i]);
            engine.makeConnection(g, keys[i], function () {});
        }
        engine.getValue("[Master]", "crossfader");
        engine.getValue("[App]", "num_decks");
        midi.sendShortMsg(0xB0, 20, 100);
    },
    shutdown: function () {}
};
