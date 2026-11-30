#pragma once

#include "core/plugin_host.hpp"
#include "core/plugin_table.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj::worker {

constexpr uint32_t kMagic = 0x4A57564Eu;
constexpr uint16_t kProtocolVersion = 1;
constexpr size_t kHeaderBytes = 16;
constexpr size_t kMaxPayload = 8192;
constexpr size_t kMaxText = 200;
constexpr size_t kMaxPath = 1024;
constexpr size_t kMaxSources = 8;

enum class MessageType : uint16_t {
    Hello = 1,
    HelloReply = 2,
    Create = 3,
    CreateReply = 4,
    CallModulation = 5,
    CallFrame = 6,
    CallReply = 7,
    Destroy = 8,
    DestroyReply = 9,
    Shutdown = 10,
    Log = 11
};

std::string pathToText(const std::filesystem::path& path);
std::filesystem::path pathFromText(const std::string& text);

bool validMessageType(uint16_t value);
const char* messageTypeName(MessageType type);

struct Message {
    MessageType type = MessageType::Shutdown;
    uint32_t sequence = 0;
    std::vector<uint8_t> payload;
};

std::vector<uint8_t> encodeMessage(MessageType type, uint32_t sequence, const std::vector<uint8_t>& payload, uint16_t protocol = kProtocolVersion);

enum class DecodeStatus { NeedMore, Message, Bad };

class StreamDecoder {
public:
    explicit StreamDecoder(uint16_t protocol = kProtocolVersion) : protocol_(protocol) {}

    void feed(const uint8_t* data, size_t size);
    DecodeStatus next(Message& out);
    bool failed() const { return failed_; }
    const std::string& error() const { return error_; }
    uint32_t foundProtocol() const { return foundProtocol_; }
    size_t buffered() const { return buffer_.size() - start_; }

private:
    uint16_t protocol_;
    std::vector<uint8_t> buffer_;
    size_t start_ = 0;
    bool failed_ = false;
    std::string error_;
    uint32_t foundProtocol_ = 0;
};

enum class Mode : uint32_t { Describe = 0, Run = 1 };

struct HelloRequest {
    uint32_t apiMajor = 0;
    uint32_t apiMinor = 0;
    Mode mode = Mode::Describe;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t maxInstances = 0;
    std::string pluginId;
    std::string library;
};

struct HelloReply {
    bool ok = false;
    uint32_t kind = 0;
    std::string error;
    plugintable::RawDescription description;
};

struct CreateRequest {
    uint32_t sourceIndex = 0;
};

struct CreateReply {
    bool ok = false;
    std::string pluginError;
};

struct CallRequest {
    double time = 0.0;
    double delta = 0.0;
    PluginHostSnapshot snapshot;
    std::array<float, kPluginParameters> parameters{};
};

enum class CallStatus : uint32_t { Ok = 0, Failed = 1, BadImage = 2, Guard = 3, Exception = 4 };

struct CallReply {
    CallStatus status = CallStatus::Failed;
    float value = 0.0f;
    uint32_t callMicros = 0;
    std::string pluginError;
};

struct LogMessage {
    uint32_t level = 0;
    std::string text;
};

std::vector<uint8_t> encode(const HelloRequest& message);
std::vector<uint8_t> encode(const HelloReply& message);
std::vector<uint8_t> encode(const CreateRequest& message);
std::vector<uint8_t> encode(const CreateReply& message);
std::vector<uint8_t> encode(const CallRequest& message);
std::vector<uint8_t> encode(const CallReply& message);
std::vector<uint8_t> encode(const LogMessage& message);

bool decode(const std::vector<uint8_t>& payload, HelloRequest& out);
bool decode(const std::vector<uint8_t>& payload, HelloReply& out);
bool decode(const std::vector<uint8_t>& payload, CreateRequest& out);
bool decode(const std::vector<uint8_t>& payload, CreateReply& out);
bool decode(const std::vector<uint8_t>& payload, CallRequest& out);
bool decode(const std::vector<uint8_t>& payload, CallReply& out);
bool decode(const std::vector<uint8_t>& payload, LogMessage& out);

}
