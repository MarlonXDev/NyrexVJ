#include "media/tls_trust.hpp"

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace nvj {

std::string tlsTrustFile() {
    static const std::string file = [] {
        std::error_code ec;
        const char* chosen = std::getenv("SSL_CERT_FILE");
        if (chosen != nullptr && *chosen != '\0' && std::filesystem::is_regular_file(chosen, ec)) {
            return std::string(chosen);
        }
        for (const char* path : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem", "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem"}) {
            if (std::filesystem::is_regular_file(path, ec)) {
                return std::string(path);
            }
        }
        return std::string();
    }();
    return file;
}

}
