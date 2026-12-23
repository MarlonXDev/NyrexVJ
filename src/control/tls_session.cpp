#include "control/tls_session.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <fstream>
#include <random>
#include <system_error>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/stat.h>
#endif

namespace nvj::tls {

namespace fs = std::filesystem;

namespace {

constexpr int kCtrlPending = 10;
constexpr int kCtrlSetMinProto = 123;
constexpr long kTls12 = 0x0303;
constexpr int kCtrlSetHostName = 55;
constexpr int kFiletypePem = 1;
constexpr int kVerifyNone = 0;
constexpr int kVerifyPeer = 1;
constexpr int kWantRead = 2;
constexpr int kWantWrite = 3;
constexpr int kZeroReturn = 6;
constexpr int kMbstringAsc = 0x1001;

class Library {
public:
    bool open(const char* name) {
#ifdef _WIN32
        wchar_t module[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            const fs::path local = fs::path(module).parent_path() / name;
            handle_ = reinterpret_cast<void*>(LoadLibraryExW(local.wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH));
        }
        if (handle_ == nullptr) {
            const std::wstring wide(name, name + std::char_traits<char>::length(name));
            handle_ = reinterpret_cast<void*>(LoadLibraryW(wide.c_str()));
        }
#else
        handle_ = dlopen(name, RTLD_NOW | RTLD_LOCAL);
#endif
        return handle_ != nullptr;
    }

    void* symbol(const char* name) const {
        if (handle_ == nullptr) {
            return nullptr;
        }
#ifdef _WIN32
        return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(handle_), name));
#else
        return dlsym(handle_, name);
#endif
    }

private:
    void* handle_ = nullptr;
};

struct Api {
    Library crypto;
    Library ssl;
    bool loaded = false;
    std::string reason;

    const void* (*BIO_s_mem)() = nullptr;
    void* (*BIO_new)(const void*) = nullptr;
    int (*BIO_free)(void*) = nullptr;
    int (*BIO_read)(void*, void*, int) = nullptr;
    int (*BIO_write)(void*, const void*, int) = nullptr;
    long (*BIO_ctrl)(void*, int, long, void*) = nullptr;
    unsigned long (*ERR_get_error)() = nullptr;
    void (*ERR_error_string_n)(unsigned long, char*, size_t) = nullptr;
    void (*ERR_clear_error)() = nullptr;
    const void* (*EVP_sha256)() = nullptr;
    int (*X509_digest)(const void*, const void*, unsigned char*, unsigned int*) = nullptr;
    void (*X509_free)(void*) = nullptr;
    const char* (*X509_verify_cert_error_string)(long) = nullptr;
    void* (*EVP_PKEY_CTX_new_from_name)(void*, const char*, const char*) = nullptr;
    int (*EVP_PKEY_keygen_init)(void*) = nullptr;
    int (*EVP_PKEY_CTX_set_group_name)(void*, const char*) = nullptr;
    int (*EVP_PKEY_generate)(void*, void**) = nullptr;
    void (*EVP_PKEY_CTX_free)(void*) = nullptr;
    void (*EVP_PKEY_free)(void*) = nullptr;
    void* (*X509_new)() = nullptr;
    int (*X509_set_version)(void*, long) = nullptr;
    void* (*X509_get_serialNumber)(void*) = nullptr;
    int (*ASN1_INTEGER_set)(void*, long) = nullptr;
    void* (*X509_gmtime_adj)(void*, long) = nullptr;
    void* (*X509_getm_notBefore)(const void*) = nullptr;
    void* (*X509_getm_notAfter)(const void*) = nullptr;
    int (*X509_set_pubkey)(void*, void*) = nullptr;
    void* (*X509_get_subject_name)(const void*) = nullptr;
    int (*X509_NAME_add_entry_by_txt)(void*, const char*, int, const unsigned char*, int, int, int) = nullptr;
    int (*X509_set_issuer_name)(void*, const void*) = nullptr;
    int (*X509_sign)(void*, void*, const void*) = nullptr;
    int (*PEM_write_bio_X509)(void*, const void*) = nullptr;
    int (*PEM_write_bio_PrivateKey)(void*, const void*, const void*, const unsigned char*, int, void*, void*) = nullptr;
    const char* (*OpenSSL_version)(int) = nullptr;

    const void* (*TLS_server_method)() = nullptr;
    const void* (*TLS_client_method)() = nullptr;
    void* (*SSL_CTX_new)(const void*) = nullptr;
    void (*SSL_CTX_free)(void*) = nullptr;
    long (*SSL_CTX_ctrl)(void*, int, long, void*) = nullptr;
    int (*SSL_CTX_use_certificate_chain_file)(void*, const char*) = nullptr;
    int (*SSL_CTX_use_PrivateKey_file)(void*, const char*, int) = nullptr;
    int (*SSL_CTX_check_private_key)(const void*) = nullptr;
    void* (*SSL_CTX_get0_certificate)(const void*) = nullptr;
    void (*SSL_CTX_set_verify)(void*, int, void*) = nullptr;
    int (*SSL_CTX_set_default_verify_paths)(void*) = nullptr;
    void* (*SSL_new)(void*) = nullptr;
    void (*SSL_free)(void*) = nullptr;
    void (*SSL_set_bio)(void*, void*, void*) = nullptr;
    void (*SSL_set_accept_state)(void*) = nullptr;
    void (*SSL_set_connect_state)(void*) = nullptr;
    int (*SSL_do_handshake)(void*) = nullptr;
    int (*SSL_read)(void*, void*, int) = nullptr;
    int (*SSL_write)(void*, const void*, int) = nullptr;
    int (*SSL_get_error)(const void*, int) = nullptr;
    int (*SSL_is_init_finished)(const void*) = nullptr;
    void* (*SSL_get1_peer_certificate)(const void*) = nullptr;
    long (*SSL_ctrl)(void*, int, long, void*) = nullptr;
    int (*SSL_set1_host)(void*, const char*) = nullptr;
    long (*SSL_get_verify_result)(const void*) = nullptr;
    const char* (*SSL_get_version)(const void*) = nullptr;
    const void* (*SSL_get_current_cipher)(const void*) = nullptr;
    const char* (*SSL_CIPHER_get_name)(const void*) = nullptr;
};

template <typename T>
bool bindSymbol(const Library& library, const char* name, T& target, std::string& missing) {
    target = reinterpret_cast<T>(library.symbol(name));
    if (target == nullptr && missing.empty()) {
        missing = name;
    }
    return target != nullptr;
}

bool openFirst(Library& library, const std::vector<const char*>& names) {
    for (const char* name : names) {
        if (library.open(name)) {
            return true;
        }
    }
    return false;
}

void loadApi(Api& a) {
#ifdef _WIN32
    const std::vector<const char*> cryptoNames = {"libcrypto-3-x64.dll", "libcrypto-3.dll"};
    const std::vector<const char*> sslNames = {"libssl-3-x64.dll", "libssl-3.dll"};
#elif defined(__APPLE__)
    const std::vector<const char*> cryptoNames = {"@executable_path/../Frameworks/libcrypto.3.dylib", "/opt/homebrew/opt/openssl@3/lib/libcrypto.3.dylib", "/usr/local/opt/openssl@3/lib/libcrypto.3.dylib", "/opt/local/lib/libcrypto.3.dylib"};
    const std::vector<const char*> sslNames = {"@executable_path/../Frameworks/libssl.3.dylib", "/opt/homebrew/opt/openssl@3/lib/libssl.3.dylib", "/usr/local/opt/openssl@3/lib/libssl.3.dylib", "/opt/local/lib/libssl.3.dylib"};
#else
    const std::vector<const char*> cryptoNames = {"libcrypto.so.3"};
    const std::vector<const char*> sslNames = {"libssl.so.3"};
#endif
    if (!openFirst(a.crypto, cryptoNames) || !openFirst(a.ssl, sslNames)) {
        a.reason = "OpenSSL 3 was not found on this computer";
        return;
    }
    std::string missing;
    bindSymbol(a.crypto, "BIO_s_mem", a.BIO_s_mem, missing);
    bindSymbol(a.crypto, "BIO_new", a.BIO_new, missing);
    bindSymbol(a.crypto, "BIO_free", a.BIO_free, missing);
    bindSymbol(a.crypto, "BIO_read", a.BIO_read, missing);
    bindSymbol(a.crypto, "BIO_write", a.BIO_write, missing);
    bindSymbol(a.crypto, "BIO_ctrl", a.BIO_ctrl, missing);
    bindSymbol(a.crypto, "ERR_get_error", a.ERR_get_error, missing);
    bindSymbol(a.crypto, "ERR_error_string_n", a.ERR_error_string_n, missing);
    bindSymbol(a.crypto, "ERR_clear_error", a.ERR_clear_error, missing);
    bindSymbol(a.crypto, "EVP_sha256", a.EVP_sha256, missing);
    bindSymbol(a.crypto, "X509_digest", a.X509_digest, missing);
    bindSymbol(a.crypto, "X509_free", a.X509_free, missing);
    bindSymbol(a.crypto, "X509_verify_cert_error_string", a.X509_verify_cert_error_string, missing);
    bindSymbol(a.crypto, "EVP_PKEY_CTX_new_from_name", a.EVP_PKEY_CTX_new_from_name, missing);
    bindSymbol(a.crypto, "EVP_PKEY_keygen_init", a.EVP_PKEY_keygen_init, missing);
    bindSymbol(a.crypto, "EVP_PKEY_CTX_set_group_name", a.EVP_PKEY_CTX_set_group_name, missing);
    bindSymbol(a.crypto, "EVP_PKEY_generate", a.EVP_PKEY_generate, missing);
    bindSymbol(a.crypto, "EVP_PKEY_CTX_free", a.EVP_PKEY_CTX_free, missing);
    bindSymbol(a.crypto, "EVP_PKEY_free", a.EVP_PKEY_free, missing);
    bindSymbol(a.crypto, "X509_new", a.X509_new, missing);
    bindSymbol(a.crypto, "X509_set_version", a.X509_set_version, missing);
    bindSymbol(a.crypto, "X509_get_serialNumber", a.X509_get_serialNumber, missing);
    bindSymbol(a.crypto, "ASN1_INTEGER_set", a.ASN1_INTEGER_set, missing);
    bindSymbol(a.crypto, "X509_gmtime_adj", a.X509_gmtime_adj, missing);
    bindSymbol(a.crypto, "X509_getm_notBefore", a.X509_getm_notBefore, missing);
    bindSymbol(a.crypto, "X509_getm_notAfter", a.X509_getm_notAfter, missing);
    bindSymbol(a.crypto, "X509_set_pubkey", a.X509_set_pubkey, missing);
    bindSymbol(a.crypto, "X509_get_subject_name", a.X509_get_subject_name, missing);
    bindSymbol(a.crypto, "X509_NAME_add_entry_by_txt", a.X509_NAME_add_entry_by_txt, missing);
    bindSymbol(a.crypto, "X509_set_issuer_name", a.X509_set_issuer_name, missing);
    bindSymbol(a.crypto, "X509_sign", a.X509_sign, missing);
    bindSymbol(a.crypto, "PEM_write_bio_X509", a.PEM_write_bio_X509, missing);
    bindSymbol(a.crypto, "PEM_write_bio_PrivateKey", a.PEM_write_bio_PrivateKey, missing);
    bindSymbol(a.crypto, "OpenSSL_version", a.OpenSSL_version, missing);
    bindSymbol(a.ssl, "TLS_server_method", a.TLS_server_method, missing);
    bindSymbol(a.ssl, "TLS_client_method", a.TLS_client_method, missing);
    bindSymbol(a.ssl, "SSL_CTX_new", a.SSL_CTX_new, missing);
    bindSymbol(a.ssl, "SSL_CTX_free", a.SSL_CTX_free, missing);
    bindSymbol(a.ssl, "SSL_CTX_ctrl", a.SSL_CTX_ctrl, missing);
    bindSymbol(a.ssl, "SSL_CTX_use_certificate_chain_file", a.SSL_CTX_use_certificate_chain_file, missing);
    bindSymbol(a.ssl, "SSL_CTX_use_PrivateKey_file", a.SSL_CTX_use_PrivateKey_file, missing);
    bindSymbol(a.ssl, "SSL_CTX_check_private_key", a.SSL_CTX_check_private_key, missing);
    bindSymbol(a.ssl, "SSL_CTX_get0_certificate", a.SSL_CTX_get0_certificate, missing);
    bindSymbol(a.ssl, "SSL_CTX_set_verify", a.SSL_CTX_set_verify, missing);
    bindSymbol(a.ssl, "SSL_CTX_set_default_verify_paths", a.SSL_CTX_set_default_verify_paths, missing);
    bindSymbol(a.ssl, "SSL_new", a.SSL_new, missing);
    bindSymbol(a.ssl, "SSL_free", a.SSL_free, missing);
    bindSymbol(a.ssl, "SSL_set_bio", a.SSL_set_bio, missing);
    bindSymbol(a.ssl, "SSL_set_accept_state", a.SSL_set_accept_state, missing);
    bindSymbol(a.ssl, "SSL_set_connect_state", a.SSL_set_connect_state, missing);
    bindSymbol(a.ssl, "SSL_do_handshake", a.SSL_do_handshake, missing);
    bindSymbol(a.ssl, "SSL_read", a.SSL_read, missing);
    bindSymbol(a.ssl, "SSL_write", a.SSL_write, missing);
    bindSymbol(a.ssl, "SSL_get_error", a.SSL_get_error, missing);
    bindSymbol(a.ssl, "SSL_is_init_finished", a.SSL_is_init_finished, missing);
    bindSymbol(a.ssl, "SSL_get1_peer_certificate", a.SSL_get1_peer_certificate, missing);
    bindSymbol(a.ssl, "SSL_ctrl", a.SSL_ctrl, missing);
    bindSymbol(a.ssl, "SSL_set1_host", a.SSL_set1_host, missing);
    bindSymbol(a.ssl, "SSL_get_verify_result", a.SSL_get_verify_result, missing);
    bindSymbol(a.ssl, "SSL_get_version", a.SSL_get_version, missing);
    bindSymbol(a.ssl, "SSL_get_current_cipher", a.SSL_get_current_cipher, missing);
    bindSymbol(a.ssl, "SSL_CIPHER_get_name", a.SSL_CIPHER_get_name, missing);
    if (!missing.empty()) {
        a.reason = "The OpenSSL on this computer has no " + missing + ", OpenSSL 3 is needed";
        return;
    }
    a.loaded = true;
}

Api& api() {
    static Api state = []() {
        Api loaded;
        loadApi(loaded);
        return loaded;
    }();
    return state;
}

std::string lastError(const char* fallback) {
    Api& a = api();
    std::string text;
    unsigned long code = 0;
    while ((code = a.ERR_get_error()) != 0) {
        char buffer[256] = {};
        a.ERR_error_string_n(code, buffer, sizeof(buffer));
        text = buffer;
    }
    return text.empty() ? std::string(fallback) : std::string(fallback) + " (" + text + ")";
}

std::string digestOf(void* certificate) {
    Api& a = api();
    unsigned char digest[64] = {};
    unsigned int length = 0;
    if (certificate == nullptr || a.X509_digest(certificate, a.EVP_sha256(), digest, &length) != 1 || length != 32) {
        return std::string();
    }
    static const char* const hex = "0123456789abcdef";
    std::string out;
    for (unsigned int i = 0; i < length; ++i) {
        out.push_back(hex[digest[i] >> 4]);
        out.push_back(hex[digest[i] & 15]);
    }
    return out;
}

std::string drain(void* bio) {
    Api& a = api();
    std::string out;
    char buffer[4096];
    int got = 0;
    while ((got = a.BIO_read(bio, buffer, static_cast<int>(sizeof(buffer)))) > 0) {
        out.append(buffer, static_cast<size_t>(got));
    }
    return out;
}

bool writeFile(const fs::path& path, const std::string& text, bool secret) {
    const fs::path temp = path.string() + ".tmp";
    {
        std::ofstream file(temp, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << text;
        if (!file) {
            return false;
        }
    }
#ifndef _WIN32
    if (secret) {
        ::chmod(temp.c_str(), 0600);
    }
#else
    (void)secret;
#endif
    std::error_code ec;
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

}

class Context {
public:
    ~Context() {
        if (ctx != nullptr) {
            api().SSL_CTX_free(ctx);
        }
    }
    void* ctx = nullptr;
    bool server = false;
    std::string pin;
};

bool available(std::string* reason) {
    Api& a = api();
    if (!a.loaded && reason != nullptr) {
        *reason = a.reason;
    }
    return a.loaded;
}

std::string libraryVersion() {
    Api& a = api();
    return a.loaded ? std::string(a.OpenSSL_version(0)) : std::string();
}

std::string fingerprintHex(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if (std::isxdigit(static_cast<unsigned char>(c)) != 0) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        } else if (c != ':' && c != ' ' && c != '-') {
            return std::string();
        }
    }
    return out.size() == kFingerprintHexChars ? out : std::string();
}

std::string fingerprintText(const std::string& hex) {
    const std::string clean = fingerprintHex(hex);
    std::string out;
    for (size_t i = 0; i < clean.size(); i += 2) {
        if (!out.empty()) {
            out.push_back(':');
        }
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(clean[i]))));
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(clean[i + 1]))));
    }
    return out;
}

bool fingerprintsEqual(const std::string& first, const std::string& second) {
    const std::string a = fingerprintHex(first);
    const std::string b = fingerprintHex(second);
    if (a.empty() || b.empty() || a.size() != b.size()) {
        return false;
    }
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff = static_cast<unsigned char>(diff | (a[i] ^ b[i]));
    }
    return diff == 0;
}

bool makeSelfSigned(const fs::path& folder, const std::string& commonName, Identity& out, std::string& error) {
    if (!available(&error)) {
        return false;
    }
    Api& a = api();
    a.ERR_clear_error();
    std::error_code ec;
    fs::create_directories(folder, ec);
    void* keyCtx = a.EVP_PKEY_CTX_new_from_name(nullptr, "EC", nullptr);
    void* key = nullptr;
    bool ok = keyCtx != nullptr && a.EVP_PKEY_keygen_init(keyCtx) == 1 && a.EVP_PKEY_CTX_set_group_name(keyCtx, "P-256") == 1 && a.EVP_PKEY_generate(keyCtx, &key) == 1;
    if (keyCtx != nullptr) {
        a.EVP_PKEY_CTX_free(keyCtx);
    }
    void* cert = ok ? a.X509_new() : nullptr;
    if (cert != nullptr) {
        std::random_device device;
        const long serial = static_cast<long>((static_cast<unsigned long>(device()) << 16) ^ static_cast<unsigned long>(device())) & 0x7fffffffL;
        const std::string name = commonName.empty() ? std::string("NyrexVJ") : utf::cut(commonName, 60);
        void* subject = a.X509_get_subject_name(cert);
        ok = a.X509_set_version(cert, 2) == 1 && a.ASN1_INTEGER_set(a.X509_get_serialNumber(cert), serial == 0 ? 1 : serial) == 1 && a.X509_gmtime_adj(a.X509_getm_notBefore(cert), -3600) != nullptr && a.X509_gmtime_adj(a.X509_getm_notAfter(cert), 60L * 60L * 24L * 825L) != nullptr && a.X509_set_pubkey(cert, key) == 1 && a.X509_NAME_add_entry_by_txt(subject, "CN", kMbstringAsc, reinterpret_cast<const unsigned char*>(name.c_str()), -1, -1, 0) == 1 && a.X509_set_issuer_name(cert, subject) == 1 && a.X509_sign(cert, key, a.EVP_sha256()) > 0;
    } else {
        ok = false;
    }
    std::string certPem;
    std::string keyPem;
    if (ok) {
        void* certBio = a.BIO_new(a.BIO_s_mem());
        void* keyBio = a.BIO_new(a.BIO_s_mem());
        ok = certBio != nullptr && keyBio != nullptr && a.PEM_write_bio_X509(certBio, cert) == 1 && a.PEM_write_bio_PrivateKey(keyBio, key, nullptr, nullptr, 0, nullptr, nullptr) == 1;
        if (ok) {
            certPem = drain(certBio);
            keyPem = drain(keyBio);
        }
        if (certBio != nullptr) {
            a.BIO_free(certBio);
        }
        if (keyBio != nullptr) {
            a.BIO_free(keyBio);
        }
    }
    if (cert != nullptr) {
        a.X509_free(cert);
    }
    if (key != nullptr) {
        a.EVP_PKEY_free(key);
    }
    if (!ok || certPem.empty() || keyPem.empty()) {
        error = lastError("The certificate could not be made");
        return false;
    }
    const fs::path keyFile = folder / "key.pem";
    const fs::path certFile = folder / "cert.pem";
    if (!writeFile(keyFile, keyPem, true) || !writeFile(certFile, certPem, false)) {
        error = "The certificate could not be saved";
        return false;
    }
    if (!loadIdentity(certFile, keyFile, out, error)) {
        return false;
    }
    out.generated = true;
    return true;
}

bool loadIdentity(const fs::path& certFile, const fs::path& keyFile, Identity& out, std::string& error) {
    if (!available(&error)) {
        return false;
    }
    std::string ignored;
    std::shared_ptr<Context> probe;
    Identity candidate;
    candidate.certFile = certFile;
    candidate.keyFile = keyFile;
    probe = serverContext(candidate, error);
    if (!probe) {
        return false;
    }
    candidate.fingerprint = digestOf(api().SSL_CTX_get0_certificate(probe->ctx));
    if (candidate.fingerprint.empty()) {
        error = "The fingerprint of the certificate could not be read";
        return false;
    }
    out = candidate;
    return true;
}

bool ownIdentity(const fs::path& folder, const std::string& commonName, Identity& out, std::string& error) {
    std::error_code ec;
    const fs::path cert = folder / "cert.pem";
    const fs::path key = folder / "key.pem";
    if (fs::is_regular_file(cert, ec) && fs::is_regular_file(key, ec)) {
        std::string loadError;
        if (loadIdentity(cert, key, out, loadError)) {
            out.generated = true;
            return true;
        }
    }
    return makeSelfSigned(folder, commonName, out, error);
}

std::shared_ptr<Context> serverContext(const Identity& identity, std::string& error) {
    if (!available(&error)) {
        return nullptr;
    }
    Api& a = api();
    a.ERR_clear_error();
    auto context = std::make_shared<Context>();
    context->server = true;
    context->ctx = a.SSL_CTX_new(a.TLS_server_method());
    if (context->ctx == nullptr) {
        error = lastError("TLS could not be set up");
        return nullptr;
    }
    a.SSL_CTX_ctrl(context->ctx, kCtrlSetMinProto, kTls12, nullptr);
    const std::string cert = identity.certFile.string();
    const std::string key = identity.keyFile.string();
    if (a.SSL_CTX_use_certificate_chain_file(context->ctx, cert.c_str()) != 1) {
        error = lastError("The certificate file could not be read");
        return nullptr;
    }
    if (a.SSL_CTX_use_PrivateKey_file(context->ctx, key.c_str(), kFiletypePem) != 1) {
        error = lastError("The key file could not be read");
        return nullptr;
    }
    if (a.SSL_CTX_check_private_key(context->ctx) != 1) {
        error = lastError("The key does not belong to the certificate");
        return nullptr;
    }
    return context;
}

std::shared_ptr<Context> clientContext(const std::string& pinnedFingerprint, std::string& error) {
    if (!available(&error)) {
        return nullptr;
    }
    Api& a = api();
    a.ERR_clear_error();
    auto context = std::make_shared<Context>();
    context->ctx = a.SSL_CTX_new(a.TLS_client_method());
    if (context->ctx == nullptr) {
        error = lastError("TLS could not be set up");
        return nullptr;
    }
    a.SSL_CTX_ctrl(context->ctx, kCtrlSetMinProto, kTls12, nullptr);
    if (!pinnedFingerprint.empty()) {
        context->pin = fingerprintHex(pinnedFingerprint);
        if (context->pin.empty()) {
            error = "The certificate fingerprint is not valid";
            return nullptr;
        }
        a.SSL_CTX_set_verify(context->ctx, kVerifyNone, nullptr);
    } else {
        a.SSL_CTX_set_verify(context->ctx, kVerifyPeer, nullptr);
        if (a.SSL_CTX_set_default_verify_paths(context->ctx) != 1) {
            error = lastError("The certificates of this computer could not be loaded");
            return nullptr;
        }
    }
    return context;
}

Session::~Session() {
    if (ssl_ != nullptr) {
        api().SSL_free(ssl_);
    }
}

std::unique_ptr<Session> Session::server(const std::shared_ptr<Context>& context, std::string& error) {
    if (!context || !context->server) {
        error = "No TLS server context";
        return nullptr;
    }
    Api& a = api();
    std::unique_ptr<Session> session(new Session());
    session->context_ = context;
    session->server_ = true;
    session->ssl_ = a.SSL_new(context->ctx);
    session->in_ = a.BIO_new(a.BIO_s_mem());
    session->out_ = a.BIO_new(a.BIO_s_mem());
    if (session->ssl_ == nullptr || session->in_ == nullptr || session->out_ == nullptr) {
        error = lastError("TLS could not be set up");
        return nullptr;
    }
    a.SSL_set_bio(session->ssl_, session->in_, session->out_);
    a.SSL_set_accept_state(session->ssl_);
    return session;
}

std::unique_ptr<Session> Session::client(const std::shared_ptr<Context>& context, const std::string& hostName, std::string& error) {
    if (!context || context->server) {
        error = "No TLS client context";
        return nullptr;
    }
    Api& a = api();
    std::unique_ptr<Session> session(new Session());
    session->context_ = context;
    session->ssl_ = a.SSL_new(context->ctx);
    session->in_ = a.BIO_new(a.BIO_s_mem());
    session->out_ = a.BIO_new(a.BIO_s_mem());
    if (session->ssl_ == nullptr || session->in_ == nullptr || session->out_ == nullptr) {
        error = lastError("TLS could not be set up");
        return nullptr;
    }
    a.SSL_set_bio(session->ssl_, session->in_, session->out_);
    const bool name = !hostName.empty() && std::any_of(hostName.begin(), hostName.end(), [](char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; });
    if (name) {
        a.SSL_ctrl(session->ssl_, kCtrlSetHostName, 0, const_cast<char*>(hostName.c_str()));
    }
    if (context->pin.empty() && !hostName.empty()) {
        a.SSL_set1_host(session->ssl_, hostName.c_str());
    }
    a.SSL_set_connect_state(session->ssl_);
    session->advance();
    return session;
}

void Session::fail(const std::string& reason) {
    if (state_ != State::Failed) {
        state_ = State::Failed;
        error_ = reason;
    }
}

void Session::advance() {
    if (state_ != State::Handshake) {
        return;
    }
    Api& a = api();
    a.ERR_clear_error();
    const int result = a.SSL_do_handshake(ssl_);
    if (result == 1) {
        void* peer = a.SSL_get1_peer_certificate(ssl_);
        peerFingerprint_ = digestOf(peer);
        if (peer != nullptr) {
            a.X509_free(peer);
        }
        if (!server_) {
            if (!context_->pin.empty()) {
                if (!fingerprintsEqual(peerFingerprint_, context_->pin)) {
                    fail("The certificate of the host does not match the invitation");
                    return;
                }
            } else {
                const long verify = a.SSL_get_verify_result(ssl_);
                if (verify != 0) {
                    fail(std::string("The certificate of the host is not trusted: ") + a.X509_verify_cert_error_string(verify));
                    return;
                }
            }
        }
        state_ = State::Established;
        return;
    }
    const int code = a.SSL_get_error(ssl_, result);
    if (code == kWantRead || code == kWantWrite) {
        return;
    }
    if (!server_) {
        const long verify = a.SSL_get_verify_result(ssl_);
        if (verify != 0 && context_->pin.empty()) {
            fail(std::string("The certificate of the host is not trusted: ") + a.X509_verify_cert_error_string(verify));
            return;
        }
    }
    fail(lastError("The TLS handshake failed"));
}

bool Session::feed(const char* data, size_t size) {
    if (state_ == State::Failed || state_ == State::Closed) {
        return false;
    }
    Api& a = api();
    size_t done = 0;
    while (done < size) {
        const int chunk = static_cast<int>(std::min<size_t>(size - done, 1 << 20));
        const int wrote = a.BIO_write(in_, data + done, chunk);
        if (wrote <= 0) {
            fail("TLS could not take the received data");
            return false;
        }
        done += static_cast<size_t>(wrote);
    }
    advance();
    return state_ != State::Failed;
}

int Session::read(char* out, int capacity) {
    advance();
    if (state_ == State::Failed) {
        return -1;
    }
    if (state_ != State::Established) {
        return 0;
    }
    Api& a = api();
    a.ERR_clear_error();
    const int got = a.SSL_read(ssl_, out, capacity);
    if (got > 0) {
        return got;
    }
    const int code = a.SSL_get_error(ssl_, got);
    if (code == kWantRead || code == kWantWrite) {
        return 0;
    }
    if (code == kZeroReturn) {
        state_ = State::Closed;
        return -1;
    }
    fail(lastError("TLS could not read"));
    return -1;
}

bool Session::write(const char* data, size_t size) {
    if (state_ != State::Established) {
        return false;
    }
    Api& a = api();
    size_t done = 0;
    while (done < size) {
        a.ERR_clear_error();
        const int chunk = static_cast<int>(std::min<size_t>(size - done, 1 << 20));
        const int wrote = a.SSL_write(ssl_, data + done, chunk);
        if (wrote <= 0) {
            fail(lastError("TLS could not write"));
            return false;
        }
        done += static_cast<size_t>(wrote);
    }
    return true;
}

size_t Session::pendingCipher() const {
    const long pending = api().BIO_ctrl(out_, kCtrlPending, 0, nullptr);
    return pending > 0 ? static_cast<size_t>(pending) : 0;
}

int Session::takeCipher(char* out, int capacity) {
    if (pendingCipher() == 0) {
        return 0;
    }
    const int got = api().BIO_read(out_, out, capacity);
    return got > 0 ? got : 0;
}

std::string Session::protocol() const {
    return ssl_ != nullptr ? std::string(api().SSL_get_version(ssl_)) : std::string();
}

std::string Session::cipher() const {
    if (ssl_ == nullptr) {
        return std::string();
    }
    const void* current = api().SSL_get_current_cipher(ssl_);
    return current != nullptr ? std::string(api().SSL_CIPHER_get_name(current)) : std::string();
}

bool looksLikeTlsHello(const char* data, size_t size) {
    return size >= 1 && static_cast<unsigned char>(data[0]) == 0x16;
}

}
