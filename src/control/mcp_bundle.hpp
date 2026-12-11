#pragma once

#include <string>
#include <vector>

namespace nvj::mcpbundle {

struct Entry {
    std::string name;
    std::string data;
};

std::vector<unsigned char> storeZip(const std::vector<Entry>& entries);
std::string manifestJson(const std::string& url, const std::string& token, const std::string& version);
std::string proxyScript();
std::vector<unsigned char> buildBundle(const std::string& url, const std::string& token, const std::string& version);
std::string codexCommand(const std::string& url, const std::string& token);
std::string desktopConfig(const std::string& url, const std::string& token);

}
