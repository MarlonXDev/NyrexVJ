#include "control/api_router.hpp"

#include <iterator>

#include <fstream>

#include <filesystem>

#include "control/api_json.hpp"
#include "control/api_page.hpp"
#include "control/control_targets.hpp"
#include "control/mcp.hpp"
#include "core/preset.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj::api {

using json = nlohmann::json;

namespace {

constexpr size_t kMaxPresetNameBytes = 96;


Reply ready(HttpResponse response) {
    Reply reply;
    reply.response = std::move(response);
    return reply;
}

std::vector<std::string> splitPath(const std::string& path) {
    std::vector<std::string> parts;
    size_t start = 1;
    while (start <= path.size()) {
        size_t end = path.find('/', start);
        if (end == std::string::npos) {
            end = path.size();
        }
        parts.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

bool parseIndex(const std::string& text, int low, int high, int& value) {
    if (text.empty() || text.size() > 3) {
        return false;
    }
    int parsed = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        parsed = parsed * 10 + (c - '0');
    }
    if (parsed < low || parsed > high) {
        return false;
    }
    value = parsed;
    return true;
}

std::string joinPath(const std::vector<std::string>& parts, size_t from) {
    std::string out;
    for (size_t i = from; i < parts.size(); ++i) {
        if (i > from) {
            out += '/';
        }
        out += parts[i];
    }
    return out;
}


bool jsonContentType(const HttpRequest& request) {
    const std::string* type = request.header("content-type");
    if (type == nullptr) {
        return false;
    }
    const std::string lower = lowerAscii(*type);
    if (lower.compare(0, 16, "application/json") != 0) {
        return false;
    }
    return lower.size() == 16 || lower[16] == ';' || lower[16] == ' ';
}

bool readBody(const HttpRequest& request, json& out, HttpResponse& error) {
    out = json::object();
    if (request.body.empty()) {
        return true;
    }
    if (!jsonContentType(request)) {
        error = errorResponse(415, "unsupported_media_type", "Send the body as application/json");
        return false;
    }
    if (!jsonDepthOk(request.body)) {
        error = errorResponse(400, "invalid_json", "The JSON is nested too deeply");
        return false;
    }
    json parsed = json::parse(request.body, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        error = errorResponse(400, "invalid_json", "The body must be a JSON object");
        return false;
    }
    out = std::move(parsed);
    return true;
}


float valueAt(const Snapshot& snapshot, size_t index) {
    return index < snapshot.controlValues.size() ? snapshot.controlValues[index] : 0.0f;
}




json deckListJson(const Snapshot& snapshot) {
    json list = json::array();
    for (int deck = 0; deck < kDecks; ++deck) {
        list.push_back(deckJson(snapshot, deck));
    }
    return list;
}

Reply unavailable() {
    HttpResponse response = errorResponse(503, "starting", "The state is not available yet");
    response.setHeader("Retry-After", "1");
    return ready(std::move(response));
}

Reply notFound(const std::string& what = "This address does not exist") {
    return ready(errorResponse(404, "not_found", what));
}

Reply methodNotAllowed(const std::string& allow) {
    HttpResponse response = errorResponse(405, "method_not_allowed", "This method is not allowed here");
    response.setHeader("Allow", allow);
    return ready(std::move(response));
}

bool validPresetName(const std::string& name) {
    return !name.empty() && name.size() <= kMaxPresetNameBytes && sanitizePresetName(name) == name;
}

std::string jsonText(const json& value) {
    return value.dump(-1, ' ', false, json::error_handler_t::replace);
}

}

HttpResponse jsonResponse(int status, const std::string& body) {
    HttpResponse response;
    response.status = status;
    response.body = body;
    response.setHeader("Content-Type", "application/json; charset=utf-8");
    applySecurityHeaders(response);
    return response;
}

HttpResponse errorResponse(int status, const std::string& code, const std::string& message) {
    json node;
    node["error"]["code"] = code;
    node["error"]["message"] = message;
    return jsonResponse(status, jsonText(node));
}

void applySecurityHeaders(HttpResponse& response) {
    response.setHeader("Cache-Control", "no-store");
    response.setHeader("X-Content-Type-Options", "nosniff");
    response.setHeader("X-Frame-Options", "DENY");
    response.setHeader("Referrer-Policy", "no-referrer");
    response.setHeader("Cross-Origin-Resource-Policy", "same-origin");
    response.setHeader("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:; base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
}

PresetAccess defaultPresetAccess() {
    PresetAccess access;
    access.listUser = [] { return listUserPresets(); };
    access.readUser = [](const std::string& name, std::string& text, std::string& error) { return readUserPresetText(name, text, error); };
    return access;
}

int Router::activeLayers() const {
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    return snapshot ? std::clamp(snapshot->layerCount, 1, kLayers) : kLayers;
}

int Router::activeColumns() const {
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    return snapshot ? std::clamp(snapshot->columnCount, 1, kColumns) : kColumns;
}

Router::Router(Hub& hub, const RouterConfig& config, PresetAccess presets) : hub_(hub), config_(config), presets_(std::move(presets)), limiter_(config.limits) {}

HttpResponse Router::parseError(int status, const std::string& message) {
    ++stats_.badRequests;
    return errorResponse(status, "bad_request", message);
}

HttpResponse Router::timeoutResponse() {
    ++stats_.busy;
    HttpResponse response = errorResponse(503, "busy", "The program did not answer in time");
    response.setHeader("Retry-After", "1");
    return response;
}

Reply Router::handle(const HttpRequest& request, std::uint32_t peerAddress, double now) {
    Reply reply = handleRequest(request, peerAddress, now);
    const std::string* origin = request.header("origin");
    if (!reply.upgrade && originListed(origin, config_.allowedOrigins)) {
        const std::string allowed = normalizeOrigin(*origin);
        reply.response.setHeader("Access-Control-Allow-Origin", allowed);
        reply.response.setHeader("Vary", "Origin");
        if (reply.finish) {
            auto inner = std::move(reply.finish);
            reply.finish = [inner, allowed](const Result& result, HttpResponse& response) {
                inner(result, response);
                response.setHeader("Access-Control-Allow-Origin", allowed);
                response.setHeader("Vary", "Origin");
            };
        }
    }
    return reply;
}

Reply Router::handleRequest(const HttpRequest& request, std::uint32_t peerAddress, double now) {
    ++stats_.requests;
    const std::string* host = request.header("host");
    if (host == nullptr || !hostAllowed(*host, config_.port, config_.allowRemote)) {
        ++stats_.rejected;
        return ready(errorResponse(403, "host_not_allowed", "Open the interface with the IP address or localhost"));
    }
    if (!originAllowed(request.header("origin"), request.header("sec-fetch-site"), *host, config_.allowedOrigins)) {
        ++stats_.rejected;
        return ready(errorResponse(403, "origin_not_allowed", "Requests from other sites are not allowed"));
    }
    double retryAfter = 0.0;
    const RateVerdict verdict = limiter_.check(peerAddress, now, retryAfter);
    if (verdict != RateVerdict::Allow) {
        ++stats_.limited;
        HttpResponse response = errorResponse(429, verdict == RateVerdict::Locked ? "locked" : "rate_limited", verdict == RateVerdict::Locked ? "Too many wrong tokens, try again later" : "Too many requests, slow down");
        response.setHeader("Retry-After", std::to_string(static_cast<int>(std::ceil(std::max(retryAfter, 1.0)))));
        return ready(std::move(response));
    }
    if (request.method == "OPTIONS" && request.header("access-control-request-method") != nullptr && originListed(request.header("origin"), config_.allowedOrigins)) {
        HttpResponse response;
        response.status = 204;
        response.setHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE");
        response.setHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
        response.setHeader("Access-Control-Max-Age", "600");
        applySecurityHeaders(response);
        return ready(std::move(response));
    }
    if (request.path == kWsPath) {
        return upgrade(request, peerAddress, now);
    }
    if (request.method != "GET" && request.method != "POST" && request.method != "PUT" && request.method != "DELETE") {
        return methodNotAllowed("GET, POST, PUT, DELETE");
    }
    if (const PageAsset* asset = findPageAsset(request.path)) {
        if (request.method != "GET") {
            return methodNotAllowed("GET");
        }
        HttpResponse response;
        response.status = 200;
        response.body = asset->body;
        response.setHeader("Content-Type", asset->type);
        applySecurityHeaders(response);
        return ready(std::move(response));
    }
    if (request.path == "/custom" || request.path.compare(0, 8, "/custom/") == 0) {
        if (request.method != "GET") {
            return methodNotAllowed("GET");
        }
        return ready(customPage(request.path));
    }
    if (request.path.compare(0, 5, "/api/") != 0 && request.path != "/api") {
        return notFound();
    }
    const std::string* authorization = request.header("authorization");
    std::string presented;
    if (authorization == nullptr || !parseBearer(*authorization, presented) || config_.token.empty() || !constantTimeEqual(presented, config_.token)) {
        ++stats_.authFailures;
        limiter_.recordAuthFailure(peerAddress, now);
        HttpResponse response = errorResponse(401, "unauthorized", "A valid token is required");
        response.setHeader("WWW-Authenticate", "Bearer");
        return ready(std::move(response));
    }
    limiter_.recordAuthSuccess(peerAddress);
    return dispatch(request);
}

std::unique_ptr<WsSession> Router::makeSession(bool authenticated, double now) {
    WsConfig config;
    config.token = config_.token;
    config.appVersion = config_.appVersion;
    config.allowWrite = config_.webSocketWrite;
    config.limits = config_.wsLimits;
    return std::make_unique<WsSession>(hub_, config, authenticated, now);
}

void Router::reportSessionAuth(std::uint32_t peerAddress, WsAuthEvent event, double now) {
    if (event == WsAuthEvent::Failed) {
        ++stats_.authFailures;
        limiter_.recordAuthFailure(peerAddress, now);
    } else if (event == WsAuthEvent::Succeeded) {
        limiter_.recordAuthSuccess(peerAddress);
    }
}

Reply Router::upgrade(const HttpRequest& request, std::uint32_t peerAddress, double now) {
    if (!config_.webSocket) {
        return notFound();
    }
    if (request.method != "GET") {
        return methodNotAllowed("GET");
    }
    const std::string* upgradeHeader = request.header("upgrade");
    const std::string* connection = request.header("connection");
    const bool asked = upgradeHeader != nullptr && lowerAscii(trimHttpSpace(*upgradeHeader)) == "websocket" && connection != nullptr;
    bool hasUpgradeToken = false;
    if (asked) {
        const std::string lower = lowerAscii(*connection);
        size_t start = 0;
        while (start <= lower.size()) {
            size_t end = lower.find(',', start);
            if (end == std::string::npos) {
                end = lower.size();
            }
            if (trimHttpSpace(lower.substr(start, end - start)) == "upgrade") {
                hasUpgradeToken = true;
            }
            start = end + 1;
        }
    }
    if (!asked || !hasUpgradeToken) {
        ++stats_.upgradeRefused;
        return ready(errorResponse(400, "upgrade_required", "This address speaks WebSocket only"));
    }
    const std::string* version = request.header("sec-websocket-version");
    if (version == nullptr || trimHttpSpace(*version) != "13" || request.headerCount("sec-websocket-version") != 1) {
        ++stats_.upgradeRefused;
        HttpResponse response = errorResponse(426, "unsupported_version", "Use WebSocket version 13");
        response.setHeader("Sec-WebSocket-Version", "13");
        return ready(std::move(response));
    }
    const std::string* key = request.header("sec-websocket-key");
    if (key == nullptr || request.headerCount("sec-websocket-key") != 1 || !ws::validClientKey(trimHttpSpace(*key))) {
        ++stats_.upgradeRefused;
        return ready(errorResponse(400, "bad_key", "The Sec-WebSocket-Key is missing or not valid"));
    }
    bool offered = false;
    bool matched = false;
    if (const std::string* protocols = request.header("sec-websocket-protocol")) {
        offered = true;
        size_t start = 0;
        while (start <= protocols->size()) {
            size_t end = protocols->find(',', start);
            if (end == std::string::npos) {
                end = protocols->size();
            }
            if (trimHttpSpace(protocols->substr(start, end - start)) == kWsSubprotocol) {
                matched = true;
            }
            start = end + 1;
        }
    }
    if (offered && !matched) {
        ++stats_.upgradeRefused;
        return ready(errorResponse(400, "unsupported_protocol", std::string("Offer the protocol ") + kWsSubprotocol));
    }
    bool authenticated = false;
    if (const std::string* authorization = request.header("authorization")) {
        std::string presented;
        if (!parseBearer(*authorization, presented) || config_.token.empty() || !constantTimeEqual(presented, config_.token)) {
            ++stats_.authFailures;
            limiter_.recordAuthFailure(peerAddress, now);
            HttpResponse response = errorResponse(401, "unauthorized", "A valid token is required");
            response.setHeader("WWW-Authenticate", "Bearer");
            return ready(std::move(response));
        }
        limiter_.recordAuthSuccess(peerAddress);
        authenticated = true;
    }
    ++stats_.upgrades;
    std::string text = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ";
    text += ws::acceptKey(trimHttpSpace(*key));
    text += "\r\n";
    if (matched) {
        text += std::string("Sec-WebSocket-Protocol: ") + kWsSubprotocol + "\r\n";
    }
    text += "Cache-Control: no-store\r\n\r\n";
    Reply reply;
    reply.upgrade = true;
    reply.authenticated = authenticated;
    reply.upgradeResponse = std::move(text);
    return reply;
}

HttpResponse Router::customPage(const std::string& path) const {
    if (config_.webRoot.empty()) {
        return errorResponse(404, "not_found", "There is no own web page. Put an index.html into the folder web of the data folder.");
    }
    std::string relative = path.size() > 8 ? path.substr(8) : std::string();
    if (relative.empty() || relative.back() == '/') {
        relative += "index.html";
    }
    if (relative.size() > 200 || relative.find("..") != std::string::npos || relative.front() == '/') {
        return errorResponse(404, "not_found", "Not found");
    }
    for (const unsigned char c : relative) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' || c == '.';
        if (!ok) {
            return errorResponse(404, "not_found", "Not found");
        }
    }
    const size_t dot = relative.rfind('.');
    const std::string extension = dot == std::string::npos ? std::string() : relative.substr(dot + 1);
    static const std::pair<const char*, const char*> kTypes[] = {
        {"html", "text/html; charset=utf-8"}, {"htm", "text/html; charset=utf-8"}, {"js", "text/javascript; charset=utf-8"}, {"css", "text/css; charset=utf-8"},
        {"json", "application/json; charset=utf-8"}, {"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"}, {"svg", "image/svg+xml"},
        {"webp", "image/webp"}, {"gif", "image/gif"}, {"txt", "text/plain; charset=utf-8"}, {"woff2", "font/woff2"}, {"ico", "image/x-icon"},
    };
    const char* type = nullptr;
    for (const auto& [ending, mime] : kTypes) {
        if (extension == ending) {
            type = mime;
        }
    }
    if (type == nullptr) {
        return errorResponse(404, "not_found", "This kind of file is not served");
    }
    const std::filesystem::path file = std::filesystem::u8path(config_.webRoot) / std::filesystem::u8path(relative);
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec || !std::filesystem::is_regular_file(file, ec) || size > 8u * 1024u * 1024u) {
        return errorResponse(404, "not_found", "Not found");
    }
    std::ifstream in(file, std::ios::binary);
    HttpResponse response;
    response.status = 200;
    response.body.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    response.setHeader("Content-Type", type);
    response.setHeader("Cache-Control", "no-store");
    applySecurityHeaders(response);
    return response;
}

Reply Router::dispatch(const HttpRequest& request) {
    const std::vector<std::string> segments = splitPath(request.path);
    if (segments.size() < 2 || segments[0] != "api" || segments[1] != "v1") {
        return notFound();
    }
    return route(request.method, std::vector<std::string>(segments.begin() + 2, segments.end()), request);
}

Reply Router::route(const std::string& method, const std::vector<std::string>& segments, const HttpRequest& request) {
    for (const std::string& part : segments) {
        if (part.empty()) {
            return notFound();
        }
    }
    if (segments.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        json node;
        node["name"] = "NyrexVJ";
        node["apiVersion"] = kApiVersion;
        node["endpoints"] = json::array({"status", "controls", "decks", "columns", "layers", "clips", "effects", "presets", "outputs", "monitors", "audio-effects", "files", "media", "title", "mcp"});
        return ready(jsonResponse(200, jsonText(node)));
    }
    const std::string& head = segments[0];
    const std::vector<std::string> rest(segments.begin() + 1, segments.end());
    const auto jsonData = [](const Result& result, HttpResponse& response) {
        response = result.ok ? jsonResponse(200, result.data) : errorResponse(result.status, result.code, result.message);
    };
    if (head == "controls" && rest.size() >= 2 && rest.back() == "animation") {
        std::string id;
        for (size_t i = 0; i + 1 < rest.size(); ++i) {
            id += (i > 0 ? "/" : "") + rest[i];
        }
        if (method != "GET" && method != "PUT" && method != "DELETE") {
            return methodNotAllowed("GET, PUT, DELETE");
        }
        Command command;
        command.type = CommandType::Animation;
        command.name = id;
        command.text = method == "PUT" ? request.body : std::string();
        command.value = method == "PUT" ? 1.0f : (method == "DELETE" ? 0.0f : 2.0f);
        return submit(command, jsonData);
    }
    if (head == "controls") {
        return controlRoute(method, rest, request);
    }
    if (head == "monitors" && rest.size() == 1) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::string& file = rest[0];
        const bool preview = file.rfind("preview.", 0) == 0;
        const bool output = file.rfind("output.", 0) == 0;
        const bool jpeg = file.size() > 4 && (file.substr(file.size() - 4) == ".jpg" || (file.size() > 5 && file.substr(file.size() - 5) == ".jpeg"));
        const bool png = file.size() > 4 && file.substr(file.size() - 4) == ".png";
        if ((!preview && !output) || (!jpeg && !png)) {
            return notFound();
        }
        Command command;
        command.type = CommandType::Monitor;
        command.name = preview ? "preview" : "output";
        command.value = jpeg ? 1.0f : 0.0f;
        return submit(command, [jpeg](const Result& result, HttpResponse& response) {
            if (!result.ok) {
                response = errorResponse(result.status, result.code, result.message);
                return;
            }
            response.status = 200;
            response.headers.clear();
            response.setHeader("Content-Type", jpeg ? "image/jpeg" : "image/png");
            response.setHeader("Cache-Control", "no-store");
            response.body = result.data;
            applySecurityHeaders(response);
        });
    }
    if (head == "audio-effects" && rest.empty()) {
        if (method != "GET" && method != "PUT") {
            return methodNotAllowed("GET, PUT");
        }
        Command command;
        command.type = CommandType::AudioEffects;
        command.text = method == "PUT" ? request.body : std::string();
        command.value = method == "PUT" ? 1.0f : 0.0f;
        return submit(command, jsonData);
    }
    if (head == "title" && rest.empty()) {
        if (method != "GET" && method != "PUT") {
            return methodNotAllowed("GET, PUT");
        }
        Command command;
        command.type = CommandType::Title;
        if (method == "PUT") {
            json body;
            HttpResponse problem;
            if (!readBody(request, body, problem)) {
                return ready(problem);
            }
            std::string error;
            if (!titleFromJson(body, command.text, error)) {
                return ready(errorResponse(400, "bad_request", error));
            }
            command.value = 1.0f;
        }
        return submit(command, jsonData);
    }
    if (head == "files" && rest.size() == 1 && rest[0] == "check") {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        const json body = json::parse(request.body.empty() ? std::string("{}") : request.body, nullptr, false);
        if (!body.is_object() || !body.contains("paths") || !body["paths"].is_array() || body["paths"].size() > 256) {
            return ready(errorResponse(400, "bad_request", "Send {\"paths\": [\"...\"]} with up to 256 paths"));
        }
        Command command;
        command.type = CommandType::CheckFiles;
        for (const json& item : body["paths"]) {
            if (!item.is_string() || item.get<std::string>().find('\n') != std::string::npos) {
                return ready(errorResponse(400, "bad_request", "Every path must be a string"));
            }
            command.text += item.get<std::string>() + "\n";
        }
        return submit(command, jsonData);
    }
    if (head == "media" && rest.size() == 1 && rest[0] == "file") {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        std::string name;
        std::string offset = "0";
        size_t at = 0;
        const std::string& query = request.query;
        while (at <= query.size() && !query.empty()) {
            const size_t amp = query.find('&', at);
            const std::string part = query.substr(at, amp == std::string::npos ? std::string::npos : amp - at);
            if (part.compare(0, 5, "name=") == 0 && !decodePercent(part.substr(5), name)) {
                return ready(errorResponse(400, "bad_request", "The name is not encoded correctly"));
            }
            if (part.compare(0, 7, "offset=") == 0) {
                offset = part.substr(7);
            }
            if (amp == std::string::npos) {
                break;
            }
            at = amp + 1;
        }
        if (name.empty() || name.size() > 300 || offset.empty() || offset.size() > 20 || offset.find_first_not_of("0123456789") != std::string::npos) {
            return ready(errorResponse(400, "bad_request", "Send ?name=<clip name>&offset=<byte>"));
        }
        Command command;
        command.type = CommandType::MediaChunk;
        command.name = name;
        command.text = offset;
        return submit(command, [](const Result& result, HttpResponse& response) {
            if (!result.ok) {
                response = errorResponse(result.status, result.code, result.message);
                return;
            }
            response.status = 200;
            response.headers.clear();
            response.setHeader("Content-Type", "application/octet-stream");
            response.setHeader("Cache-Control", "no-store");
            response.setHeader("X-NyrexVJ-Size", result.code);
            response.setHeader("X-NyrexVJ-File", result.message);
            response.body = result.data;
            applySecurityHeaders(response);
        });
    }
    if (head == "media" && rest.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        Command command;
        command.type = CommandType::MediaList;
        return submit(command, jsonData);
    }
    const auto toFromBody = [&](const char* key) {
        const json body = json::parse(request.body.empty() ? std::string("{}") : request.body, nullptr, false);
        if (body.is_object() && body.contains(key) && body[key].is_number_integer()) {
            return body[key].get<int>() - 1;
        }
        return -1;
    };
    if ((head == "layers" || head == "columns") && rest.size() == 2 && (rest[1] == "move" || rest[1] == "swap")) {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        int index = 0;
        if (!parseIndex(rest[0], 1, head == "layers" ? activeLayers() : activeColumns(), index)) {
            return notFound();
        }
        const int other = toFromBody(rest[1] == "move" ? "to" : "with");
        if (other < 0) {
            return ready(errorResponse(400, "bad_request", rest[1] == "move" ? "Send {\"to\": number}" : "Send {\"with\": number}"));
        }
        Command command;
        command.type = CommandType::Structure;
        command.name = std::string(rest[1]) + (head == "layers" ? "-layer" : "-column");
        command.layer = index - 1;
        command.column = other;
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, jsonText(json{{"done", true}})) : errorResponse(result.status, result.code, result.message);
        });
    }
    if (head == "layers" && rest.size() == 4 && rest[1] == "clips" && rest[3] == "swap") {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        int layerIndex = 0;
        int columnIndex = 0;
        if (!parseIndex(rest[0], 1, activeLayers(), layerIndex) || !parseIndex(rest[2], 1, activeColumns(), columnIndex)) {
            return notFound();
        }
        const int otherLayer = toFromBody("layer");
        const int otherColumn = toFromBody("column");
        if (otherLayer < 0 || otherColumn < 0) {
            return ready(errorResponse(400, "bad_request", "Send {\"layer\": number, \"column\": number}"));
        }
        Command command;
        command.type = CommandType::Structure;
        command.name = "swap-cells";
        command.layer = layerIndex - 1;
        command.column = columnIndex - 1;
        command.control = otherLayer;
        command.value = static_cast<float>(otherColumn);
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, jsonText(json{{"done", true}})) : errorResponse(result.status, result.code, result.message);
        });
    }
    const auto structure = [&](const std::string& op, int at) {
        Command command;
        command.type = CommandType::Structure;
        command.name = op;
        command.layer = at;
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, jsonText(json{{"index", static_cast<int>(result.value) + 1}})) : errorResponse(result.status, result.code, result.message);
        });
    };
    const auto atFromBody = [&](int fallback) {
        const json body = json::parse(request.body.empty() ? std::string("{}") : request.body, nullptr, false);
        if (body.is_object() && body.contains("at") && body["at"].is_number_integer()) {
            return body["at"].get<int>() - 1;
        }
        return fallback;
    };
    if ((head == "layers" || head == "columns") && rest.empty() && method == "POST") {
        return structure(head == "layers" ? "add-layer" : "add-column", atFromBody(-1));
    }
    if ((head == "layers" || head == "columns") && rest.size() == 1 && method == "DELETE") {
        int index = 0;
        if (!parseIndex(rest[0], 1, head == "layers" ? activeLayers() : activeColumns(), index)) {
            return notFound();
        }
        return structure(head == "layers" ? "remove-layer" : "remove-column", index - 1);
    }
    const auto ownedEffect = [&](const std::string& owner, int index, int clipColumn, int slot) {
        if (method != "PUT" && method != "DELETE") {
            return methodNotAllowed("PUT, DELETE");
        }
        Command command;
        command.type = CommandType::SetOwnedEffect;
        command.name = owner;
        command.layer = index;
        command.column = slot;
        command.value = static_cast<float>(clipColumn);
        command.control = -1;
        if (method == "PUT") {
            const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
            if (!snapshot || !snapshot->library) {
                return unavailable();
            }
            const json body = json::parse(request.body, nullptr, false);
            if (!body.is_object() || !body.contains("effect") || !body["effect"].is_string()) {
                return ready(errorResponse(400, "bad_request", "Send the name of the effect"));
            }
            const std::string wanted = body["effect"].get<std::string>();
            for (size_t i = 0; i < snapshot->library->effects.size(); ++i) {
                if (snapshot->library->effects[i].name == wanted) {
                    command.control = static_cast<int>(i);
                    break;
                }
            }
            if (command.control < 0) {
                return ready(errorResponse(404, "not_found", "No effect has this name"));
            }
        }
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, "{}") : errorResponse(result.status, result.code, result.message);
        });
    };
    if (head == "master" && rest.size() == 2 && rest[0] == "effects") {
        int slot = 0;
        if (!parseIndex(rest[1], 1, kSlots, slot)) {
            return notFound();
        }
        return ownedEffect("master", 0, -1, slot - 1);
    }
    if (head == "groups" && rest.size() == 3 && rest[1] == "effects") {
        int group = 0;
        int slot = 0;
        if (!parseIndex(rest[0], 1, kGroupCount, group) || !parseIndex(rest[2], 1, kSlots, slot)) {
            return notFound();
        }
        return ownedEffect("group", group - 1, -1, slot - 1);
    }
    if (head == "layers" && rest.size() == 5 && rest[1] == "clips" && rest[3] == "effects") {
        int layer = 0;
        int column = 0;
        int slot = 0;
        if (!parseIndex(rest[0], 1, activeLayers(), layer) || !parseIndex(rest[2], 1, activeColumns(), column) || !parseIndex(rest[4], 1, kSlots, slot)) {
            return notFound();
        }
        return ownedEffect("clip", layer - 1, column - 1, slot - 1);
    }
    if (head == "layers") {
        return layerRoute(method, rest, request);
    }
    if (head == "decks") {
        return deckRoute(method, rest);
    }
    if (head == "presets") {
        return presetRoute(method, rest, request);
    }
    if (head == "mcp" && rest.empty()) {
        return mcpRoute(method, request);
    }
    if (head == "columns") {
        int column = 0;
        if (rest.size() != 2 || rest[1] != "trigger" || !parseIndex(rest[0], 1, activeColumns(), column)) {
            return notFound();
        }
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        return controlCommand("column/" + std::to_string(column), 1.0f);
    }

    if (head == "clips" && rest.size() == 1 && rest[0] == "import") {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        const json body = json::parse(request.body, nullptr, false);
        if (!body.is_object() || !body.contains("paths") || !body["paths"].is_array() || body["paths"].empty() || body["paths"].size() > 64) {
            return ready(errorResponse(400, "bad_request", "Send {\"paths\": [...]} with 1 to 64 absolute file paths"));
        }
        Command command;
        command.type = CommandType::ImportFiles;
        for (const json& item : body["paths"]) {
            if (!item.is_string() || item.get<std::string>().empty() || item.get<std::string>().size() > 1024 || item.get<std::string>().find('\n') != std::string::npos || item.get<std::string>().find('\0') != std::string::npos) {
                return ready(errorResponse(400, "bad_request", "Every path must be a text of up to 1024 bytes"));
            }
            command.text += item.get<std::string>() + "\n";
        }
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, jsonText(json{{"imported", static_cast<int>(result.value)}})) : errorResponse(result.status, result.code, result.message);
        });
    }
    if (head == "clips" && rest.size() == 2 && rest[1] == "thumbnail") {
        int clipNumber = 0;
        if (!parseIndex(rest[0], 1, 100000, clipNumber)) {
            return notFound();
        }
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        Command command;
        command.type = CommandType::ClipThumbnail;
        command.control = clipNumber - 1;
        return submit(command, [](const Result& result, HttpResponse& response) {
            if (!result.ok) {
                response = errorResponse(result.status, result.code, result.message);
                return;
            }
            response.status = 200;
            response.headers.clear();
            response.setHeader("Content-Type", "image/png");
            response.setHeader("Cache-Control", "no-store");
            response.body = result.data;
            applySecurityHeaders(response);
        });
    }
    const bool known = head == "status" || head == "clips" || head == "effects" || head == "outputs";
    if (!known || !rest.empty()) {
        return notFound();
    }
    if (method != "GET") {
        return methodNotAllowed("GET");
    }
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    if (!snapshot) {
        return unavailable();
    }
    json node;
    if (head == "status") {
        node = statusJson(*snapshot);
    } else if (head == "clips") {
        node["clips"] = json::array();
        if (snapshot->library) {
            int number = 0;
            for (const ClipInfo& clip : snapshot->library->clips) {
                json item;
                item["index"] = ++number;
                item["name"] = clip.name;
                item["kind"] = clip.kind;
                node["clips"].push_back(item);
            }
        }
    } else if (head == "effects") {
        node["effects"] = json::array();
        if (snapshot->library) {
            int number = 0;
            for (const EffectInfo& effect : snapshot->library->effects) {
                json item;
                item["index"] = ++number;
                item["name"] = effect.name;
                item["params"] = effect.params;
                item["graph"] = effect.graph;
                node["effects"].push_back(item);
            }
        }
    } else {
        node["outputs"] = json::array();
        int number = 0;
        for (const OutputInfo& output : snapshot->outputs) {
            node["outputs"].push_back(outputJson(output, ++number));
        }
    }
    return ready(jsonResponse(200, jsonText(node)));
}

Reply Router::controlRoute(const std::string& method, const std::vector<std::string>& rest, const HttpRequest& request) {
    const auto& targets = controlTargets();
    if (rest.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        std::string prefix;
        const std::string& query = request.query;
        if (query.compare(0, 7, "prefix=") == 0) {
            if (!decodePercent(query.substr(7), prefix) || prefix.size() > 64) {
                return ready(errorResponse(400, "bad_request", "The prefix is not valid"));
            }
        } else if (!query.empty()) {
            return ready(errorResponse(400, "bad_request", "Only the prefix parameter is supported"));
        }
        json node;
        node["controls"] = json::array();
        for (size_t i = 0; i < targets.size(); ++i) {
            if (!prefix.empty() && targets[i].id.compare(0, prefix.size(), prefix) != 0) {
                continue;
            }
            json item;
            item["id"] = targets[i].id;
            item["kind"] = kindName(targets[i].kind);
            item["value"] = num(valueAt(*snapshot, i));
            node["controls"].push_back(item);
        }
        return ready(jsonResponse(200, jsonText(node)));
    }
    const std::string id = joinPath(rest, 0);
    const int index = controlTargetIndex(id);
    if (index < 0) {
        return notFound("This control does not exist");
    }
    if (method == "GET") {
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        json node;
        node["id"] = id;
        node["kind"] = kindName(targets[static_cast<size_t>(index)].kind);
        node["value"] = num(valueAt(*snapshot, static_cast<size_t>(index)));
        return ready(jsonResponse(200, jsonText(node)));
    }
    if (method != "PUT" && method != "POST") {
        return methodNotAllowed("GET, PUT, POST");
    }
    json body;
    HttpResponse error;
    if (!readBody(request, body, error)) {
        return ready(std::move(error));
    }
    const ControlKind kind = targets[static_cast<size_t>(index)].kind;
    float value = 1.0f;
    bool given = false;
    if (body.contains("value")) {
        const json& raw = body["value"];
        if (raw.is_boolean()) {
            value = raw.get<bool>() ? 1.0f : 0.0f;
        } else if (raw.is_number()) {
            const double number = raw.get<double>();
            if (!std::isfinite(number) || number < 0.0 || number > 1.0) {
                return ready(errorResponse(400, "value_out_of_range", "The value must be between 0 and 1"));
            }
            value = static_cast<float>(number);
        } else {
            return ready(errorResponse(400, "invalid_value", "The value must be a number or true or false"));
        }
        given = true;
    }
    if (!given && kind != ControlKind::Trigger) {
        return ready(errorResponse(400, "missing_value", "This control needs a value"));
    }
    return controlCommand(id, value);
}

Reply Router::controlCommand(const std::string& id, float value) {
    const int index = controlTargetIndex(id);
    if (index < 0) {
        return notFound("This control does not exist");
    }
    Command command;
    command.type = CommandType::Control;
    command.control = index;
    command.value = value;
    const std::string kind = kindName(controlTargets()[static_cast<size_t>(index)].kind);
    return submit(command, [id, kind](const Result& result, HttpResponse& response) {
        if (!result.ok) {
            response = errorResponse(result.status, result.code, result.message);
            return;
        }
        json node;
        node["id"] = id;
        node["kind"] = kind;
        node["value"] = num(result.value);
        response = jsonResponse(200, jsonText(node));
    });
}

Reply Router::layerRoute(const std::string& method, const std::vector<std::string>& rest, const HttpRequest& request) {
    if (rest.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        json node;
        node["layers"] = json::array();
        for (int layer = 0; layer < std::clamp(snapshot->layerCount, 1, kLayers); ++layer) {
            node["layers"].push_back(layerJson(*snapshot, layer));
        }
        return ready(jsonResponse(200, jsonText(node)));
    }
    int layer = 0;
    if (!parseIndex(rest[0], 1, activeLayers(), layer)) {
        return notFound("This layer does not exist");
    }
    if (rest.size() == 1) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        return ready(jsonResponse(200, jsonText(layerJson(*snapshot, layer - 1))));
    }
    if (rest.size() == 2 && rest[1] == "clear") {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        return controlCommand("layer/" + std::to_string(layer) + "/clear", 1.0f);
    }
    int column = 0;
    if (rest.size() == 4 && rest[1] == "clips" && rest[3] == "trigger" && parseIndex(rest[2], 1, activeColumns(), column)) {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        if (snapshot->layers[static_cast<size_t>(layer - 1)].cells[static_cast<size_t>(column - 1)] < 0) {
            return ready(errorResponse(409, "cell_empty", "This cell has no clip"));
        }
        return controlCommand("layer/" + std::to_string(layer) + "/clip/" + std::to_string(column), 1.0f);
    }
    if (rest.size() == 3 && rest[1] == "clips" && parseIndex(rest[2], 1, activeColumns(), column)) {
        if (method != "PUT" && method != "DELETE") {
            return methodNotAllowed("PUT, DELETE");
        }
        Command command;
        command.type = CommandType::SetCell;
        command.layer = layer - 1;
        command.column = column - 1;
        command.control = -1;
        if (method == "PUT") {
            const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
            if (!snapshot || !snapshot->library) {
                return unavailable();
            }
            const json body = json::parse(request.body, nullptr, false);
            const int count = static_cast<int>(snapshot->library->clips.size());
            if (body.is_object() && body.contains("clip") && body["clip"].is_number_integer()) {
                const int number = body["clip"].get<int>();
                if (number < 1 || number > count) {
                    return ready(errorResponse(404, "not_found", "This clip does not exist"));
                }
                command.control = number - 1;
            } else if (body.is_object() && body.contains("name") && body["name"].is_string()) {
                const std::string wanted = body["name"].get<std::string>();
                for (int i = 0; i < count; ++i) {
                    if (snapshot->library->clips[static_cast<size_t>(i)].name == wanted) {
                        command.control = i;
                        break;
                    }
                }
                if (command.control < 0) {
                    return ready(errorResponse(404, "not_found", "No clip has this name"));
                }
            } else {
                return ready(errorResponse(400, "bad_request", "Send the clip number or the clip name"));
            }
        }
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, "{}") : errorResponse(result.status, result.code, result.message);
        });
    }
    int slot = 0;
    if (rest.size() == 3 && rest[1] == "effects" && parseIndex(rest[2], 1, kSlots, slot)) {
        if (method != "PUT" && method != "DELETE") {
            return methodNotAllowed("PUT, DELETE");
        }
        Command command;
        command.type = CommandType::SetEffect;
        command.layer = layer - 1;
        command.column = slot - 1;
        command.control = -1;
        if (method == "PUT") {
            const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
            if (!snapshot || !snapshot->library) {
                return unavailable();
            }
            const json body = json::parse(request.body, nullptr, false);
            if (!body.is_object() || !body.contains("effect") || !body["effect"].is_string()) {
                return ready(errorResponse(400, "bad_request", "Send the name of the effect"));
            }
            const std::string wanted = body["effect"].get<std::string>();
            for (size_t i = 0; i < snapshot->library->effects.size(); ++i) {
                if (snapshot->library->effects[i].name == wanted) {
                    command.control = static_cast<int>(i);
                    break;
                }
            }
            if (command.control < 0) {
                return ready(errorResponse(404, "not_found", "No effect has this name"));
            }
        }
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, "{}") : errorResponse(result.status, result.code, result.message);
        });
    }
    if (rest.size() == 2 && rest[1] == "text") {
        if (method != "PUT") {
            return methodNotAllowed("PUT");
        }
        const json body = json::parse(request.body, nullptr, false);
        if (!body.is_object() || !body.contains("text") || !body["text"].is_string() || body["text"].get_ref<const std::string&>().size() > kMaxLayerTextBytes) {
            return ready(errorResponse(400, "bad_request", "Send {\"text\": \"...\"} with at most " + std::to_string(kMaxLayerTextBytes) + " bytes"));
        }
        Command command;
        command.type = CommandType::LayerText;
        command.layer = layer - 1;
        command.text = body["text"].get<std::string>();
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, "{}") : errorResponse(result.status, result.code, result.message);
        });
    }
    if (rest.size() == 2 && rest[1] == "blend") {
        if (method != "PUT") {
            return methodNotAllowed("PUT");
        }
        const json body = json::parse(request.body, nullptr, false);
        if (!body.is_object() || !body.contains("blend") || !body["blend"].is_string() || body["blend"].get<std::string>().size() > 40) {
            return ready(errorResponse(400, "bad_request", "Send the name of the blend mode"));
        }
        Command command;
        command.type = CommandType::SetBlend;
        command.layer = layer - 1;
        command.name = body["blend"].get<std::string>();
        return submit(command, [](const Result& result, HttpResponse& response) {
            response = result.ok ? jsonResponse(200, "{}") : errorResponse(result.status, result.code, result.message);
        });
    }
    return notFound();
}

Reply Router::deckRoute(const std::string& method, const std::vector<std::string>& rest) {
    if (rest.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        json node;
        node["decks"] = deckListJson(*snapshot);
        return ready(jsonResponse(200, jsonText(node)));
    }
    if (rest.size() == 1 && (rest[0] == "next" || rest[0] == "previous")) {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        return controlCommand("deck/" + rest[0], 1.0f);
    }
    int deck = 0;
    if (rest.size() == 2 && rest[1] == "activate" && parseIndex(rest[0], 1, kDecks, deck)) {
        if (method != "POST") {
            return methodNotAllowed("POST");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        if (!snapshot->deckUsed[static_cast<size_t>(deck - 1)]) {
            return ready(errorResponse(409, "deck_not_used", "This deck is empty"));
        }
        return controlCommand("deck/" + std::to_string(deck), 1.0f);
    }
    return notFound();
}

Reply Router::mcpRoute(const std::string& method, const HttpRequest& request) {
    if (method != "POST") {
        return methodNotAllowed("POST");
    }
    const json message = json::parse(request.body, nullptr, false);
    if (message.is_discarded() || !message.is_object()) {
        return ready(jsonResponse(200, jsonText(mcp::rpcError(nullptr, -32700, "Parse error"))));
    }
    const auto methodIt = message.find("method");
    if (methodIt == message.end() || !methodIt->is_string()) {
        return ready(jsonResponse(200, jsonText(mcp::rpcError(message.contains("id") ? message["id"] : json(nullptr), -32600, "Invalid request"))));
    }
    if (!message.contains("id")) {
        HttpResponse accepted;
        accepted.status = 202;
        return ready(std::move(accepted));
    }
    const json id = message["id"];
    const std::string rpc = methodIt->get<std::string>();
    if (rpc == "initialize") {
        return ready(jsonResponse(200, jsonText(mcp::rpcResult(id, mcp::initializeResult(config_.appVersion)))));
    }
    if (rpc == "ping") {
        return ready(jsonResponse(200, jsonText(mcp::rpcResult(id, json::object()))));
    }
    if (rpc == "tools/list") {
        return ready(jsonResponse(200, jsonText(mcp::rpcResult(id, json{{"tools", mcp::toolList()}}))));
    }
    if (rpc != "tools/call") {
        return ready(jsonResponse(200, jsonText(mcp::rpcError(id, -32601, "Method not found"))));
    }
    const json params = message.contains("params") && message["params"].is_object() ? message["params"] : json::object();
    const std::string name = params.contains("name") && params["name"].is_string() ? params["name"].get<std::string>() : std::string();
    mcp::Call call;
    std::string error;
    if (!mcp::toolCall(name, params.contains("arguments") ? params["arguments"] : json::object(), call, error)) {
        if (error.rfind("Unknown tool", 0) == 0) {
            return ready(jsonResponse(200, jsonText(mcp::rpcError(id, -32602, error))));
        }
        return ready(jsonResponse(200, jsonText(mcp::rpcResult(id, mcp::toolResult(400, jsonText(json{{"error", error}}))))));
    }
    HttpRequest inner = request;
    inner.method = call.method;
    inner.body = call.body;
    inner.path = "/api/v1/" + call.path;
    inner.target = inner.path;
    Reply reply = route(call.method, splitPath("/" + call.path), inner);
    if (reply.ticket) {
        auto previous = std::move(reply.finish);
        reply.finish = [previous, id](const Result& result, HttpResponse& response) {
            if (previous) {
                previous(result, response);
            }
            response.body = jsonText(mcp::rpcResult(id, mcp::toolResult(response.status, response.body)));
            response.status = 200;
            response.setHeader("Content-Type", "application/json");
        };
        return reply;
    }
    reply.response.body = jsonText(mcp::rpcResult(id, mcp::toolResult(reply.response.status, reply.response.body)));
    reply.response.status = 200;
    reply.response.setHeader("Content-Type", "application/json");
    return reply;
}

Reply Router::presetRoute(const std::string& method, const std::vector<std::string>& rest, const HttpRequest& request) {
    if (rest.empty()) {
        if (method != "GET") {
            return methodNotAllowed("GET");
        }
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        json node;
        node["factory"] = json::array();
        if (snapshot->library) {
            for (const std::string& name : snapshot->library->factoryPresets) {
                node["factory"].push_back(name);
            }
        }
        node["user"] = json::array();
        if (presets_.listUser) {
            for (const std::string& name : presets_.listUser()) {
                node["user"].push_back(name);
            }
        }
        return ready(jsonResponse(200, jsonText(node)));
    }
    if (rest.size() != 1 || rest[0] != "load") {
        return notFound();
    }
    if (method != "POST") {
        return methodNotAllowed("POST");
    }
    json body;
    HttpResponse error;
    if (!readBody(request, body, error)) {
        return ready(std::move(error));
    }
    if (!body.contains("source") || !body["source"].is_string() || !body.contains("name") || !body["name"].is_string()) {
        return ready(errorResponse(400, "bad_request", "Send the source and the name of the preset"));
    }
    const std::string source = body["source"].get<std::string>();
    const std::string name = body["name"].get<std::string>();
    if (!validPresetName(name)) {
        return ready(errorResponse(400, "invalid_name", "The preset name is not valid"));
    }
    Command command;
    command.name = name;
    if (source == "factory") {
        const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
        if (!snapshot) {
            return unavailable();
        }
        const bool known = snapshot->library && std::find(snapshot->library->factoryPresets.begin(), snapshot->library->factoryPresets.end(), name) != snapshot->library->factoryPresets.end();
        if (!known) {
            return notFound("This preset does not exist");
        }
        command.type = CommandType::LoadFactoryPreset;
    } else if (source == "user") {
        const std::vector<std::string> names = presets_.listUser ? presets_.listUser() : std::vector<std::string>();
        if (std::find(names.begin(), names.end(), name) == names.end()) {
            return notFound("This preset does not exist");
        }
        std::string text;
        std::string readError;
        if (!presets_.readUser || !presets_.readUser(name, text, readError)) {
            return ready(errorResponse(500, "read_failed", "The preset file could not be read"));
        }
        command.type = CommandType::LoadUserPreset;
        command.text = std::move(text);
    } else {
        return ready(errorResponse(400, "invalid_source", "The source must be factory or user"));
    }
    return submit(command, [name, source](const Result& result, HttpResponse& response) {
        if (!result.ok) {
            response = errorResponse(result.status, result.code, result.message);
            return;
        }
        json node;
        node["loaded"] = name;
        node["source"] = source;
        response = jsonResponse(200, jsonText(node));
    });
}

Reply Router::submit(const Command& command, std::function<void(const Result&, HttpResponse&)> finish) {
    std::shared_ptr<Ticket> ticket = hub_.submit(command);
    if (!ticket) {
        ++stats_.busy;
        HttpResponse response = errorResponse(503, "busy", "Too many commands are waiting");
        response.setHeader("Retry-After", "1");
        return ready(std::move(response));
    }
    ++stats_.commands;
    Reply reply;
    reply.ticket = std::move(ticket);
    reply.finish = std::move(finish);
    return reply;
}

}
