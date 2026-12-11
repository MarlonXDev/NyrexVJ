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
    tools.push_back(tool("set_cell", "Puts a clip from the library into a cell, by its number from list_clips or by its name. Layers and columns count from 1.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"column", integerProperty("Column, from 1", 1, 64)}, {"clip", integerProperty("Clip number from list_clips, from 1", 1, 100000)}, {"clip_name", json{{"type", "string"}, {"description", "Clip name, used when no number is given"}}}}, json::array({"layer", "column"})));
    tools.push_back(tool("clear_cell", "Empties a cell. A clip that plays there stops.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"column", integerProperty("Column, from 1", 1, 64)}}, json::array({"layer", "column"})));
    tools.push_back(tool("set_effect", "Puts an effect into one of the four effect slots of a layer, with its default settings. Use a name from list_effects.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"slot", integerProperty("Effect slot, from 1", 1, 4)}, {"effect", json{{"type", "string"}, {"description", "Effect name from list_effects"}}}}, json::array({"layer", "slot", "effect"})));
    tools.push_back(tool("clear_effect", "Removes the effect from a slot of a layer.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"slot", integerProperty("Effect slot, from 1", 1, 32)}}, json::array({"layer", "slot"})));
    tools.push_back(tool("set_blend_mode", "Sets how a layer mixes with the layers below, for example Normal, Add, Screen, Multiply or Luma Key.", json{{"layer", integerProperty("Layer, from 1", 1, 64)}, {"blend", json{{"type", "string"}, {"description", "Name of the blend mode"}}}}, json::array({"layer", "blend"})));
    tools.push_back(tool("import_files", "Adds picture, video, sound, shader or 3D model files from this computer to the library. Give absolute paths.", json{{"paths", json{{"type", "array"}, {"items", json{{"type", "string"}}}, {"description", "Absolute file paths, 1 to 64"}}}}, json::array({"paths"})));
    tools.push_back(tool("add_layer", "Adds an empty layer. Without a position it goes on top.", json{{"at", integerProperty("Position of the new layer, from 1", 1, 16)}}, json::array()));
    tools.push_back(tool("remove_layer", "Removes a layer with its clips and effects.", json{{"layer", integerProperty("Layer, from 1", 1, 16)}}, json::array({"layer"})));
    tools.push_back(tool("add_column", "Adds an empty column. Without a position it goes at the end.", json{{"at", integerProperty("Position of the new column, from 1", 1, 32)}}, json::array()));
    tools.push_back(tool("remove_column", "Removes a column with the clips in it.", json{{"column", integerProperty("Column, from 1", 1, 32)}}, json::array({"column"})));
    tools.push_back(tool("set_owner_effect", "Puts an effect into a slot of the master, a group or one clip. Leave effect empty to clear the slot.", json{{"owner", json{{"type", "string"}, {"enum", json::array({"master", "group", "clip"})}}}, {"group", integerProperty("Group, from 1, for owner group", 1, 8)}, {"layer", integerProperty("Layer of the clip, from 1", 1, 16)}, {"column", integerProperty("Column of the clip, from 1", 1, 32)}, {"slot", integerProperty("Effect slot, from 1", 1, 32)}, {"effect", json{{"type", "string"}, {"description", "Name of the effect, empty clears the slot"}}}}, json::array({"owner", "slot"})));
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
    if (name == "import_files") {
        auto paths = args.find("paths");
        if (paths == args.end() || !paths->is_array() || paths->empty() || paths->size() > 64) {
            error = "Give 1 to 64 file paths";
            return false;
        }
        for (const json& item : *paths) {
            if (!item.is_string()) {
                error = "Every path must be text";
                return false;
            }
        }
        call.method = "POST";
        call.path = "clips/import";
        call.body = json{{"paths", *paths}}.dump();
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
    if (name == "set_cell" || name == "clear_cell") {
        int layer = 0;
        int column = 0;
        if (!readInteger(args, "layer", 1, 64, layer, error) || !readInteger(args, "column", 1, 64, column, error)) {
            return false;
        }
        call.path = "layers/" + std::to_string(layer) + "/clips/" + std::to_string(column);
        if (name == "clear_cell") {
            call.method = "DELETE";
            return true;
        }
        call.method = "PUT";
        auto number = args.find("clip");
        auto clipName = args.find("clip_name");
        if (number != args.end()) {
            int clip = 0;
            if (!readInteger(args, "clip", 1, 100000, clip, error)) {
                return false;
            }
            call.body = json{{"clip", clip}}.dump();
            return true;
        }
        if (clipName != args.end() && clipName->is_string() && !clipName->get<std::string>().empty() && clipName->get<std::string>().size() <= 256) {
            call.body = json{{"name", *clipName}}.dump();
            return true;
        }
        error = "Send the clip number or the clip name";
        return false;
    }
    if (name == "set_effect" || name == "clear_effect") {
        int layer = 0;
        int slot = 0;
        if (!readInteger(args, "layer", 1, 64, layer, error) || !readInteger(args, "slot", 1, 32, slot, error)) {
            return false;
        }
        call.path = "layers/" + std::to_string(layer) + "/effects/" + std::to_string(slot);
        if (name == "clear_effect") {
            call.method = "DELETE";
            return true;
        }
        auto effect = args.find("effect");
        if (effect == args.end() || !effect->is_string() || effect->get<std::string>().empty() || effect->get<std::string>().size() > 256) {
            error = "Send the name of the effect";
            return false;
        }
        call.method = "PUT";
        call.body = json{{"effect", *effect}}.dump();
        return true;
    }
    if (name == "add_layer" || name == "add_column") {
        call.method = "POST";
        call.path = name == "add_layer" ? "layers" : "columns";
        if (args.contains("at")) {
            int at = 0;
            if (!readInteger(args, "at", 1, name == "add_layer" ? 16 : 32, at, error)) {
                return false;
            }
            call.body = json{{"at", at}}.dump();
        }
        return true;
    }
    if (name == "remove_layer" || name == "remove_column") {
        int index = 0;
        const bool layer = name == "remove_layer";
        if (!readInteger(args, layer ? "layer" : "column", 1, layer ? 16 : 32, index, error)) {
            return false;
        }
        call.method = "DELETE";
        call.path = std::string(layer ? "layers/" : "columns/") + std::to_string(index);
        return true;
    }
    if (name == "set_owner_effect") {
        auto owner = args.find("owner");
        int slot = 0;
        if (owner == args.end() || !owner->is_string() || !readInteger(args, "slot", 1, 32, slot, error)) {
            if (error.empty()) {
                error = "Send the owner: master, group or clip";
            }
            return false;
        }
        const std::string kind = owner->get<std::string>();
        if (kind == "master") {
            call.path = "master/effects/" + std::to_string(slot);
        } else if (kind == "group") {
            int group = 0;
            if (!readInteger(args, "group", 1, 8, group, error)) {
                return false;
            }
            call.path = "groups/" + std::to_string(group) + "/effects/" + std::to_string(slot);
        } else if (kind == "clip") {
            int layer = 0;
            int column = 0;
            if (!readInteger(args, "layer", 1, 16, layer, error) || !readInteger(args, "column", 1, 32, column, error)) {
                return false;
            }
            call.path = "layers/" + std::to_string(layer) + "/clips/" + std::to_string(column) + "/effects/" + std::to_string(slot);
        } else {
            error = "Send the owner: master, group or clip";
            return false;
        }
        auto effect = args.find("effect");
        if (effect == args.end() || !effect->is_string() || effect->get<std::string>().empty()) {
            call.method = "DELETE";
            return true;
        }
        if (effect->get<std::string>().size() > 256) {
            error = "Send the name of the effect";
            return false;
        }
        call.method = "PUT";
        call.body = json{{"effect", *effect}}.dump();
        return true;
    }
    if (name == "set_blend_mode") {
        int layer = 0;
        if (!readInteger(args, "layer", 1, 64, layer, error)) {
            return false;
        }
        auto blend = args.find("blend");
        if (blend == args.end() || !blend->is_string() || blend->get<std::string>().empty() || blend->get<std::string>().size() > 40) {
            error = "Send the name of the blend mode";
            return false;
        }
        call.method = "PUT";
        call.path = "layers/" + std::to_string(layer) + "/blend";
        call.body = json{{"blend", *blend}}.dump();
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
