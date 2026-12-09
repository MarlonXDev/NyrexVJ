#include "control/mcp.hpp"

#include <cmath>

namespace nvj::mcp {

namespace {

using json = nlohmann::json;

json tool(const char* name, const char* description, json properties, json required) {
    json schema;
    schema["type"] = "object";
    schema["properties"] = std::move(properties);
    if (!required.empty()) {
        schema["required"] = std::move(required);
    }
    json item;
    item["name"] = name;
    item["description"] = description;
    item["inputSchema"] = std::move(schema);
    return item;
}

json integerProperty(const char* description, int minimum, int maximum) {
    return json{{"type", "integer"}, {"description", description}, {"minimum", minimum}, {"maximum", maximum}};
}

bool readInteger(const json& arguments, const char* key, int minimum, int maximum, int& value, std::string& error) {
    auto it = arguments.find(key);
    if (it == arguments.end() || !it->is_number()) {
        error = std::string("Missing number: ") + key;
        return false;
    }
    const double raw = it->get<double>();
    if (!std::isfinite(raw) || raw != std::floor(raw) || raw < minimum || raw > maximum) {
        error = std::string("Out of range: ") + key;
        return false;
    }
    value = static_cast<int>(raw);
    return true;
}

bool safeControlId(const std::string& id) {
    if (id.empty() || id.size() > 120 || id.front() == '/' || id.back() == '/' || id.find("..") != std::string::npos || id.find("//") != std::string::npos) {
        return false;
    }
    for (unsigned char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' || c == '.';
        if (!ok) {
            return false;
        }
    }
    return true;
}

}

json toolList() {
    json tools = json::array();
    tools.push_back(tool("get_status", "Reads the current state of NyrexVJ: tempo, active deck, which clip plays on each layer and the output.", json::object(), json::array()));
    tools.push_back(tool("list_clips", "Lists every clip in the library with its number.", json::object(), json::array()));
    tools.push_back(tool("list_effects", "Lists every effect that can be used.", json::object(), json::array()));
    tools.push_back(tool("list_controls", "Lists every control that can be read or set, with its id and range.", json::object(), json::array()));
    tools.push_back(tool("get_control", "Reads one control by its id, for example master/level or layer/1/opacity.", json{{"id", json{{"type", "string"}, {"description", "Control id from list_controls"}}}}, json::array({"id"})));
    tools.push_back(tool("set_control", "Sets one control by its id. Numbers usually go from 0 to 1, switches take true or false.", json{{"id", json{{"type", "string"}, {"description", "Control id from list_controls"}}}, {"value", json{{"description", "New value, a number or true or false"}}}}, json::array({"id", "value"})));
    tools.push_back(tool("trigger_clip", "Starts the clip in a cell. Layers and columns count from 1.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"column", integerProperty("Column, from 1", 1, 64)}}, json::array({"layer", "column"})));
    tools.push_back(tool("clear_layer", "Stops the clip on a layer.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}}, json::array({"layer"})));
    tools.push_back(tool("trigger_column", "Starts every clip in a column.", json{{"column", integerProperty("Column, from 1", 1, 64)}}, json::array({"column"})));
    tools.push_back(tool("activate_deck", "Switches to a deck. Decks count from 1.", json{{"deck", integerProperty("Deck, from 1", 1, 64)}}, json::array({"deck"})));
    tools.push_back(tool("list_presets", "Lists the factory presets and your own presets.", json::object(), json::array()));
    tools.push_back(tool("load_preset", "Loads a preset into the current deck.", json{{"source", json{{"type", "string"}, {"enum", json::array({"factory", "user"})}}}, {"name", json{{"type", "string"}}}}, json::array({"source", "name"})));
    return tools;
}

bool toolCall(const std::string& name, const json& arguments, Call& call, std::string& error) {
    const json args = arguments.is_object() ? arguments : json::object();
    call = Call{};
    if (name == "get_status" || name == "list_clips" || name == "list_effects" || name == "list_controls" || name == "list_presets") {
        call.method = "GET";
        call.path = name == "get_status" ? "status" : (name == "list_clips" ? "clips" : (name == "list_effects" ? "effects" : (name == "list_controls" ? "controls" : "presets")));
        return true;
    }
    if (name == "get_control" || name == "set_control") {
        auto id = args.find("id");
        if (id == args.end() || !id->is_string() || !safeControlId(id->get<std::string>())) {
            error = "The control id is missing or not valid";
            return false;
        }
        call.path = "controls/" + id->get<std::string>();
        if (name == "get_control") {
            call.method = "GET";
            return true;
        }
        auto value = args.find("value");
        if (value == args.end() || !(value->is_number() || value->is_boolean())) {
            error = "The value must be a number or true or false";
            return false;
        }
        call.method = "PUT";
        call.body = json{{"value", *value}}.dump();
        return true;
    }
    if (name == "trigger_clip") {
        int layer = 0;
        int column = 0;
        if (!readInteger(args, "layer", 1, 64, layer, error) || !readInteger(args, "column", 1, 64, column, error)) {
            return false;
        }
        call.method = "POST";
        call.path = "layers/" + std::to_string(layer) + "/clips/" + std::to_string(column) + "/trigger";
        return true;
    }
    if (name == "clear_layer") {
        int layer = 0;
        if (!readInteger(args, "layer", 1, 64, layer, error)) {
            return false;
        }
        call.method = "POST";
        call.path = "layers/" + std::to_string(layer) + "/clear";
        return true;
    }
    if (name == "trigger_column") {
        int column = 0;
        if (!readInteger(args, "column", 1, 64, column, error)) {
            return false;
        }
        call.method = "POST";
        call.path = "columns/" + std::to_string(column) + "/trigger";
        return true;
    }
    if (name == "activate_deck") {
        int deck = 0;
        if (!readInteger(args, "deck", 1, 64, deck, error)) {
            return false;
        }
        call.method = "POST";
        call.path = "decks/" + std::to_string(deck) + "/activate";
        return true;
    }
    if (name == "load_preset") {
        auto source = args.find("source");
        auto preset = args.find("name");
        if (source == args.end() || !source->is_string() || preset == args.end() || !preset->is_string()) {
            error = "Send the source and the name of the preset";
            return false;
        }
        call.method = "POST";
        call.path = "presets/load";
        call.body = json{{"source", *source}, {"name", *preset}}.dump();
        return true;
    }
    error = "Unknown tool: " + name;
    return false;
}

json initializeResult(const std::string& version) {
    json result;
    result["protocolVersion"] = kProtocolVersion;
    result["capabilities"] = json{{"tools", json{{"listChanged", false}}}};
    result["serverInfo"] = json{{"name", "NyrexVJ"}, {"version", version}};
    result["instructions"] = "Controls a running NyrexVJ. Start with get_status and list_controls. Layers, columns and decks count from 1.";
    return result;
}

json rpcResult(const json& id, const json& result) {
    return json{{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
}

json rpcError(const json& id, int code, const std::string& message) {
    return json{{"jsonrpc", "2.0"}, {"id", id}, {"error", json{{"code", code}, {"message", message}}}};
}

json toolResult(int status, const std::string& body) {
    json result;
    result["content"] = json::array({json{{"type", "text"}, {"text", body.empty() ? std::string("{}") : body}}});
    result["isError"] = status < 200 || status >= 300;
    return result;
}

}
