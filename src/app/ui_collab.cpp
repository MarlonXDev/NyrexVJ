#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "control/tunnel_logic.hpp"
#include "core/collab_doc.hpp"
#include "core/i18n.hpp"
#include "core/settings.hpp"
#include "render/recorder.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

std::string formatted(const char* format, ...) {
    char buffer[640];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    return buffer;
}

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 210.0f;

const std::array<ImVec4, 8> kPeople = {
    ImVec4(1.00f, 0.55f, 0.12f, 1.0f),
    ImVec4(0.30f, 0.75f, 1.00f, 1.0f),
    ImVec4(0.55f, 0.90f, 0.45f, 1.0f),
    ImVec4(0.95f, 0.45f, 0.80f, 1.0f),
    ImVec4(0.95f, 0.85f, 0.30f, 1.0f),
    ImVec4(0.65f, 0.55f, 1.00f, 1.0f),
    ImVec4(0.30f, 0.90f, 0.80f, 1.0f),
    ImVec4(1.00f, 0.50f, 0.45f, 1.0f),
};

void rowLabel(const char* label) {
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(ui::px(kLabelColumn));
}

void valueRow(const char* label, const std::string& value, const ImVec4* color = nullptr) {
    rowLabel(label);
    if (color != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, *color);
    }
    ImGui::TextWrapped("%s", value.c_str());
    if (color != nullptr) {
        ImGui::PopStyleColor();
    }
}

void wrappedColored(const ImVec4& color, const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

std::string shortValue(const collab::Json& value, bool missing) {
    if (missing) {
        return "-";
    }
    return collab::cleanText(collab::jsonText(value), 44, false);
}

const char* roleLabel(collab::Role role) {
    switch (role) {
    case collab::Role::Owner:
        return tr("Owner");
    case collab::Role::Editor:
        return tr("Editor");
    case collab::Role::Viewer:
        break;
    }
    return tr("Viewer");
}

const char* eventText(collab::Event::Kind kind) {
    switch (kind) {
    case collab::Event::Kind::Joined:
        return tr("joined");
    case collab::Event::Kind::Left:
        return tr("left");
    case collab::Event::Kind::Kicked:
        return tr("was removed from the session");
    case collab::Event::Kind::AuthFailed:
        return tr("could not sign in");
    case collab::Event::Kind::Locked:
        return tr("is locked out for a minute");
    case collab::Event::Kind::VersionMismatch:
        return tr("uses a version that does not fit");
    case collab::Event::Kind::Denied:
        return tr("tried to change something without permission");
    case collab::Event::Kind::RateLimited:
        return tr("sends too many changes");
    case collab::Event::Kind::Malformed:
        return tr("sent a damaged message");
    case collab::Event::Kind::Replaced:
        return tr("signed in again from another computer");
    case collab::Event::Kind::Conflict:
        return tr("had a change that clashed");
    case collab::Event::Kind::Resynced:
        return tr("was brought up to date");
    case collab::Event::Kind::Rejected:
        return tr("was refused");
    }
    return tr("joined");
}

const char* stateLabel(const std::string& state) {
    if (state == "Hosting") {
        return tr("Hosting");
    }
    if (state == "Connecting") {
        return tr("Connecting");
    }
    if (state == "Connected") {
        return tr("Connected");
    }
    if (state == "Refused") {
        return tr("Refused");
    }
    if (state == "Connection lost, trying again") {
        return tr("Connection lost, trying again");
    }
    return tr("Not in a session");
}

std::string clockAgo(double seconds) {
    const int total = static_cast<int>(std::max(seconds, 0.0));
    char text[32];
    std::snprintf(text, sizeof(text), "%d:%02d", total / 60, total % 60);
    return text;
}

}

void App::configureCollab() {
    CollabSettings config;
    config.enabled = settings_.collabEnabled;
    config.port = settings_.collabPort;
    config.allowRemote = settings_.collabAllowRemote;
    config.host = settings_.collabHost;
    config.name = settings_.collabName;
    config.autoShare = settings_.collabAutoShare;
    config.protectLive = settings_.collabProtectLive;
    config.tls = settings_.collabTls;
    config.tlsCert = settings_.collabTlsCert;
    config.tlsKey = settings_.collabTlsKey;
    config.joinTls = settings_.collabJoinTls;
    collab_.configure(config);
}

void App::drawCollabSession() {
    const double now = steadyNowSeconds();
    if (ui::section(tr("Settings"))) {
        char name[48] = {};
        std::snprintf(name, sizeof(name), "%s", settings_.collabName.c_str());
        ImGui::SetNextItemWidth(ui::px(260.0f));
        if (ImGui::InputText(tr("Your name in the session"), name, sizeof(name))) {
            settings_.collabName = name;
            configureCollab();
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            saveSettings(settings_);
        }
        ImGui::BeginDisabled(collab_.active());
        ImGui::SetNextItemWidth(ui::px(140.0f));
        if (ImGui::InputInt(tr("Port"), &settings_.collabPort, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
            settings_.collabPort = std::clamp(settings_.collabPort, 1024, 65535);
            configureCollab();
            saveSettings(settings_);
        }
        bool remote = settings_.collabAllowRemote;
        if (ImGui::Checkbox(tr("Allow other computers to join"), &remote)) {
            settings_.collabAllowRemote = remote;
            configureCollab();
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Off by default. Then only programs on this computer can join. Everyone who joins still needs their own invitation."));
        bool encrypt = settings_.collabTls;
        if (ImGui::Checkbox(tr("Encrypt the connection with TLS"), &encrypt)) {
            settings_.collabTls = encrypt;
            configureCollab();
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("On by default. When you host, guests from other computers must use TLS, and the invitations carry the fingerprint of the certificate, so a guest only talks to this computer. Programs on this computer may still join without TLS. Needs OpenSSL 3 on this computer."));
        if (settings_.collabTls) {
            char cert[512] = {};
            char key[512] = {};
            std::snprintf(cert, sizeof(cert), "%s", settings_.collabTlsCert.c_str());
            std::snprintf(key, sizeof(key), "%s", settings_.collabTlsKey.c_str());
            ImGui::SetNextItemWidth(ui::px(360.0f));
            if (ImGui::InputText(tr("Certificate file (optional)"), cert, sizeof(cert))) {
                settings_.collabTlsCert = cert;
                configureCollab();
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                saveSettings(settings_);
            }
            ImGui::SetItemTooltip("%s", tr("A PEM file with the certificate, for example from your own certificate authority. Leave both fields empty and NyrexVJ makes a certificate of its own for this computer."));
            ImGui::SetNextItemWidth(ui::px(360.0f));
            if (ImGui::InputText(tr("Key file (optional)"), key, sizeof(key))) {
                settings_.collabTlsKey = key;
                configureCollab();
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                saveSettings(settings_);
            }
            ImGui::SetItemTooltip("%s", tr("The PEM file with the private key of the certificate. Keep it to yourself: whoever has it can pretend to be this computer."));
            std::string reason;
            if (!tls::available(&reason)) {
                ImGui::TextColored(kWarn, "%s", formatted(tr("TLS is not available: %s. Sessions are not encrypted."), trMessage(reason).c_str()).c_str());
            }
        }
        ImGui::EndDisabled();
        if (settings_.collabAllowRemote) {
            ImGui::TextColored(kWarn, "%s", tr("Other computers on the network can reach this port. Only share invitations with people you trust."));
            if (!settings_.collabTls || !tls::available()) {
                ImGui::TextColored(kWarn, "%s", tr("The connection is not encrypted. Anyone who can read that network can read the project, so use a network you trust or a VPN."));
            }
        }
        bool share = settings_.collabAutoShare;
        if (ImGui::Checkbox(tr("Share my changes automatically"), &share)) {
            settings_.collabAutoShare = share;
            configureCollab();
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Off by default. Your changes then stay with you until you press Share my changes on the Changes tab."));
        bool protect = settings_.collabProtectLive;
        if (ImGui::Checkbox(tr("Keep the live deck as it is"), &protect)) {
            settings_.collabProtectLive = protect;
            configureCollab();
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("On by default. Changes from others to the live deck, the cues and the tempo settings wait until you take them into the show."));

    }
    if (collab_.active()) {
        if (ui::section(tr("This session"))) {
            const std::string state = collab_.stateText();
            const ImVec4* color = collab_.online() ? &kGood : &kWarn;
            valueRow(tr("State"), stateLabel(state), color);
            if (collab_.mode() == CollabMode::Host) {
                valueRow(tr("Port"), std::to_string(collab_.port()));
                valueRow(tr("People online"), std::to_string(collab_.onlineCount()));
            } else if (collab_.client() != nullptr) {
                valueRow(tr("Role"), roleLabel(collab_.role()));
                valueRow(tr("Host"), collab_.hostName());
                const collab::RejectInfo& reject = collab_.client()->rejection();
                if (collab_.client()->state() == collab::Client::State::Rejected && reject.valid) {
                    ImGui::TextColored(kBad, "%s", trMessage(reject.text).c_str());
                }
            }
            if (collab_.mode() == CollabMode::Host) {
                if (collab_.hostEncrypted()) {
                    valueRow(tr("Connection"), tr("Encrypted with TLS"), &kGood);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%s", tr("Guests from other computers must use TLS. Programs on this computer may also join without it."));
                    ImGui::TextDisabled("%s", formatted(tr("Certificate fingerprint (SHA-256): %s"), tls::fingerprintText(collab_.tlsFingerprint()).c_str()).c_str());
                    ImGui::TextDisabled("%s", collab_.tlsIdentity().generated ? tr("The certificate was made by NyrexVJ for this computer. The invitations carry its fingerprint.") : tr("Your own certificate is used. The invitations carry its fingerprint."));
                    const collab::NetStats net = collab_.netStats();
                    ImGui::TextDisabled("%s", formatted(tr("TLS connections: %llu, without TLS from this computer: %llu, refused without TLS: %llu, failed handshakes: %llu"), static_cast<unsigned long long>(net.tlsSessions), static_cast<unsigned long long>(net.plainLocal), static_cast<unsigned long long>(net.plainRefused), static_cast<unsigned long long>(net.tlsFailures)).c_str());
                    ImGui::PopTextWrapPos();
                } else {
                    valueRow(tr("Connection"), tr("Not encrypted"), collab_.listeningForOthers() ? &kWarn : nullptr);
                    if (!collab_.tlsProblem().empty()) {
                        wrappedColored(kWarn, formatted(tr("TLS is not available: %s. Sessions are not encrypted."), trMessage(collab_.tlsProblem()).c_str()).c_str());
                    }
                }
            } else if (collab_.client() != nullptr) {
                const collab::Security security = collab_.guestSecurity();
                if (!collab_.guestUsesTls()) {
                    valueRow(tr("Connection"), tr("Not encrypted"), &kWarn);
                } else if (security.failed) {
                    valueRow(tr("Connection"), tr("Encryption failed"), &kBad);
                    wrappedColored(kBad, trMessage(security.error).c_str());
                } else if (security.established) {
                    valueRow(tr("Connection"), formatted(tr("Encrypted with %s"), security.protocol.c_str()), &kGood);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%s", collab_.guestPinned() ? tr("The certificate of the host matches the fingerprint in the invitation.") : tr("The certificate of the host is trusted by this computer and fits the address."));
                    ImGui::TextDisabled("%s", formatted(tr("Certificate fingerprint (SHA-256): %s"), tls::fingerprintText(security.fingerprint).c_str()).c_str());
                    ImGui::PopTextWrapPos();
                } else {
                    valueRow(tr("Connection"), tr("Setting up encryption"), &kWarn);
                }
            }
            valueRow(tr("Changes in the project"), std::to_string(collab_.seq()));
            if (tunnel_.role() == TunnelRole::Guest) {
                const bool failed = tunnel_.state() == TunnelState::Failed;
                valueRow(tr("Cloudflare tunnel"), failed ? tr("Failed") : tr("Open for guests"), failed ? &kBad : &kGood);
                if (failed) {
                    wrappedColored(kBad, tunnel_.problem().c_str());
                }
            }
            if (!collab_.error().empty()) {
                ImGui::TextColored(kBad, "%s", trMessage(collab_.error()).c_str());
            }
            if (ui::accentButton(tr("Leave the session"), false)) {
                collab_.leave(now);
                collabMessage_.clear();
            }
        }
        if (collab_.mode() == CollabMode::Host) {
            drawCollabTunnelHost(now);
        }
        return;
    }

    if (ui::section(tr("Host a session"))) {
        ImGui::TextWrapped("%s", tr("You keep the project and decide who may join. Add people on the Users tab first."));
        if (ui::accentButton(tr("Start hosting"), false)) {
            std::string error;
            if (collab_.startHost(now, error)) {
                collabMessage_.clear();
            } else {
                collabMessage_ = trMessage(error);
            }
        }
    }
    if (ui::section(tr("Join a session"))) {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputText(tr("Address of the host"), collabAddress_, sizeof(collabAddress_));
        std::string tunnelHost;
        const bool throughTunnel = tunnel::normalizeHost(collabAddress_, tunnelHost);
        if (throughTunnel) {
            ImGui::TextWrapped("%s", tr("This is a Cloudflare address. NyrexVJ joins through the helper program cloudflared, which has to be on this computer."));
            drawCollabTunnelDownload();
        }
        ImGui::SetNextItemWidth(ui::px(420.0f));
        ImGui::InputText(tr("Your invitation"), collabInvite_, sizeof(collabInvite_), ImGuiInputTextFlags_Password);
        ImGui::SetItemTooltip("%s", tr("The host gives you this text. It works like a password, so keep it to yourself."));
        bool joinTls = settings_.collabJoinTls;
        if (ImGui::Checkbox(tr("Use TLS even when the invitation has no fingerprint"), &joinTls)) {
            settings_.collabJoinTls = joinTls;
            configureCollab();
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("For a host behind a TLS proxy with a certificate that this computer trusts, for example one for a domain name. An invitation with a fingerprint always uses TLS and checks that fingerprint instead."));
        ImGui::Checkbox(tr("Take the shared project into my show"), &collabTakeShared_);
        ImGui::SetItemTooltip("%s", tr("On: your decks that are not live are replaced by the shared ones. Off: your own project stays and you decide what to share."));
        std::string packSource;
        ImGui::BeginDisabled(throughTunnel && (!tunnel_.packReady(packSource) || tunnel_.downloading()));
        if (ui::accentButton(tr("Join"), false)) {
            std::string error;
            bool joined = false;
            if (throughTunnel) {
                int localPort = 0;
                joined = tunnel_.openGuest(collabAddress_, now, localPort, error);
                if (joined) {
                    joined = collab_.join("127.0.0.1", localPort, collabInvite_, collabTakeShared_, now, error);
                    if (!joined) {
                        tunnel_.close();
                    }
                }
            } else {
                joined = collab_.join(collabAddress_, settings_.collabPort, collabInvite_, collabTakeShared_, now, error);
                if (joined) {
                    settings_.collabHost = collabAddress_;
                    saveSettings(settings_);
                }
            }
            if (joined) {
                collabMessage_.clear();
            } else {
                collabMessage_ = trMessage(error);
            }
        }
        ImGui::EndDisabled();
        if (!collabMessage_.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(kBad, "%s", collabMessage_.c_str());
        }
    }
}

void App::updateTunnel(double now) {
    const bool hostEnded = tunnel_.role() == TunnelRole::Host && collab_.mode() != CollabMode::Host;
    const bool guestEnded = tunnel_.role() == TunnelRole::Guest && collab_.mode() != CollabMode::Guest;
    if (hostEnded || guestEnded) {
        tunnel_.close();
    }
    tunnel_.update(now);
}

void App::drawCollabTunnelDownload() {
    std::string source;
    if (tunnel_.packReady(source)) {
        wrappedColored(kGood, tr("cloudflared is on this computer."));
        return;
    }
    if (!tunnel_.packAvailableForThisSystem()) {
        wrappedColored(kWarn, tr("There is no ready made cloudflared for this system. You can set the path of your own copy in the environment variable NYREXVJ_CLOUDFLARED."));
        return;
    }
    const bool busy = tunnel_.downloading();
    const tunnel::SetupState setup = tunnel_.downloadState();
    wrappedColored(kWarn, tr("The helper program cloudflared is not on this computer yet."));
    ImGui::Checkbox(trId("I agree that NyrexVJ connects to github.com once to download cloudflared", "tunnelConsent"), &tunnelConsent_);
    ImGui::SetItemTooltip("%s", tr("Nothing is downloaded before you agree and press the button. The file comes from the official cloudflare/cloudflared releases on GitHub and is checked against a fixed checksum before it is used. Nothing from this computer is sent."));
    ImGui::BeginDisabled(!tunnelConsent_ || busy);
    if (ImGui::Button(trId("Download cloudflared", "tunnelDownload"))) {
        tunnel_.startDownload();
    }
    ImGui::EndDisabled();
    if (busy) {
        ImGui::SameLine();
        if (ImGui::Button(trId("Cancel", "tunnelCancel"))) {
            tunnel_.cancelDownload();
        }
        const float fraction = setup.total > 0 ? static_cast<float>(static_cast<double>(setup.received) / static_cast<double>(setup.total)) : 0.0f;
        ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(ui::px(260.0f), ui::px(12.0f)), "");
    }
    if (!setup.message.empty() && setup.stage != tunnel::SetupStage::Done) {
        ImGui::TextDisabled("%s", trMessage(setup.message).c_str());
    }
    if (!setup.detail.empty() && setup.stage != tunnel::SetupStage::Done) {
        ImGui::TextDisabled("%s", setup.detail.c_str());
    }
}

void App::drawCollabTunnelHost(double now) {
    if (!ui::section(tr("Public address through Cloudflare"))) {
        return;
    }
    ImGui::TextWrapped("%s", tr("Lets people join over the internet without opening a port on your router. NyrexVJ starts the helper program cloudflared, which gets a temporary address from Cloudflare. Anyone who has the address can try to connect, but still needs their own invitation."));
    if (settings_.collabTls && tls::available()) {
        wrappedColored(kWarn, tr("With TLS on, guests whose invitation carries the certificate fingerprint talk TLS with this computer through the tunnel, so Cloudflare cannot read the project. The address is new every time and the connection can stop at any moment, Cloudflare gives no guarantee for it. Everyone who joins this way appears to come from this computer, so wrong invitations can lock out the others for a minute."));
    } else {
        wrappedColored(kWarn, tr("The traffic is encrypted on the way, but Cloudflare can read it. The address is new every time and the connection can stop at any moment, Cloudflare gives no guarantee for it. Everyone who joins this way appears to come from this computer, so wrong invitations can lock out the others for a minute."));
    }
    if (tunnel_.role() != TunnelRole::Host) {
        drawCollabTunnelDownload();
        std::string source;
        ImGui::BeginDisabled(!tunnel_.packReady(source) || tunnel_.downloading());
        if (ui::accentButton(tr("Open the public address"), false)) {
            std::string error;
            if (tunnel_.openHost(collab_.port(), now, error)) {
                tunnelMessage_.clear();
            } else {
                tunnelMessage_ = trMessage(error);
            }
        }
        ImGui::EndDisabled();
        if (!tunnelMessage_.empty()) {
            ImGui::SameLine();
            wrappedColored(kBad, tunnelMessage_.c_str());
        }
        return;
    }
    const TunnelState state = tunnel_.state();
    const char* stateText = tr("Waiting for Cloudflare to give an address");
    const ImVec4* stateColor = &kWarn;
    if (state == TunnelState::Running) {
        stateText = tr("Open for guests");
        stateColor = &kGood;
    } else if (state == TunnelState::Failed) {
        stateText = tr("Failed");
        stateColor = &kBad;
    }
    valueRow(tr("State"), stateText, stateColor);
    if (state == TunnelState::Running) {
        rowLabel(tr("Public address"));
        ImGui::TextUnformatted(tunnel_.address().c_str());
        ImGui::SameLine();
        if (ImGui::Button(trId("Copy", "tunnelCopy"))) {
            ImGui::SetClipboardText(tunnel_.address().c_str());
        }
        ImGui::TextDisabled("%s", tr("Guests type this address under Join a session and use their own invitation. They need cloudflared on their computer too."));
        const tunnel::BridgeStats stats = tunnel_.bridgeStats();
        valueRow(tr("Connections through the tunnel"), std::to_string(stats.active) + " / " + std::to_string(stats.relayed));
    }
    if (state == TunnelState::Failed) {
        wrappedColored(kBad, tunnel_.problem().c_str());
    }
    if (ui::accentButton(tr("Close the public address"), false)) {
        tunnel_.close();
        tunnelMessage_.clear();
    }
}

void App::drawCollabChanges() {
    if (!collab_.active()) {
        ImGui::TextDisabled("%s", tr("Start or join a session to see changes here."));
        return;
    }
    const collab::BridgeStatus& status = collab_.bridge().status();
    ImGui::TextWrapped("%s", tr("Your show is what plays now. The project is what everyone edits. Changes move between them only when you say so."));
    valueRow(tr("Waiting for you to take them"), std::to_string(status.held), status.held > 0 ? &kWarn : nullptr);
    valueRow(tr("Yours, not shared yet"), std::to_string(status.outgoing), status.outgoing > 0 ? &kWarn : nullptr);
    valueRow(tr("Clashes to settle"), std::to_string(status.conflicts), status.conflicts > 0 ? &kBad : nullptr);
    if (status.unmatched > 0) {
        valueRow(tr("Values this program changed"), std::to_string(status.unmatched));
    }
    if (status.refused > 0) {
        valueRow(tr("Values the host refused"), std::to_string(status.refused));
    }

    if (ui::section(tr("From others"))) {
        if (status.heldList.empty()) {
            ImGui::TextDisabled("%s", tr("Nothing is waiting."));
        }
        ImGui::BeginDisabled(status.held == 0);
        if (ui::accentButton(tr("Take into the show"), false)) {
            collab_.takeIntoShow();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Brings the waiting changes into the running show. The picture can change right away."));
        for (const collab::PendingChange& change : status.heldList) {
            ImGui::BulletText("%s: %s -> %s", change.path.c_str(), shortValue(change.mine, change.mineMissing).c_str(), shortValue(change.theirs, change.theirsMissing).c_str());
        }
    }

    if (ui::section(tr("From you"))) {
        ImGui::BeginDisabled(status.outgoing == 0 || !collab_.mayEdit());
        if (ui::accentButton(tr("Share my changes"), false)) {
            collab_.shareNow();
        }
        ImGui::EndDisabled();
        if (collab_.online() && !collab_.mayEdit()) {
            ImGui::SameLine();
            ImGui::TextColored(kWarn, "%s", tr("You may only watch in this session."));
        }
        for (const collab::PendingChange& change : status.outgoingList) {
            ImGui::BulletText("%s: %s -> %s", change.path.c_str(), shortValue(change.theirs, change.theirsMissing).c_str(), shortValue(change.mine, change.mineMissing).c_str());
        }
    }

    if (ui::section(tr("Clashes"))) {
        if (status.conflictList.empty()) {
            ImGui::TextDisabled("%s", tr("No clashes."));
        }
        int index = 0;
        for (const collab::PendingChange& change : status.conflictList) {
            ImGui::PushID(index++);
            ImGui::TextWrapped("%s", change.path.c_str());
            ImGui::TextDisabled("%s: %s", tr("Yours"), shortValue(change.mine, change.mineMissing).c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("%s: %s", tr("Theirs"), shortValue(change.theirs, change.theirsMissing).c_str());
            if (ImGui::Button(tr("Take theirs"))) {
                collab_.bridge().takeTheirs(change.path);
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!collab_.mayEdit());
            if (ImGui::Button(tr("Keep mine"))) {
                collab_.bridge().keepMine(change.path);
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
    }

    if (ui::section(tr("Undo my shared changes"))) {
        ImGui::BeginDisabled(!collab_.bridge().canUndo() || !collab_.mayEdit());
        if (ImGui::Button(tr("Undo my last change"))) {
            const collab::UndoResult result = collab_.undo();
            collabMessage_ = result.skipped > 0 ? tr("Some values were changed by others and stay as they are.") : std::string();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!collab_.bridge().canRedo() || !collab_.mayEdit());
        if (ImGui::Button(tr("Redo"))) {
            const collab::UndoResult result = collab_.redo();
            collabMessage_ = result.skipped > 0 ? tr("Some values were changed by others and stay as they are.") : std::string();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Only your own shared changes are undone, and only where nobody changed the value after you."));
        if (!collabMessage_.empty()) {
            ImGui::TextWrapped("%s", collabMessage_.c_str());
        }
    }
}

void App::drawCollabPeople() {
    if (!collab_.active()) {
        ImGui::TextDisabled("%s", tr("Start or join a session to see who is here."));
        return;
    }
    const double now = steadyNowSeconds();
    const std::vector<collab::Member> members = collab_.members();
    if (ui::section(tr("People"))) {
        for (const collab::Member& member : members) {
            const ImVec4 color = kPeople[static_cast<size_t>(std::clamp(member.colour, 0, 7))];
            ImGui::PushID(member.site);
            ImGui::TextColored(member.online ? color : ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%s", member.online ? "*" : "-");
            ImGui::SameLine();
            ImGui::Text("%s", member.name.c_str());
            ImGui::SameLine(ui::px(200.0f));
            ImGui::TextDisabled("%s", roleLabel(member.role));
            ImGui::SameLine(ui::px(290.0f));
            if (member.online && !member.focus.empty()) {
                ImGui::TextDisabled("%s%s", member.focus.c_str(), member.editing ? "  (!)" : "");
            } else if (!member.online) {
                ImGui::TextDisabled("%s", tr("offline"));
            }
            if (collab_.mode() == CollabMode::Host && member.site != collab::kOwnerSite && member.online) {
                ImGui::SameLine(ui::px(560.0f));
                if (ImGui::SmallButton(tr("Remove from the session"))) {
                    collab_.kickUser(member.userId, now);
                }
            }
            ImGui::PopID();
        }
    }
    if (ui::section(tr("Recent events"))) {
        if (collab_.events().empty()) {
            ImGui::TextDisabled("%s", tr("Nothing has happened yet."));
        }
        const auto& events = collab_.events();
        int shown = 0;
        for (auto it = events.rbegin(); it != events.rend() && shown < 30; ++it, ++shown) {
            if (it->event.kind == collab::Event::Kind::Rejected && it->event.detail == "connections") {
                ImGui::TextWrapped("%s  %s", clockAgo(now - it->time).c_str(), tr("Connections from one address were closed because too many of them did not sign in."));
                continue;
            }
            const std::string who = it->event.name.empty() ? std::string("-") : it->event.name;
            ImGui::TextWrapped("%s  %s %s", clockAgo(now - it->time).c_str(), who.c_str(), eventText(it->event.kind));
        }
    }
}

void App::drawCollabUsers() {
    const double now = steadyNowSeconds();
    ImGui::TextWrapped("%s", tr("People you invite get their own invitation text. You can remove one at any time and their invitation stops working."));
    if (ui::section(tr("Invited people"))) {
        const std::vector<collab::UserRecord> users = collab_.users().all();
        if (users.empty()) {
            ImGui::TextDisabled("%s", tr("Nobody is invited yet."));
        }
        for (const collab::UserRecord& user : users) {
            ImGui::PushID(user.id.c_str());
            ImGui::Text("%s", user.name.c_str());
            ImGui::SameLine(ui::px(220.0f));
            int roleIndex = user.role == collab::Role::Editor ? 1 : 0;
            const char* roles[] = {tr("Viewer"), tr("Editor")};
            ImGui::SetNextItemWidth(ui::px(110.0f));
            if (ui::beginCombo("##role", roles[roleIndex])) {
                for (int i = 0; i < 2; ++i) {
                    if (ImGui::Selectable(roles[i], i == roleIndex)) {
                        collab_.setUserRole(user.id, i == 1 ? collab::Role::Editor : collab::Role::Viewer);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Show invitation"))) {
                collabShownInvite_ = collab_.inviteFor(user.id);
                collabShownFor_ = user.id;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Remove"))) {
                if (collabShownFor_ == user.id) {
                    collabShownInvite_.clear();
                    collabShownFor_.clear();
                }
                collab_.removeUser(user.id, now);
            }
            ImGui::PopID();
        }
        if (!collabShownInvite_.empty()) {
            if (ui::section(tr("Invitation"))) {
                ImGui::TextColored(kWarn, "%s", tr("Whoever has this text can sign in as this person. Send it only to them."));
                char text[256] = {};
                std::snprintf(text, sizeof(text), "%s", collabShownInvite_.c_str());
                ImGui::SetNextItemWidth(ui::px(520.0f));
                ImGui::InputText("##invite", text, sizeof(text), ImGuiInputTextFlags_ReadOnly);
                ImGui::SameLine();
                if (ImGui::Button(tr("Copy"))) {
                    ImGui::SetClipboardText(collabShownInvite_.c_str());
                }
                ImGui::SameLine();
                if (ImGui::Button(tr("Hide"))) {
                    collabShownInvite_.clear();
                    collabShownFor_.clear();
                }
            }
        }
    }
    if (ui::section(tr("Invite someone"))) {
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputText(tr("Name"), collabNewName_, sizeof(collabNewName_));
        const char* roles[] = {tr("Viewer"), tr("Editor")};
        collabNewRole_ = std::clamp(collabNewRole_, 0, 1);
        ImGui::SetNextItemWidth(ui::px(140.0f));
        if (ui::beginCombo(tr("May"), roles[collabNewRole_])) {
            for (int i = 0; i < 2; ++i) {
                if (ImGui::Selectable(roles[i], i == collabNewRole_)) {
                    collabNewRole_ = i;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("A viewer can watch and take changes into the show. An editor can also change the project."));
        if (ui::accentButton(tr("Invite"), false)) {
            collab::UserRecord made;
            std::string error;
            if (collab_.addUser(collabNewName_, collabNewRole_ == 1 ? collab::Role::Editor : collab::Role::Viewer, made, error)) {
                collabNewName_[0] = '\0';
                collabShownInvite_ = collab_.inviteFor(made.id);
                collabShownFor_ = made.id;
                collabMessage_.clear();
            } else {
                collabMessage_ = trMessage(error);
            }
        }
        if (!collabMessage_.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(kBad, "%s", collabMessage_.c_str());
        }
    }
}

void App::drawCollabWindow() {
    if (!collabOpen_) {
        collabShownInvite_.clear();
        collabShownFor_.clear();
        return;
    }
    ui::setNextWindowSize(ImVec2(780.0f, 720.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Collaboration")) + "###collabWindow";
    if (!ui::beginTool(title.c_str(), &collabOpen_)) {
        ImGui::End();
        return;
    }
    bool enabled = settings_.collabEnabled;
    if (ImGui::Checkbox(tr("Allow collaboration"), &enabled)) {
        settings_.collabEnabled = enabled;
        configureCollab();
        if (!enabled) {
            collab_.leave(steadyNowSeconds());
        }
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. While it is off nothing is opened on the network and the live show does not change."));
    if (!settings_.collabEnabled) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("Collaboration lets two or more people edit the same project from their own computers. Everyone keeps their own running show. Changes from others wait until you take them in. Nothing goes through the internet or a cloud service."));
        ImGui::End();
        return;
    }
    if (ImGui::BeginTabBar("##collabTabs")) {
        if (ImGui::BeginTabItem(tr("Session"))) {
            drawCollabSession();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Changes"))) {
            drawCollabChanges();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("People"))) {
            drawCollabPeople();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Users"))) {
            drawCollabUsers();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

}
