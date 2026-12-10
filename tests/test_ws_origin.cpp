#include "check.hpp"

#include "control/api_hub.hpp"
#include "control/api_router.hpp"
#include "control/api_security.hpp"
#include "core/http_message.hpp"

#include <memory>
#include <string>
#include <vector>

using namespace nvj;
using namespace nvj::api;

namespace {

const char* const kKey = "dGhlIHNhbXBsZSBub25jZQ==";

std::string httpGet(const std::string& target, const std::string& host, const std::string& extra = "") {
    return "GET " + target + " HTTP/1.1\r\nHost: " + host + "\r\n" + extra + "\r\n";
}

std::string upgradeRequest(const std::string& host, const std::string& extra = "") {
    return httpGet("/api/v1/ws", host, "Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " + std::string(kKey) + "\r\n" + extra);
}

struct Rig {
    Hub hub;
    std::string token;
    std::unique_ptr<Router> router;
    double now = 1000.0;

    explicit Rig(const std::vector<std::string>& allowed = {}, bool remote = false) {
        generateToken(token);
        RouterConfig config;
        config.port = 9020;
        config.allowRemote = remote;
        config.token = token;
        config.webSocket = true;
        config.allowedOrigins = allowed;
        router = std::make_unique<Router>(hub, config);
    }

    Reply send(const std::string& raw, std::uint32_t peer = 0x7f000001u) {
        HttpRequestParser parser;
        const HttpParseState state = parser.feed(raw.data(), raw.size());
        CHECK(state == HttpParseState::Complete);
        now += 0.05;
        return router->handle(parser.request(), peer, now);
    }

    std::string auth() const { return "Authorization: Bearer " + token + "\r\n"; }
};

bool hasCors(const HttpResponse& response) {
    for (const auto& header : response.headers) {
        if (lowerAscii(header.first).compare(0, 14, "access-control") == 0) {
            return true;
        }
    }
    return false;
}

void testNormalize() {
    CHECK(normalizeOrigin("http://127.0.0.1:9020") == "http://127.0.0.1:9020");
    CHECK(normalizeOrigin("HTTPS://Control.Example.COM") == "https://control.example.com");
    CHECK(normalizeOrigin("https://control.example.com:443") == "https://control.example.com");
    CHECK(normalizeOrigin("http://control.example.com:80") == "http://control.example.com");
    CHECK(normalizeOrigin("http://control.example.com:8080") == "http://control.example.com:8080");
    CHECK(normalizeOrigin("https://control.example.com:80") == "https://control.example.com:80");
    CHECK(normalizeOrigin("  https://a.example  ") == "https://a.example");
    CHECK(normalizeOrigin("http://[::1]:9020") == "http://[::1]:9020");
    CHECK(normalizeOrigin("http://localhost") == "http://localhost");

    for (const char* bad : {"", "null", "*", "NULL", "file:///tmp/x", "ftp://a.example", "ws://a.example", "wss://a.example", "a.example", "//a.example",
                            "http://", "https://:443", "http://a.example/", "http://a.example/path", "http://a.example?x=1", "http://a.example#x",
                            "http://user@a.example", "http://user:pw@a.example", "http://a b.example", "http://a.example:0", "http://a.example:65536",
                            "http://a.example:99999999", "http://a.example:80x", "http://a..example", "http://.a.example", "http://a.example.", "http://-a.example",
                            "http://*.example.com", "http://exa_mple.com", "http://\xc3\xa4.example", "http://a.example:", "http://[::1", "http://[]:80"}) {
        CHECK(normalizeOrigin(bad).empty());
    }
    CHECK(normalizeOrigin(std::string("https://") + std::string(300, 'a') + ".example").empty());
    CHECK(normalizeOrigin(std::string("http://a.example\r\nX: y")).empty());
    CHECK(normalizeOrigin(std::string("http://a.example\0b", 18)).empty());
}

void testParseList() {
    OriginList list = parseAllowedOrigins("");
    CHECK(list.origins.empty() && list.invalid.empty());
    list = parseAllowedOrigins("   \n , ; ");
    CHECK(list.origins.empty() && list.invalid.empty());
    list = parseAllowedOrigins("https://a.example, http://b.example:8080;https://A.EXAMPLE\nhttps://c.example/");
    CHECK(list.origins.size() == 3);
    CHECK(list.origins[0] == "https://a.example" && list.origins[1] == "http://b.example:8080" && list.origins[2] == "https://c.example");
    CHECK(list.invalid.empty());
    list = parseAllowedOrigins("* null https://ok.example http://bad.example/path file:///x");
    CHECK(list.origins.size() == 1 && list.origins[0] == "https://ok.example");
    CHECK(list.invalid.size() == 4);
    std::string many;
    for (int i = 0; i < 30; ++i) {
        many += "https://h" + std::to_string(i) + ".example ";
    }
    list = parseAllowedOrigins(many);
    CHECK(list.origins.size() == kMaxAllowedOrigins);
    CHECK(list.invalid.size() == 30 - kMaxAllowedOrigins);
    list = parseAllowedOrigins(std::string(5000, 'x'));
    CHECK(list.origins.empty() && list.invalid.size() == 1 && list.invalid[0].size() <= 80);
}

void testFunction() {
    const std::string host = "127.0.0.1:9020";
    const std::vector<std::string> none;
    const std::vector<std::string> allowed = {"https://control.example.com", "http://192.168.1.50:3000"};
    const std::string own = "http://127.0.0.1:9020";
    const std::string listed = "https://control.example.com";
    const std::string listedUpper = "HTTPS://CONTROL.EXAMPLE.COM:443";
    const std::string listedPort = "http://192.168.1.50:3000";
    const std::string foreign = "https://evil.example";
    const std::string wrongScheme = "http://control.example.com";
    const std::string wrongPort = "https://control.example.com:8443";
    const std::string subdomain = "https://a.control.example.com";
    const std::string suffix = "https://control.example.com.evil.example";
    const std::string null = "null";
    const std::string star = "*";
    const std::string empty;
    const std::string crossSite = "cross-site";
    const std::string sameSite = "same-site";
    const std::string sameOrigin = "same-origin";

    CHECK(originAllowed(nullptr, nullptr, host, none));
    CHECK(originAllowed(nullptr, nullptr, host, allowed));
    CHECK(originAllowed(&own, nullptr, host, allowed));
    CHECK(!originAllowed(&foreign, nullptr, host, none));
    CHECK(!originAllowed(&listed, nullptr, host, none));
    CHECK(originAllowed(&listed, nullptr, host, allowed));
    CHECK(originAllowed(&listed, &crossSite, host, allowed));
    CHECK(originAllowed(&listedUpper, &crossSite, host, allowed));
    CHECK(originAllowed(&listedPort, &sameSite, host, allowed));
    CHECK(!originAllowed(&foreign, &crossSite, host, allowed));
    CHECK(!originAllowed(&wrongScheme, nullptr, host, allowed));
    CHECK(!originAllowed(&wrongPort, nullptr, host, allowed));
    CHECK(!originAllowed(&subdomain, nullptr, host, allowed));
    CHECK(!originAllowed(&suffix, nullptr, host, allowed));
    CHECK(!originAllowed(&null, nullptr, host, allowed));
    CHECK(!originAllowed(&star, nullptr, host, allowed));
    CHECK(!originAllowed(&empty, nullptr, host, allowed));
    CHECK(!originListed(&null, allowed));
    CHECK(!originListed(nullptr, allowed));
    CHECK(!originListed(&listed, none));
    CHECK(originListed(&listedUpper, allowed));
    CHECK(!originAllowed(nullptr, &crossSite, host, allowed));
    CHECK(originAllowed(nullptr, &sameOrigin, host, allowed));
    CHECK(originAllowed(&listed, nullptr, host) == false);
    CHECK(originAllowed(&own, nullptr, host) == true);
    const std::vector<std::string> nullListed = {"null"};
    CHECK(!originAllowed(&null, nullptr, host, nullListed));
}

void testHttpDefault() {
    Rig rig;
    for (const char* origin : {"http://evil.example", "https://control.example.com", "null", "http://127.0.0.1:9021", "https://127.0.0.1:9020", "http://127.0.0.1:9020/"}) {
        const Reply reply = rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", rig.auth() + "Origin: " + origin + "\r\n"));
        CHECK(reply.response.status == 403);
        CHECK(!hasCors(reply.response));
    }
    CHECK(rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", rig.auth() + "Origin: http://127.0.0.1:9020\r\n")).response.status != 403);
    CHECK(rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", rig.auth())).response.status != 403);
    for (const char* site : {"cross-site", "same-site"}) {
        CHECK(rig.send(httpGet("/", "127.0.0.1:9020", std::string("Sec-Fetch-Site: ") + site + "\r\n")).response.status == 403);
    }
    HttpRequestParser repeated;
    const std::string twice = httpGet("/api/v1/status", "127.0.0.1:9020", "Origin: http://evil.example\r\nOrigin: http://127.0.0.1:9020\r\n");
    CHECK(repeated.feed(twice.data(), twice.size()) == HttpParseState::Failed && repeated.errorStatus() == 400);
    const Reply asset = rig.send(httpGet("/", "127.0.0.1:9020"));
    CHECK(asset.response.status == 200 && !hasCors(asset.response));
    const Reply preflight = rig.send("OPTIONS /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nOrigin: https://control.example.com\r\nAccess-Control-Request-Method: GET\r\nAccess-Control-Request-Headers: authorization\r\n\r\n");
    CHECK(preflight.response.status == 403 && !hasCors(preflight.response));
    const Reply bare = rig.send("OPTIONS /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nAccess-Control-Request-Method: GET\r\n\r\n");
    CHECK(bare.response.status == 405 && !hasCors(bare.response));
}

void testHttpListed() {
    Rig rig({"https://control.example.com", "http://192.168.1.50:3000"});
    const std::string origin = "Origin: https://control.example.com\r\n";

    const Reply asset = rig.send(httpGet("/", "127.0.0.1:9020", origin + "Sec-Fetch-Site: cross-site\r\n"));
    CHECK(asset.response.status == 200);
    CHECK(asset.response.header("Access-Control-Allow-Origin") != nullptr && *asset.response.header("Access-Control-Allow-Origin") == "https://control.example.com");
    CHECK(asset.response.header("Vary") != nullptr && *asset.response.header("Vary") == "Origin");
    CHECK(asset.response.header("Access-Control-Allow-Credentials") == nullptr);

    const Reply noToken = rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", origin));
    CHECK(noToken.response.status == 401);
    CHECK(noToken.response.header("Access-Control-Allow-Origin") != nullptr);

    const Reply wrongToken = rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", origin + "Authorization: Bearer nope\r\n"));
    CHECK(wrongToken.response.status == 401);

    const Reply withToken = rig.send(httpGet("/api/v1/", "127.0.0.1:9020", rig.auth() + origin));
    CHECK(withToken.response.status == 404);
    const Reply root = rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + origin));
    CHECK(root.response.status == 200);
    CHECK(root.response.header("Access-Control-Allow-Origin") != nullptr && *root.response.header("Access-Control-Allow-Origin") == "https://control.example.com");

    const Reply upper = rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + "Origin: HTTPS://CONTROL.EXAMPLE.COM:443\r\n"));
    CHECK(upper.response.status == 200);
    CHECK(upper.response.header("Access-Control-Allow-Origin") != nullptr && *upper.response.header("Access-Control-Allow-Origin") == "https://control.example.com");

    const Reply foreign = rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + "Origin: https://evil.example\r\n"));
    CHECK(foreign.response.status == 403 && !hasCors(foreign.response));
    const Reply nullOrigin = rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + "Origin: null\r\n"));
    CHECK(nullOrigin.response.status == 403 && !hasCors(nullOrigin.response));
    const Reply wrongHost = rig.send(httpGet("/api/v1", "evil.example:9020", rig.auth() + origin));
    CHECK(wrongHost.response.status == 403);
    const Reply wrongPort = rig.send(httpGet("/api/v1", "127.0.0.1:9999", rig.auth() + origin));
    CHECK(wrongPort.response.status == 403);
    const Reply lan = rig.send(httpGet("/api/v1", "192.168.1.5:9020", rig.auth() + origin));
    CHECK(lan.response.status == 403);

    const Reply preflight = rig.send("OPTIONS /api/v1/layers/1/opacity HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nOrigin: https://control.example.com\r\nAccess-Control-Request-Method: PUT\r\nAccess-Control-Request-Headers: authorization,content-type\r\nSec-Fetch-Site: cross-site\r\n\r\n");
    CHECK(preflight.response.status == 204);
    CHECK(preflight.response.body.empty());
    CHECK(preflight.response.header("Access-Control-Allow-Origin") != nullptr && *preflight.response.header("Access-Control-Allow-Origin") == "https://control.example.com");
    CHECK(preflight.response.header("Access-Control-Allow-Methods") != nullptr && *preflight.response.header("Access-Control-Allow-Methods") == "GET, POST, PUT, DELETE");
    CHECK(preflight.response.header("Access-Control-Allow-Headers") != nullptr && *preflight.response.header("Access-Control-Allow-Headers") == "Authorization, Content-Type");
    CHECK(preflight.response.header("Access-Control-Max-Age") != nullptr);
    CHECK(preflight.response.header("Access-Control-Allow-Credentials") == nullptr);
    CHECK(rig.router->stats().authFailures.load() == 2);

    const Reply foreignPreflight = rig.send("OPTIONS /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nOrigin: https://evil.example\r\nAccess-Control-Request-Method: GET\r\n\r\n");
    CHECK(foreignPreflight.response.status == 403 && !hasCors(foreignPreflight.response));
    const Reply plainOptions = rig.send("OPTIONS /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nOrigin: https://control.example.com\r\n\r\n");
    CHECK(plainOptions.response.status == 405);
    const Reply noOrigin = rig.send("OPTIONS /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:9020\r\nAccess-Control-Request-Method: GET\r\n\r\n");
    CHECK(noOrigin.response.status == 405 && !hasCors(noOrigin.response));
}

void testWebSocketHandshake() {
    {
        Rig rig;
        CHECK(rig.send(upgradeRequest("127.0.0.1:9020")).upgrade);
        CHECK(rig.send(upgradeRequest("127.0.0.1:9020", "Origin: http://127.0.0.1:9020\r\n")).upgrade);
        for (const char* origin : {"http://evil.example", "null", "https://control.example.com", "http://127.0.0.1:9021", "https://127.0.0.1:9020", "*"}) {
            const Reply reply = rig.send(upgradeRequest("127.0.0.1:9020", std::string("Origin: ") + origin + "\r\n"));
            CHECK(!reply.upgrade && reply.response.status == 403);
        }
        const Reply crossSite = rig.send(upgradeRequest("127.0.0.1:9020", "Sec-Fetch-Site: cross-site\r\n"));
        CHECK(!crossSite.upgrade && crossSite.response.status == 403);
        CHECK(rig.router->stats().upgrades.load() == 2);
    }
    {
        Rig rig({"https://control.example.com"});
        const Reply listed = rig.send(upgradeRequest("127.0.0.1:9020", "Origin: https://control.example.com\r\nSec-Fetch-Site: cross-site\r\n"));
        CHECK(listed.upgrade);
        CHECK(!listed.authenticated);
        CHECK(listed.upgradeResponse.find("101 Switching Protocols") != std::string::npos);
        CHECK(listed.upgradeResponse.find("Access-Control") == std::string::npos);
        const Reply withToken = rig.send(upgradeRequest("127.0.0.1:9020", "Origin: https://control.example.com\r\n" + rig.auth()));
        CHECK(withToken.upgrade && withToken.authenticated);
        const Reply wrongToken = rig.send(upgradeRequest("127.0.0.1:9020", "Origin: https://control.example.com\r\nAuthorization: Bearer nope\r\n"));
        CHECK(!wrongToken.upgrade && wrongToken.response.status == 401);
        for (const char* origin : {"https://evil.example", "http://control.example.com", "null", "https://control.example.com:8443", "https://sub.control.example.com"}) {
            const Reply reply = rig.send(upgradeRequest("127.0.0.1:9020", std::string("Origin: ") + origin + "\r\n"));
            CHECK(!reply.upgrade && reply.response.status == 403);
        }
        const Reply wrongHost = rig.send(upgradeRequest("evil.example:9020", "Origin: https://control.example.com\r\n"));
        CHECK(!wrongHost.upgrade && wrongHost.response.status == 403);
        CHECK(rig.send(upgradeRequest("127.0.0.1:9020")).upgrade);
        std::unique_ptr<WsSession> session = rig.router->makeSession(listed.authenticated, rig.now);
        CHECK(session != nullptr);
    }
    {
        Rig rig({"https://control.example.com"}, true);
        const Reply lan = rig.send(upgradeRequest("192.168.1.20:9020", "Origin: https://control.example.com\r\n"));
        CHECK(lan.upgrade);
        const Reply lanForeign = rig.send(upgradeRequest("192.168.1.20:9020", "Origin: https://evil.example\r\n"));
        CHECK(!lanForeign.upgrade && lanForeign.response.status == 403);
        const Reply lanOwn = rig.send(upgradeRequest("192.168.1.20:9020", "Origin: http://192.168.1.20:9020\r\n"));
        CHECK(lanOwn.upgrade);
    }
}

void testLockoutStillAppliesToListedOrigin() {
    Rig rig({"https://control.example.com"});
    for (int i = 0; i < 5; ++i) {
        const Reply reply = rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", "Origin: https://control.example.com\r\nAuthorization: Bearer nope\r\n"));
        CHECK(reply.response.status == 401);
    }
    const Reply locked = rig.send(httpGet("/api/v1/status", "127.0.0.1:9020", rig.auth() + "Origin: https://control.example.com\r\n"));
    CHECK(locked.response.status == 429);
    CHECK(locked.response.header("Access-Control-Allow-Origin") != nullptr);
    CHECK(locked.response.header("Retry-After") != nullptr);
    const Reply other = rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + "Origin: https://control.example.com\r\n"), 0xc0a80105u);
    CHECK(other.response.status == 200);
}

void testReplacedTokenIsRefused() {
    Rig rig({"https://control.example.com"});
    const std::string oldHeader = rig.auth();
    const std::string origin = "Origin: https://control.example.com\r\n";
    CHECK(rig.send(httpGet("/api/v1", "127.0.0.1:9020", oldHeader + origin)).response.status == 200);
    CHECK(rig.send(upgradeRequest("127.0.0.1:9020", oldHeader + origin)).response.status != 401);

    std::string fresh;
    CHECK(generateToken(fresh));
    CHECK(fresh != rig.token);
    RouterConfig config;
    config.port = 9020;
    config.token = fresh;
    config.webSocket = true;
    config.allowedOrigins = {"https://control.example.com"};
    rig.router = std::make_unique<Router>(rig.hub, config);
    rig.token = fresh;

    const Reply oldToken = rig.send(httpGet("/api/v1", "127.0.0.1:9020", oldHeader + origin));
    CHECK(oldToken.response.status == 401);
    CHECK(oldToken.response.header("Access-Control-Allow-Origin") != nullptr);
    const Reply oldSocket = rig.send(upgradeRequest("127.0.0.1:9020", oldHeader + origin), 0x7f000002u);
    CHECK(oldSocket.response.status == 401);
    CHECK(rig.send(httpGet("/api/v1", "127.0.0.1:9020", rig.auth() + origin), 0x7f000003u).response.status == 200);
    CHECK(rig.send(upgradeRequest("127.0.0.1:9020", rig.auth() + origin), 0x7f000003u).response.status != 401);
}

}

int main() {
    testNormalize();
    testParseList();
    testFunction();
    testHttpDefault();
    testHttpListed();
    testWebSocketHandshake();
    testLockoutStillAppliesToListedOrigin();
    testReplacedTokenIsRefused();
    return testing::finish();
}
