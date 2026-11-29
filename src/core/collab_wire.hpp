#pragma once

#include "core/collab_doc.hpp"
#include "core/netsync.hpp"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj::collab {

constexpr int kProtocolVersion = 1;
constexpr int kMinProtocolVersion = 1;
constexpr size_t kMaxFrameBytes = 2 * 1024 * 1024;
constexpr size_t kTagBytes = 16;
constexpr size_t kNonceBytes = 16;
constexpr size_t kUserIdChars = 8;
constexpr size_t kMaxNameBytes = 40;
constexpr size_t kMaxFocusBytes = 96;
constexpr size_t kMaxUsers = 8;

using Key = netsync::Key;
using RandomSource = std::function<bool(unsigned char*, size_t)>;

enum class Role { Viewer, Editor, Owner };

const char* roleName(Role role);
bool roleFromName(const std::string& name, Role& role);
bool roleMayEdit(Role role);

enum class RejectCode { Version, Auth, Locked, Full, Role, Frame, Rate, Closed, Session };

const char* rejectName(RejectCode code);
bool rejectFromName(const std::string& name, RejectCode& code);

class Link {
public:
    virtual ~Link() = default;
    virtual bool send(const std::string& payload) = 0;
    virtual bool receive(std::string& payload) = 0;
    virtual bool open() const = 0;
    virtual void close() = 0;
    virtual std::uint32_t address() const { return 0; }
};

class MemoryLink : public Link {
public:
    struct Shared {
        std::deque<std::string> toA;
        std::deque<std::string> toB;
        bool closed = false;
        bool blockAB = false;
        bool blockBA = false;
        size_t sentAB = 0;
        size_t sentBA = 0;
    };

    MemoryLink(std::shared_ptr<Shared> shared, bool sideA, std::uint32_t address = 0x7f000001u);
    bool send(const std::string& payload) override;
    bool receive(std::string& payload) override;
    bool open() const override;
    void close() override;
    std::uint32_t address() const override { return address_; }

    static std::pair<std::unique_ptr<MemoryLink>, std::unique_ptr<MemoryLink>> pair(std::shared_ptr<Shared>& shared, std::uint32_t address = 0x7f000001u);

private:
    std::shared_ptr<Shared> shared_;
    bool sideA_;
    std::uint32_t address_;
};

std::string makeUserId(const RandomSource& random);
bool validUserId(const std::string& id);
std::string hexEncode(const unsigned char* data, size_t size);
bool hexDecode(const std::string& text, std::vector<unsigned char>& out);

netsync::Bytes authProof(const Key& key, const std::string& userId, const std::string& clientNonce, const std::string& hostNonce);
Key sessionKey(const Key& key, const std::string& userId, const std::string& clientNonce, const std::string& hostNonce);

class Channel {
public:
    explicit Channel(bool hostSide) : hostSide_(hostSide) {}

    void secure(const Key& key) { key_ = key; secure_ = true; sendCounter_ = 0; receiveCounter_ = 0; }
    bool isSecure() const { return secure_; }

    std::string sealPlain(const std::string& body) const;
    std::string seal(const std::string& body);
    bool open(const std::string& payload, std::string& body, bool& plain, std::string& error);

private:
    bool hostSide_;
    bool secure_ = false;
    Key key_{};
    std::uint64_t sendCounter_ = 0;
    std::uint64_t receiveCounter_ = 0;
};

Json message(const char* type);
bool messageType(const Json& node, std::string& type);
bool readString(const Json& node, const char* key, std::string& out, size_t maxBytes);
bool readInt(const Json& node, const char* key, std::int64_t& out);
bool readBool(const Json& node, const char* key, bool& out);

}
