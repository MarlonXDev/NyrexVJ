#include "check.hpp"
#include "control/mcp.hpp"

#include <set>
#include <string>

using nlohmann::json;

int main() {
    const json tools = nvj::mcp::toolList();
    CHECK(tools.is_array() && tools.size() == 12);
    std::set<std::string> names;
    for (const json& item : tools) {
        CHECK(item.contains("name") && item.contains("description") && item["inputSchema"]["type"] == "object");
        names.insert(item["name"].get<std::string>());
    }
    CHECK(names.size() == tools.size());

    nvj::mcp::Call call;
    std::string error;
    CHECK(nvj::mcp::toolCall("get_status", json::object(), call, error) && call.method == "GET" && call.path == "status");
    CHECK(nvj::mcp::toolCall("list_controls", nullptr, call, error) && call.path == "controls");
    CHECK(nvj::mcp::toolCall("set_control", json{{"id", "master/level"}, {"value", 0.4}}, call, error));
    CHECK(call.method == "PUT" && call.path == "controls/master/level" && json::parse(call.body)["value"] == 0.4);
    CHECK(nvj::mcp::toolCall("set_control", json{{"id", "master/blackout"}, {"value", true}}, call, error));
    CHECK(!nvj::mcp::toolCall("set_control", json{{"id", "master/level"}, {"value", "x"}}, call, error));
    CHECK(!nvj::mcp::toolCall("set_control", json{{"id", "../etc"}, {"value", 1}}, call, error));
    CHECK(!nvj::mcp::toolCall("get_control", json{{"id", "a b"}}, call, error));
    CHECK(nvj::mcp::toolCall("trigger_clip", json{{"layer", 2}, {"column", 5}}, call, error));
    CHECK(call.method == "POST" && call.path == "layers/2/clips/5/trigger");
    CHECK(!nvj::mcp::toolCall("trigger_clip", json{{"layer", 0}, {"column", 5}}, call, error));
    CHECK(!nvj::mcp::toolCall("trigger_clip", json{{"layer", 1.5}, {"column", 5}}, call, error));
    CHECK(nvj::mcp::toolCall("clear_layer", json{{"layer", 3}}, call, error) && call.path == "layers/3/clear");
    CHECK(nvj::mcp::toolCall("trigger_column", json{{"column", 8}}, call, error) && call.path == "columns/8/trigger");
    CHECK(nvj::mcp::toolCall("activate_deck", json{{"deck", 4}}, call, error) && call.path == "decks/4/activate");
    CHECK(nvj::mcp::toolCall("load_preset", json{{"source", "factory"}, {"name", "Neon"}}, call, error) && call.path == "presets/load");
    CHECK(!nvj::mcp::toolCall("load_preset", json{{"source", "factory"}}, call, error));
    CHECK(!nvj::mcp::toolCall("format_disk", json::object(), call, error) && error.find("Unknown") == 0);

    const json init = nvj::mcp::initializeResult("0.122.0");
    CHECK(init["protocolVersion"] == nvj::mcp::kProtocolVersion && init["serverInfo"]["version"] == "0.122.0");
    CHECK(nvj::mcp::rpcResult(7, json::object())["id"] == 7);
    CHECK(nvj::mcp::rpcError("a", -32601, "x")["error"]["code"] == -32601);
    const json good = nvj::mcp::toolResult(200, "{\"ok\":true}");
    CHECK(good["isError"] == false && good["content"][0]["text"] == "{\"ok\":true}");
    CHECK(nvj::mcp::toolResult(404, "")["isError"] == true);
    return testing::finish();
}
