var NyrexBridge = {
    init: function () {
        engine.makeConnection("[Channel1]", "artist", function () {});
    },
    shutdown: function () {}
};
