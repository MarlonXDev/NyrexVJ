#include "core/collab_wire.hpp"

#include <algorithm>
#include <cstring>

namespace nvj::collab {

namespace {

netsync::Bytes tagFor(const Key& key, char direction, std::uint64_t counter, const std::string& body) {
    netsync::Bytes data;
    data.reserve(body.size() + 9);
    data.push_back(static_cast<std::uint8_t>(direction));
    for (int shift = 56; shift >= 0; shift -= 8) {
        data.push_back(static_cast<std::uint8_t>((counter >> shift) & 0xff));
    }
    data.insert(data.end(), body.begin(), body.end());
    return netsync::hmacSha256(key.data(), key.size(), data.data(), data.size());
}

std::string bindingText(const char* label, const std::string& userId, const std::string& clientNonce, const std::string& hostNonce) {
    return std::string(label) + "|" + userId + "|" + clientNonce + "|" + hostNonce;
}

}

const char* roleName(Role role) {
    switch (role) {
    case Role::Viewer:
        return "viewer";
    case Role::Editor:
        return "editor";
    case Role::Owner:
        return "owner";
    }
    return "viewer";
}

bool roleFromName(const std::string& name, Role& role) {
    if (name == "viewer") {
        role = Role::Viewer;
        return true;
    }
    if (name == "editor") {
        role = Role::Editor;
        return true;
    }
    if (name == "owner") {
        role = Role::Owner;
        return true;
    }
    return false;
}

bool roleMayEdit(Role role) {
    return role == Role::Editor || role == Role::Owner;
}

const char* rejectName(RejectCode code) {
    switch (code) {
    case RejectCode::Version:
        return "version";
    case RejectCode::Auth:
        return "auth";
    case RejectCode::Locked:
        return "locked";
    case RejectCode::Full:
        return "full";
    case RejectCode::Role:
        return "role";
    case RejectCode::Frame:
        return "frame";
    case RejectCode::Rate:
        return "rate";
    case RejectCode::Closed:
        return "closed";
    case RejectCode::Session:
        return "session";
    }
    return "closed";
}

bool rejectFromName(const std::string& name, RejectCode& code) {
    static const RejectCode all[] = {RejectCode::Version, RejectCode::Auth, RejectCode::Locked, RejectCode::Full, RejectCode::Role, RejectCode::Frame, RejectCode::Rate, RejectCode::Closed, RejectCode::Session};
    for (const RejectCode candidate : all) {
        if (name == rejectName(candidate)) {
            code = candidate;
            return true;
        }
    }
    return false;
}

MemoryLink::MemoryLink(std::shared_ptr<Shared> shared, bool sideA, std::uint32_t address) : shared_(std::move(shared)), sideA_(sideA), address_(address) {}

bool MemoryLink::send(const std::string& payload) {
    if (shared_->closed) {
        return false;
    }
    if (sideA_) {
        ++shared_->sentAB;
        if (!shared_->blockAB) {
            shared_->toB.push_back(payload);
        }
    } else {
        ++shared_->sentBA;
        if (!shared_->blockBA) {
            shared_->toA.push_back(payload);
        }
    }
    return true;
}

bool MemoryLink::receive(std::string& payload) {
    std::deque<std::string>& inbox = sideA_ ? shared_->toA : shared_->toB;
    if (inbox.empty()) {
        return false;
    }
    payload = std::move(inbox.front());
    inbox.pop_front();
    return true;
}

bool MemoryLink::open() const {
    return !shared_->closed;
}

void MemoryLink::close() {
    shared_->closed = true;
}

std::pair<std::unique_ptr<MemoryLink>, std::unique_ptr<MemoryLink>> MemoryLink::pair(std::shared_ptr<Shared>& shared, std::uint32_t address) {
    shared = std::make_shared<Shared>();
    return {std::make_unique<MemoryLink>(shared, true, address), std::make_unique<MemoryLink>(shared, false, address)};
}

std::string hexEncode(const unsigned char* data, size_t size) {
    static const char digits[] = "0123456789abcdef";
    std::string text;
    text.reserve(size * 2);
    for (size_t i = 0; i < size; ++i) {
        text.push_back(digits[data[i] >> 4]);
        text.push_back(digits[data[i] & 15]);
    }
    return text;
}

bool hexDecode(const std::string& text, std::vector<unsigned char>& out) {
    if (text.size() % 2 != 0) {
        return false;
    }
    std::vector<unsigned char> bytes;
    bytes.reserve(text.size() / 2);
    for (size_t i = 0; i < text.size(); i += 2) {
        int parts[2];
        for (int j = 0; j < 2; ++j) {
            const char c = text[i + static_cast<size_t>(j)];
            if (c >= '0' && c <= '9') {
                parts[j] = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                parts[j] = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                parts[j] = c - 'A' + 10;
            } else {
                return false;
            }
        }
        bytes.push_back(static_cast<unsigned char>(parts[0] * 16 + parts[1]));
    }
    out = std::move(bytes);
    return true;
}

std::string makeUserId(const RandomSource& random) {
    unsigned char bytes[kUserIdChars / 2] = {};
    if (!random || !random(bytes, sizeof(bytes))) {
        return std::string();
    }
    return hexEncode(bytes, sizeof(bytes));
}

bool validUserId(const std::string& id) {
    if (id.size() != kUserIdChars) {
        return false;
    }
    for (const char c : id) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

netsync::Bytes authProof(const Key& key, const std::string& userId, const std::string& clientNonce, const std::string& hostNonce) {
    const std::string text = bindingText("nvj-collab-auth", userId, clientNonce, hostNonce);
    return netsync::hmacSha256(key.data(), key.size(), reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
}

Key sessionKey(const Key& key, const std::string& userId, const std::string& clientNonce, const std::string& hostNonce) {
    const std::string text = bindingText("nvj-collab-session", userId, clientNonce, hostNonce);
    const netsync::Bytes mac = netsync::hmacSha256(key.data(), key.size(), reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    Key result{};
    std::copy_n(mac.begin(), std::min(mac.size(), result.size()), result.begin());
    return result;
}

std::string Channel::sealPlain(const std::string& body) const {
    std::string payload;
    payload.reserve(body.size() + 1);
    payload.push_back('\0');
    payload += body;
    return payload;
}

std::string Channel::seal(const std::string& body) {
    const netsync::Bytes tag = tagFor(key_, hostSide_ ? 'H' : 'C', sendCounter_++, body);
    std::string payload;
    payload.reserve(body.size() + 1 + kTagBytes);
    payload.push_back('\1');
    payload += body;
    payload.append(reinterpret_cast<const char*>(tag.data()), kTagBytes);
    return payload;
}

bool Channel::open(const std::string& payload, std::string& body, bool& plain, std::string& error) {
    plain = false;
    if (payload.empty() || payload.size() > kMaxFrameBytes) {
        error = "The frame has a wrong size";
        return false;
    }
    const unsigned char kind = static_cast<unsigned char>(payload[0]);
    if (kind == 0) {
        plain = true;
        body = payload.substr(1);
        return true;
    }
    if (kind != 1 || !secure_) {
        error = "The frame has an unknown kind";
        return false;
    }
    if (payload.size() < 1 + kTagBytes) {
        error = "The frame is too short";
        return false;
    }
    const size_t bodySize = payload.size() - 1 - kTagBytes;
    const std::string text = payload.substr(1, bodySize);
    const netsync::Bytes expected = tagFor(key_, hostSide_ ? 'C' : 'H', receiveCounter_, text);
    if (!netsync::constantTimeEqual(expected.data(), reinterpret_cast<const std::uint8_t*>(payload.data() + 1 + bodySize), kTagBytes)) {
        error = "The frame did not pass the check";
        return false;
    }
    ++receiveCounter_;
    body = text;
    return true;
}

Json message(const char* type) {
    Json node = Json::object();
    node["t"] = type;
    node["v"] = kProtocolVersion;
    return node;
}

bool messageType(const Json& node, std::string& type) {
    if (!node.is_object()) {
        return false;
    }
    const auto it = node.find("t");
    if (it == node.end() || !it->is_string()) {
        return false;
    }
    type = it->get<std::string>();
    return !type.empty() && type.size() <= 24;
}

bool readString(const Json& node, const char* key, std::string& out, size_t maxBytes) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return false;
    }
    const std::string& text = it->get_ref<const std::string&>();
    if (text.size() > maxBytes) {
        return false;
    }
    out = text;
    return true;
}

bool readInt(const Json& node, const char* key, std::int64_t& out) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_number_integer()) {
        return false;
    }
    out = it->get<std::int64_t>();
    return true;
}

bool readBool(const Json& node, const char* key, bool& out) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_boolean()) {
        return false;
    }
    out = it->get<bool>();
    return true;
}

}
