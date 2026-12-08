#include "control/collab_net.hpp"
#include "control/tls_session.hpp"
#include "core/collab_session.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace {

using namespace nvj::collab;

double clockSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Json sampleRoot() {
    Json root = Document::emptyRoot();
    root["meta"] = Json{{"beatsPerBar", 4}};
    root["decks"] = Json::object();
    root["decks"]["0"] = Json{{"name", "Main"}, {"layers", Json::array({Json{{"opacity", 1.0}, {"speed", 1.0}}, Json{{"opacity", 0.5}, {"speed", 1.0}}})}};
    root["cues"] = Json::object();
    root["cues"]["c1"] = Json{{"seconds", 1.5}, {"target", "layer1"}, {"value", 1.0}};
    return root;
}

const char* kindName(Event::Kind kind) {
    switch (kind) {
    case Event::Kind::Joined:
        return "Joined";
    case Event::Kind::Left:
        return "Left";
    case Event::Kind::Kicked:
        return "Kicked";
    case Event::Kind::AuthFailed:
        return "AuthFailed";
    case Event::Kind::Locked:
        return "Locked";
    case Event::Kind::VersionMismatch:
        return "VersionMismatch";
    case Event::Kind::Denied:
        return "Denied";
    case Event::Kind::RateLimited:
        return "RateLimited";
    case Event::Kind::Malformed:
        return "Malformed";
    case Event::Kind::Replaced:
        return "Replaced";
    case Event::Kind::Conflict:
        return "Conflict";
    case Event::Kind::Resynced:
        return "Resynced";
    case Event::Kind::Rejected:
        return "Rejected";
    }
    return "Unknown";
}

void print(const Json& line) {
    std::cout << line.dump() << std::endl;
}

Json userJson(const UserRecord& user) {
    return Json{{"id", user.id}, {"name", user.name}, {"role", roleName(user.role)}, {"invite", UserTable::inviteText(user)}};
}

}

int main(int argc, char** argv) {
    int port = 0;
    bool remote = false;
    double seconds = 180.0;
    std::string tlsFolder;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
        } else if (arg == "--seconds" && i + 1 < argc) {
            seconds = std::atof(argv[++i]);
        } else if (arg == "--remote") {
            remote = true;
        } else if (arg == "--tls" && i + 1 < argc) {
            tlsFolder = argv[++i];
        } else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }

    UserTable users;
    UserRecord ada;
    UserRecord bo;
    UserRecord cy;
    std::string error;
    if (!users.add("Ada", Role::Editor, systemRandom(), ada, error) || !users.add("Bo", Role::Viewer, systemRandom(), bo, error) || !users.add("Cy", Role::Editor, systemRandom(), cy, error)) {
        std::fprintf(stderr, "users: %s\n", error.c_str());
        return 1;
    }
    HostConfig config;
    config.name = "Serve";
    Host host(config, users, systemRandom());
    if (!host.start(sampleRoot(), error)) {
        std::fprintf(stderr, "host: %s\n", error.c_str());
        return 1;
    }
    std::shared_ptr<nvj::tls::Context> serverTls;
    nvj::tls::Identity identity;
    if (!tlsFolder.empty()) {
        if (!nvj::tls::ownIdentity(tlsFolder, "NyrexVJ serve", identity, error) || !(serverTls = nvj::tls::serverContext(identity, error))) {
            std::fprintf(stderr, "tls: %s\n", error.c_str());
            return 1;
        }
    }
    Net net;
    if (!net.listen(port, remote, serverTls, error)) {
        std::fprintf(stderr, "listen: %s\n", error.c_str());
        return 1;
    }
    print(Json{{"ready", true}, {"port", net.port()}, {"remote", net.remote()}, {"tls", serverTls != nullptr}, {"tlsFingerprint", identity.fingerprint}, {"session", host.sessionId()}, {"users", Json{{"ada", userJson(ada)}, {"bo", userJson(bo)}, {"cy", userJson(cy)}}}});

    std::atomic<bool> quit{false};
    std::atomic<bool> wantStats{false};
    std::thread reader([&]() {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (line == "quit") {
                break;
            }
            if (line == "stats") {
                wantStats = true;
            }
        }
        quit = true;
    });

    const double end = clockSeconds() + seconds;
    while (!quit.load() && clockSeconds() < end) {
        const double now = clockSeconds();
        for (std::unique_ptr<Link>& link : net.takeAccepted()) {
            host.addLink(std::move(link), now);
        }
        host.update(now);
        for (const Event& event : host.takeEvents()) {
            print(Json{{"event", kindName(event.kind)}, {"site", event.site}, {"name", event.name}, {"detail", event.detail}});
        }
        if (wantStats.exchange(false)) {
            const SessionStats& stats = host.stats();
            const NetStats netStats = net.stats();
            print(Json{{"stats", Json{{"accepted", stats.accepted}, {"rejected", stats.rejected}, {"authFailures", stats.authFailures}, {"malformed", stats.malformed}, {"rateLimited", stats.rateLimited}, {"opsApplied", stats.opsApplied}, {"opsRefused", stats.opsRefused}, {"resyncs", stats.resyncs}, {"framesIn", stats.framesIn}, {"framesOut", stats.framesOut}, {"links", host.linkCount()}, {"online", host.onlineCount()}, {"seq", host.seq()}, {"netAccepted", netStats.accepted}, {"netRefused", netStats.refused}, {"netDropped", netStats.dropped}, {"tlsSessions", netStats.tlsSessions}, {"tlsFailures", netStats.tlsFailures}, {"plainLocal", netStats.plainLocal}, {"plainRefused", netStats.plainRefused}}}, {"doc", host.project().root()}});
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    host.stop();
    net.stop();
    print(Json{{"stopped", true}});
    reader.detach();
    std::_Exit(0);
}
