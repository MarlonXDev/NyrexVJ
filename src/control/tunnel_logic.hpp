#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace nvj::tunnel {

constexpr const char* kPackVersion = "2026.10.7";
constexpr unsigned long long kMaxPackBytes = 120ull * 1024ull * 1024ull;
constexpr int kMinLocalPort = 20000;
constexpr int kMaxLocalPort = 60000;

struct Package {
    std::string version;
    std::string platform;
    std::string assetName;
    std::string url;
    std::string sha256;
    unsigned long long maxBytes = kMaxPackBytes;
};

std::string platformKey();
bool choosePackage(const std::string& platform, Package& package, std::string& reason);
bool trustedUrl(const std::string& url);
bool validHost(const std::string& host);
bool normalizeHost(const std::string& text, std::string& host);
bool parseQuickTunnelUrl(const std::string& line, std::string& url);
std::vector<std::string> hostArguments(int localPort);
std::vector<std::string> guestArguments(const std::string& host, int localPort);
std::filesystem::path installFolder();
std::filesystem::path installFile(const std::string& platform);
std::filesystem::path locate(std::string& source);
std::string describeExit(const std::string& output, const std::string& exitText);

}
