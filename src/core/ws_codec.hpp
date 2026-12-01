#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

namespace nvj::ws {

constexpr size_t kMaxControlPayload = 125;
constexpr uint16_t kCloseNormal = 1000;
constexpr uint16_t kCloseGoingAway = 1001;
constexpr uint16_t kCloseProtocol = 1002;
constexpr uint16_t kCloseUnsupported = 1003;
constexpr uint16_t kCloseInvalidData = 1007;
constexpr uint16_t kClosePolicy = 1008;
constexpr uint16_t kCloseTooBig = 1009;
constexpr uint16_t kCloseInternal = 1011;
constexpr uint16_t kCloseTryAgain = 1013;

enum class Opcode : std::uint8_t { Continuation = 0, Text = 1, Binary = 2, Close = 8, Ping = 9, Pong = 10 };

std::string sha1(const std::string& data);
std::string base64Encode(const std::string& data);
bool base64Decode(const std::string& text, std::string& data);
bool validClientKey(const std::string& key);
std::string acceptKey(const std::string& clientKey);
bool validUtf8(const char* data, size_t size);
bool validCloseCode(std::uint16_t code);

struct Message {
    Opcode opcode = Opcode::Text;
    std::string payload;
};

class FrameParser {
public:
    explicit FrameParser(size_t maxMessageBytes = 16384, bool requireMask = true);

    bool feed(const char* data, size_t size);
    bool next(Message& message);
    bool failed() const { return failed_; }
    std::uint16_t closeCode() const { return closeCode_; }
    const std::string& error() const { return error_; }
    size_t buffered() const { return buffer_.size() + message_.size(); }
    size_t pending() const { return ready_.size(); }

private:
    enum class Stage { Header, Length16, Length64, Mask, Payload };

    bool fail(std::uint16_t code, const char* text);
    bool parse();
    bool finishFrame();

    size_t maxMessageBytes_;
    bool requireMask_;
    bool failed_ = false;
    std::uint16_t closeCode_ = 0;
    std::string error_;
    std::string buffer_;
    Stage stage_ = Stage::Header;
    bool fin_ = false;
    Opcode opcode_ = Opcode::Text;
    bool masked_ = false;
    std::uint64_t length_ = 0;
    unsigned char mask_[4] = {0, 0, 0, 0};
    std::string payload_;
    bool fragmenting_ = false;
    Opcode fragmentOpcode_ = Opcode::Text;
    std::string message_;
    std::deque<Message> ready_;
};

std::string encodeFrame(Opcode opcode, const std::string& payload);
std::string encodeClose(std::uint16_t code, const std::string& reason);
bool decodeClose(const std::string& payload, std::uint16_t& code, std::string& reason);
std::string maskFrame(Opcode opcode, const std::string& payload, const unsigned char mask[4]);

}
