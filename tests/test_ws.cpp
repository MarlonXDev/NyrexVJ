#include "check.hpp"

#include "control/api_hub.hpp"
#include "control/api_router.hpp"
#include "control/api_security.hpp"
#include "control/api_server.hpp"
#include "control/api_ws.hpp"
#include "control/control_targets.hpp"
#include "control/ws_client.hpp"
#include "core/http_message.hpp"
#include "core/ws_codec.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

using json = nlohmann::json;
using namespace nvj;
using namespace nvj::api;

namespace {

std::string hex(const std::string& raw) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (const char c : raw) {
        out += digits[(static_cast<unsigned char>(c) >> 4) & 15];
        out += digits[static_cast<unsigned char>(c) & 15];
    }
    return out;
}

const unsigned char kMask[4] = {0x37, 0xfa, 0x21, 0x3d};

void testSha1AndBase64() {
    CHECK(hex(ws::sha1("")) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK(hex(ws::sha1("abc")) == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(hex(ws::sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) == "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    const struct {
        size_t length;
        const char* digest;
    } known[] = {
        {1, "86f7e437faa5a7fce15d1ddcb9eaeaea377667b8"},
        {3, "7e240de74fb1ed08fa08d38063f6a6a91462a815"},
        {55, "c1c8bbdc22796e28c0e15163d20899b65621d65a"},
        {56, "c2db330f6083854c99d4b5bfb6e8f29f201be699"},
        {57, "f08f24908d682555111be7ff6f004e78283d989a"},
        {63, "03f09f5b158a7a8cdad920bddc29b81c18a551f5"},
        {64, "0098ba824b5c16427bd7a1122a5a442a25ec644d"},
        {65, "11655326c708d70319be2610e8a57d9a5b959d3b"},
        {119, "ee971065aaa017e0632a8ca6c77bb3bf8b1dfc56"},
        {120, "f34c1488385346a55709ba056ddd08280dd4c6d6"},
        {127, "89d95fa32ed44a7c610b7ee38517ddf57e0bb975"},
        {128, "ad5b3fdbcb526778c2839d2f151ea753995e26a0"},
        {200, "e61cfffe0d9195a525fc6cf06ca2d77119c24a40"},
        {1000000, "34aa973cd4c4daa4f61eeb2bdbad27316534016f"},
    };
    for (const auto& entry : known) {
        CHECK(hex(ws::sha1(std::string(entry.length, 'a'))) == entry.digest);
    }
    CHECK(ws::acceptKey("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    const struct {
        const char* plain;
        const char* coded;
    } vectors[] = {{"", ""}, {"f", "Zg=="}, {"fo", "Zm8="}, {"foo", "Zm9v"}, {"foob", "Zm9vYg=="}, {"fooba", "Zm9vYmE="}, {"foobar", "Zm9vYmFy"}};
    for (const auto& entry : vectors) {
        CHECK(ws::base64Encode(entry.plain) == entry.coded);
        std::string decoded;
        CHECK(ws::base64Decode(entry.coded, decoded) && decoded == entry.plain);
    }
    std::string sink;
    CHECK(!ws::base64Decode("Zg=", sink));
    CHECK(!ws::base64Decode("Z===", sink));
    CHECK(!ws::base64Decode("Zm9v!A==", sink));
    CHECK(!ws::base64Decode("Zg==Zg==", sink));
    CHECK(!ws::base64Decode("Zm9=Zm9v", sink));
    CHECK(!ws::base64Decode("Zm 9", sink));
    std::mt19937 random(11);
    for (int i = 0; i < 300; ++i) {
        std::string raw(random() % 70, '\0');
        for (char& c : raw) {
            c = static_cast<char>(random() & 255);
        }
        std::string back;
        CHECK(ws::base64Decode(ws::base64Encode(raw), back) && back == raw);
    }
    CHECK(ws::validClientKey("dGhlIHNhbXBsZSBub25jZQ=="));
    CHECK(!ws::validClientKey("dGhlIHNhbXBsZSBub25jZQ="));
    CHECK(!ws::validClientKey("dGhlIHNhbXBsZSBub25jZQ==="));
    CHECK(!ws::validClientKey("AAAAAAAAAAAAAAAAAAAAAAAA"));
    CHECK(!ws::validClientKey(std::string(24, '!')));
    CHECK(!ws::validClientKey(""));
}

void testUtf8() {
    auto valid = [](const std::string& text) { return ws::validUtf8(text.data(), text.size()); };
    CHECK(valid(""));
    CHECK(valid("plain ascii"));
    CHECK(valid("Caf\xc3\xa9 \xe6\x97\xa5\xe6\x9c\xac \xf0\x9f\x98\x80"));
    CHECK(valid("\xed\x9f\xbf"));
    CHECK(valid("\xf4\x8f\xbf\xbf"));
    CHECK(!valid("\xc3"));
    CHECK(!valid("\xe6\x97"));
    CHECK(!valid("\xf0\x9f\x98"));
    CHECK(!valid("\x80"));
    CHECK(!valid("\xc0\xaf"));
    CHECK(!valid("\xc1\xbf"));
    CHECK(!valid("\xe0\x80\xaf"));
    CHECK(!valid("\xf0\x80\x80\xaf"));
    CHECK(!valid("\xed\xa0\x80"));
    CHECK(!valid("\xed\xbf\xbf"));
    CHECK(!valid("\xf4\x90\x80\x80"));
    CHECK(!valid("\xf8\x88\x80\x80\x80"));
    CHECK(!valid("a\xff" "b"));
    CHECK(!valid("\xc3\x28"));
    CHECK(!valid("\xe2\x28\xa1"));
}

bool feedAll(ws::FrameParser& parser, const std::string& bytes) {
    return parser.feed(bytes.data(), bytes.size());
}

void testFrameParserBasics() {
    {
        ws::FrameParser parser;
        CHECK(feedAll(parser, ws::maskFrame(ws::Opcode::Text, "hello", kMask)));
        ws::Message message;
        CHECK(parser.next(message));
        CHECK(message.opcode == ws::Opcode::Text && message.payload == "hello");
        CHECK(!parser.next(message));
    }
    {
        ws::FrameParser parser;
        const std::string two = ws::maskFrame(ws::Opcode::Text, "one", kMask) + ws::maskFrame(ws::Opcode::Text, "two", kMask) + ws::maskFrame(ws::Opcode::Ping, "p", kMask);
        CHECK(feedAll(parser, two));
        CHECK(parser.pending() == 3);
        ws::Message message;
        CHECK(parser.next(message) && message.payload == "one");
        CHECK(parser.next(message) && message.payload == "two");
        CHECK(parser.next(message) && message.opcode == ws::Opcode::Ping && message.payload == "p");
    }
    for (const size_t length : {size_t(0), size_t(1), size_t(125), size_t(126), size_t(127), size_t(65535), size_t(65536), size_t(70000)}) {
        ws::FrameParser parser(1u << 20);
        const std::string payload(length, 'x');
        CHECK(feedAll(parser, ws::maskFrame(ws::Opcode::Text, payload, kMask)));
        ws::Message message;
        CHECK(parser.next(message) && message.payload == payload);
    }
    {
        ws::FrameParser parser;
        std::string fragments;
        {
            std::string first = ws::maskFrame(ws::Opcode::Text, "Hel", kMask);
            first[0] = static_cast<char>(first[0] & 0x7f);
            std::string middle = ws::maskFrame(ws::Opcode::Continuation, "lo, ", kMask);
            middle[0] = static_cast<char>(middle[0] & 0x7f);
            fragments = first + ws::maskFrame(ws::Opcode::Ping, "mid", kMask) + middle + ws::maskFrame(ws::Opcode::Continuation, "world", kMask);
        }
        CHECK(feedAll(parser, fragments));
        ws::Message message;
        CHECK(parser.next(message) && message.opcode == ws::Opcode::Ping && message.payload == "mid");
        CHECK(parser.next(message) && message.opcode == ws::Opcode::Text && message.payload == "Hello, world");
    }
    {
        ws::FrameParser parser(64, false);
        CHECK(feedAll(parser, ws::encodeFrame(ws::Opcode::Text, "unmasked from a server")));
        ws::Message message;
        CHECK(parser.next(message) && message.payload == "unmasked from a server");
    }
    {
        ws::FrameParser parser;
        CHECK(feedAll(parser, ws::maskFrame(ws::Opcode::Binary, std::string("\x00\xff\x10", 3), kMask)));
        ws::Message message;
        CHECK(parser.next(message) && message.opcode == ws::Opcode::Binary && message.payload.size() == 3);
    }
    {
        ws::FrameParser parser;
        std::string close = ws::encodeClose(1000, "bye");
        close[1] = static_cast<char>(close[1] | 0x80);
        close.insert(2, std::string(reinterpret_cast<const char*>(kMask), 4));
        for (size_t i = 6; i < close.size(); ++i) {
            close[i] = static_cast<char>(static_cast<unsigned char>(close[i]) ^ kMask[(i - 6) & 3]);
        }
        CHECK(feedAll(parser, close));
        ws::Message message;
        CHECK(parser.next(message) && message.opcode == ws::Opcode::Close);
        std::uint16_t code = 0;
        std::string reason;
        CHECK(ws::decodeClose(message.payload, code, reason) && code == 1000 && reason == "bye");
    }
}

std::uint16_t failureOf(const std::string& bytes, size_t limit = 1024, bool requireMask = true) {
    ws::FrameParser parser(limit, requireMask);
    const bool ok = parser.feed(bytes.data(), bytes.size());
    return ok ? 0 : parser.closeCode();
}

void testFrameParserErrors() {
    CHECK(failureOf(std::string("\x81\x05hello", 7)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\xc1\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\xa1\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x91\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x83\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x8b\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x09\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x89\xfe\x00\x7e", 4)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x89\xff", 2)) == ws::kCloseProtocol);
    CHECK(failureOf(std::string("\x89\xfd", 2)) == 0);
    CHECK(failureOf(std::string("\x80\x80\0\0\0\0", 6)) == ws::kCloseProtocol);
    CHECK(failureOf(ws::maskFrame(ws::Opcode::Text, std::string(2000, 'a'), kMask), 1024) == ws::kCloseTooBig);
    {
        std::string header = ws::maskFrame(ws::Opcode::Text, "", kMask).substr(0, 2);
        header[1] = static_cast<char>(0xfe);
        header += std::string("\x00\x40", 2);
        CHECK(failureOf(header + std::string(4, '\0') + std::string(64, 'a')) == ws::kCloseProtocol);
    }
    {
        std::string header(1, static_cast<char>(0x81));
        header += static_cast<char>(0xff);
        header += std::string("\x00\x00\x00\x00\x00\x00\x00\x64", 8);
        CHECK(failureOf(header) == ws::kCloseProtocol);
        std::string medium(1, static_cast<char>(0x81));
        medium += static_cast<char>(0xff);
        medium += std::string("\x00\x00\x00\x00\x00\x01\x00\x00", 8);
        CHECK(failureOf(medium) == ws::kCloseTooBig);
        std::string huge(1, static_cast<char>(0x81));
        huge += static_cast<char>(0xff);
        huge += std::string("\x00\x00\x00\x01\x00\x00\x00\x00", 8);
        CHECK(failureOf(huge) == ws::kCloseTooBig);
        std::string negative(1, static_cast<char>(0x81));
        negative += static_cast<char>(0xff);
        negative += std::string("\x80\x00\x00\x00\x00\x00\x00\x00", 8);
        CHECK(failureOf(negative) == ws::kCloseProtocol);
    }
    CHECK(failureOf(ws::maskFrame(ws::Opcode::Text, std::string("\xff\xfe", 2), kMask)) == ws::kCloseInvalidData);
    CHECK(failureOf(ws::maskFrame(ws::Opcode::Binary, std::string("\xff\xfe", 2), kMask)) == 0);
    {
        std::string bad = ws::maskFrame(ws::Opcode::Close, std::string("\x03\xee", 2), kMask);
        CHECK(failureOf(bad) == ws::kCloseProtocol);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Close, "x", kMask)) == ws::kCloseProtocol);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Close, std::string("\x03\xe8\xff", 3), kMask)) == ws::kCloseProtocol);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Close, std::string("\x03\xed", 2), kMask)) == ws::kCloseProtocol);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Close, "", kMask)) == 0);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Close, std::string("\x03\xe9", 2), kMask)) == 0);
    }
    {
        std::string first = ws::maskFrame(ws::Opcode::Text, "a", kMask);
        first[0] = static_cast<char>(first[0] & 0x7f);
        CHECK(failureOf(first + ws::maskFrame(ws::Opcode::Text, "b", kMask)) == ws::kCloseProtocol);
        CHECK(failureOf(ws::maskFrame(ws::Opcode::Continuation, "b", kMask)) == ws::kCloseProtocol);
        std::string second = ws::maskFrame(ws::Opcode::Continuation, "b", kMask);
        second[0] = static_cast<char>(second[0] & 0x7f);
        std::string longMessage = first + second + second + second;
        CHECK(failureOf(longMessage, 3) == ws::kCloseTooBig);
    }
    {
        ws::FrameParser parser;
        CHECK(!feedAll(parser, std::string("\x81\x05hello", 7)));
        CHECK(parser.failed());
        CHECK(!feedAll(parser, ws::maskFrame(ws::Opcode::Text, "fine", kMask)));
        ws::Message message;
        CHECK(!parser.next(message));
        CHECK(parser.buffered() == 0);
    }
}

void testFrameParserSplits() {
    std::mt19937 random(5);
    std::string stream;
    std::vector<std::string> expected;
    for (int i = 0; i < 40; ++i) {
        std::string payload(random() % 300, 'a');
        for (char& c : payload) {
            c = static_cast<char>('a' + random() % 26);
        }
        expected.push_back(payload);
        stream += ws::maskFrame(ws::Opcode::Text, payload, kMask);
    }
    for (const size_t chunk : {size_t(1), size_t(2), size_t(3), size_t(7), size_t(100)}) {
        ws::FrameParser parser(4096);
        size_t at = 0;
        std::vector<std::string> got;
        bool ok = true;
        while (at < stream.size()) {
            const size_t take = std::min(chunk, stream.size() - at);
            ok = ok && parser.feed(stream.data() + at, take);
            at += take;
            ws::Message message;
            while (parser.next(message)) {
                got.push_back(message.payload);
            }
        }
        CHECK(ok);
        CHECK(got == expected);
    }
    for (int i = 0; i < 200; ++i) {
        std::string payload(random() % 400, '\0');
        for (char& c : payload) {
            c = static_cast<char>('A' + random() % 26);
        }
        unsigned char mask[4];
        for (unsigned char& value : mask) {
            value = static_cast<unsigned char>(random() & 255);
        }
        ws::FrameParser parser(4096);
        CHECK(feedAll(parser, ws::maskFrame(ws::Opcode::Text, payload, mask)));
        ws::Message message;
        CHECK(parser.next(message) && message.payload == payload);
    }
}

void testFrameParserFuzz() {
    std::mt19937 random(99);
    size_t failedRuns = 0;
    for (int run = 0; run < 3000; ++run) {
        ws::FrameParser parser(2048);
        const size_t size = random() % 400;
        std::string bytes(size, '\0');
        for (char& c : bytes) {
            c = static_cast<char>(random() & 255);
        }
        if ((run & 3) == 0 && size > 2) {
            bytes[0] = static_cast<char>(0x81);
            bytes[1] = static_cast<char>(0x80 | (random() % 100));
        }
        size_t at = 0;
        while (at < bytes.size() && !parser.failed()) {
            const size_t take = std::min<size_t>(1 + random() % 40, bytes.size() - at);
            parser.feed(bytes.data() + at, take);
            at += take;
            CHECK(parser.buffered() <= 2048 + 16);
        }
        if (parser.failed()) {
            ++failedRuns;
            CHECK(parser.closeCode() >= 1000 && parser.closeCode() <= 1011);
        }
        ws::Message message;
        while (parser.next(message)) {
            if (message.opcode == ws::Opcode::Text) {
                CHECK(ws::validUtf8(message.payload.data(), message.payload.size()));
            }
        }
    }
    CHECK(failedRuns > 100);
}

void testEncode() {
    CHECK(ws::encodeFrame(ws::Opcode::Text, "ab") == std::string("\x81\x02" "ab", 4));
    CHECK(ws::encodeFrame(ws::Opcode::Ping, "") == std::string("\x89\x00", 2));
    const std::string medium = ws::encodeFrame(ws::Opcode::Text, std::string(300, 'x'));
    CHECK(static_cast<unsigned char>(medium[1]) == 126 && static_cast<unsigned char>(medium[2]) == 1 && static_cast<unsigned char>(medium[3]) == 44);
    const std::string large = ws::encodeFrame(ws::Opcode::Binary, std::string(70000, 'x'));
    CHECK(static_cast<unsigned char>(large[1]) == 127 && large.size() == 70000 + 10);
    const std::string close = ws::encodeClose(1001, std::string(300, 'r'));
    CHECK(close.size() == 2 + 125);
    std::uint16_t code = 0;
    std::string reason;
    CHECK(ws::decodeClose(close.substr(2), code, reason) && code == 1001 && reason.size() == 123);
    CHECK(ws::validCloseCode(1000) && ws::validCloseCode(1003) && ws::validCloseCode(1007) && ws::validCloseCode(1013) && ws::validCloseCode(3000) && ws::validCloseCode(4999));
    CHECK(!ws::validCloseCode(999) && !ws::validCloseCode(1004) && !ws::validCloseCode(1005) && !ws::validCloseCode(1006) && !ws::validCloseCode(1015) && !ws::validCloseCode(2999) && !ws::validCloseCode(5000));
}

std::shared_ptr<const Snapshot> makeSnap(std::uint64_t revision, float level = 0.75f, int pattern = 11, float fps = 59.5f) {
    auto snapshot = std::make_shared<Snapshot>();
    snapshot->revision = revision;
    snapshot->appVersion = "0.97.0";
    snapshot->composition = "Test";
    snapshot->bpm = 120.0f;
    snapshot->activeDeck = 1;
    snapshot->masterLevel = level;
    snapshot->fps = fps;
    snapshot->width = 1920;
    snapshot->height = 1080;
    for (int i = 0; i < kDecks; ++i) {
        snapshot->deckNames[static_cast<size_t>(i)] = "Deck " + std::to_string(i + 1);
        snapshot->deckUsed[static_cast<size_t>(i)] = i < 3;
    }
    for (int layer = 0; layer < kLayers; ++layer) {
        LayerInfo& info = snapshot->layers[static_cast<size_t>(layer)];
        info.cells.fill(-1);
        info.cells[0] = 0;
        info.cells[1] = 1;
        info.activeColumn = layer == 0 ? 1 : -1;
        info.opacity = 0.5f;
        info.fx.resize(4);
        info.fx[0].effect = 1;
        info.fx[0].params = {0.1f, 0.2f, 0.3f, 0.4f};
    }
    snapshot->controlValues.resize(controlTargets().size());
    for (size_t i = 0; i < snapshot->controlValues.size(); ++i) {
        snapshot->controlValues[i] = static_cast<float>(i % static_cast<size_t>(pattern)) / 10.0f;
    }
    const int master = controlTargetIndex("master/level");
    if (master >= 0) {
        snapshot->controlValues[static_cast<size_t>(master)] = level;
    }
    OutputInfo output;
    output.name = "Main";
    output.enabled = true;
    output.open = true;
    snapshot->outputs.push_back(output);
    auto library = std::make_shared<Library>();
    library->clips = {{"Plasma", "shader"}, {"Tunnel", "scene"}};
    library->effects = {{"Blur", {"Radius", "", "", ""}, false}, {"Mirror", {"Axis", "Mix", "", ""}, true}};
    snapshot->library = library;
    return snapshot;
}

Result okResult(float value) {
    Result result;
    result.ok = true;
    result.status = 200;
    result.value = value;
    return result;
}

struct Rig {
    Hub hub;
    WsConfig config;
    std::unique_ptr<WsSession> session;
    ws::FrameParser reader{1u << 22, false};
    double now = 1000.0;
    std::string token = std::string(64, 'a');

    explicit Rig(bool authenticated = true, bool write = true, const WsLimits& limits = WsLimits(), bool publish = true) {
        config.token = token;
        config.appVersion = "0.97.0";
        config.allowWrite = write;
        config.limits = limits;
        if (publish) {
            hub.publish(makeSnap(1));
        }
        session = std::make_unique<WsSession>(hub, config, authenticated, now);
    }

    void sendFrame(ws::Opcode opcode, const std::string& payload) {
        const std::string frame = ws::maskFrame(opcode, payload, kMask);
        session->receive(frame.data(), frame.size(), now);
    }

    void send(const std::string& text) { sendFrame(ws::Opcode::Text, text); }
    void sendJson(const json& message) { send(message.dump()); }
    void raw(const std::string& bytes) { session->receive(bytes.data(), bytes.size(), now); }

    void tick(double dt) {
        now += dt;
        session->update(now);
    }

    std::vector<ws::Message> frames() {
        if (session->outputSize() > 0) {
            const std::string chunk(session->output(), session->outputSize());
            session->consume(chunk.size());
            reader.feed(chunk.data(), chunk.size());
        }
        std::vector<ws::Message> out;
        ws::Message message;
        while (reader.next(message)) {
            out.push_back(message);
        }
        return out;
    }

    std::vector<json> texts() {
        std::vector<json> out;
        for (const ws::Message& message : frames()) {
            if (message.opcode == ws::Opcode::Text) {
                out.push_back(json::parse(message.payload));
            }
        }
        return out;
    }

    void drain() {
        hub.drain(64, [](const Command& command) { return okResult(command.value); });
    }
};

const json* findType(const std::vector<json>& messages, const std::string& type, size_t skip = 0) {
    for (const json& message : messages) {
        if (message.value("type", "") == type && skip-- == 0) {
            return &message;
        }
    }
    return nullptr;
}

size_t countType(const std::vector<json>& messages, const std::string& type) {
    return static_cast<size_t>(std::count_if(messages.begin(), messages.end(), [&](const json& message) { return message.value("type", "") == type; }));
}

void testSessionHello() {
    Rig rig(true, false);
    std::vector<json> messages = rig.texts();
    CHECK(messages.size() == 1);
    CHECK(messages[0]["type"] == "hello" && messages[0]["version"] == 1 && messages[0]["apiVersion"] == 1);
    CHECK(messages[0]["rights"] == json::array({"read"}));
    CHECK(messages[0]["revision"] == 1);
    CHECK(messages[0]["app"] == "0.97.0");
    CHECK(messages[0]["limits"]["maxMessageBytes"] == 8192);
    CHECK(messages[0]["topics"].size() == 5);
    CHECK(rig.session->takeAuthEvent() == WsAuthEvent::Succeeded);
    CHECK(rig.session->takeAuthEvent() == WsAuthEvent::None);
    Rig writer(true, true);
    CHECK(writer.texts()[0]["rights"] == json::array({"read", "write"}));
}

void testSessionAuth() {
    {
        Rig rig(false);
        CHECK(rig.session->outputSize() == 0 && !rig.session->authenticated());
        rig.sendJson({{"type", "auth"}, {"token", rig.token}, {"id", "a1"}});
        const std::vector<json> messages = rig.texts();
        CHECK(messages.size() == 2 && messages[0]["type"] == "hello" && messages[1]["type"] == "ack" && messages[1]["id"] == "a1");
        CHECK(rig.session->authenticated() && !rig.session->closing());
        CHECK(rig.session->takeAuthEvent() == WsAuthEvent::Succeeded);
        rig.sendJson({{"type", "auth"}, {"token", rig.token}});
        CHECK(findType(rig.texts(), "ack") != nullptr);
    }
    {
        Rig rig(false);
        rig.sendJson({{"type", "auth"}, {"token", std::string(64, 'b')}});
        const std::vector<ws::Message> frames = rig.frames();
        CHECK(frames.size() == 2 && frames[0].opcode == ws::Opcode::Text && frames[1].opcode == ws::Opcode::Close);
        CHECK(json::parse(frames[0].payload)["code"] == "unauthorized");
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kClosePolicy);
        CHECK(rig.session->takeAuthEvent() == WsAuthEvent::Failed);
        CHECK(!rig.session->authenticated());
    }
    for (const char* first : {"{\"type\":\"subscribe\",\"topics\":[\"status\"]}", "not json", "[1,2]", "{\"type\":5}", "{\"type\":\"auth\",\"token\":5}", "{\"id\":{},\"type\":\"auth\"}"}) {
        Rig rig(false);
        rig.send(first);
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kClosePolicy);
        CHECK(!rig.session->authenticated());
        CHECK(findType(rig.texts(), "state") == nullptr);
    }
    {
        Rig rig(false);
        rig.sendFrame(ws::Opcode::Binary, "x");
        CHECK(rig.session->closeCode() == ws::kCloseUnsupported);
    }
    {
        Rig rig(false);
        rig.tick(4.0);
        CHECK(!rig.session->closing());
        rig.tick(1.5);
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kClosePolicy && rig.session->closeReason() == "Authentication timeout");
        CHECK(rig.session->takeAuthEvent() == WsAuthEvent::None);
    }
    {
        Rig rig(false);
        rig.config.token.clear();
        WsSession open(rig.hub, rig.config, false, rig.now);
        const std::string frame = ws::maskFrame(ws::Opcode::Text, "{\"type\":\"auth\",\"token\":\"\"}", kMask);
        open.receive(frame.data(), frame.size(), rig.now);
        CHECK(open.closing() && !open.authenticated());
    }
}

void testSessionSubscribe() {
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"id", "s1"}, {"topics", {"status", "controls:layer/1", "layers", "decks", "outputs"}}});
    const std::vector<json> messages = rig.texts();
    CHECK(messages.size() == 6);
    const json* ack = findType(messages, "ack");
    CHECK(ack != nullptr && (*ack)["id"] == "s1" && (*ack)["topics"].size() == 5 && (*ack)["rate"] == 10);
    CHECK(countType(messages, "state") == 5);
    for (const json& message : messages) {
        if (message["type"] == "state") {
            CHECK(message["seq"] == 1 && message["revision"] == 1);
        }
    }
    const json* status = findType(messages, "state");
    CHECK(status != nullptr && (*status)["topic"] == "status");
    CHECK((*status)["data"]["composition"] == "Test" && (*status)["data"]["masterLevel"] == 0.75 && (*status)["data"]["activeDeck"] == 2);
    CHECK((*status)["data"]["fps"] == 60 && (*status)["data"]["width"] == 1920 && !(*status)["data"].contains("revision"));
    const json* controls = findType(messages, "state", 1);
    CHECK(controls != nullptr && (*controls)["topic"] == "controls:layer/1");
    size_t expected = 0;
    for (const ControlTarget& target : controlTargets()) {
        if (target.id.compare(0, 7, "layer/1") == 0 && !deepEffectTarget(target)) {
            ++expected;
        }
    }
    CHECK(expected > 5 && (*controls)["data"].size() == expected);
    for (const auto& entry : (*controls)["data"].items()) {
        CHECK(entry.key().compare(0, 7, "layer/1") == 0 && entry.value().is_number());
    }
    const json* layers = findType(messages, "state", 2);
    CHECK(layers != nullptr && (*layers)["data"]["1"]["activeColumn"] == 2 && (*layers)["data"]["1"]["clips"][0]["clip"] == "Plasma" && (*layers)["data"]["2"]["activeColumn"].is_null());
    const json* decks = findType(messages, "state", 3);
    CHECK(decks != nullptr && (*decks)["data"].size() == 16 && (*decks)["data"]["03"]["used"] == true && (*decks)["data"]["04"]["used"] == false && (*decks)["data"]["02"]["active"] == true);
    const json* outputs = findType(messages, "state", 4);
    CHECK(outputs != nullptr && (*outputs)["data"]["1"]["name"] == "Main");
    CHECK(rig.session->subscriptions() == 5);

    rig.sendJson({{"type", "subscribe"}, {"topics", {"status"}}});
    const std::vector<json> again = rig.texts();
    CHECK(again.size() == 2 && again[1]["type"] == "state" && again[1]["seq"] == 2);
    CHECK(rig.session->subscriptions() == 5);

    for (const json& bad : {json{{"type", "subscribe"}}, json{{"type", "subscribe"}, {"topics", "status"}}, json{{"type", "subscribe"}, {"topics", json::array()}},
                           json{{"type", "subscribe"}, {"topics", {1}}}, json{{"type", "subscribe"}, {"topics", {"status", nullptr}}}}) {
        rig.sendJson(bad);
        const std::vector<json> out = rig.texts();
        CHECK(out.size() == 1 && out[0]["type"] == "error" && out[0]["code"] == "bad_message");
    }
    for (const char* name : {"nothing", "controls:nothing/here", "controls:", "Status", "controls:layer/1\n", ""}) {
        rig.sendJson({{"type", "subscribe"}, {"id", 7}, {"topics", {"layers", name}}});
        const std::vector<json> out = rig.texts();
        CHECK(out.size() == 1 && out[0]["code"] == "unknown_topic" && out[0]["id"] == 7);
    }
    json many = json::array();
    for (int i = 0; i < 17; ++i) {
        many.push_back("status");
    }
    rig.sendJson({{"type", "subscribe"}, {"topics", many}});
    CHECK(rig.texts()[0]["code"] == "bad_message");
    CHECK(rig.session->subscriptions() == 5);

    for (const json& rate : {json(0), json(31), json("fast"), json(2.5), json(-1)}) {
        rig.sendJson({{"type", "subscribe"}, {"topics", {"status"}}, {"rate", rate}});
        CHECK(rig.texts()[0]["code"] == "bad_rate");
    }
    rig.sendJson({{"type", "subscribe"}, {"topics", {"status"}}, {"rate", 25}});
    CHECK(rig.texts()[0]["rate"] == 25 && rig.session->rate() == 25);

    rig.sendJson({{"type", "unsubscribe"}, {"id", "u"}, {"topics", {"status", "never"}}});
    const std::vector<json> removed = rig.texts();
    CHECK(removed.size() == 1 && removed[0]["topics"] == json::array({"status"}) && removed[0]["id"] == "u");
    CHECK(rig.session->subscriptions() == 4);
    rig.sendJson({{"type", "unsubscribe"}, {"topics", {7}}});
    CHECK(rig.texts()[0]["code"] == "bad_message");
}

void testSessionSubscribeLimits() {
    WsLimits limits;
    limits.maxSubscriptions = 3;
    Rig rig(true, true, limits);
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"topics", {"status", "layers", "decks"}}});
    CHECK(rig.texts().size() == 4);
    rig.sendJson({{"type", "subscribe"}, {"topics", {"outputs"}}});
    CHECK(rig.texts()[0]["code"] == "too_many_subscriptions");
    rig.sendJson({{"type", "subscribe"}, {"topics", {"layers"}}});
    CHECK(rig.texts().size() == 2);
    rig.sendJson({{"type", "unsubscribe"}, {"topics", {"layers"}}});
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"topics", {"outputs"}}});
    CHECK(rig.texts().size() == 2);
    Rig empty(true, true, WsLimits(), false);
    empty.texts();
    empty.sendJson({{"type", "subscribe"}, {"topics", {"status"}}});
    CHECK(empty.texts()[0]["code"] == "starting");
    empty.sendJson({{"type", "resync"}});
    CHECK(empty.texts()[0]["code"] == "starting");
    CHECK(empty.session->subscriptions() == 0);
}

void testSessionDeltas() {
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"topics", {"status", "controls:master/"}}});
    rig.texts();
    rig.tick(0.2);
    CHECK(rig.texts().empty());
    rig.hub.publish(makeSnap(2, 0.5f));
    rig.tick(0.0);
    std::vector<json> messages = rig.texts();
    CHECK(messages.size() == 2);
    const json* status = findType(messages, "delta");
    CHECK(status != nullptr && (*status)["topic"] == "status" && (*status)["seq"] == 2 && (*status)["revision"] == 2);
    CHECK((*status)["changes"] == json({{"masterLevel", 0.5}}));
    const json* controls = findType(messages, "delta", 1);
    CHECK(controls != nullptr && (*controls)["topic"] == "controls:master/" && (*controls)["changes"] == json({{"master/level", 0.5}}));

    rig.hub.publish(makeSnap(3, 0.5f));
    rig.tick(0.5);
    CHECK(rig.texts().empty());

    rig.hub.publish(makeSnap(4, 0.5f, 11, 30.0f));
    rig.tick(0.2);
    messages = rig.texts();
    CHECK(messages.size() == 1 && messages[0]["changes"] == json({{"fps", 30}}) && messages[0]["seq"] == 3);

    rig.hub.publish(makeSnap(5, 0.5f, 11, 30.4f));
    rig.tick(0.2);
    CHECK(rig.texts().empty());

    rig.sendJson({{"type", "subscribe"}, {"topics", {"controls"}}, {"rate", 2}});
    rig.texts();
    rig.hub.publish(makeSnap(6, 0.25f, 11, 30.0f));
    rig.tick(0.0);
    messages = rig.texts();
    CHECK(countType(messages, "delta") >= 1);
    rig.hub.publish(makeSnap(7, 0.3f, 11, 30.0f));
    rig.tick(0.2);
    CHECK(rig.texts().empty());
    rig.tick(0.4);
    messages = rig.texts();
    CHECK(countType(messages, "delta") >= 1);

    rig.sendJson({{"type", "subscribe"}, {"topics", {"controls"}}, {"rate", 30}});
    rig.texts();
    rig.hub.publish(makeSnap(8, 0.3f, 7, 30.0f));
    rig.tick(0.1);
    messages = rig.texts();
    const json* big = nullptr;
    for (const json& message : messages) {
        if (message.value("topic", "") == "controls") {
            big = &message;
        }
    }
    CHECK(big != nullptr && (*big)["type"] == "state" && (*big)["data"].size() == static_cast<size_t>(std::count_if(controlTargets().begin(), controlTargets().end(), [](const ControlTarget& target) { return !deepEffectTarget(target); })));
    CHECK(rig.session->counters().states >= 3 && rig.session->counters().deltas >= 4);

    rig.sendJson({{"type", "unsubscribe"}, {"topics", {"status", "controls", "controls:master/"}}});
    rig.texts();
    rig.hub.publish(makeSnap(9, 0.9f));
    rig.tick(0.5);
    CHECK(rig.texts().empty());
}

void testSessionLayerAndDeckDeltas() {
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"topics", {"layers", "decks", "outputs"}}, {"rate", 30}});
    rig.texts();
    auto changed = std::make_shared<Snapshot>(*makeSnap(2));
    changed->layers[2].activeColumn = 5;
    changed->layers[2].cells[3] = 1;
    changed->activeDeck = 4;
    changed->deckUsed[5] = true;
    changed->outputs[0].fullscreen = true;
    rig.hub.publish(changed);
    rig.tick(0.1);
    const std::vector<json> messages = rig.texts();
    CHECK(messages.size() == 3);
    const json* layers = findType(messages, "delta", 0);
    CHECK(layers != nullptr && (*layers)["topic"] == "layers" && (*layers)["changes"].size() == 1 && (*layers)["changes"].contains("3"));
    CHECK((*layers)["changes"]["3"]["activeColumn"] == 6 && (*layers)["changes"]["3"]["clips"][3]["clip"] == "Tunnel");
    const json* decks = findType(messages, "delta", 1);
    CHECK(decks != nullptr && (*decks)["changes"].size() == 3 && (*decks)["changes"]["06"]["used"] == true && (*decks)["changes"]["05"]["active"] == true && (*decks)["changes"]["02"]["active"] == false);
    const json* outputs = findType(messages, "delta", 2);
    CHECK(outputs != nullptr && (*outputs)["changes"]["1"]["fullscreen"] == true);
}

void testSessionResync() {
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "subscribe"}, {"topics", {"status", "layers"}}});
    rig.texts();
    rig.hub.publish(makeSnap(5, 0.1f));
    rig.sendJson({{"type", "resync"}, {"id", "r"}});
    const std::vector<json> messages = rig.texts();
    CHECK(messages.size() == 3 && messages[0]["type"] == "ack" && messages[0]["id"] == "r" && messages[0]["topics"].size() == 2);
    CHECK(messages[1]["type"] == "state" && messages[1]["seq"] == 2 && messages[1]["revision"] == 5 && messages[1]["data"]["masterLevel"] == 0.1);
    CHECK(messages[2]["type"] == "state" && messages[2]["seq"] == 2);
    rig.tick(0.5);
    CHECK(rig.texts().empty());
    rig.hub.publish(makeSnap(6, 0.2f));
    rig.tick(0.2);
    const std::vector<json> after = rig.texts();
    CHECK(after.size() == 1 && after[0]["seq"] == 3);
}

void testSessionControl() {
    {
        Rig rig(true, false);
        rig.texts();
        rig.sendJson({{"type", "control"}, {"id", "c"}, {"control", "master/level"}, {"value", 0.4}});
        const std::vector<json> out = rig.texts();
        CHECK(out.size() == 1 && out[0]["code"] == "forbidden" && out[0]["id"] == "c");
        CHECK(rig.hub.queued() == 0);
    }
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "control"}, {"id", "c1"}, {"control", "master/level"}, {"value", 0.4}});
    CHECK(rig.hub.queued() == 1 && rig.session->pendingCommands() == 1);
    CHECK(rig.texts().empty());
    rig.drain();
    rig.tick(0.0);
    std::vector<json> out = rig.texts();
    CHECK(out.size() == 1 && out[0]["type"] == "result" && out[0]["id"] == "c1" && out[0]["ok"] == true && out[0]["control"] == "master/level");
    CHECK(std::abs(out[0]["value"].get<double>() - 0.4) < 1e-6);
    CHECK(rig.session->pendingCommands() == 0 && rig.session->counters().commands == 1);

    rig.sendJson({{"type", "control"}, {"control", "column/1"}});
    CHECK(rig.hub.queued() == 1);
    rig.drain();
    rig.tick(0.0);
    out = rig.texts();
    CHECK(out.size() == 1 && out[0]["type"] == "result" && !out[0].contains("id"));
    rig.sendJson({{"type", "control"}, {"control", "master/level"}, {"value", true}});
    CHECK(rig.hub.queued() == 1);
    rig.drain();
    rig.tick(0.0);
    CHECK(rig.texts()[0]["value"] == 1.0);

    struct Case {
        json message;
        const char* code;
    };
    const Case cases[] = {
        {{{"type", "control"}, {"control", "master/level"}}, "missing_value"},
        {{{"type", "control"}, {"control", "master/level"}, {"value", 1.5}}, "value_out_of_range"},
        {{{"type", "control"}, {"control", "master/level"}, {"value", -0.1}}, "value_out_of_range"},
        {{{"type", "control"}, {"control", "master/level"}, {"value", "0.5"}}, "invalid_value"},
        {{{"type", "control"}, {"control", "master/level"}, {"value", nullptr}}, "invalid_value"},
        {{{"type", "control"}, {"control", "master/level"}, {"value", json::array()}}, "invalid_value"},
        {{{"type", "control"}, {"control", "nothing/here"}, {"value", 0.5}}, "unknown_control"},
        {{{"type", "control"}, {"control", "Master/Level"}, {"value", 0.5}}, "unknown_control"},
        {{{"type", "control"}, {"control", 5}, {"value", 0.5}}, "bad_message"},
        {{{"type", "control"}, {"value", 0.5}}, "bad_message"},
        {{{"type", "control"}, {"control", ""}, {"value", 0.5}}, "bad_message"},
        {{{"type", "control"}, {"control", std::string(200, 'a')}, {"value", 0.5}}, "bad_message"},
    };
    for (const Case& entry : cases) {
        rig.sendJson(entry.message);
        const std::vector<json> reply = rig.texts();
        CHECK(reply.size() == 1 && reply[0]["code"] == entry.code);
    }
    CHECK(rig.hub.queued() == 0);

    {
        WsLimits limits;
        limits.maxPending = 3;
        Rig small(true, true, limits);
        small.texts();
        for (int i = 0; i < 4; ++i) {
            small.sendJson({{"type", "control"}, {"id", i}, {"control", "master/level"}, {"value", 0.1 * i}});
        }
        const std::vector<json> reply = small.texts();
        CHECK(reply.size() == 1 && reply[0]["code"] == "too_many_pending" && reply[0]["id"] == 3);
        CHECK(small.hub.queued() == 3);
        small.drain();
        small.tick(0.0);
        CHECK(countType(small.texts(), "result") == 3);
        small.sendJson({{"type", "control"}, {"control", "master/level"}, {"value", 0.5}});
        CHECK(small.hub.queued() == 1);
    }
    {
        Rig busy(true, true);
        busy.texts();
        Command filler;
        filler.type = CommandType::Control;
        filler.control = 0;
        std::vector<std::shared_ptr<Ticket>> held;
        for (size_t i = 0; i < kMaxQueuedCommands; ++i) {
            held.push_back(busy.hub.submit(filler));
        }
        CHECK(busy.hub.queued() == kMaxQueuedCommands);
        busy.sendJson({{"type", "control"}, {"control", "master/level"}, {"value", 0.5}});
        CHECK(busy.texts()[0]["code"] == "busy");
    }
    {
        Rig slow(true, true);
        slow.texts();
        slow.sendJson({{"type", "control"}, {"id", "t"}, {"control", "master/level"}, {"value", 0.5}});
        slow.tick(0.5);
        CHECK(slow.texts().empty());
        slow.tick(0.6);
        const std::vector<json> reply = slow.texts();
        CHECK(reply.size() == 1 && reply[0]["code"] == "timeout" && reply[0]["id"] == "t");
        int applied = slow.hub.drain(8, [](const Command& command) { return okResult(command.value); });
        CHECK(applied == 0);
        CHECK(slow.session->pendingCommands() == 0);
    }
    {
        Rig failing(true, true);
        failing.texts();
        failing.sendJson({{"type", "control"}, {"id", "f"}, {"control", "deck/next"}});
        failing.hub.drain(8, [](const Command&) {
            Result result;
            result.status = 409;
            result.code = "deck_not_used";
            result.message = "This deck is empty";
            return result;
        });
        failing.tick(0.0);
        const std::vector<json> reply = failing.texts();
        CHECK(reply.size() == 1 && reply[0]["code"] == "deck_not_used" && reply[0]["message"] == "This deck is empty" && reply[0]["id"] == "f");
    }
    {
        Rig closing(true, true);
        closing.texts();
        closing.sendJson({{"type", "control"}, {"control", "master/level"}, {"value", 0.5}});
        CHECK(closing.hub.queued() == 1);
        closing.sendFrame(ws::Opcode::Binary, "x");
        CHECK(closing.session->closing());
        CHECK(closing.session->pendingCommands() == 0);
        CHECK(closing.hub.drain(8, [](const Command& command) { return okResult(command.value); }) == 0);
    }
}

void testSessionPing() {
    Rig rig(true, true);
    rig.texts();
    rig.sendJson({{"type", "ping"}, {"id", "p"}});
    std::vector<json> out = rig.texts();
    CHECK(out.size() == 1 && out[0]["type"] == "pong" && out[0]["id"] == "p");
    rig.sendFrame(ws::Opcode::Ping, "abc");
    std::vector<ws::Message> frames = rig.frames();
    CHECK(frames.size() == 1 && frames[0].opcode == ws::Opcode::Pong && frames[0].payload == "abc");
    rig.sendFrame(ws::Opcode::Pong, "");
    CHECK(rig.frames().empty());
    rig.send("{\"id\":\"x\"}");
    CHECK(rig.texts()[0]["code"] == "bad_message");
    rig.send("{\"type\":\"nothing\",\"id\":\"y\"}");
    out = rig.texts();
    CHECK(out[0]["code"] == "unknown_type" && out[0]["id"] == "y");
    for (const json& id : {json(std::string(65, 'i')), json(1.5), json::array(), json::object(), json(true)}) {
        rig.sendJson({{"type", "ping"}, {"id", id}});
        CHECK(rig.texts()[0]["code"] == "bad_message");
    }
    rig.send("[1]");
    CHECK(rig.texts()[0]["code"] == "bad_json");
    std::string deep;
    for (int i = 0; i < 40; ++i) {
        deep += "{\"a\":";
    }
    deep += "1";
    for (int i = 0; i < 40; ++i) {
        deep += "}";
    }
    rig.send(deep);
    CHECK(rig.texts()[0]["code"] == "bad_json");
    CHECK(!rig.session->closing());
}

void testSessionKeepAlive() {
    {
        Rig rig(true, true);
        rig.texts();
        rig.tick(19.0);
        CHECK(rig.frames().empty());
        rig.tick(1.5);
        std::vector<ws::Message> frames = rig.frames();
        CHECK(frames.size() == 1 && frames[0].opcode == ws::Opcode::Ping);
        rig.sendFrame(ws::Opcode::Pong, frames[0].payload);
        rig.tick(5.0);
        CHECK(!rig.session->closing());
        rig.tick(16.0);
        frames = rig.frames();
        CHECK(frames.size() == 1 && frames[0].opcode == ws::Opcode::Ping);
        rig.tick(5.0);
        CHECK(!rig.session->closing());
        rig.tick(6.0);
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseGoingAway && rig.session->closeReason() == "Ping timeout");
        const std::vector<ws::Message> last = rig.frames();
        CHECK(!last.empty() && last.back().opcode == ws::Opcode::Close);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.tick(21.0);
        CHECK(rig.frames().size() == 1);
        rig.sendJson({{"type", "ping"}});
        rig.texts();
        rig.tick(9.0);
        CHECK(!rig.session->closing());
        rig.tick(5.0);
        CHECK(!rig.session->closing());
    }
}

void testSessionRateLimit() {
    {
        Rig rig(true, true);
        rig.texts();
        for (int i = 0; i < 100; ++i) {
            rig.sendJson({{"type", "ping"}});
        }
        CHECK(rig.session->counters().dropped == 0);
        CHECK(countType(rig.texts(), "pong") == 100);
        for (int i = 0; i < 30; ++i) {
            rig.sendJson({{"type", "ping"}});
        }
        const std::vector<json> out = rig.texts();
        CHECK(countType(out, "pong") == 0 && countType(out, "error") == 1 && out[0]["code"] == "rate_limited");
        CHECK(rig.session->counters().dropped == 30 && !rig.session->closing());
        rig.now += 1.0;
        for (int i = 0; i < 40; ++i) {
            rig.sendJson({{"type", "ping"}});
        }
        CHECK(countType(rig.texts(), "pong") == 40);
        CHECK(rig.session->counters().dropped == 30);
    }
    {
        Rig rig(true, true);
        rig.texts();
        for (int i = 0; i < 400 && !rig.session->closing(); ++i) {
            rig.sendJson({{"type", "ping"}});
        }
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kClosePolicy && rig.session->closeReason() == "Too many messages");
        CHECK(rig.session->counters().dropped == 100);
        const std::vector<ws::Message> frames = rig.frames();
        CHECK(frames.back().opcode == ws::Opcode::Close);
        const size_t bytes = rig.session->counters().bytesIn;
        rig.sendJson({{"type", "ping"}});
        CHECK(rig.session->counters().bytesIn == bytes && rig.session->outputSize() == 0);
    }
    {
        WsLimits limits;
        limits.messagesPerSecond = 5.0;
        limits.messageBurst = 5.0;
        Rig rig(true, true, limits);
        rig.texts();
        int answered = 0;
        for (int second = 0; second < 20; ++second) {
            for (int i = 0; i < 4; ++i) {
                rig.sendJson({{"type", "ping"}});
            }
            answered += static_cast<int>(countType(rig.texts(), "pong"));
            rig.now += 1.0;
        }
        CHECK(answered == 80 && !rig.session->closing());
    }
}

void testSessionInvalidRun() {
    Rig rig(true, true);
    rig.texts();
    for (int i = 0; i < 9; ++i) {
        rig.send("nonsense");
    }
    CHECK(!rig.session->closing());
    rig.sendJson({{"type", "ping"}});
    for (int i = 0; i < 9; ++i) {
        rig.send("nonsense");
    }
    CHECK(!rig.session->closing());
    rig.send("nonsense");
    CHECK(rig.session->closing() && rig.session->closeCode() == ws::kClosePolicy && rig.session->closeReason() == "Too many invalid messages");
}

void testSessionFrameErrors() {
    {
        Rig rig(true, true);
        rig.texts();
        rig.raw(std::string("\x81\x05hello", 7));
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseProtocol);
        const std::vector<ws::Message> frames = rig.frames();
        CHECK(frames.size() == 1 && frames[0].opcode == ws::Opcode::Close);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendFrame(ws::Opcode::Text, std::string(9000, 'a'));
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseTooBig);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendFrame(ws::Opcode::Text, std::string("{\"type\":\"ping\",\"x\":\"\xff\"}"));
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseInvalidData);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendFrame(ws::Opcode::Binary, "x");
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseUnsupported);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.raw(ws::maskFrame(ws::Opcode::Text, "{\"type\":\"ping\"", kMask).substr(0, 9));
        CHECK(!rig.session->closing());
        const std::string whole = ws::maskFrame(ws::Opcode::Text, "{\"type\":\"ping\"}", kMask);
        Rig other(true, true);
        other.texts();
        for (const char c : whole) {
            other.raw(std::string(1, c));
        }
        CHECK(countType(other.texts(), "pong") == 1);
    }
    {
        Rig rig(true, true);
        rig.texts();
        const std::string bytes = ws::maskFrame(ws::Opcode::Text, "{\"type\":\"ping\",\"id\":1}", kMask) + ws::maskFrame(ws::Opcode::Text, "{\"type\":\"ping\",\"id\":2}", kMask) + ws::maskFrame(ws::Opcode::Text, "{\"type\":\"ping\",\"id\":3}", kMask);
        rig.raw(bytes);
        const std::vector<json> out = rig.texts();
        CHECK(out.size() == 3 && out[0]["id"] == 1 && out[2]["id"] == 3);
    }
}

void testSessionClose() {
    {
        Rig rig(true, true);
        rig.texts();
        std::string payload;
        payload += static_cast<char>(1000 >> 8);
        payload += static_cast<char>(1000 & 255);
        payload += "bye";
        rig.sendFrame(ws::Opcode::Close, payload);
        CHECK(rig.session->closing() && rig.session->closeCode() == 1000);
        const std::vector<ws::Message> frames = rig.frames();
        CHECK(frames.size() == 1 && frames[0].opcode == ws::Opcode::Close);
        CHECK(rig.session->finished(rig.now));
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendFrame(ws::Opcode::Close, "");
        CHECK(rig.session->closing() && rig.session->closeCode() == 1000);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.session->shutdown(ws::kCloseGoingAway, "Server stopping", rig.now);
        CHECK(rig.session->closing() && !rig.session->finished(rig.now));
        rig.tick(1.0);
        CHECK(!rig.session->finished(rig.now));
        rig.tick(1.5);
        CHECK(rig.session->finished(rig.now));
        std::uint16_t code = 0;
        std::string reason;
        const std::vector<ws::Message> frames = rig.frames();
        CHECK(!frames.empty() && frames.back().opcode == ws::Opcode::Close);
        CHECK(ws::decodeClose(frames.back().payload, code, reason) && code == ws::kCloseGoingAway && reason == "Server stopping");
        rig.session->shutdown(ws::kCloseNormal, "again", rig.now);
        CHECK(rig.session->closeCode() == ws::kCloseGoingAway);
    }
}

void testSessionBackpressure() {
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendJson({{"type", "subscribe"}, {"topics", {"controls"}}, {"rate", 30}});
        size_t first = rig.session->outputSize();
        CHECK(first > 1000);
        std::uint64_t revision = 2;
        size_t peak = first;
        for (int step = 0; step < 400; ++step) {
            rig.hub.publish(makeSnap(revision, 0.5f, 5 + static_cast<int>(revision % 5)));
            ++revision;
            rig.tick(0.04);
            peak = std::max(peak, rig.session->outputSize());
        }
        CHECK(peak > rig.config.limits.highWaterBytes);
        CHECK(peak < rig.config.limits.highWaterBytes + 64 * 1024);
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseTryAgain);
        const std::uint64_t sentAtClose = rig.session->counters().messagesOut;
        for (int step = 0; step < 20; ++step) {
            rig.hub.publish(makeSnap(revision++, 0.5f, 3 + step % 7));
            rig.tick(0.04);
        }
        CHECK(rig.session->counters().messagesOut == sentAtClose);
    }
    {
        Rig rig(true, true);
        rig.texts();
        rig.sendJson({{"type", "subscribe"}, {"topics", {"controls"}}, {"rate", 30}});
        std::uint64_t revision = 2;
        for (int step = 0; step < 100; ++step) {
            rig.hub.publish(makeSnap(revision, 0.5f, 5 + static_cast<int>(revision % 5)));
            ++revision;
            rig.tick(0.04);
            if (rig.session->outputSize() > rig.config.limits.highWaterBytes) {
                break;
            }
        }
        CHECK(rig.session->outputSize() > rig.config.limits.highWaterBytes);
        const size_t held = rig.session->outputSize();
        rig.hub.publish(makeSnap(revision++, 0.1f, 9));
        rig.tick(0.1);
        CHECK(rig.session->outputSize() == held);
        const std::string chunk(rig.session->output(), rig.session->outputSize());
        rig.session->consume(chunk.size());
        rig.reader.feed(chunk.data(), chunk.size());
        rig.tick(0.1);
        CHECK(!rig.session->closing());
        CHECK(rig.session->outputSize() > 0);
        rig.hub.publish(makeSnap(revision++, 0.2f, 4));
        rig.tick(0.1);
        CHECK(!rig.session->closing());
    }
    {
        WsLimits limits;
        limits.highWaterBytes = 4000;
        limits.closeWaterBytes = 20000;
        Rig rig(true, true, limits);
        rig.texts();
        for (int i = 0; i < 6; ++i) {
            rig.sendJson({{"type", "subscribe"}, {"topics", {"controls"}}});
        }
        CHECK(rig.session->outputSize() > limits.closeWaterBytes);
        rig.tick(0.1);
        CHECK(rig.session->closing() && rig.session->closeCode() == ws::kCloseTryAgain && rig.session->closeReason() == "Too slow to read");
    }
}

void testSessionPartialConsume() {
    Rig rig(true, true);
    const size_t total = rig.session->outputSize();
    CHECK(total > 100);
    rig.session->consume(10);
    CHECK(rig.session->outputSize() == total - 10);
    rig.session->consume(total);
    CHECK(rig.session->outputSize() == 0);
    rig.sendJson({{"type", "ping"}});
    CHECK(rig.session->outputSize() > 0);
}

HttpRequest wsRequest(int port, const std::string& extra = "", const std::string& key = "dGhlIHNhbXBsZSBub25jZQ==", const std::string& host = "") {
    HttpRequest request;
    request.method = "GET";
    request.target = "/api/v1/ws";
    request.path = "/api/v1/ws";
    request.version = "HTTP/1.1";
    request.headers.push_back({"host", host.empty() ? "127.0.0.1:" + std::to_string(port) : host});
    request.headers.push_back({"upgrade", "websocket"});
    request.headers.push_back({"connection", "Upgrade"});
    request.headers.push_back({"sec-websocket-version", "13"});
    if (!key.empty()) {
        request.headers.push_back({"sec-websocket-key", key});
    }
    (void)extra;
    return request;
}

void setHeader(HttpRequest& request, const std::string& name, const std::string& value) {
    for (auto& entry : request.headers) {
        if (entry.first == name) {
            entry.second = value;
            return;
        }
    }
    request.headers.push_back({name, value});
}

void removeHeader(HttpRequest& request, const std::string& name) {
    request.headers.erase(std::remove_if(request.headers.begin(), request.headers.end(), [&](const auto& entry) { return entry.first == name; }), request.headers.end());
}

struct RouterRig {
    Hub hub;
    RouterConfig config;
    std::unique_ptr<Router> router;
    double now = 500.0;
    std::string token = std::string(64, 'k');

    explicit RouterRig(bool enabled = true, bool remote = false) {
        config.port = 9020;
        config.token = token;
        config.webSocket = enabled;
        config.webSocketWrite = true;
        config.allowRemote = remote;
        config.appVersion = "0.97.0";
        hub.publish(makeSnap(1));
        router = std::make_unique<Router>(hub, config);
    }

    Reply send(const HttpRequest& request, std::uint32_t peer = 0x7f000001u) { return router->handle(request, peer, now); }
};

void testRouterUpgrade() {
    {
        RouterRig rig;
        const Reply reply = rig.send(wsRequest(9020));
        CHECK(reply.upgrade && !reply.authenticated);
        CHECK(reply.upgradeResponse.compare(0, 36, "HTTP/1.1 101 Switching Protocols\r\nUp") == 0);
        CHECK(reply.upgradeResponse.find("Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n") != std::string::npos);
        CHECK(reply.upgradeResponse.find("Sec-WebSocket-Protocol") == std::string::npos);
        CHECK(reply.upgradeResponse.find("Cache-Control: no-store") != std::string::npos);
        CHECK(reply.upgradeResponse.size() > 4 && reply.upgradeResponse.compare(reply.upgradeResponse.size() - 4, 4, "\r\n\r\n") == 0);
        CHECK(rig.router->stats().upgrades.load() == 1);
        std::unique_ptr<WsSession> session = rig.router->makeSession(false, rig.now);
        CHECK(session && !session->authenticated());
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        setHeader(request, "authorization", "Bearer " + rig.token);
        setHeader(request, "sec-websocket-protocol", "other, nyrexvj.v1");
        const Reply reply = rig.send(request);
        CHECK(reply.upgrade && reply.authenticated);
        CHECK(reply.upgradeResponse.find("Sec-WebSocket-Protocol: nyrexvj.v1\r\n") != std::string::npos);
        std::unique_ptr<WsSession> session = rig.router->makeSession(true, rig.now);
        CHECK(session && session->authenticated() && session->outputSize() > 0);
    }
    {
        RouterRig rig(false);
        const Reply reply = rig.send(wsRequest(9020));
        CHECK(!reply.upgrade && reply.response.status == 404);
        CHECK(rig.router->stats().upgrades.load() == 0);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        request.method = "POST";
        CHECK(rig.send(request).response.status == 405);
        request.method = "PUT";
        CHECK(rig.send(request).response.status == 405);
    }
    for (const char* name : {"upgrade", "connection"}) {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        removeHeader(request, name);
        const Reply reply = rig.send(request);
        CHECK(!reply.upgrade && reply.response.status == 400);
        CHECK(rig.router->stats().upgradeRefused.load() == 1);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        setHeader(request, "upgrade", "h2c");
        CHECK(rig.send(request).response.status == 400);
        request = wsRequest(9020);
        setHeader(request, "connection", "keep-alive");
        CHECK(rig.send(request).response.status == 400);
        request = wsRequest(9020);
        setHeader(request, "connection", "keep-alive, Upgrade");
        setHeader(request, "upgrade", "WebSocket");
        CHECK(rig.send(request).upgrade);
        request = wsRequest(9020);
        setHeader(request, "connection", "keep-alive,upgrade");
        CHECK(rig.send(request).upgrade);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        setHeader(request, "sec-websocket-version", "8");
        Reply reply = rig.send(request);
        CHECK(reply.response.status == 426 && reply.response.header("Sec-WebSocket-Version") != nullptr && *reply.response.header("Sec-WebSocket-Version") == "13");
        removeHeader(request, "sec-websocket-version");
        CHECK(rig.send(request).response.status == 426);
        request = wsRequest(9020);
        request.headers.push_back({"sec-websocket-version", "13"});
        CHECK(rig.send(request).response.status == 426);
    }
    {
        RouterRig rig;
        for (const char* key : {"", "short", "dGhlIHNhbXBsZSBub25jZQ=", "AAAAAAAAAAAAAAAAAAAAAAAA", "dGhlIHNhbXBsZSBub25jZQ==\r\nX: y"}) {
            const Reply reply = rig.send(wsRequest(9020, "", key));
            CHECK(!reply.upgrade && reply.response.status == 400);
        }
        HttpRequest twice = wsRequest(9020);
        twice.headers.push_back({"sec-websocket-key", "dGhlIHNhbXBsZSBub25jZQ=="});
        CHECK(rig.send(twice).response.status == 400);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        setHeader(request, "sec-websocket-protocol", "chat, superchat");
        const Reply reply = rig.send(request);
        CHECK(!reply.upgrade && reply.response.status == 400);
        CHECK(reply.response.body.find("unsupported_protocol") != std::string::npos);
    }
    {
        RouterRig rig;
        for (int i = 0; i < 5; ++i) {
            HttpRequest request = wsRequest(9020);
            setHeader(request, "authorization", "Bearer wrong");
            const Reply reply = rig.send(request);
            CHECK(!reply.upgrade && reply.response.status == 401);
        }
        const Reply locked = rig.send(wsRequest(9020));
        CHECK(locked.response.status == 429);
        CHECK(rig.router->stats().authFailures.load() == 5);
        const Reply other = rig.send(wsRequest(9020), 0xc0a80105u);
        CHECK(other.upgrade);
        rig.now += 61.0;
        CHECK(rig.send(wsRequest(9020)).upgrade);
    }
    {
        RouterRig rig;
        rig.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, rig.now);
        rig.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, rig.now);
        rig.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, rig.now);
        rig.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, rig.now);
        rig.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, rig.now);
        CHECK(rig.send(wsRequest(9020)).response.status == 429);
        RouterRig fresh;
        for (int i = 0; i < 4; ++i) {
            fresh.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, fresh.now);
        }
        fresh.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Succeeded, fresh.now);
        fresh.router->reportSessionAuth(0x7f000001u, WsAuthEvent::Failed, fresh.now);
        CHECK(fresh.send(wsRequest(9020)).upgrade);
        fresh.router->reportSessionAuth(0x7f000001u, WsAuthEvent::None, fresh.now);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020, "", "dGhlIHNhbXBsZSBub25jZQ==", "evil.example:9020");
        Reply reply = rig.send(request);
        CHECK(!reply.upgrade && reply.response.status == 403);
        request = wsRequest(9020);
        setHeader(request, "origin", "http://evil.example");
        reply = rig.send(request);
        CHECK(!reply.upgrade && reply.response.status == 403);
        request = wsRequest(9020);
        setHeader(request, "origin", "http://127.0.0.1:9020");
        CHECK(rig.send(request).upgrade);
        request = wsRequest(9020);
        setHeader(request, "origin", "null");
        CHECK(rig.send(request).response.status == 403);
        request = wsRequest(9020, "", "dGhlIHNhbXBsZSBub25jZQ==", "127.0.0.1:9021");
        CHECK(rig.send(request).response.status == 403);
    }
    {
        RouterRig rig(true, true);
        const Reply reply = rig.send(wsRequest(9020, "", "dGhlIHNhbXBsZSBub25jZQ==", "192.168.1.20:9020"));
        CHECK(reply.upgrade);
    }
    {
        RouterRig rig(true, false);
        const Reply reply = rig.send(wsRequest(9020, "", "dGhlIHNhbXBsZSBub25jZQ==", "192.168.1.20:9020"));
        CHECK(!reply.upgrade && reply.response.status == 403);
    }
    {
        RouterRig rig;
        HttpRequest request = wsRequest(9020);
        request.path = "/api/v1/ws/";
        request.target = request.path;
        CHECK(!rig.send(request).upgrade);
        request.path = "/api/v1/ws2";
        CHECK(!rig.send(request).upgrade);
        request.path = "/api/v1/status";
        CHECK(rig.send(request).response.status == 401);
    }
}

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

template <typename Predicate>
bool waitUntil(Predicate&& predicate, double seconds) {
    const double end = nowSeconds() + seconds;
    while (nowSeconds() < end) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return predicate();
}

struct LiveOptions {
    bool webSocket = true;
    bool write = true;
    bool mainThread = true;
    bool fastLimiter = true;
    size_t maxWebSockets = 16;
    int wsPollMs = 5;
    WsLimits limits;
};

struct WsLive {
    Hub hub;
    RouterConfig config;
    std::unique_ptr<Router> router;
    Server server;
    ServerConfig serverConfig;
    std::string token;
    std::atomic<bool> stopMain{false};
    std::thread mainThread;
    std::atomic<int> applied{0};

    explicit WsLive(const LiveOptions& options = LiveOptions()) {
        generateToken(token);
        config.token = token;
        config.appVersion = "0.97.0";
        config.webSocket = options.webSocket;
        config.webSocketWrite = options.write;
        config.wsLimits = options.limits;
        if (options.fastLimiter) {
            config.limits.ratePerSecond = 100000.0;
            config.limits.burst = 100000.0;
        }
        serverConfig.port = 0;
        serverConfig.headerSeconds = 0.6;
        serverConfig.requestSeconds = 1.2;
        serverConfig.idlePollMs = 10;
        serverConfig.wsPollMs = options.wsPollMs;
        serverConfig.maxPerAddress = 64;
        serverConfig.maxConnections = 96;
        serverConfig.maxWebSockets = options.maxWebSockets;
        hub.publish(makeSnap(1));
        router = std::make_unique<Router>(hub, config);
        std::string error;
        CHECK(server.start(serverConfig, *router, error));
        router->setPort(server.port());
        if (options.mainThread) {
            mainThread = std::thread([this] {
                while (!stopMain.load()) {
                    applied += hub.drain(16, [](const Command& command) { return okResult(command.value); });
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            });
        }
    }

    ~WsLive() {
        server.stop();
        stopMain = true;
        if (mainThread.joinable()) {
            mainThread.join();
        }
    }

    int port() const { return server.port(); }
    std::string bearer() const { return "Authorization: Bearer " + token + "\r\n"; }
};

bool readUntil(ws::Client& client, json& out, const std::function<bool(const json&)>& wanted, int timeoutMs) {
    const double end = nowSeconds() + timeoutMs / 1000.0;
    while (nowSeconds() < end) {
        std::string text;
        const int left = std::max(1, static_cast<int>((end - nowSeconds()) * 1000.0));
        if (!client.readText(text, left)) {
            return false;
        }
        out = json::parse(text, nullptr, false);
        if (!out.is_discarded() && wanted(out)) {
            return true;
        }
    }
    return false;
}

bool readType(ws::Client& client, json& out, const std::string& type, int timeoutMs = 2000) {
    return readUntil(client, out, [&](const json& message) { return message.value("type", "") == type; }, timeoutMs);
}

bool openClient(WsLive& live, ws::Client& client, bool header = true) {
    return client.connect(live.port(), header ? live.bearer() : "", "nyrexvj.v1", 2000);
}

void testLiveBasics() {
    WsLive live;
    ws::Client client;
    CHECK(openClient(live, client));
    CHECK(client.status() == 101 && client.acceptOk());
    CHECK(client.response().find("Sec-WebSocket-Protocol: nyrexvj.v1") != std::string::npos);
    json message;
    CHECK(readType(client, message, "hello") && message["version"] == 1 && message["rights"].size() == 2);

    CHECK(client.sendText("{\"type\":\"subscribe\",\"id\":1,\"topics\":[\"status\",\"controls:master/\"],\"rate\":30}"));
    CHECK(readType(client, message, "ack") && message["id"] == 1);
    CHECK(readType(client, message, "state") && message["topic"] == "status" && message["seq"] == 1);
    CHECK(readType(client, message, "state") && message["topic"] == "controls:master/");

    live.hub.publish(makeSnap(2, 0.25f));
    CHECK(readUntil(client, message, [](const json& m) { return m.value("type", "") == "delta" && m.value("topic", "") == "status"; }, 2000));
    CHECK(message["changes"]["masterLevel"] == 0.25);

    CHECK(client.sendText("{\"type\":\"control\",\"id\":\"c\",\"control\":\"master/level\",\"value\":0.6}"));
    CHECK(readType(client, message, "result") && message["id"] == "c" && message["ok"] == true);
    CHECK(live.applied.load() == 1);

    CHECK(client.sendText("{\"type\":\"control\",\"id\":\"d\",\"control\":\"master/level\",\"value\":3}"));
    CHECK(readType(client, message, "error") && message["code"] == "value_out_of_range");
    CHECK(live.applied.load() == 1);

    CHECK(client.sendText("{\"type\":\"title\",\"id\":\"t\",\"title\":\"Track\",\"artist\":\"DJ\"}"));
    CHECK(readType(client, message, "result") && message["id"] == "t" && message["control"] == "title");
    CHECK(live.applied.load() == 2);
    CHECK(client.sendText("{\"type\":\"title\",\"id\":\"u\",\"title\":7}"));
    CHECK(readType(client, message, "error") && message["code"] == "bad_message");

    CHECK(client.sendText("{\"type\":\"ping\",\"id\":\"p\"}"));
    CHECK(readType(client, message, "pong") && message["id"] == "p");

    CHECK(client.sendFrame(ws::Opcode::Close, std::string("\x03\xe8", 2)));
    ws::Message frame;
    bool gotClose = false;
    for (int i = 0; i < 50 && !gotClose; ++i) {
        gotClose = client.read(frame, 500) && frame.opcode == ws::Opcode::Close;
    }
    CHECK(gotClose && client.peerCloseCode() == 1000);
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 3.0));
    const ServerStats stats = live.server.stats();
    CHECK(stats.wsAccepted == 1 && stats.wsClosed == 1 && stats.wsMessagesIn >= 5 && stats.wsMessagesOut >= 8);
}

void testLiveAuth() {
    WsLive live;
    {
        ws::Client client;
        CHECK(openClient(live, client, false));
        json message;
        CHECK(client.sendText("{\"type\":\"auth\",\"id\":\"a\",\"token\":\"" + live.token + "\"}"));
        CHECK(readType(client, message, "hello"));
        CHECK(readType(client, message, "ack") && message["id"] == "a");
    }
    {
        ws::Client client;
        CHECK(!client.connect(live.port(), "Authorization: Bearer wrong\r\n", "", 2000));
        CHECK(client.status() == 401);
    }
    {
        ws::Client client;
        CHECK(openClient(live, client, false));
        CHECK(client.sendText("{\"type\":\"subscribe\",\"topics\":[\"status\"]}"));
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 20 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed && client.peerCloseCode() == ws::kClosePolicy);
    }
    {
        ws::Client client;
        CHECK(client.connect(live.port(), "", "", 2000));
        CHECK(client.sendText("{\"type\":\"auth\",\"token\":\"nope\"}"));
        json message;
        CHECK(readType(client, message, "error") && message["code"] == "unauthorized");
    }
    for (int i = 0; i < 6; ++i) {
        ws::Client client;
        client.connect(live.port(), "", "", 2000);
        client.sendText("{\"type\":\"auth\",\"token\":\"wrong\"}");
        ws::Message frame;
        client.read(frame, 300);
    }
    ws::Client locked;
    CHECK(!locked.connect(live.port(), live.bearer(), "", 2000));
    CHECK(locked.status() == 429);
}

void testLiveAuthTimeout() {
    LiveOptions options;
    options.limits.authSeconds = 0.4;
    WsLive live(options);
    ws::Client client;
    CHECK(openClient(live, client, false));
    ws::Message frame;
    bool closed = false;
    const double start = nowSeconds();
    for (int i = 0; i < 40 && !closed; ++i) {
        closed = client.read(frame, 200) && frame.opcode == ws::Opcode::Close;
    }
    CHECK(closed && client.peerCloseCode() == ws::kClosePolicy);
    CHECK(nowSeconds() - start < 3.0);
}

void testLiveRefusals() {
    {
        WsLive live;
        ws::Client client;
        CHECK(!client.connect(live.port(), "Sec-WebSocket-Version: 8\r\n", "", 2000));
    }
    {
        LiveOptions options;
        options.webSocket = false;
        WsLive live(options);
        ws::Client client;
        CHECK(!openClient(live, client));
        CHECK(client.status() == 404);
        CHECK(live.server.stats().webSockets == 0);
    }
    {
        WsLive live;
        ws::Client client;
        CHECK(!client.connect(live.port(), "Origin: http://evil.example\r\n" + live.bearer(), "", 2000));
        CHECK(client.status() == 403);
    }
    {
        WsLive live;
        ws::Client client;
        CHECK(!client.connect(live.port(), live.bearer(), "chat", 2000));
        CHECK(client.status() == 400);
    }
    {
        WsLive live;
        std::string error;
        std::unique_ptr<TcpConnection> connection = tcpConnectLoopback(live.port(), error);
        CHECK(connection != nullptr);
        const std::string request = "GET /api/v1/ws HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(live.port()) + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n" + live.bearer() + "\r\n" + "{\"type\":\"ping\"}";
        size_t sent = 0;
        while (sent < request.size()) {
            const int wrote = connection->send(request.data() + sent, static_cast<int>(request.size() - sent));
            if (wrote < 0) {
                break;
            }
            sent += static_cast<size_t>(wrote);
        }
        std::string answer;
        for (int i = 0; i < 100 && answer.find("\r\n\r\n") == std::string::npos; ++i) {
            std::vector<TcpPollEntry> entries(1);
            entries[0].connection = connection.get();
            tcpPoll(entries, 20);
            char buffer[2048];
            const int got = connection->receive(buffer, sizeof(buffer));
            if (got > 0) {
                answer.append(buffer, static_cast<size_t>(got));
            } else if (got < 0) {
                break;
            }
        }
        CHECK(answer.compare(0, 12, "HTTP/1.1 400") == 0);
        CHECK(live.server.stats().webSockets == 0);
    }
}

void testLiveReadOnlyAndTimeouts() {
    {
        LiveOptions options;
        options.write = false;
        WsLive live(options);
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello") && message["rights"] == json::array({"read"}));
        CHECK(client.sendText("{\"type\":\"control\",\"id\":1,\"control\":\"master/level\",\"value\":0.5}"));
        CHECK(readType(client, message, "error") && message["code"] == "forbidden");
        CHECK(live.applied.load() == 0);
        CHECK(client.sendText("{\"type\":\"subscribe\",\"topics\":[\"status\"]}"));
        CHECK(readType(client, message, "ack"));
    }
    {
        LiveOptions options;
        options.mainThread = false;
        options.limits.commandSeconds = 0.3;
        WsLive live(options);
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        const double start = nowSeconds();
        CHECK(client.sendText("{\"type\":\"control\",\"id\":\"slow\",\"control\":\"master/level\",\"value\":0.5}"));
        CHECK(readType(client, message, "error", 3000) && message["code"] == "timeout" && message["id"] == "slow");
        CHECK(nowSeconds() - start < 2.0);
        CHECK(live.hub.drain(8, [](const Command& command) { return okResult(command.value); }) == 0);
    }
}

void testLiveReconnect() {
    WsLive live;
    for (int round = 0; round < 12; ++round) {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        CHECK(client.sendText("{\"type\":\"subscribe\",\"topics\":[\"layers\"]}"));
        CHECK(readType(client, message, "state"));
        if (round % 3 == 0) {
            client.sendFrame(ws::Opcode::Close, "");
            ws::Message frame;
            client.read(frame, 500);
        }
    }
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 3.0));
    CHECK(live.server.stats().wsAccepted == 12);

    ws::Client again;
    CHECK(openClient(live, again));
    json message;
    CHECK(readType(again, message, "hello") && message["revision"] == 1);
    live.hub.publish(makeSnap(7, 0.9f));
    CHECK(again.sendText("{\"type\":\"subscribe\",\"topics\":[\"status\"]}"));
    CHECK(readType(again, message, "state") && message["revision"] == 7 && message["seq"] == 1 && message["data"]["masterLevel"] == 0.9);
}

void testLiveAbruptDisconnects() {
    WsLive live;
    for (int i = 0; i < 6; ++i) {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        CHECK(client.sendText("{\"type\":\"subscribe\",\"topics\":[\"controls\"],\"rate\":30}"));
        if (i % 2 == 0) {
            CHECK(client.sendText("{\"type\":\"control\",\"id\":1,\"control\":\"master/level\",\"value\":0.5}"));
        }
        client.close();
    }
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 3.0));
    ws::Client check;
    CHECK(openClient(live, check));
    json message;
    CHECK(readType(check, message, "hello"));
    CHECK(waitUntil([&] { return live.hub.queued() == 0; }, 2.0));
}

void testLiveBadFrames() {
    WsLive live;
    {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        CHECK(client.sendRaw(std::string("\x81\x05hello", 7)));
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 20 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed && client.peerCloseCode() == ws::kCloseProtocol);
    }
    {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        CHECK(client.sendText(std::string(20000, 'a')));
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 20 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed && client.peerCloseCode() == ws::kCloseTooBig);
    }
    {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        std::mt19937 random(3);
        std::string garbage(3000, '\0');
        for (char& c : garbage) {
            c = static_cast<char>(random() & 255);
        }
        client.sendRaw(garbage);
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 20 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed || client.closed());
    }
    {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        for (int i = 0; i < 12; ++i) {
            client.sendText("nonsense");
        }
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 40 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed && client.peerCloseCode() == ws::kClosePolicy);
    }
    {
        ws::Client client;
        CHECK(openClient(live, client));
        json message;
        CHECK(readType(client, message, "hello"));
        CHECK(client.sendFrame(ws::Opcode::Binary, "x"));
        ws::Message frame;
        bool closed = false;
        for (int i = 0; i < 20 && !closed; ++i) {
            closed = client.read(frame, 300) && frame.opcode == ws::Opcode::Close;
        }
        CHECK(closed && client.peerCloseCode() == ws::kCloseUnsupported);
    }
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 3.0));
    ws::Client fine;
    CHECK(openClient(live, fine));
    json message;
    CHECK(readType(fine, message, "hello"));
}

void testLiveSocketLimit() {
    LiveOptions options;
    options.maxWebSockets = 4;
    WsLive live(options);
    std::vector<std::unique_ptr<ws::Client>> clients;
    for (int i = 0; i < 4; ++i) {
        clients.push_back(std::make_unique<ws::Client>());
        CHECK(openClient(live, *clients.back()));
    }
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 4; }, 2.0));
    ws::Client extra;
    CHECK(!openClient(live, extra));
    CHECK(extra.status() == 503);
    json message;
    CHECK(readType(*clients[0], message, "hello"));
    CHECK(clients[1]->sendText("{\"type\":\"ping\"}") && readType(*clients[1], message, "hello") && readType(*clients[1], message, "pong"));
    clients[2]->close();
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 3; }, 3.0));
    ws::Client later;
    CHECK(openClient(live, later));
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 4; }, 2.0));
}

void testLiveRestart() {
    LiveOptions options;
    WsLive live(options);
    ws::Client client;
    CHECK(openClient(live, client));
    json message;
    CHECK(readType(client, message, "hello"));
    CHECK(client.sendText("{\"type\":\"subscribe\",\"topics\":[\"status\"]}"));
    CHECK(readType(client, message, "state"));
    live.server.stop();
    ws::Message frame;
    bool sawClose = false;
    for (int i = 0; i < 20 && !client.closed(); ++i) {
        if (client.read(frame, 200) && frame.opcode == ws::Opcode::Close) {
            sawClose = true;
            break;
        }
    }
    CHECK(sawClose && client.peerCloseCode() == ws::kCloseGoingAway);
    CHECK(live.server.stats().webSockets == 0);
    std::string error;
    CHECK(live.server.start(live.serverConfig, *live.router, error));
    live.router->setPort(live.server.port());
    ws::Client second;
    CHECK(openClient(live, second));
    CHECK(readType(second, message, "hello"));
}

void testLiveStopRightAfterUpgrade() {
    int told = 0;
    for (int round = 0; round < 20; ++round) {
        WsLive live;
        ws::Client client;
        CHECK(openClient(live, client));
        live.server.stop();
        ws::Message frame;
        bool sawClose = false;
        while (!sawClose && client.read(frame, 200)) {
            sawClose = frame.opcode == ws::Opcode::Close;
        }
        if (sawClose && client.peerCloseCode() == ws::kCloseGoingAway) {
            ++told;
        }
    }
    CHECK(told == 20);
}

void testLiveSlowClient() {
    LiveOptions options;
    options.wsPollMs = 2;
    options.limits.maxRate = 1000;
    options.limits.highWaterBytes = 16384;
    options.limits.closeWaterBytes = 262144;
    options.limits.slowSeconds = 0.5;
    options.limits.closeSeconds = 0.5;
    WsLive live(options);

    ws::Client slow;
    CHECK(openClient(live, slow));
    CHECK(slow.sendText("{\"type\":\"subscribe\",\"topics\":[\"controls\",\"controls:layer/\",\"controls:master/\"],\"rate\":1000}"));

    ws::Client healthy;
    CHECK(openClient(live, healthy));
    CHECK(healthy.sendText("{\"type\":\"subscribe\",\"topics\":[\"status\"],\"rate\":30}"));

    std::atomic<bool> stopPublisher{false};
    std::thread publisher([&] {
        std::uint64_t revision = 2;
        while (!stopPublisher.load()) {
            live.hub.publish(makeSnap(revision, 0.1f + static_cast<float>(revision % 7) / 10.0f, 4 + static_cast<int>(revision % 6)));
            ++revision;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });

    std::vector<double> latencies;
    json message;
    bool healthyOk = true;
    const double start = nowSeconds();
    while (nowSeconds() - start < 12.0 && live.server.stats().wsSlowClosed == 0) {
        const double sent = nowSeconds();
        healthy.sendText("{\"type\":\"ping\",\"id\":\"l\"}");
        if (!readUntil(healthy, message, [](const json& m) { return m.value("type", "") == "pong"; }, 2000)) {
            healthyOk = false;
            break;
        }
        latencies.push_back(nowSeconds() - sent);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    const bool slowClosed = waitUntil([&] { return live.server.stats().wsSlowClosed >= 1; }, 6.0);
    stopPublisher = true;
    publisher.join();
    CHECK(slowClosed);
    CHECK(healthyOk && latencies.size() > 5);
    std::sort(latencies.begin(), latencies.end());
    CHECK(!latencies.empty() && latencies[latencies.size() * 99 / 100 >= latencies.size() ? latencies.size() - 1 : latencies.size() * 99 / 100] < 1.0);
    CHECK(healthy.sendText("{\"type\":\"ping\",\"id\":\"after\"}"));
    CHECK(readUntil(healthy, message, [](const json& m) { return m.value("id", "") == "after"; }, 2000));
    CHECK(live.server.stats().webSockets <= 2);
}

struct ClientResult {
    bool connected = false;
    bool converged = false;
    bool continuous = true;
    std::uint64_t messages = 0;
    std::uint64_t bytes = 0;
    double maxGap = 0.0;
    std::map<std::string, double> values;
};

void runLoadClient(int port, const std::string& bearer, float finalLevel, int finalPattern, ClientResult& result, std::atomic<bool>& go) {
    ws::Client client;
    if (!client.connect(port, bearer, "nyrexvj.v1", 3000)) {
        return;
    }
    result.connected = true;
    client.sendText("{\"type\":\"subscribe\",\"topics\":[\"controls\",\"status\"],\"rate\":30}");
    std::map<std::string, std::uint64_t> lastSeq;
    const double expectedStatus = finalLevel;
    bool statusDone = false;
    bool controlsDone = false;
    double last = nowSeconds();
    const double end = nowSeconds() + 25.0;
    while (nowSeconds() < end && !(statusDone && controlsDone && go.load())) {
        std::string text;
        if (!client.readText(text, 200)) {
            if (client.closed()) {
                break;
            }
            continue;
        }
        const double at = nowSeconds();
        result.maxGap = std::max(result.maxGap, at - last);
        last = at;
        ++result.messages;
        result.bytes += text.size();
        const json message = json::parse(text, nullptr, false);
        if (message.is_discarded()) {
            result.continuous = false;
            break;
        }
        const std::string type = message.value("type", "");
        if (type != "state" && type != "delta") {
            continue;
        }
        const std::string topic = message.value("topic", "");
        const std::uint64_t seq = message.value("seq", std::uint64_t(0));
        const auto found = lastSeq.find(topic);
        if (found != lastSeq.end() && seq != found->second + 1) {
            result.continuous = false;
        }
        lastSeq[topic] = seq;
        if (topic == "controls") {
            if (type == "state") {
                result.values.clear();
                for (const auto& entry : message["data"].items()) {
                    result.values[entry.key()] = entry.value().get<double>();
                }
            } else {
                for (const auto& entry : message["changes"].items()) {
                    result.values[entry.key()] = entry.value().get<double>();
                }
            }
            const auto level = result.values.find("master/level");
            controlsDone = level != result.values.end() && std::abs(level->second - finalLevel) < 1e-3;
            if (controlsDone) {
                const std::vector<float> expected = makeSnap(1, finalLevel, finalPattern)->controlValues;
                for (size_t i = 0; i < controlTargets().size() && controlsDone; ++i) {
                    if (deepEffectTarget(controlTargets()[i])) {
                        continue;
                    }
                    const auto entry = result.values.find(controlTargets()[i].id);
                    controlsDone = entry != result.values.end() && std::abs(entry->second - expected[i]) < 1e-3;
                }
            }
        } else if (topic == "status") {
            const json& node = type == "state" ? message["data"] : message["changes"];
            if (node.contains("masterLevel")) {
                statusDone = std::abs(node["masterLevel"].get<double>() - expectedStatus) < 1e-3;
            }
        }
    }
    result.converged = statusDone && controlsDone;
    client.sendFrame(ws::Opcode::Close, "");
}

void testLiveLoad() {
    LiveOptions options;
    options.wsPollMs = 5;
    WsLive live(options);
    constexpr int kClients = 12;
    constexpr float kFinalLevel = 0.625f;
    constexpr int kFinalPattern = 9;
    std::vector<ClientResult> results(kClients);
    std::vector<std::thread> threads;
    std::atomic<bool> go{false};
    for (int i = 0; i < kClients; ++i) {
        threads.emplace_back(runLoadClient, live.port(), live.bearer(), kFinalLevel, kFinalPattern, std::ref(results[static_cast<size_t>(i)]), std::ref(go));
    }
    CHECK(waitUntil([&] { return live.server.stats().webSockets == kClients; }, 5.0));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::uint64_t revision = 2;
    for (int step = 0; step < 300; ++step) {
        live.hub.publish(makeSnap(revision, 0.05f + static_cast<float>(revision % 10) / 20.0f, 3 + static_cast<int>(revision % 6)));
        ++revision;
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    live.hub.publish(makeSnap(revision, kFinalLevel, kFinalPattern));
    go = true;
    for (std::thread& thread : threads) {
        thread.join();
    }
    std::uint64_t messages = 0;
    for (const ClientResult& result : results) {
        CHECK(result.connected);
        CHECK(result.converged);
        CHECK(result.continuous);
        CHECK(result.messages > 10);
        messages += result.messages;
    }
    CHECK(messages > static_cast<std::uint64_t>(kClients) * 10);
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 5.0));
}

void testLiveHandshakeRate() {
    LiveOptions options;
    options.fastLimiter = false;
    WsLive live(options);
    int limited = 0;
    int accepted = 0;
    for (int i = 0; i < 160; ++i) {
        ws::Client client;
        if (client.connect(live.port(), live.bearer(), "", 2000)) {
            ++accepted;
        } else if (client.status() == 429) {
            ++limited;
        }
        client.close();
    }
    CHECK(limited > 0 && accepted > 20);
    CHECK(waitUntil([&] { return live.server.stats().webSockets == 0; }, 5.0));
}

}

int main() {
    testSha1AndBase64();
    testUtf8();
    testFrameParserBasics();
    testFrameParserErrors();
    testFrameParserSplits();
    testFrameParserFuzz();
    testEncode();
    testSessionHello();
    testSessionAuth();
    testSessionSubscribe();
    testSessionSubscribeLimits();
    testSessionDeltas();
    testSessionLayerAndDeckDeltas();
    testSessionResync();
    testSessionControl();
    testSessionPing();
    testSessionKeepAlive();
    testSessionRateLimit();
    testSessionInvalidRun();
    testSessionFrameErrors();
    testSessionClose();
    testSessionBackpressure();
    testSessionPartialConsume();
    testRouterUpgrade();
    testLiveBasics();
    testLiveAuth();
    testLiveAuthTimeout();
    testLiveRefusals();
    testLiveReadOnlyAndTimeouts();
    testLiveReconnect();
    testLiveAbruptDisconnects();
    testLiveBadFrames();
    testLiveSocketLimit();
    testLiveRestart();
    testLiveStopRightAfterUpgrade();
    testLiveSlowClient();
    testLiveLoad();
    testLiveHandshakeRate();
    return testing::finish();
}
