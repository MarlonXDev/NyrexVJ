#include "core/plugin_worker_protocol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj::worker {

namespace {

class Writer {
public:
    void u8(uint8_t value) { bytes_.push_back(value); }

    void u16(uint16_t value) {
        u8(static_cast<uint8_t>(value & 0xFFu));
        u8(static_cast<uint8_t>((value >> 8) & 0xFFu));
    }

    void u32(uint32_t value) {
        u16(static_cast<uint16_t>(value & 0xFFFFu));
        u16(static_cast<uint16_t>((value >> 16) & 0xFFFFu));
    }

    void u64(uint64_t value) {
        u32(static_cast<uint32_t>(value & 0xFFFFFFFFull));
        u32(static_cast<uint32_t>((value >> 32) & 0xFFFFFFFFull));
    }

    void f32(float value) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }

    void f64(double value) {
        uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u64(bits);
    }

    void text(const std::string& value, size_t limit) {
        const size_t length = std::min(value.size(), limit);
        u16(static_cast<uint16_t>(length));
        bytes_.insert(bytes_.end(), value.begin(), value.begin() + static_cast<std::ptrdiff_t>(length));
    }

    std::vector<uint8_t> take() { return std::move(bytes_); }

private:
    std::vector<uint8_t> bytes_;
};

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}

    uint8_t u8() {
        if (position_ + 1 > bytes_.size()) {
            ok_ = false;
            return 0;
        }
        return bytes_[position_++];
    }

    uint16_t u16() {
        const uint16_t low = u8();
        const uint16_t high = u8();
        return static_cast<uint16_t>(low | (high << 8));
    }

    uint32_t u32() {
        const uint32_t low = u16();
        const uint32_t high = u16();
        return low | (high << 16);
    }

    uint64_t u64() {
        const uint64_t low = u32();
        const uint64_t high = u32();
        return low | (high << 32);
    }

    float f32() {
        const uint32_t bits = u32();
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    double f64() {
        const uint64_t bits = u64();
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    std::string text(size_t limit) {
        const size_t length = u16();
        if (length > limit || position_ + length > bytes_.size()) {
            ok_ = false;
            return std::string();
        }
        std::string value(reinterpret_cast<const char*>(bytes_.data() + position_), length);
        position_ += length;
        return value;
    }

    bool finished() const { return ok_ && position_ == bytes_.size(); }

private:
    const std::vector<uint8_t>& bytes_;
    size_t position_ = 0;
    bool ok_ = true;
};

uint32_t readLe32(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) | (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

uint16_t readLe16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0] | (data[1] << 8));
}

void writeLe32(uint8_t* data, uint32_t value) {
    data[0] = static_cast<uint8_t>(value & 0xFFu);
    data[1] = static_cast<uint8_t>((value >> 8) & 0xFFu);
    data[2] = static_cast<uint8_t>((value >> 16) & 0xFFu);
    data[3] = static_cast<uint8_t>((value >> 24) & 0xFFu);
}

void writeLe16(uint8_t* data, uint16_t value) {
    data[0] = static_cast<uint8_t>(value & 0xFFu);
    data[1] = static_cast<uint8_t>((value >> 8) & 0xFFu);
}

constexpr uint32_t kMaxErrorKind = static_cast<uint32_t>(PluginErrorKind::Crash);

}

std::string pathToText(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

std::filesystem::path pathFromText(const std::string& text) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

bool validMessageType(uint16_t value) {
    return value >= static_cast<uint16_t>(MessageType::Hello) && value <= static_cast<uint16_t>(MessageType::EffectReply);
}

const char* messageTypeName(MessageType type) {
    switch (type) {
    case MessageType::Hello:
        return "hello";
    case MessageType::HelloReply:
        return "hello reply";
    case MessageType::Create:
        return "create";
    case MessageType::CreateReply:
        return "create reply";
    case MessageType::CallModulation:
        return "modulation call";
    case MessageType::CallFrame:
        return "frame call";
    case MessageType::CallReply:
        return "call reply";
    case MessageType::Destroy:
        return "destroy";
    case MessageType::DestroyReply:
        return "destroy reply";
    case MessageType::Shutdown:
        return "shutdown";
    case MessageType::Log:
        return "log";
    case MessageType::DescribeSource:
        return "describe source";
    case MessageType::DescribeSourceReply:
        return "describe source reply";
    case MessageType::CallSync:
        return "sync call";
    case MessageType::SyncReply:
        return "sync reply";
    case MessageType::SetParameter:
        return "set parameter";
    case MessageType::CallEffect:
        return "effect call";
    case MessageType::EffectReply:
        return "effect reply";
    }
    return "unknown";
}

std::vector<uint8_t> encodeMessage(MessageType type, uint32_t sequence, const std::vector<uint8_t>& payload, uint16_t protocol) {
    const size_t length = std::min(payload.size(), kMaxPayload);
    std::vector<uint8_t> out(kHeaderBytes + length);
    writeLe32(out.data(), kMagic);
    writeLe16(out.data() + 4, protocol);
    writeLe16(out.data() + 6, static_cast<uint16_t>(type));
    writeLe32(out.data() + 8, static_cast<uint32_t>(length));
    writeLe32(out.data() + 12, sequence);
    if (length > 0) {
        std::memcpy(out.data() + kHeaderBytes, payload.data(), length);
    }
    return out;
}

void StreamDecoder::feed(const uint8_t* data, size_t size) {
    if (failed_ || data == nullptr || size == 0) {
        return;
    }
    if (start_ > 0 && start_ >= buffer_.size() / 2) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(start_));
        start_ = 0;
    }
    buffer_.insert(buffer_.end(), data, data + size);
}

DecodeStatus StreamDecoder::next(Message& out) {
    if (failed_) {
        return DecodeStatus::Bad;
    }
    const size_t available = buffer_.size() - start_;
    if (available < kHeaderBytes) {
        return DecodeStatus::NeedMore;
    }
    const uint8_t* head = buffer_.data() + start_;
    if (readLe32(head) != kMagic) {
        failed_ = true;
        error_ = "the message does not start with the protocol marker";
        return DecodeStatus::Bad;
    }
    const uint16_t protocol = readLe16(head + 4);
    foundProtocol_ = protocol;
    if (protocol != protocol_) {
        failed_ = true;
        error_ = "protocol " + std::to_string(protocol) + " instead of " + std::to_string(protocol_);
        return DecodeStatus::Bad;
    }
    const uint16_t type = readLe16(head + 6);
    if (!validMessageType(type)) {
        failed_ = true;
        error_ = "unknown message type " + std::to_string(type);
        return DecodeStatus::Bad;
    }
    const uint32_t length = readLe32(head + 8);
    if (length > kMaxPayload) {
        failed_ = true;
        error_ = "a message of " + std::to_string(length) + " bytes is over the limit of " + std::to_string(kMaxPayload);
        return DecodeStatus::Bad;
    }
    if (available < kHeaderBytes + length) {
        return DecodeStatus::NeedMore;
    }
    out.type = static_cast<MessageType>(type);
    out.sequence = readLe32(head + 12);
    out.payload.assign(head + kHeaderBytes, head + kHeaderBytes + length);
    start_ += kHeaderBytes + length;
    if (start_ == buffer_.size()) {
        buffer_.clear();
        start_ = 0;
    }
    return DecodeStatus::Message;
}

std::vector<uint8_t> encode(const HelloRequest& message) {
    Writer w;
    w.u32(message.apiMajor);
    w.u32(message.apiMinor);
    w.u32(static_cast<uint32_t>(message.mode));
    w.u32(message.width);
    w.u32(message.height);
    w.u32(message.maxInstances);
    w.u32(message.inputImage);
    w.text(message.pluginId, kMaxPluginIdLength);
    w.text(message.library, kMaxPath);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, HelloRequest& out) {
    Reader r(payload);
    HelloRequest value;
    value.apiMajor = r.u32();
    value.apiMinor = r.u32();
    const uint32_t mode = r.u32();
    value.width = r.u32();
    value.height = r.u32();
    value.maxInstances = r.u32();
    value.inputImage = r.u32();
    value.pluginId = r.text(kMaxPluginIdLength);
    value.library = r.text(kMaxPath);
    if (!r.finished() || mode > static_cast<uint32_t>(Mode::Run) || value.inputImage > 1u) {
        return false;
    }
    value.mode = static_cast<Mode>(mode);
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const HelloReply& message) {
    Writer w;
    w.u8(message.ok ? 1 : 0);
    w.u32(message.kind);
    w.text(message.error, kMaxText);
    const plugintable::RawDescription& d = message.description;
    w.u32(d.apiMajor);
    w.u32(d.apiMinor);
    w.text(d.id, kMaxPluginIdLength + 1);
    w.text(d.name, kMaxPluginNameLength + 1);
    w.text(d.version, 32);
    w.u8(static_cast<uint8_t>(std::min<size_t>(message.sourceCount, kMaxSources)));
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, HelloReply& out) {
    Reader r(payload);
    HelloReply value;
    value.ok = r.u8() == 1;
    value.kind = r.u32();
    value.error = r.text(kMaxText);
    plugintable::RawDescription& d = value.description;
    d.apiMajor = r.u32();
    d.apiMinor = r.u32();
    d.id = r.text(kMaxPluginIdLength + 1);
    d.name = r.text(kMaxPluginNameLength + 1);
    d.version = r.text(32);
    value.sourceCount = r.u8();
    if (value.sourceCount > kMaxSources) {
        return false;
    }
    if (!r.finished() || value.kind > kMaxErrorKind) {
        return false;
    }
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const CreateRequest& message) {
    Writer w;
    w.u32(message.sourceIndex);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, CreateRequest& out) {
    Reader r(payload);
    CreateRequest value;
    value.sourceIndex = r.u32();
    if (!r.finished()) {
        return false;
    }
    out = value;
    return true;
}

std::vector<uint8_t> encode(const CreateReply& message) {
    Writer w;
    w.u8(message.ok ? 1 : 0);
    w.text(message.pluginError, kMaxText);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, CreateReply& out) {
    Reader r(payload);
    CreateReply value;
    value.ok = r.u8() == 1;
    value.pluginError = r.text(kMaxText);
    if (!r.finished()) {
        return false;
    }
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const CallRequest& message) {
    Writer w;
    w.f64(message.time);
    w.f64(message.delta);
    w.f32(message.snapshot.bass);
    w.f32(message.snapshot.mid);
    w.f32(message.snapshot.high);
    w.f32(message.snapshot.level);
    w.f32(message.snapshot.kick);
    w.f64(message.snapshot.beat);
    w.f32(message.snapshot.bpm);
    w.u32(message.snapshot.beatsPerBar);
    for (float value : message.parameters) {
        w.f32(value);
    }
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, CallRequest& out) {
    Reader r(payload);
    CallRequest value;
    value.time = r.f64();
    value.delta = r.f64();
    value.snapshot.bass = r.f32();
    value.snapshot.mid = r.f32();
    value.snapshot.high = r.f32();
    value.snapshot.level = r.f32();
    value.snapshot.kick = r.f32();
    value.snapshot.beat = r.f64();
    value.snapshot.bpm = r.f32();
    value.snapshot.beatsPerBar = r.u32();
    for (float& parameter : value.parameters) {
        parameter = r.f32();
    }
    if (!r.finished()) {
        return false;
    }
    out = value;
    return true;
}

std::vector<uint8_t> encode(const CallReply& message) {
    Writer w;
    w.u32(static_cast<uint32_t>(message.status));
    w.f32(message.value);
    w.u32(message.callMicros);
    w.text(message.pluginError, kMaxText);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, CallReply& out) {
    Reader r(payload);
    CallReply value;
    const uint32_t status = r.u32();
    value.value = r.f32();
    value.callMicros = r.u32();
    value.pluginError = r.text(kMaxText);
    if (!r.finished() || status > static_cast<uint32_t>(CallStatus::Exception)) {
        return false;
    }
    value.status = static_cast<CallStatus>(status);
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const LogMessage& message) {
    Writer w;
    w.u32(message.level);
    w.text(message.text, plugintable::kMaxLogLength);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, LogMessage& out) {
    Reader r(payload);
    LogMessage value;
    value.level = r.u32();
    value.text = r.text(plugintable::kMaxLogLength);
    if (!r.finished()) {
        return false;
    }
    out = std::move(value);
    return true;
}

namespace {

void writeParam(Writer& w, const PluginParamDesc& p) {
    w.text(p.id, kPluginMaxParamId + 1);
    w.text(p.name, kPluginMaxParamName + 1);
    w.u32(static_cast<uint32_t>(p.type));
    w.f64(p.minimum);
    w.f64(p.maximum);
    w.f64(p.defaultNumber);
    w.text(p.defaultText, kPluginMaxStringValue + 1);
    w.u8(static_cast<uint8_t>(std::min(p.options.size(), kPluginMaxEnumOptions + 1)));
    for (size_t i = 0; i < p.options.size() && i <= kPluginMaxEnumOptions; ++i) {
        w.text(p.options[i], kPluginMaxOptionName + 1);
    }
    w.text(p.unit, kPluginMaxParamUnit + 1);
    w.text(p.description, kPluginMaxParamDescription + 1);
}

bool readParam(Reader& r, PluginParamDesc& p) {
    p.id = r.text(kPluginMaxParamId + 1);
    p.name = r.text(kPluginMaxParamName + 1);
    p.type = static_cast<PluginParamType>(r.u32());
    p.minimum = r.f64();
    p.maximum = r.f64();
    p.defaultNumber = r.f64();
    p.defaultText = r.text(kPluginMaxStringValue + 1);
    const size_t options = r.u8();
    if (options > kPluginMaxEnumOptions + 1) {
        return false;
    }
    for (size_t i = 0; i < options; ++i) {
        p.options.push_back(r.text(kPluginMaxOptionName + 1));
    }
    p.unit = r.text(kPluginMaxParamUnit + 1);
    p.description = r.text(kPluginMaxParamDescription + 1);
    return true;
}

void writeSyncState(Writer& w, const PluginSyncState& s) {
    w.u32(s.status);
    w.u32(s.flags);
    w.u32(s.participants);
    w.f64(s.bpm);
    w.f64(s.beat);
    w.f64(s.quantum);
    w.f64(s.age);
    w.u32(s.playing);
}

void readSyncState(Reader& r, PluginSyncState& s) {
    s.status = r.u32();
    s.flags = r.u32();
    s.participants = r.u32();
    s.bpm = r.f64();
    s.beat = r.f64();
    s.quantum = r.f64();
    s.age = r.f64();
    s.playing = r.u32();
}

}

std::vector<uint8_t> encode(const DescribeSourceRequest& message) {
    Writer w;
    w.u32(message.sourceIndex);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, DescribeSourceRequest& out) {
    Reader r(payload);
    DescribeSourceRequest value;
    value.sourceIndex = r.u32();
    if (!r.finished()) {
        return false;
    }
    out = value;
    return true;
}

std::vector<uint8_t> encode(const DescribeSourceReply& message) {
    Writer w;
    w.u8(message.ok ? 1 : 0);
    const plugintable::RawSource& s = message.source;
    w.text(s.id, kMaxPluginIdLength + 1);
    w.text(s.name, kMaxPluginNameLength + 1);
    w.u32(s.kind);
    w.u32(s.parameterCount);
    w.u8(s.typed ? 1 : 0);
    if (s.typed) {
        w.u8(static_cast<uint8_t>(std::min(s.params.size(), kPluginMaxParametersTyped + 1)));
        for (size_t i = 0; i < s.params.size() && i <= kPluginMaxParametersTyped; ++i) {
            writeParam(w, s.params[i]);
        }
    } else {
        for (int p = 0; p < kPluginParameters; ++p) {
            w.text(s.parameterNames[static_cast<size_t>(p)], 25);
        }
    }
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, DescribeSourceReply& out) {
    Reader r(payload);
    DescribeSourceReply value;
    value.ok = r.u8() == 1;
    plugintable::RawSource& s = value.source;
    s.id = r.text(kMaxPluginIdLength + 1);
    s.name = r.text(kMaxPluginNameLength + 1);
    s.kind = r.u32();
    s.parameterCount = r.u32();
    s.typed = r.u8() == 1;
    if (s.typed) {
        const size_t count = r.u8();
        if (count > kPluginMaxParametersTyped + 1) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            PluginParamDesc param;
            if (!readParam(r, param)) {
                return false;
            }
            s.params.push_back(std::move(param));
        }
    } else {
        for (int p = 0; p < kPluginParameters; ++p) {
            s.parameterNames[static_cast<size_t>(p)] = r.text(25);
        }
    }
    if (!r.finished()) {
        return false;
    }
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const SyncCall& message) {
    Writer w;
    const std::vector<uint8_t> call = encode(message.call);
    w.u16(static_cast<uint16_t>(call.size()));
    std::vector<uint8_t> head = w.take();
    head.insert(head.end(), call.begin(), call.end());
    Writer q;
    q.u32(message.request.flags);
    q.f64(message.request.time);
    q.f64(message.request.delta);
    q.f64(message.request.hostBpm);
    q.f64(message.request.quantum);
    q.f64(message.request.setBpm);
    q.u32(message.request.setPlaying);
    const std::vector<uint8_t> tail = q.take();
    head.insert(head.end(), tail.begin(), tail.end());
    return head;
}

bool decode(const std::vector<uint8_t>& payload, SyncCall& out) {
    if (payload.size() < 2) {
        return false;
    }
    const size_t callBytes = static_cast<size_t>(payload[0]) | (static_cast<size_t>(payload[1]) << 8);
    if (2 + callBytes > payload.size()) {
        return false;
    }
    SyncCall value;
    const std::vector<uint8_t> call(payload.begin() + 2, payload.begin() + 2 + static_cast<std::ptrdiff_t>(callBytes));
    if (!decode(call, value.call)) {
        return false;
    }
    const std::vector<uint8_t> rest(payload.begin() + 2 + static_cast<std::ptrdiff_t>(callBytes), payload.end());
    Reader r(rest);
    value.request.flags = r.u32();
    value.request.time = r.f64();
    value.request.delta = r.f64();
    value.request.hostBpm = r.f64();
    value.request.quantum = r.f64();
    value.request.setBpm = r.f64();
    value.request.setPlaying = r.u32();
    if (!r.finished()) {
        return false;
    }
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const SyncReply& message) {
    Writer w;
    w.u32(static_cast<uint32_t>(message.status));
    w.u32(message.callMicros);
    w.text(message.pluginError, kMaxText);
    writeSyncState(w, message.state);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, SyncReply& out) {
    Reader r(payload);
    SyncReply value;
    const uint32_t status = r.u32();
    value.callMicros = r.u32();
    value.pluginError = r.text(kMaxText);
    readSyncState(r, value.state);
    if (!r.finished() || status > static_cast<uint32_t>(CallStatus::Exception)) {
        return false;
    }
    value.status = static_cast<CallStatus>(status);
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const SetParameterRequest& message) {
    Writer w;
    w.u32(message.parameterIndex);
    w.u32(message.type);
    w.f64(message.number);
    w.text(message.text, kPluginMaxStringValue);
    return w.take();
}

bool decode(const std::vector<uint8_t>& payload, SetParameterRequest& out) {
    Reader r(payload);
    SetParameterRequest value;
    value.parameterIndex = r.u32();
    value.type = r.u32();
    value.number = r.f64();
    value.text = r.text(kPluginMaxStringValue);
    if (!r.finished()) {
        return false;
    }
    out = std::move(value);
    return true;
}

std::vector<uint8_t> encode(const EffectCall& message) {
    Writer w;
    const std::vector<uint8_t> call = encode(message.call);
    w.u16(static_cast<uint16_t>(call.size()));
    w.u32(message.width);
    w.u32(message.height);
    std::vector<uint8_t> out = w.take();
    out.insert(out.end(), call.begin(), call.end());
    return out;
}

bool decode(const std::vector<uint8_t>& payload, EffectCall& out) {
    if (payload.size() < 10) {
        return false;
    }
    const size_t callBytes = static_cast<size_t>(payload[0]) | (static_cast<size_t>(payload[1]) << 8);
    const std::vector<uint8_t> head(payload.begin() + 2, payload.begin() + 10);
    Reader r(head);
    EffectCall value;
    value.width = r.u32();
    value.height = r.u32();
    if (!r.finished() || 10 + callBytes != payload.size()) {
        return false;
    }
    const std::vector<uint8_t> call(payload.begin() + 10, payload.end());
    if (!decode(call, value.call)) {
        return false;
    }
    out = std::move(value);
    return true;
}

}
