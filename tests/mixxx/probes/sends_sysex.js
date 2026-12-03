var NyrexBridge = {
    init: function () {
        midi.sendSysexMsg([0xF0, 0x7D, 0xF7], 3);
    },
    shutdown: function () {}
};
