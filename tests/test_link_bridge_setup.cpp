#include "check.hpp"

#include "control/link_bridge_runner.hpp"
#include "control/link_bridge_setup.hpp"
#include "core/archive.hpp"
#include "core/ed25519.hpp"
#include "core/sha256.hpp"
#include "platform/platform.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

void put16(std::string& out, unsigned v) {
    out.push_back(static_cast<char>(v & 0xffu));
    out.push_back(static_cast<char>((v >> 8) & 0xffu));
}

void put32(std::string& out, unsigned v) {
    put16(out, v & 0xffffu);
    put16(out, (v >> 16) & 0xffffu);
}

std::string storedZip(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string out;
    std::string central;
    unsigned count = 0;
    for (const auto& file : files) {
        const unsigned crc = archive::crc32Update(0u, reinterpret_cast<const unsigned char*>(file.second.data()), file.second.size());
        const unsigned offset = static_cast<unsigned>(out.size());
        put32(out, 0x04034b50u);
        put16(out, 20);
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        put32(out, crc);
        put32(out, static_cast<unsigned>(file.second.size()));
        put32(out, static_cast<unsigned>(file.second.size()));
        put16(out, static_cast<unsigned>(file.first.size()));
        put16(out, 0);
        out += file.first;
        out += file.second;
        put32(central, 0x02014b50u);
        put16(central, 20);
        put16(central, 20);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, crc);
        put32(central, static_cast<unsigned>(file.second.size()));
        put32(central, static_cast<unsigned>(file.second.size()));
        put16(central, static_cast<unsigned>(file.first.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, 0);
        put32(central, offset);
        central += file.first;
        ++count;
    }
    const unsigned centralOffset = static_cast<unsigned>(out.size());
    out += central;
    put32(out, 0x06054b50u);
    put16(out, 0);
    put16(out, 0);
    put16(out, count);
    put16(out, count);
    put32(out, static_cast<unsigned>(central.size()));
    put32(out, centralOffset);
    put16(out, 0);
    return out;
}

std::string hashOf(const std::string& data) {
    const fs::path temp = fs::temp_directory_path() / "nvj_lb_hash.bin";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
    }
    std::string hex;
    sha256FileHex(temp, hex);
    std::error_code ec;
    fs::remove(temp, ec);
    return hex;
}

std::string readAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

linkbridge::Package testPackage(const std::string& zip) {
    linkbridge::Package package;
    package.version = "1.0.0";
    package.platform = linkbridge::platformKey().empty() ? std::string("linux-x64") : linkbridge::platformKey();
    package.folderName = "nyrexvj-link-bridge-1.0.0-" + package.platform;
    package.assetName = package.folderName + ".zip";
    package.url = std::string(linkbridge::kReleaseBase) + "v1.0.0/" + package.assetName;
    package.sha256 = hashOf(zip);
    package.size = zip.size();
    return package;
}

std::string padding() {
    return std::string(20000, 'x');
}

std::vector<std::pair<std::string, std::string>> goodFiles(const linkbridge::Package& package) {
    const std::string top = package.folderName + "/";
    return {
        {top + linkbridge::programName(package.platform), "#!/bin/sh\necho bridge\n" + padding()},
        {top + "LICENSE", "GNU GENERAL PUBLIC LICENSE\n"},
        {top + "licenses/asio-LICENSE_1_0.txt", "Boost\n"},
        {"../outside.txt", "no"},
        {"other/file.txt", "no"},
    };
}

linkbridge::Fetcher serve(const std::string& data, std::atomic<int>* calls = nullptr) {
    return [data, calls](const std::string&, const std::string& destination, unsigned long long, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        if (calls) {
            ++*calls;
        }
        if (progress && !progress(data.size(), data.size())) {
            result.cancelled = true;
            return false;
        }
        std::ofstream out(fs::u8path(destination), std::ios::binary | std::ios::trunc);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        result.bytes = data.size();
        result.status = 200;
        return static_cast<bool>(out);
    };
}

fs::path freshFolder(const std::string& name) {
    const fs::path root = fs::temp_directory_path() / ("nvj_link_bridge_setup_" + name);
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    return root / "link-bridge";
}

linkbridge::SetupState runSetup(const fs::path& folder, linkbridge::Fetcher fetcher, const linkbridge::Package& package) {
    linkbridge::Setup setup(folder, std::move(fetcher), package);
    CHECK(setup.start());
    CHECK(setup.waitUntilFinished(20000));
    return setup.state();
}

std::string unhex(const std::string& text) {
    std::string out;
    for (size_t i = 0; i + 1 < text.size(); i += 2) {
        out.push_back(static_cast<char>(std::stoi(text.substr(i, 2), nullptr, 16)));
    }
    return out;
}

constexpr const char* kTestKey = "afbb56f82f9f315d994e579b40a5695859ab7c89cf1814e63d7e4489874baae1";
constexpr const char* kGoodIndex = R"({"assets":{"linux-x64":{"name":"nyrexvj-link-bridge-1.2.0-linux-x64.zip","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","size":200000},"macos-universal":{"name":"nyrexvj-link-bridge-1.2.0-macos-universal.zip","sha256":"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc","size":200000},"windows-x64":{"name":"nyrexvj-link-bridge-1.2.0-windows-x64.zip","sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","size":200000}},"format":"nyrexvj-link-bridge-index","formatVersion":1,"license":"GPL-2.0-or-later","minAdapterRevision":1,"protocol":1,"revision":2,"version":"1.2.0"})";
constexpr const char* kGoodIndexSig = "5107b7438adf876fc950035711df2ec5c24f2978eb905528f533e343ce3fa1a354eb9f41fdcdc54df9e9225de6ab0194986cae094729542dcde4c9652cb47c0a";
constexpr const char* kOtherProtocol = R"({"assets":{"linux-x64":{"name":"nyrexvj-link-bridge-1.3.0-linux-x64.zip","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","size":200000},"macos-universal":{"name":"nyrexvj-link-bridge-1.3.0-macos-universal.zip","sha256":"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc","size":200000},"windows-x64":{"name":"nyrexvj-link-bridge-1.3.0-windows-x64.zip","sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","size":200000}},"format":"nyrexvj-link-bridge-index","formatVersion":1,"license":"GPL-2.0-or-later","minAdapterRevision":1,"protocol":2,"revision":2,"version":"1.3.0"})";
constexpr const char* kOtherProtocolSig = "f83925dd70254be98e7dc8bd5908667cc31e3eecb97df93cd3c2b1778511d997e62e41debca32064160ed7454f25c8f7728f6de156240f55ec8ea01b557c9f03";
constexpr const char* kNewAdapter = R"({"assets":{"linux-x64":{"name":"nyrexvj-link-bridge-1.3.0-linux-x64.zip","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","size":200000},"macos-universal":{"name":"nyrexvj-link-bridge-1.3.0-macos-universal.zip","sha256":"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc","size":200000},"windows-x64":{"name":"nyrexvj-link-bridge-1.3.0-windows-x64.zip","sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","size":200000}},"format":"nyrexvj-link-bridge-index","formatVersion":1,"license":"GPL-2.0-or-later","minAdapterRevision":9,"protocol":1,"revision":2,"version":"1.3.0"})";
constexpr const char* kNewAdapterSig = "63aa06e34af19c7f9f44b5b1570c4df0663081763c285811ea72a4f57a109429e46b8a3af9968f7a349415caf00f5369703f808920f249df08ca347d61b24800";

void testReleaseIndex() {
    linkbridge::ReleaseIndex index;
    std::string error;
    CHECK(linkbridge::checkReleaseIndex(kGoodIndex, unhex(kGoodIndexSig), kTestKey, index, error));
    CHECK(index.version == "1.2.0" && index.protocol == 1 && index.revision == 2 && index.assets.size() == 3);
    linkbridge::Package package;
    std::string reason;
    CHECK(linkbridge::packageFromIndex(index, "linux-x64", package, reason));
    CHECK(package.url == std::string(linkbridge::kReleaseBase) + "v1.2.0/nyrexvj-link-bridge-1.2.0-linux-x64.zip");
    CHECK(package.sha256 == std::string(64, 'a') && package.size == 200000 && package.version == "1.2.0" && package.folderName == "nyrexvj-link-bridge-1.2.0-linux-x64");
    CHECK(linkbridge::packageFromIndex(index, "macos-universal", package, reason) && package.sha256 == std::string(64, 'c'));
    CHECK(!linkbridge::packageFromIndex(index, "freebsd-x64", package, reason) && !reason.empty());
    std::string tampered = kGoodIndex;
    tampered.replace(tampered.find("aaaa"), 4, "dddd");
    CHECK(!linkbridge::checkReleaseIndex(tampered, unhex(kGoodIndexSig), kTestKey, index, error) && !error.empty());
    CHECK(!linkbridge::checkReleaseIndex(kGoodIndex, unhex(kGoodIndexSig), linkbridge::kSigningKeyHex, index, error));
    CHECK(!linkbridge::checkReleaseIndex(kGoodIndex, std::string(), kTestKey, index, error));
    CHECK(!linkbridge::checkReleaseIndex(kOtherProtocol, unhex(kOtherProtocolSig), kTestKey, index, error) && error.find("newer NyrexVJ") != std::string::npos);
    CHECK(!linkbridge::checkReleaseIndex(kNewAdapter, unhex(kNewAdapterSig), kTestKey, index, error) && error.find("newer NyrexVJ") != std::string::npos);
    CHECK(linkbridge::parseReleaseIndex(kGoodIndex, index, error));
    CHECK(!linkbridge::parseReleaseIndex("{}", index, error));
    CHECK(!linkbridge::parseReleaseIndex(std::string(20000, ' '), index, error));
    CHECK(linkbridge::compareVersions("1.1.0", "1.0.9") > 0 && linkbridge::compareVersions("1.1.0", "1.1.0") == 0 && linkbridge::compareVersions("1.9.0", "1.10.0") < 0);

    std::string consent = "GPL-2.0-or-later 1.0.0";
    CHECK(linkbridge::consentGiven(consent, "1.0.0") && !linkbridge::consentGiven(consent, "1.1.1"));
    consent = linkbridge::addConsent(consent, "1.1.1");
    CHECK(consent == "GPL-2.0-or-later 1.0.0;GPL-2.0-or-later 1.1.1");
    CHECK(linkbridge::consentGiven(consent, "1.0.0") && linkbridge::consentGiven(consent, "1.1.1"));
    CHECK(linkbridge::addConsent(consent, "1.1.1") == consent);
    for (const char* v : {"1.2.0", "1.3.0", "1.4.0", "1.5.0"}) {
        consent = linkbridge::addConsent(consent, v);
    }
    CHECK(!linkbridge::consentGiven(consent, "1.0.0") && linkbridge::consentGiven(consent, "1.5.0") && consent.size() <= 200);
    CHECK(!linkbridge::consentGiven("", "1.1.1"));
}

void testEd25519() {
    const std::string key = unhex(kTestKey);
    const std::string sig = unhex(kGoodIndexSig);
    const std::string text = kGoodIndex;
    CHECK(ed25519::verify(reinterpret_cast<const unsigned char*>(sig.data()), reinterpret_cast<const unsigned char*>(text.data()), text.size(), reinterpret_cast<const unsigned char*>(key.data())));
    std::string bad = sig;
    bad[40] = static_cast<char>(bad[40] ^ 0x10);
    CHECK(!ed25519::verify(reinterpret_cast<const unsigned char*>(bad.data()), reinterpret_cast<const unsigned char*>(text.data()), text.size(), reinterpret_cast<const unsigned char*>(key.data())));
    const std::array<std::uint8_t, 64> empty = ed25519::sha512(nullptr, 0);
    CHECK(empty[0] == 0xcf && empty[1] == 0x83 && empty[63] == 0x3e);
    const std::string abc = "abc";
    const std::array<std::uint8_t, 64> digest = ed25519::sha512(reinterpret_cast<const unsigned char*>(abc.data()), abc.size());
    CHECK(digest[0] == 0xdd && digest[1] == 0xaf && digest[63] == 0x9f);
}

void testAccessToken() {
    CHECK(linkbridge::prepareAccessToken());
    CHECK(linkbridge::accessTokenSet());
    const char* firstValue = std::getenv("NYREXVJ_LINK_BRIDGE_TOKEN");
    CHECK(firstValue != nullptr);
    const std::string first = firstValue != nullptr ? firstValue : "";
    CHECK(first.size() == 64 && first.find_first_not_of("0123456789abcdef") == std::string::npos);
    CHECK(linkbridge::prepareAccessToken());
    const char* secondValue = std::getenv("NYREXVJ_LINK_BRIDGE_TOKEN");
    CHECK(secondValue != nullptr && std::string(secondValue) != first);
}

void testPackageTable() {
    linkbridge::Package package;
    std::string reason;
    CHECK(linkbridge::choosePackage("windows-x64", package, reason));
    CHECK(package.url == "https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/v1.1.1/nyrexvj-link-bridge-1.1.1-windows-x64.zip");
    CHECK(package.sha256.size() == 64 && package.size > linkbridge::kMinPackBytes && package.size < linkbridge::kMaxPackBytes);
    CHECK(linkbridge::trustedUrl(package.url));
    const std::string windowsHash = package.sha256;
    CHECK(linkbridge::choosePackage("linux-x64", package, reason));
    CHECK(package.assetName == "nyrexvj-link-bridge-1.1.1-linux-x64.zip" && package.folderName == "nyrexvj-link-bridge-1.1.1-linux-x64");
    CHECK(package.sha256.size() == 64 && package.sha256 != windowsHash);
    CHECK(linkbridge::choosePackage("macos-universal", package, reason) && package.size == 370372 && package.assetName == "nyrexvj-link-bridge-1.1.1-macos-universal.zip");
    CHECK(linkbridge::programName("macos-universal") == "nyrexvj-link-bridge");
    CHECK(!linkbridge::choosePackage("macos-arm64", package, reason) && !reason.empty());
    CHECK(!linkbridge::choosePackage("", package, reason));
    CHECK(linkbridge::consentKey() == "GPL-2.0-or-later 1.1.1");
    CHECK(linkbridge::sourceUrl() == "https://github.com/MarlonXDev/nyrexvj-link-bridge/tree/v1.1.1");
    CHECK(linkbridge::programName("windows-x64") == "nyrexvj-link-bridge.exe" && linkbridge::programName("linux-x64") == "nyrexvj-link-bridge");
}

void testTrustedUrl() {
    CHECK(!linkbridge::trustedUrl("https://github.com/someone/nyrexvj-link-bridge/releases/download/v1.0.0/a.zip"));
    CHECK(!linkbridge::trustedUrl("http://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/v1.0.0/a.zip"));
    CHECK(!linkbridge::trustedUrl(std::string(linkbridge::kReleaseBase) + "v1.0.0/sub/a.zip"));
    CHECK(!linkbridge::trustedUrl(std::string(linkbridge::kReleaseBase) + "../a.zip"));
    CHECK(!linkbridge::trustedUrl(std::string(linkbridge::kReleaseBase) + "v1.0.0/"));
    CHECK(!linkbridge::trustedUrl(std::string(linkbridge::kReleaseBase) + "v1.0.0/a b.zip"));
    CHECK(!linkbridge::trustedUrl(std::string(linkbridge::kReleaseBase) + "v1.0.0/a.zip?x=1"));
    CHECK(!linkbridge::trustedUrl(linkbridge::kReleaseBase));
}

void testArchiveMap() {
    linkbridge::Package package;
    std::string reason;
    CHECK(linkbridge::choosePackage("linux-x64", package, reason));
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge-1.1.1-linux-x64/nyrexvj-link-bridge") == "nyrexvj-link-bridge");
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge-1.1.1-linux-x64/licenses/a.txt") == "licenses/a.txt");
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge-1.1.1-linux-x64/").empty());
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge-1.1.1-linux-x64/licenses/").empty());
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge-1.1.1-linux-x64/../x").empty());
    CHECK(linkbridge::archiveMap(package, "other/nyrexvj-link-bridge").empty());
    CHECK(linkbridge::archiveMap(package, "nyrexvj-link-bridge").empty());
}

void testArguments() {
    std::vector<std::string> args = linkbridge::bridgeArguments(20812, false, false);
    CHECK(args.size() == 3 && args[0] == "--port" && args[1] == "20812" && args[2] == "--quiet");
    args = linkbridge::bridgeArguments(20900, true, true);
    CHECK(args.size() == 5 && args[1] == "20900" && args[3] == "--allow-tempo" && args[4] == "--start-stop");
    args = linkbridge::bridgeArguments(20812, false, true);
    CHECK(args.size() == 4 && args[3] == "--start-stop");
}

void testGplText() {
    const std::string text = linkbridge::gplText();
    CHECK(text.find("GNU GENERAL PUBLIC LICENSE") != std::string::npos);
    CHECK(text.find("Version 2, June 1991") != std::string::npos);
    CHECK(text.find("NO WARRANTY") != std::string::npos);
    CHECK(text.size() > 17000);
}

void testInstall() {
    linkbridge::Package probe = testPackage(storedZip({}));
    const std::string zip = storedZip(goodFiles(probe));
    const linkbridge::Package package = testPackage(zip);
    const fs::path folder = freshFolder("good");
    std::atomic<int> calls{0};
    const linkbridge::SetupState state = runSetup(folder, serve(zip, &calls), package);
    CHECK(state.stage == linkbridge::SetupStage::Done);
    CHECK(calls.load() == 1);
    CHECK(fs::is_regular_file(folder / linkbridge::programName(package.platform)));
    CHECK(fs::is_regular_file(folder / "LICENSE"));
    CHECK(fs::is_regular_file(folder / "licenses" / "asio-LICENSE_1_0.txt"));
    CHECK(fs::is_regular_file(folder / "version.txt"));
    CHECK(!fs::exists(folder.parent_path() / "outside.txt"));
    CHECK(!fs::exists(folder / "other"));
    CHECK(!fs::exists(folder.parent_path() / "link-bridge.zip.part"));
    CHECK(!fs::exists(folder.parent_path() / "link-bridge.staging"));
    if (!linkbridge::platformKey().empty()) {
        std::string version;
        const fs::path program = linkbridge::locate(folder, version);
        CHECK(program == folder / linkbridge::programName(package.platform));
        CHECK(version == "1.0.0");
#ifndef _WIN32
        CHECK((fs::status(program).permissions() & fs::perms::owner_exec) != fs::perms::none);
#endif
    }

    CHECK(!fs::exists(folder.parent_path() / "link-bridge.previous"));
    const linkbridge::SetupState again = runSetup(folder, serve(zip), package);
    CHECK(again.stage == linkbridge::SetupStage::Done);
    CHECK(fs::exists(folder.parent_path() / "link-bridge.previous"));
    if (!linkbridge::platformKey().empty()) {
        std::string restored;
        std::string rollbackError;
        CHECK(linkbridge::rollback(folder, restored, rollbackError));
        CHECK(restored == "1.0.0" && !fs::exists(folder.parent_path() / "link-bridge.previous"));
        CHECK(!linkbridge::rollback(folder, restored, rollbackError) && !rollbackError.empty());
    }

    std::string error;
    CHECK(linkbridge::uninstall(folder, error));
    CHECK(!fs::exists(folder));
    CHECK(linkbridge::uninstall(folder, error));
    std::string version;
    CHECK(linkbridge::locate(folder, version).empty() && version.empty());
}

void testRejects() {
    linkbridge::Package probe = testPackage(storedZip({}));
    const std::string zip = storedZip(goodFiles(probe));
    const fs::path folder = freshFolder("rejects");

    CHECK(runSetup(folder, serve(zip), testPackage(zip)).stage == linkbridge::SetupStage::Done);
    const std::string before = readAll(folder / linkbridge::programName(probe.platform));

    linkbridge::Package wrongHash = testPackage(zip);
    wrongHash.sha256[0] = wrongHash.sha256[0] == 'a' ? 'b' : 'a';
    linkbridge::SetupState state = runSetup(folder, serve(zip), wrongHash);
    CHECK(state.stage == linkbridge::SetupStage::Failed);
    CHECK(readAll(folder / linkbridge::programName(probe.platform)) == before);

    linkbridge::Package wrongSize = testPackage(zip);
    wrongSize.size += 1;
    CHECK(runSetup(folder, serve(zip), wrongSize).stage == linkbridge::SetupStage::Failed);

    const std::string tampered = zip.substr(0, zip.size() - 1) + "x";
    CHECK(runSetup(folder, serve(tampered), testPackage(zip)).stage == linkbridge::SetupStage::Failed);

    std::vector<std::pair<std::string, std::string>> noLicense = goodFiles(probe);
    noLicense.erase(noLicense.begin() + 1);
    const std::string noLicenseZip = storedZip(noLicense);
    CHECK(runSetup(freshFolder("nolicense"), serve(noLicenseZip), testPackage(noLicenseZip)).stage == linkbridge::SetupStage::Failed);

    std::vector<std::pair<std::string, std::string>> noProgram = goodFiles(probe);
    noProgram.erase(noProgram.begin());
    noProgram.push_back({probe.folderName + "/filler.bin", padding()});
    const std::string noProgramZip = storedZip(noProgram);
    const fs::path noProgramFolder = freshFolder("noprogram");
    CHECK(runSetup(noProgramFolder, serve(noProgramZip), testPackage(noProgramZip)).stage == linkbridge::SetupStage::Failed);
    CHECK(!fs::exists(noProgramFolder));

    linkbridge::Package untrusted = testPackage(zip);
    untrusted.url = "https://example.com/nyrexvj-link-bridge.zip";
    std::atomic<int> calls{0};
    CHECK(runSetup(freshFolder("untrusted"), serve(zip, &calls), untrusted).stage == linkbridge::SetupStage::Failed);
    CHECK(calls.load() == 0);

    const std::string tiny = storedZip({{probe.folderName + "/LICENSE", "x"}});
    CHECK(runSetup(freshFolder("tiny"), serve(tiny), testPackage(tiny)).stage == linkbridge::SetupStage::Failed);

    linkbridge::Fetcher failing = [](const std::string&, const std::string&, unsigned long long, const platform::DownloadProgressFn&, platform::DownloadResult& result) {
        result.error = "no network";
        return false;
    };
    state = runSetup(freshFolder("offline"), failing, testPackage(zip));
    CHECK(state.stage == linkbridge::SetupStage::Failed && state.detail == "no network");

    linkbridge::Fetcher slow = [](const std::string&, const std::string&, unsigned long long, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        for (int i = 0; i < 400; ++i) {
            if (!progress(static_cast<unsigned long long>(i), 400ull)) {
                result.cancelled = true;
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    };
    linkbridge::Setup setup(freshFolder("cancel"), slow, testPackage(zip));
    CHECK(setup.start());
    CHECK(!setup.start());
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    setup.cancel();
    CHECK(setup.waitUntilFinished(10000));
    CHECK(setup.state().stage == linkbridge::SetupStage::Cancelled);
}

void testLocateRejectsBrokenFolders() {
    const fs::path folder = freshFolder("locate");
    std::error_code ec;
    fs::create_directories(folder, ec);
    std::string version;
    CHECK(linkbridge::locate(folder, version).empty());
    if (linkbridge::platformKey().empty()) {
        return;
    }
    std::ofstream(folder / linkbridge::programName(linkbridge::platformKey())) << "x";
    CHECK(linkbridge::locate(folder, version).empty());
    std::ofstream(folder / "version.txt") << "1.0.0; rm -rf /\n";
    CHECK(linkbridge::locate(folder, version).empty());
    std::ofstream(folder / "version.txt", std::ios::trunc) << "1.0.0\n";
    CHECK(!linkbridge::locate(folder, version).empty() && version == "1.0.0");
}

void testRunner() {
#ifndef _WIN32
    linkbridge::Runner runner;
    std::string error;
    CHECK(!runner.started() && !runner.ended() && runner.pid() == 0);
    CHECK(runner.start("/bin/sh", {"-c", "echo first; echo last line; exit 3"}, error));
    CHECK(runner.started() && runner.pid() != 0);
    for (int i = 0; i < 200 && !runner.ended(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(runner.ended());
    CHECK(runner.lastLine() == "last line");
    runner.stop();
    CHECK(!runner.started());

    CHECK(runner.start("/bin/sh", {"-c", "sleep 30"}, error));
    const auto begin = std::chrono::steady_clock::now();
    runner.stop();
    CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(6));
    CHECK(!runner.started());

    CHECK(!runner.start("/no/such/program", {}, error) || (std::this_thread::sleep_for(std::chrono::milliseconds(300)), runner.ended()));
    runner.stop();
#endif
}


int realDownload(const char* folder, const char* platformName) {
    linkbridge::Package package;
    if (platformName != nullptr) {
        std::string reason;
        if (!linkbridge::choosePackage(platformName, package, reason)) {
            std::printf("real download: %s\n", reason.c_str());
            return 1;
        }
    }
    linkbridge::Setup setup{fs::u8path(folder), linkbridge::Fetcher(), package};
    if (!setup.start() || !setup.waitUntilFinished(300000)) {
        std::printf("real download: did not finish\n");
        return 1;
    }
    const linkbridge::SetupState state = setup.state();
    std::printf("real download: %s %s\n", state.message.c_str(), state.detail.c_str());
    const std::string platform = platformName != nullptr ? std::string(platformName) : linkbridge::platformKey();
    const fs::path program = fs::u8path(folder) / linkbridge::programName(platform);
    std::error_code ec;
    const bool present = fs::is_regular_file(program, ec);
    std::printf("real download: %s %s, %llu bytes\n", program.string().c_str(), present ? "present" : "missing", present ? static_cast<unsigned long long>(fs::file_size(program, ec)) : 0ull);
    return state.stage == linkbridge::SetupStage::Done && present ? 0 : 1;
}

}

int main(int argc, char** argv) {
    if ((argc == 3 || argc == 4) && std::strcmp(argv[1], "--real") == 0) {
        return realDownload(argv[2], argc == 4 ? argv[3] : nullptr);
    }
    testEd25519();
    testReleaseIndex();
    testAccessToken();
    testPackageTable();
    testTrustedUrl();
    testArchiveMap();
    testArguments();
    testGplText();
    testInstall();
    testRejects();
    testLocateRejectsBrokenFolders();
    testRunner();
    return testing::finish();
}
