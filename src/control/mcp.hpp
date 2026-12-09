#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace nvj::mcp {

constexpr const char* kProtocolVersion = "2025-06-18";

struct Call {
    std::string method;
    std::string path;
    std::string body;
};

nlohmann::json toolList();
bool toolCall(const std::string& name, const nlohmann::json& arguments, Call& call, std::string& error);
nlohmann::json initializeResult(const std::string& version);
nlohmann::json rpcResult(const nlohmann::json& id, const nlohmann::json& result);
nlohmann::json rpcError(const nlohmann::json& id, int code, const std::string& message);
nlohmann::json toolResult(int status, const std::string& body);

}
