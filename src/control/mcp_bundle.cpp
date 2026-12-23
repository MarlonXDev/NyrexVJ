#include "control/mcp_bundle.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>

namespace nvj::mcpbundle {

namespace {

std::uint32_t crc32(const std::string& data) {
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> made{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            made[i] = c;
        }
        return made;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const char ch : data) {
        crc = table[(crc ^ static_cast<unsigned char>(ch)) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

void put16(std::vector<unsigned char>& out, std::uint32_t value) {
    out.push_back(static_cast<unsigned char>(value & 0xFFu));
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
}

void put32(std::vector<unsigned char>& out, std::uint32_t value) {
    put16(out, value & 0xFFFFu);
    put16(out, value >> 16);
}

}

std::vector<unsigned char> storeZip(const std::vector<Entry>& entries) {
    std::vector<unsigned char> out;
    std::vector<unsigned char> central;
    for (const Entry& entry : entries) {
        const std::uint32_t crc = crc32(entry.data);
        const std::uint32_t size = static_cast<std::uint32_t>(entry.data.size());
        const std::uint32_t offset = static_cast<std::uint32_t>(out.size());
        put32(out, 0x04034B50u);
        put16(out, 20);
        put16(out, 0x0800);
        put16(out, 0);
        put16(out, 0);
        put16(out, 0x21);
        put32(out, crc);
        put32(out, size);
        put32(out, size);
        put16(out, static_cast<std::uint32_t>(entry.name.size()));
        put16(out, 0);
        out.insert(out.end(), entry.name.begin(), entry.name.end());
        out.insert(out.end(), entry.data.begin(), entry.data.end());
        put32(central, 0x02014B50u);
        put16(central, 20);
        put16(central, 20);
        put16(central, 0x0800);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0x21);
        put32(central, crc);
        put32(central, size);
        put32(central, size);
        put16(central, static_cast<std::uint32_t>(entry.name.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central.insert(central.end(), entry.name.begin(), entry.name.end());
    }
    const std::uint32_t centralOffset = static_cast<std::uint32_t>(out.size());
    out.insert(out.end(), central.begin(), central.end());
    put32(out, 0x06054B50u);
    put16(out, 0);
    put16(out, 0);
    put16(out, static_cast<std::uint32_t>(entries.size()));
    put16(out, static_cast<std::uint32_t>(entries.size()));
    put32(out, static_cast<std::uint32_t>(central.size()));
    put32(out, centralOffset);
    put16(out, 0);
    return out;
}

std::string manifestJson(const std::string& url, const std::string& token, const std::string& version) {
    nlohmann::json manifest;
    manifest["manifest_version"] = "0.2";
    manifest["name"] = "nyrexvj";
    manifest["display_name"] = "NyrexVJ";
    manifest["version"] = version.empty() ? std::string("0.0.0") : version;
    manifest["description"] = "Controls the NyrexVJ program that runs on this computer: clips, columns, decks, effects and controls.";
    manifest["author"] = {{"name", "NyrexFur"}};
    manifest["license"] = "MIT";
    manifest["server"] = {
        {"type", "node"},
        {"entry_point", "server/index.js"},
        {"mcp_config", {{"command", "node"}, {"args", nlohmann::json::array({"${__dirname}/server/index.js"})}, {"env", {{"NYREXVJ_URL", url}, {"NYREXVJ_TOKEN", token}}}}}};
    manifest["compatibility"] = {{"platforms", nlohmann::json::array({"win32", "darwin", "linux"})}, {"runtimes", {{"node", ">=18.0.0"}}}};
    return manifest.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string proxyScript() {
    return R"js(const url = process.env.NYREXVJ_URL;
const token = process.env.NYREXVJ_TOKEN;
let buffer = "";
let queue = Promise.resolve();

function reply(message) {
  process.stdout.write(JSON.stringify(message) + "\n");
}

async function forward(line) {
  let request;
  try {
    request = JSON.parse(line);
  } catch (error) {
    reply({ jsonrpc: "2.0", id: null, error: { code: -32700, message: "Parse error" } });
    return;
  }
  try {
    const response = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json", "Authorization": "Bearer " + token },
      body: JSON.stringify(request)
    });
    if (response.status === 202 || request.id === undefined) {
      return;
    }
    const text = await response.text();
    if (text.length > 0) {
      process.stdout.write(text.trim() + "\n");
    }
  } catch (error) {
    if (request.id !== undefined) {
      reply({ jsonrpc: "2.0", id: request.id, error: { code: -32000, message: "NyrexVJ is not reachable. Start NyrexVJ and turn on the web interface. " + String(error) } });
    }
  }
}

process.stdin.setEncoding("utf8");
process.stdin.on("data", (chunk) => {
  buffer += chunk;
  let newline = buffer.indexOf("\n");
  while (newline >= 0) {
    const line = buffer.slice(0, newline).trim();
    buffer = buffer.slice(newline + 1);
    if (line.length > 0) {
      queue = queue.then(() => forward(line));
    }
    newline = buffer.indexOf("\n");
  }
});
)js";
}

std::vector<unsigned char> buildBundle(const std::string& url, const std::string& token, const std::string& version) {
    return storeZip({{"manifest.json", manifestJson(url, token, version)}, {"server/index.js", proxyScript()}});
}

std::string codexCommand(const std::string& url, const std::string& token) {
    return "codex mcp add nyrexvj -- npx -y mcp-remote " + url + " --header \"Authorization: Bearer " + token + "\"";
}

std::string desktopConfig(const std::string& url, const std::string& token) {
    nlohmann::json config;
    config["mcpServers"]["nyrexvj"] = {{"command", "npx"}, {"args", nlohmann::json::array({"-y", "mcp-remote", url, "--header", "Authorization: Bearer " + token})}};
    return config.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

}
