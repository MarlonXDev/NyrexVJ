#include "control/tunnel_logic.hpp"

#include "core/log.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace nvj::tunnel {

namespace {

constexpr const char* kReleaseBase = "https://github.com/cloudflare/cloudflared/releases/download/";
constexpr const char* kDomain = ".trycloudflare.com";
constexpr const char* kLinuxHash = "1f99fb518b83dec2ba8d870a7cc991d82a77e6196295a3d2754ba17ab9f91872";
constexpr const char* kWindowsHash = "2493dbc168923bb3e59e5e7716f71deced92992eea9acd6e9d74f84ac7751343";

bool hostChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '.';
}

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}

std::string platformKey() {
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
    return "windows-amd64";
#elif defined(__linux__) && defined(__x86_64__)
    return "linux-amd64";
#else
    return std::string();
#endif
}

bool choosePackage(const std::string& platform, Package& package, std::string& reason) {
    package = Package();
    package.version = kPackVersion;
    package.platform = platform;
    if (platform == "windows-amd64") {
        package.assetName = "cloudflared-windows-amd64.exe";
        package.sha256 = kWindowsHash;
    } else if (platform == "linux-amd64") {
        package.assetName = "cloudflared-linux-amd64";
        package.sha256 = kLinuxHash;
    } else {
        reason = "There is no ready made cloudflared file for this system. Put your own cloudflared file in the tunnel folder of the data folder.";
        return false;
    }
    package.url = std::string(kReleaseBase) + package.version + "/" + package.assetName;
    return true;
}

bool trustedUrl(const std::string& url) {
    const std::string prefix = kReleaseBase;
    if (url.size() <= prefix.size() || url.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    const std::string rest = url.substr(prefix.size());
    const size_t slash = rest.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= rest.size()) {
        return false;
    }
    if (rest.find('/', slash + 1) != std::string::npos) {
        return false;
    }
    for (char c : rest) {
        if (c == '?' || c == '#' || c == '%' || c == '\\' || c == ' ' || static_cast<unsigned char>(c) < 0x21) {
            return false;
        }
    }
    return rest.find("..") == std::string::npos;
}

bool validHost(const std::string& host) {
    const size_t domain = std::string(kDomain).size();
    if (host.size() <= domain || host.size() > 120) {
        return false;
    }
    if (host.compare(host.size() - domain, domain, kDomain) != 0) {
        return false;
    }
    const std::string name = host.substr(0, host.size() - domain);
    if (name == "api" || name == "www") {
        return false;
    }
    size_t labelStart = 0;
    for (size_t i = 0; i <= name.size(); ++i) {
        if (i == name.size() || name[i] == '.') {
            const size_t length = i - labelStart;
            if (length == 0 || length > 63 || name[labelStart] == '-' || name[i - 1] == '-') {
                return false;
            }
            labelStart = i + 1;
            continue;
        }
        const char c = name[i];
        if (!(std::islower(static_cast<unsigned char>(c)) != 0 || std::isdigit(static_cast<unsigned char>(c)) != 0 || c == '-')) {
            return false;
        }
    }
    return true;
}

bool normalizeHost(const std::string& text, std::string& host) {
    std::string value = text;
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())) != 0) {
        value.erase(value.begin());
    }
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())) != 0) {
        value.pop_back();
    }
    value = lower(value);
    if (value.compare(0, 8, "https://") == 0) {
        value.erase(0, 8);
    }
    const size_t end = value.find_first_of("/?#");
    if (end != std::string::npos) {
        const std::string rest = value.substr(end);
        if (rest.find_first_not_of("/") != std::string::npos) {
            return false;
        }
        value.erase(end);
    }
    if (!validHost(value)) {
        return false;
    }
    host = value;
    return true;
}

bool parseQuickTunnelUrl(const std::string& line, std::string& url) {
    size_t position = 0;
    while ((position = line.find("https://", position)) != std::string::npos) {
        size_t end = position + 8;
        while (end < line.size() && hostChar(line[end])) {
            ++end;
        }
        std::string host = lower(line.substr(position + 8, end - position - 8));
        while (!host.empty() && host.back() == '.') {
            host.pop_back();
        }
        if (validHost(host)) {
            url = "https://" + host;
            return true;
        }
        position = end;
    }
    return false;
}

std::vector<std::string> hostArguments(int localPort) {
    return {"tunnel", "--no-autoupdate", "--url", "http://127.0.0.1:" + std::to_string(localPort)};
}

std::vector<std::string> guestArguments(const std::string& host, int localPort) {
    return {"access", "tcp", "--hostname", host, "--url", "127.0.0.1:" + std::to_string(localPort)};
}

std::filesystem::path installFolder() {
    return std::filesystem::path(userDataDir()) / "tunnel";
}

std::filesystem::path installFile(const std::string& platform) {
    const bool windows = platform.compare(0, 7, "windows") == 0;
    return installFolder() / (windows ? "cloudflared.exe" : "cloudflared");
}

std::filesystem::path locate(std::string& source) {
    source.clear();
    if (const char* env = std::getenv("NYREXVJ_CLOUDFLARED")) {
        if (*env != '\0') {
            std::error_code ec;
            const std::filesystem::path path(env);
            if (std::filesystem::is_regular_file(path, ec)) {
                source = "the file named in NYREXVJ_CLOUDFLARED";
                return path;
            }
            return std::filesystem::path();
        }
    }
    const std::string platform = platformKey();
    std::error_code ec;
    const std::filesystem::path own = installFile(platform.empty() ? std::string("linux") : platform);
    if (std::filesystem::is_regular_file(own, ec)) {
        source = "the tunnel folder";
        return own;
    }
    return std::filesystem::path();
}

std::string describeExit(const std::string& output, const std::string& exitText) {
    std::string lastLine;
    size_t start = 0;
    while (start < output.size()) {
        size_t end = output.find('\n', start);
        if (end == std::string::npos) {
            end = output.size();
        }
        std::string line = output.substr(start, end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (!line.empty()) {
            lastLine = line;
        }
        start = end + 1;
    }
    if (lastLine.size() > 200) {
        lastLine.resize(200);
    }
    if (lastLine.empty()) {
        return exitText;
    }
    return exitText + ": " + lastLine;
}

}
