#include "check.hpp"
#include "control/mdns.hpp"

#include <string>
#include <vector>

namespace {

std::vector<unsigned char> query(const std::string& name, std::uint16_t type) {
    std::vector<unsigned char> out = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0};
    size_t start = 0;
    while (start < name.size()) {
        size_t dot = name.find('.', start);
        if (dot == std::string::npos) {
            dot = name.size();
        }
        out.push_back(static_cast<unsigned char>(dot - start));
        out.insert(out.end(), name.begin() + static_cast<std::ptrdiff_t>(start), name.begin() + static_cast<std::ptrdiff_t>(dot));
        start = dot + 1;
    }
    out.push_back(0);
    out.push_back(static_cast<unsigned char>(type >> 8));
    out.push_back(static_cast<unsigned char>(type & 0xFF));
    out.push_back(0);
    out.push_back(1);
    return out;
}

}

int main() {
    using namespace nvj::mdns;
    CHECK(safeLabel("My PC_2!") == "My-PC-2");
    CHECK(safeLabel("") == "NyrexVJ");
    Service service;
    service.instance = "NyrexVJ on Stage";
    service.host = "nyrexvj-stage";
    service.port = 9010;
    service.address = 0xC0A80114u;
    service.txt = {"app=NyrexVJ"};
    CHECK(serviceName(service) == "_osc._udp.local");
    CHECK(hostName(service) == "nyrexvj-stage.local");

    std::vector<Question> questions;
    const std::vector<unsigned char> ptr = query("_osc._udp.local", kTypePtr);
    CHECK(parseQuestions(ptr.data(), ptr.size(), questions));
    CHECK(questions.size() == 1 && questions[0].name == "_osc._udp.local" && questions[0].type == kTypePtr);
    CHECK(wantsService(questions, service));
    const std::vector<unsigned char> upper = query("_OSC._UDP.local", kTypePtr);
    CHECK(parseQuestions(upper.data(), upper.size(), questions) && wantsService(questions, service));
    const std::vector<unsigned char> other = query("_http._tcp.local", kTypePtr);
    CHECK(parseQuestions(other.data(), other.size(), questions) && !wantsService(questions, service));
    const std::vector<unsigned char> host = query("nyrexvj-stage.local", kTypeA);
    CHECK(parseQuestions(host.data(), host.size(), questions) && wantsService(questions, service));
    std::vector<unsigned char> reply = ptr;
    reply[2] = 0x84;
    CHECK(!parseQuestions(reply.data(), reply.size(), questions));
    const unsigned char broken[] = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0xC0, 0xFF};
    CHECK(!parseQuestions(broken, sizeof(broken), questions));
    const unsigned char loop[] = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0xC0, 12, 0, 12, 0, 1};
    CHECK(!parseQuestions(loop, sizeof(loop), questions));

    const std::vector<unsigned char> packet = buildAnnouncement(service, 120);
    std::vector<std::string> names;
    std::uint16_t port = 0;
    CHECK(parseAnswerNames(packet.data(), packet.size(), names, port));
    CHECK(names.size() == 4);
    CHECK(names[0] == "_osc._udp.local");
    CHECK(names[1] == "NyrexVJ on Stage._osc._udp.local");
    CHECK(names[3] == "nyrexvj-stage.local");
    CHECK(port == 9010);
    CHECK((packet[2] & 0x84) == 0x84);
    return testing::finish();
}
