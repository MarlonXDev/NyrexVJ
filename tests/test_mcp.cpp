#include "check.hpp"
#include "control/mcp.hpp"
#include "control/mcp_bundle.hpp"

#include <cstdint>
#include <set>
#include <vector>
#include <string>

using nlohmann::json;

namespace {

std::uint32_t read32(const std::vector<unsigned char>& data, size_t at) {
    return static_cast<std::uint32_t>(data[at]) | (static_cast<std::uint32_t>(data[at + 1]) << 8) | (static_cast<std::uint32_t>(data[at + 2]) << 16) | (static_cast<std::uint32_t>(data[at + 3]) << 24);
}

unsigned read16(const std::vector<unsigned char>& data, size_t at) {
    return static_cast<unsigned>(data[at]) | (static_cast<unsigned>(data[at + 1]) << 8);
}

void testBundle() {
    const std::vector<unsigned char> zip = nvj::mcpbundle::buildBundle("http://127.0.0.1:9020/api/v1/mcp", "secret-token", "0.127.0");
    CHECK(zip.size() > 100);
    CHECK(read32(zip, 0) == 0x04034B50u);
    const size_t end = zip.size() - 22;
    CHECK(read32(zip, end) == 0x06054B50u);
    CHECK(read16(zip, end + 10) == 2);
    size_t at = read32(zip, end + 16);
    std::set<std::string> names;
    std::string manifest;
    for (int i = 0; i < 2; ++i) {
        CHECK(read32(zip, at) == 0x02014B50u);
        const unsigned nameLength = read16(zip, at + 28);
        const std::string name(zip.begin() + static_cast<std::ptrdiff_t>(at + 46), zip.begin() + static_cast<std::ptrdiff_t>(at + 46 + nameLength));
        names.insert(name);
        const size_t local = read32(zip, at + 42);
        const std::uint32_t size = read32(zip, at + 24);
        CHECK(read32(zip, local) == 0x04034B50u);
        const size_t data = local + 30 + read16(zip, local + 26) + read16(zip, local + 28);
        const std::string content(zip.begin() + static_cast<std::ptrdiff_t>(data), zip.begin() + static_cast<std::ptrdiff_t>(data + size));
        if (name == "manifest.json") {
            manifest = content;
        }
        if (name == "server/index.js") {
            CHECK(content.find("NYREXVJ_TOKEN") != std::string::npos);
            CHECK(content.find("Authorization") != std::string::npos);
        }
        at += 46 + nameLength + read16(zip, at + 30) + read16(zip, at + 32);
    }
    CHECK(names.count("manifest.json") == 1 && names.count("server/index.js") == 1);
    const json parsed = json::parse(manifest, nullptr, false);
    CHECK(!parsed.is_discarded());
    CHECK(parsed["server"]["entry_point"] == "server/index.js");
    CHECK(parsed["server"]["mcp_config"]["env"]["NYREXVJ_TOKEN"] == "secret-token");
    CHECK(parsed["version"] == "0.127.0");
    CHECK(parsed["author"]["name"] == "NyrexFur");
    CHECK(nvj::mcpbundle::codexCommand("http://x/mcp", "t").find("codex mcp add nyrexvj") == 0);
    const json desktop = json::parse(nvj::mcpbundle::desktopConfig("http://x/mcp", "t"), nullptr, false);
    CHECK(desktop["mcpServers"]["nyrexvj"]["command"] == "npx");
}

}

int main() {
    testBundle();
    const json tools = nvj::mcp::toolList();
    CHECK(tools.is_array() && tools.size() == 23);
    std::set<std::string> names;
    for (const json& item : tools) {
        CHECK(item.contains("name") && item.contains("description") && item["inputSchema"]["type"] == "object");
        names.insert(item["name"].get<std::string>());
        if (item["inputSchema"]["properties"].contains("slot")) {
            CHECK(item["inputSchema"]["properties"]["slot"]["maximum"] == 32);
        }
    }
    CHECK(names.size() == tools.size());

    nvj::mcp::Call call;
    std::string error;
    CHECK(nvj::mcp::toolCall("get_status", json::object(), call, error) && call.method == "GET" && call.path == "status");
    CHECK(nvj::mcp::toolCall("list_controls", nullptr, call, error) && call.path == "controls");
    CHECK(nvj::mcp::toolCall("add_layer", json::object(), call, error) && call.method == "POST" && call.path == "layers" && call.body.empty());
    CHECK(nvj::mcp::toolCall("add_column", json{{"at", 3}}, call, error) && call.path == "columns" && call.body.find("3") != std::string::npos);
    CHECK(nvj::mcp::toolCall("remove_layer", json{{"layer", 2}}, call, error) && call.method == "DELETE" && call.path == "layers/2");
    CHECK(!nvj::mcp::toolCall("remove_column", json{{"column", 40}}, call, error));
    CHECK(nvj::mcp::toolCall("set_owner_effect", json{{"owner", "master"}, {"slot", 2}, {"effect", "Blur"}}, call, error) && call.method == "PUT" && call.path == "master/effects/2");
    CHECK(nvj::mcp::toolCall("set_owner_effect", json{{"owner", "clip"}, {"layer", 1}, {"column", 4}, {"slot", 1}}, call, error) && call.method == "DELETE" && call.path == "layers/1/clips/4/effects/1");
    CHECK(!nvj::mcp::toolCall("set_owner_effect", json{{"owner", "group"}, {"slot", 1}}, call, error));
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
    CHECK(nvj::mcp::toolCall("set_cell", json{{"layer", 1}, {"column", 3}, {"clip", 12}}, call, error));
    CHECK(call.method == "PUT" && call.path == "layers/1/clips/3" && json::parse(call.body)["clip"] == 12);
    CHECK(nvj::mcp::toolCall("set_cell", json{{"layer", 2}, {"column", 1}, {"clip_name", "Plasma"}}, call, error));
    CHECK(json::parse(call.body)["name"] == "Plasma");
    CHECK(!nvj::mcp::toolCall("set_cell", json{{"layer", 2}, {"column", 1}}, call, error));
    CHECK(!nvj::mcp::toolCall("set_cell", json{{"layer", 2}, {"column", 1}, {"clip", 0}}, call, error));
    CHECK(nvj::mcp::toolCall("clear_cell", json{{"layer", 4}, {"column", 8}}, call, error) && call.method == "DELETE" && call.path == "layers/4/clips/8");
    CHECK(nvj::mcp::toolCall("set_effect", json{{"layer", 1}, {"slot", 2}, {"effect", "Kaleido"}}, call, error));
    CHECK(call.method == "PUT" && call.path == "layers/1/effects/2" && json::parse(call.body)["effect"] == "Kaleido");
    CHECK(!nvj::mcp::toolCall("set_effect", json{{"layer", 1}, {"slot", 33}, {"effect", "Kaleido"}}, call, error));
    CHECK(!nvj::mcp::toolCall("set_effect", json{{"layer", 1}, {"slot", 1}}, call, error));
    CHECK(nvj::mcp::toolCall("clear_effect", json{{"layer", 1}, {"slot", 1}}, call, error) && call.method == "DELETE");
    CHECK(nvj::mcp::toolCall("set_blend_mode", json{{"layer", 3}, {"blend", "Luma Key"}}, call, error));
    CHECK(call.method == "PUT" && call.path == "layers/3/blend" && json::parse(call.body)["blend"] == "Luma Key");
    CHECK(!nvj::mcp::toolCall("set_blend_mode", json{{"layer", 3}, {"blend", std::string(60, 'x')}}, call, error));
    CHECK(nvj::mcp::toolCall("import_files", json{{"paths", json::array({"/media/a.mp4"})}}, call, error));
    CHECK(call.method == "POST" && call.path == "clips/import" && call.body.find("/media/a.mp4") != std::string::npos);
    CHECK(!nvj::mcp::toolCall("import_files", json{{"paths", json::array()}}, call, error));
    CHECK(!nvj::mcp::toolCall("import_files", json{{"paths", json::array({1})}}, call, error));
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
