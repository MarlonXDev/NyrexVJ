#include "check.hpp"
#include "core/stage.hpp"
#include "core/stage_json.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace {

unsigned be16(const std::vector<std::uint8_t>& p, size_t at) {
    return (static_cast<unsigned>(p[at]) << 8) | p[at + 1];
}

}

int main() {
    std::uint8_t data[nvj::kDmxChannels];
    for (int i = 0; i < nvj::kDmxChannels; ++i) {
        data[i] = static_cast<std::uint8_t>(i & 0xff);
    }
    const std::uint8_t cid[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    const std::vector<std::uint8_t> packet = nvj::sacnDataPacket(7, 42, 150, cid, "NyrexVJ", data, nvj::kDmxChannels);
    CHECK(packet.size() == 638);
    CHECK(be16(packet, 0) == 0x0010);
    CHECK(std::memcmp(packet.data() + 4, "ASC-E1.17\0\0\0", 12) == 0);
    CHECK(be16(packet, 16) == (0x7000u | 622u));
    CHECK(packet[21] == 0x04);
    CHECK(std::memcmp(packet.data() + 22, cid, 16) == 0);
    CHECK(be16(packet, 38) == (0x7000u | 600u));
    CHECK(packet[43] == 0x02);
    CHECK(std::string(reinterpret_cast<const char*>(packet.data() + 44)) == "NyrexVJ");
    CHECK(packet[108] == 150);
    CHECK(packet[111] == 42);
    CHECK(be16(packet, 113) == 7);
    CHECK(be16(packet, 115) == (0x7000u | 523u));
    CHECK(packet[117] == 0x02 && packet[118] == 0xa1);
    CHECK(be16(packet, 121) == 1);
    CHECK(be16(packet, 123) == 513);
    CHECK(packet[125] == 0);
    CHECK(packet[126] == 0 && packet[127] == 1 && packet[637] == 255);

    const std::vector<std::uint8_t> small = nvj::sacnDataPacket(70000, 1, 999, nullptr, std::string(100, 'x'), data, 10);
    CHECK(small.size() == 136);
    CHECK(be16(small, 113) == 63999);
    CHECK(small[108] == 200);
    CHECK(small[107] == 0);
    CHECK(be16(small, 123) == 11);

    CHECK(nvj::sacnMulticastHost(1) == "239.255.0.1");
    CHECK(nvj::sacnMulticastHost(300) == "239.255.1.44");
    nvj::DmxConfig config;
    config.sacnFirstUniverse = 5;
    CHECK(nvj::sacnUniverse(config, 2) == 7);

    const std::vector<std::uint8_t> sync = nvj::artSyncPacket();
    CHECK(sync.size() == 14);
    CHECK(std::memcmp(sync.data(), "Art-Net\0", 8) == 0);
    CHECK(sync[8] == 0x00 && sync[9] == 0x52 && sync[11] == 14);

    nvj::DmxConfig saved;
    saved.artSync = true;
    saved.sacnEnabled = true;
    saved.sacnMulticast = false;
    saved.sacnHost = "10.0.0.5";
    saved.sacnFirstUniverse = 9;
    saved.sacnPriority = 120;
    saved.sacnBind = "192.168.2.10";
    saved.artnetBind = "10.0.0.2";
    nvj::DmxConfig loaded;
    nvj::dmxFromJson(nvj::dmxToJson(saved), loaded);
    CHECK(loaded.artSync && loaded.sacnEnabled && !loaded.sacnMulticast);
    CHECK(loaded.sacnHost == "10.0.0.5" && loaded.sacnFirstUniverse == 9 && loaded.sacnPriority == 120);
    CHECK(loaded.sacnBind == "192.168.2.10" && loaded.artnetBind == "10.0.0.2");
    nvj::DmxConfig plain;
    CHECK(!nvj::dmxToJson(plain).contains("sacnEnabled"));
    CHECK(!nvj::dmxToJson(plain).contains("sacnBind"));
    nvj::DmxConfig odd;
    odd.sacnPriority = 500;
    odd.sacnFirstUniverse = -3;
    odd.sacnHost.clear();
    nvj::normalizeDmx(odd);
    CHECK(odd.sacnPriority == 200 && odd.sacnFirstUniverse == 1 && odd.sacnHost == "127.0.0.1");
    return testing::finish();
}
