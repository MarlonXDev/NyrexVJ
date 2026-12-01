#include "core/ws_codec.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace nvj::ws {

namespace {

std::uint32_t rotateLeft(std::uint32_t value, int bits) {
    return (value << bits) | (value >> (32 - bits));
}

void sha1Block(std::array<std::uint32_t, 5>& state, const unsigned char* block) {
    std::uint32_t w[80];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<std::uint32_t>(block[i * 4]) << 24) | (static_cast<std::uint32_t>(block[i * 4 + 1]) << 16) |
               (static_cast<std::uint32_t>(block[i * 4 + 2]) << 8) | static_cast<std::uint32_t>(block[i * 4 + 3]);
    }
    for (int i = 16; i < 80; ++i) {
        w[i] = rotateLeft(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    std::uint32_t e = state[4];
    for (int i = 0; i < 80; ++i) {
        std::uint32_t f = 0;
        std::uint32_t k = 0;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        const std::uint32_t temp = rotateLeft(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotateLeft(b, 30);
        b = a;
        a = temp;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

const char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int base64Value(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

bool knownOpcode(unsigned value) {
    return value <= 2 || (value >= 8 && value <= 10);
}

}

std::string sha1(const std::string& data) {
    std::array<std::uint32_t, 5> state = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    const unsigned char* bytes = reinterpret_cast<const unsigned char*>(data.data());
    size_t offset = 0;
    while (data.size() - offset >= 64) {
        sha1Block(state, bytes + offset);
        offset += 64;
    }
    unsigned char tail[128] = {};
    const size_t rest = data.size() - offset;
    if (rest > 0) {
        std::memcpy(tail, bytes + offset, rest);
    }
    tail[rest] = 0x80;
    const size_t tailSize = rest + 1 + 8 <= 64 ? 64 : 128;
    const std::uint64_t bits = static_cast<std::uint64_t>(data.size()) * 8u;
    for (int i = 0; i < 8; ++i) {
        tail[tailSize - 1 - static_cast<size_t>(i)] = static_cast<unsigned char>(bits >> (8 * i));
    }
    sha1Block(state, tail);
    if (tailSize == 128) {
        sha1Block(state, tail + 64);
    }
    std::string out(20, '\0');
    for (size_t i = 0; i < 5; ++i) {
        out[i * 4] = static_cast<char>(state[i] >> 24);
        out[i * 4 + 1] = static_cast<char>(state[i] >> 16);
        out[i * 4 + 2] = static_cast<char>(state[i] >> 8);
        out[i * 4 + 3] = static_cast<char>(state[i]);
    }
    return out;
}

std::string base64Encode(const std::string& data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    size_t i = 0;
    while (i + 2 < data.size()) {
        const unsigned value = (static_cast<unsigned char>(data[i]) << 16) | (static_cast<unsigned char>(data[i + 1]) << 8) | static_cast<unsigned char>(data[i + 2]);
        out += kBase64[(value >> 18) & 63];
        out += kBase64[(value >> 12) & 63];
        out += kBase64[(value >> 6) & 63];
        out += kBase64[value & 63];
        i += 3;
    }
    if (i + 1 == data.size()) {
        const unsigned value = static_cast<unsigned char>(data[i]) << 16;
        out += kBase64[(value >> 18) & 63];
        out += kBase64[(value >> 12) & 63];
        out += "==";
    } else if (i + 2 == data.size()) {
        const unsigned value = (static_cast<unsigned char>(data[i]) << 16) | (static_cast<unsigned char>(data[i + 1]) << 8);
        out += kBase64[(value >> 18) & 63];
        out += kBase64[(value >> 12) & 63];
        out += kBase64[(value >> 6) & 63];
        out += '=';
    }
    return out;
}

bool base64Decode(const std::string& text, std::string& data) {
    data.clear();
    if (text.size() % 4 != 0) {
        return false;
    }
    for (size_t i = 0; i < text.size(); i += 4) {
        const bool last = i + 4 == text.size();
        int values[4];
        int padding = 0;
        for (size_t j = 0; j < 4; ++j) {
            const char c = text[i + j];
            if (c == '=') {
                if (!last || j < 2) {
                    return false;
                }
                ++padding;
                values[j] = 0;
            } else {
                if (padding > 0) {
                    return false;
                }
                values[j] = base64Value(c);
                if (values[j] < 0) {
                    return false;
                }
            }
        }
        const unsigned value = (static_cast<unsigned>(values[0]) << 18) | (static_cast<unsigned>(values[1]) << 12) | (static_cast<unsigned>(values[2]) << 6) | static_cast<unsigned>(values[3]);
        data += static_cast<char>((value >> 16) & 255);
        if (padding < 2) {
            data += static_cast<char>((value >> 8) & 255);
        }
        if (padding < 1) {
            data += static_cast<char>(value & 255);
        }
    }
    return true;
}

bool validClientKey(const std::string& key) {
    if (key.size() != 24) {
        return false;
    }
    std::string decoded;
    return base64Decode(key, decoded) && decoded.size() == 16;
}

std::string acceptKey(const std::string& clientKey) {
    return base64Encode(sha1(clientKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
}

bool validUtf8(const char* data, size_t size) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(data);
    size_t i = 0;
    while (i < size) {
        const unsigned char c = p[i];
        if (c < 0x80) {
            ++i;
            continue;
        }
        size_t extra = 0;
        std::uint32_t code = 0;
        std::uint32_t minimum = 0;
        if ((c & 0xE0) == 0xC0) {
            extra = 1;
            code = c & 0x1F;
            minimum = 0x80;
        } else if ((c & 0xF0) == 0xE0) {
            extra = 2;
            code = c & 0x0F;
            minimum = 0x800;
        } else if ((c & 0xF8) == 0xF0) {
            extra = 3;
            code = c & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (i + extra >= size) {
            return false;
        }
        for (size_t j = 1; j <= extra; ++j) {
            const unsigned char next = p[i + j];
            if ((next & 0xC0) != 0x80) {
                return false;
            }
            code = (code << 6) | (next & 0x3F);
        }
        if (code < minimum || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
            return false;
        }
        i += extra + 1;
    }
    return true;
}

bool validCloseCode(std::uint16_t code) {
    return (code >= 1000 && code <= 1003) || (code >= 1007 && code <= 1014) || (code >= 3000 && code <= 4999);
}

FrameParser::FrameParser(size_t maxMessageBytes, bool requireMask) : maxMessageBytes_(maxMessageBytes), requireMask_(requireMask) {}

bool FrameParser::fail(std::uint16_t code, const char* text) {
    failed_ = true;
    closeCode_ = code;
    error_ = text;
    buffer_.clear();
    message_.clear();
    payload_.clear();
    return false;
}

bool FrameParser::feed(const char* data, size_t size) {
    if (failed_) {
        return false;
    }
    buffer_.append(data, size);
    return parse();
}

bool FrameParser::next(Message& message) {
    if (ready_.empty()) {
        return false;
    }
    message = std::move(ready_.front());
    ready_.pop_front();
    return true;
}

bool FrameParser::parse() {
    size_t pos = 0;
    while (!failed_) {
        const size_t have = buffer_.size() - pos;
        const unsigned char* p = reinterpret_cast<const unsigned char*>(buffer_.data()) + pos;
        if (stage_ == Stage::Header) {
            if (have < 2) {
                break;
            }
            const unsigned b0 = p[0];
            const unsigned b1 = p[1];
            if ((b0 & 0x70) != 0) {
                return fail(kCloseProtocol, "A reserved bit is set");
            }
            const unsigned op = b0 & 0x0F;
            if (!knownOpcode(op)) {
                return fail(kCloseProtocol, "Unknown frame type");
            }
            fin_ = (b0 & 0x80) != 0;
            opcode_ = static_cast<Opcode>(op);
            masked_ = (b1 & 0x80) != 0;
            if (requireMask_ && !masked_) {
                return fail(kCloseProtocol, "Frames from a client must be masked");
            }
            const unsigned len7 = b1 & 0x7F;
            const bool control = op >= 8;
            if (control && (!fin_ || len7 > kMaxControlPayload)) {
                return fail(kCloseProtocol, "A control frame is fragmented or too long");
            }
            if (opcode_ == Opcode::Continuation && !fragmenting_) {
                return fail(kCloseProtocol, "A continuation frame without a message");
            }
            if ((opcode_ == Opcode::Text || opcode_ == Opcode::Binary) && fragmenting_) {
                return fail(kCloseProtocol, "A new message started before the last one ended");
            }
            pos += 2;
            if (len7 == 126) {
                stage_ = Stage::Length16;
            } else if (len7 == 127) {
                stage_ = Stage::Length64;
            } else {
                length_ = len7;
                stage_ = masked_ ? Stage::Mask : Stage::Payload;
                if (!control && message_.size() + length_ > maxMessageBytes_) {
                    return fail(kCloseTooBig, "The message is too big");
                }
            }
            continue;
        }
        if (stage_ == Stage::Length16) {
            if (have < 2) {
                break;
            }
            length_ = (static_cast<std::uint64_t>(p[0]) << 8) | p[1];
            if (length_ < 126) {
                return fail(kCloseProtocol, "A length is not written in its shortest form");
            }
            pos += 2;
            if (message_.size() + length_ > maxMessageBytes_) {
                return fail(kCloseTooBig, "The message is too big");
            }
            stage_ = masked_ ? Stage::Mask : Stage::Payload;
            continue;
        }
        if (stage_ == Stage::Length64) {
            if (have < 8) {
                break;
            }
            std::uint64_t value = 0;
            for (int i = 0; i < 8; ++i) {
                value = (value << 8) | p[i];
            }
            if ((value >> 63) != 0 || value <= 65535) {
                return fail(kCloseProtocol, "A length is not valid");
            }
            length_ = value;
            pos += 8;
            if (length_ > maxMessageBytes_ || message_.size() + length_ > maxMessageBytes_) {
                return fail(kCloseTooBig, "The message is too big");
            }
            stage_ = masked_ ? Stage::Mask : Stage::Payload;
            continue;
        }
        if (stage_ == Stage::Mask) {
            if (have < 4) {
                break;
            }
            std::memcpy(mask_, p, 4);
            pos += 4;
            stage_ = Stage::Payload;
            continue;
        }
        if (have < length_) {
            break;
        }
        payload_.assign(buffer_, pos, static_cast<size_t>(length_));
        pos += static_cast<size_t>(length_);
        if (masked_) {
            for (size_t i = 0; i < payload_.size(); ++i) {
                payload_[i] = static_cast<char>(static_cast<unsigned char>(payload_[i]) ^ mask_[i & 3]);
            }
        }
        stage_ = Stage::Header;
        if (!finishFrame()) {
            return false;
        }
    }
    if (pos > 0 && !failed_) {
        buffer_.erase(0, pos);
    }
    return !failed_;
}

bool FrameParser::finishFrame() {
    if (opcode_ == Opcode::Close) {
        std::uint16_t code = 0;
        std::string reason;
        if (!decodeClose(payload_, code, reason)) {
            return fail(kCloseProtocol, "A close frame is not valid");
        }
        ready_.push_back({opcode_, payload_});
        return true;
    }
    if (opcode_ == Opcode::Ping || opcode_ == Opcode::Pong) {
        ready_.push_back({opcode_, payload_});
        return true;
    }
    if (opcode_ == Opcode::Text || opcode_ == Opcode::Binary) {
        fragmentOpcode_ = opcode_;
        message_ = payload_;
    } else {
        message_ += payload_;
    }
    fragmenting_ = !fin_;
    if (fin_) {
        if (fragmentOpcode_ == Opcode::Text && !validUtf8(message_.data(), message_.size())) {
            return fail(kCloseInvalidData, "The text is not valid UTF-8");
        }
        ready_.push_back({fragmentOpcode_, std::move(message_)});
        message_.clear();
    }
    return true;
}

std::string encodeFrame(Opcode opcode, const std::string& payload) {
    std::string out;
    out.reserve(payload.size() + 10);
    out += static_cast<char>(0x80 | static_cast<unsigned>(opcode));
    if (payload.size() < 126) {
        out += static_cast<char>(payload.size());
    } else if (payload.size() <= 65535) {
        out += static_cast<char>(126);
        out += static_cast<char>((payload.size() >> 8) & 255);
        out += static_cast<char>(payload.size() & 255);
    } else {
        out += static_cast<char>(127);
        for (int i = 7; i >= 0; --i) {
            out += static_cast<char>((static_cast<std::uint64_t>(payload.size()) >> (8 * i)) & 255);
        }
    }
    out += payload;
    return out;
}

std::string maskFrame(Opcode opcode, const std::string& payload, const unsigned char mask[4]) {
    std::string frame = encodeFrame(opcode, payload);
    const size_t headerSize = frame.size() - payload.size();
    frame[1] = static_cast<char>(static_cast<unsigned char>(frame[1]) | 0x80);
    std::string out = frame.substr(0, headerSize);
    out.append(reinterpret_cast<const char*>(mask), 4);
    for (size_t i = 0; i < payload.size(); ++i) {
        out += static_cast<char>(static_cast<unsigned char>(payload[i]) ^ mask[i & 3]);
    }
    return out;
}

std::string encodeClose(std::uint16_t code, const std::string& reason) {
    std::string payload;
    payload += static_cast<char>((code >> 8) & 255);
    payload += static_cast<char>(code & 255);
    payload += reason.substr(0, kMaxControlPayload - 2);
    return encodeFrame(Opcode::Close, payload);
}

bool decodeClose(const std::string& payload, std::uint16_t& code, std::string& reason) {
    code = 1005;
    reason.clear();
    if (payload.empty()) {
        return true;
    }
    if (payload.size() == 1) {
        return false;
    }
    code = static_cast<std::uint16_t>((static_cast<unsigned char>(payload[0]) << 8) | static_cast<unsigned char>(payload[1]));
    reason = payload.substr(2);
    return validCloseCode(code) && validUtf8(reason.data(), reason.size());
}

}
