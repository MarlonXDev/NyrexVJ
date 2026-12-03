var NyrexBridge = {
    init: function () {
        midi.sendShortMsg(0xB0, 20, 200);
    },
    shutdown: function () {}
};
