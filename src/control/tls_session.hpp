#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace nvj::tls {

constexpr size_t kFingerprintHexChars = 64;

bool available(std::string* reason = nullptr);
std::string libraryVersion();

std::string fingerprintHex(const std::string& text);
std::string fingerprintText(const std::string& hex);
bool fingerprintsEqual(const std::string& first, const std::string& second);

struct Identity {
    std::filesystem::path certFile;
    std::filesystem::path keyFile;
    std::string fingerprint;
    bool generated = false;
};

bool makeSelfSigned(const std::filesystem::path& folder, const std::string& commonName, Identity& out, std::string& error);
bool loadIdentity(const std::filesystem::path& certFile, const std::filesystem::path& keyFile, Identity& out, std::string& error);
bool ownIdentity(const std::filesystem::path& folder, const std::string& commonName, Identity& out, std::string& error);

class Context;

std::shared_ptr<Context> serverContext(const Identity& identity, std::string& error);
std::shared_ptr<Context> clientContext(const std::string& pinnedFingerprint, std::string& error);

enum class State { Handshake, Established, Failed, Closed };

class Session {
public:
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static std::unique_ptr<Session> server(const std::shared_ptr<Context>& context, std::string& error);
    static std::unique_ptr<Session> client(const std::shared_ptr<Context>& context, const std::string& hostName, std::string& error);

    bool feed(const char* data, size_t size);
    int read(char* out, int capacity);
    bool write(const char* data, size_t size);
    size_t pendingCipher() const;
    int takeCipher(char* out, int capacity);

    State state() const { return state_; }
    bool established() const { return state_ == State::Established; }
    const std::string& error() const { return error_; }
    const std::string& peerFingerprint() const { return peerFingerprint_; }
    std::string protocol() const;
    std::string cipher() const;

private:
    Session() = default;
    void advance();
    void fail(const std::string& reason);

    std::shared_ptr<Context> context_;
    void* ssl_ = nullptr;
    void* in_ = nullptr;
    void* out_ = nullptr;
    bool server_ = false;
    State state_ = State::Handshake;
    std::string error_;
    std::string peerFingerprint_;
};

bool looksLikeTlsHello(const char* data, size_t size);

}
