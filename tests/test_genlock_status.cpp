#include "check.hpp"
#include "core/genlock_status.hpp"
#include "core/hardware_sync.hpp"
#include "core/i18n.hpp"

#include <array>
#include <deque>
#include <string>
#include <vector>

namespace {

struct FakeDriver {
    bool context = true;
    bool readable = true;
    bool haveVendor = true;
    bool haveRenderer = true;
    std::string vendor;
    std::string renderer;
    std::vector<std::string> names;
    std::deque<std::string> errors;
    int vendorCalls = 0;
    int rendererCalls = 0;
    int listedCalls = 0;
    int readableCalls = 0;
    int errorCalls = 0;

    nvj::DriverQueries queries() {
        nvj::DriverQueries q;
        q.contextCurrent = [this] { return context; };
        q.namesReadable = [this] {
            ++readableCalls;
            return readable;
        };
        q.vendor = [this](std::string& out) {
            ++vendorCalls;
            out = vendor;
            return haveVendor;
        };
        q.renderer = [this](std::string& out) {
            ++rendererCalls;
            out = renderer;
            return haveRenderer;
        };
        q.listed = [this](const char* name) {
            ++listedCalls;
            for (const std::string& listed : names) {
                if (listed == name) {
                    return true;
                }
            }
            return false;
        };
        q.takeError = [this]() {
            ++errorCalls;
            if (errors.empty()) {
                return std::string();
            }
            std::string front = errors.front();
            errors.pop_front();
            return front;
        };
        return q;
    }

    nvj::HardwareSyncStatus status() {
        return nvj::assessHardwareSync(nvj::readProbe(queries()));
    }
};

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void testNoContext() {
    FakeDriver driver;
    driver.context = false;
    driver.names = {"WGL_NV_swap_group"};
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::Unknown);
    CHECK(status.names.empty());
    CHECK(driver.vendorCalls == 0 && driver.rendererCalls == 0 && driver.listedCalls == 0 && driver.readableCalls == 0);
    const nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::NotChecked);
    CHECK(report.state == "Not active");
    CHECK(contains(report.because, "no graphics context"));
    CHECK(report.warning);
    CHECK(std::string(nvj::genlockReasonName(report.reason)) == "not checked");
}

void testWindowSystemCannotListNames() {
    FakeDriver driver;
    driver.readable = false;
    driver.vendor = "NVIDIA Corporation";
    driver.renderer = "Quadro RTX 4000/PCIe/SSE2";
    driver.names = {"GLX_NV_swap_group", "GLX_SGIX_swap_barrier"};
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::Unavailable);
    CHECK(status.names.empty());
    CHECK(driver.listedCalls == 0);
    CHECK(std::string(nvj::hardwareSyncStateName(status.state)) == "detection not possible");
    const nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::DetectionImpossible);
    CHECK(report.state == "Not active");
    CHECK(contains(report.because, "cannot be detected here"));
    CHECK(contains(report.because, "Wayland or EGL"));
    CHECK(report.extensions.empty());
    CHECK(report.warning);
}

void testSoftwareRendererWins() {
    FakeDriver driver;
    driver.vendor = "Mesa";
    driver.renderer = "llvmpipe (LLVM 17.0.6, 256 bits)";
    driver.names = {"GLX_NV_swap_group"};
    nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::NotOffered);
    CHECK(status.softwareRenderer);
    nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::SoftwareRenderer);
    CHECK(contains(report.because, "software renderer"));
    CHECK(!report.warning);
    CHECK(report.extensions == "GLX_NV_swap_group");

    driver.readable = false;
    status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::NotOffered);
    CHECK(nvj::describeGenlock(status, true).reason == nvj::GenlockReason::SoftwareRenderer);
}

void testNoHardware() {
    FakeDriver driver;
    driver.vendor = "NVIDIA Corporation";
    driver.renderer = "NVIDIA GeForce RTX 3060/PCIe/SSE2";
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::NotOffered);
    CHECK(!status.softwareRenderer);
    CHECK(driver.listedCalls == 6);
    const nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::NoExtensions);
    CHECK(report.state == "Not active");
    CHECK(contains(report.because, "lists no swap group or genlock extension"));
    CHECK(report.extensions.empty());
    CHECK(!report.warning);
}

void testListedButNotUsed() {
    FakeDriver driver;
    driver.vendor = "NVIDIA Corporation";
    driver.renderer = "Quadro RTX 4000/PCIe/SSE2";
    driver.names = {"WGL_I3D_genlock", "WGL_NV_swap_group"};
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::OfferedByDriver);
    const nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::ExtensionsNotUsed);
    CHECK(report.state == "Not active");
    CHECK(contains(report.because, "only when it is turned on"));
    CHECK(contains(report.because, "changes no driver setting"));
    CHECK(report.extensions == "WGL_NV_swap_group, WGL_I3D_genlock");
    CHECK(!report.warning);
    CHECK(!contains(report.because, "locked"));
}

void testReadFailed() {
    FakeDriver driver;
    driver.vendor = "NVIDIA Corporation";
    driver.renderer = "Quadro RTX 4000/PCIe/SSE2";
    driver.names = {"WGL_NV_swap_group"};
    driver.errors = {"", "X11: Failed to query the extension list"};
    nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::Failed);
    CHECK(status.error == "X11: Failed to query the extension list");
    CHECK(status.names.empty());
    CHECK(std::string(nvj::hardwareSyncStateName(status.state)) == "detection failed");
    nvj::GenlockReport report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::ReadFailed);
    CHECK(report.state == "Not active");
    CHECK(contains(report.because, "Reading the graphics driver failed (X11: Failed to query the extension list)"));
    CHECK(!contains(report.because, "%s"));
    CHECK(report.warning);
    CHECK(report.extensions.empty());

    FakeDriver silent;
    silent.haveVendor = false;
    silent.haveRenderer = false;
    status = silent.status();
    CHECK(status.state == nvj::HardwareSyncState::Failed);
    CHECK(contains(status.error, "no vendor and no renderer"));
    report = nvj::describeGenlock(status, true);
    CHECK(report.reason == nvj::GenlockReason::ReadFailed);
    CHECK(contains(report.because, "no vendor and no renderer"));

    FakeDriver partial;
    partial.haveVendor = false;
    partial.renderer = "Intel(R) UHD Graphics 770";
    status = partial.status();
    CHECK(status.state == nvj::HardwareSyncState::NotOffered);
    CHECK(status.vendor == nvj::GraphicsVendor::Intel);

    nvj::HardwareSyncStatus bare;
    bare.state = nvj::HardwareSyncState::Failed;
    CHECK(contains(nvj::describeGenlock(bare, true).because, "(unknown error)"));
}

void testStaleErrorIsDropped() {
    FakeDriver driver;
    driver.vendor = "Intel";
    driver.renderer = "Intel(R) Iris(R) Xe Graphics";
    driver.errors = {"an older error from somewhere else", ""};
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::NotOffered);
    CHECK(status.error.empty());
    CHECK(driver.errorCalls == 2);
}

void testErrorBeatsEverything() {
    FakeDriver driver;
    driver.vendor = "Mesa";
    driver.renderer = "llvmpipe";
    driver.readable = false;
    driver.errors = {"", "something broke"};
    const nvj::HardwareSyncStatus status = driver.status();
    CHECK(status.state == nvj::HardwareSyncState::Failed);
    CHECK(nvj::describeGenlock(status, false).reason == nvj::GenlockReason::ReadFailed);
}

void testLongTextIsBounded() {
    FakeDriver driver;
    driver.vendor = std::string(5000, 'v');
    driver.renderer = std::string(5000, 'r');
    driver.errors = {"", std::string(5000, 'e')};
    const nvj::HardwareSyncProbe probe = nvj::readProbe(driver.queries());
    CHECK(probe.vendor.size() == nvj::kHardwareSyncMaxText);
    CHECK(probe.renderer.size() == nvj::kHardwareSyncMaxText);
    CHECK(probe.error.size() == nvj::kHardwareSyncMaxText);
    const nvj::HardwareSyncStatus status = nvj::assessHardwareSync(probe);
    CHECK(status.error.size() == nvj::kHardwareSyncMaxText);
    CHECK(nvj::describeGenlock(status, true).because.size() < 600);
}

void testMissingQueries() {
    nvj::DriverQueries none;
    const nvj::HardwareSyncProbe probe = nvj::readProbe(none);
    CHECK(!probe.contextKnown);
    nvj::DriverQueries onlyContext;
    onlyContext.contextCurrent = [] { return true; };
    const nvj::HardwareSyncStatus status = nvj::assessHardwareSync(nvj::readProbe(onlyContext));
    CHECK(status.state == nvj::HardwareSyncState::Failed);
}

void testSoftwareLockLine() {
    nvj::HardwareSyncStatus status;
    status.state = nvj::HardwareSyncState::NotOffered;
    const nvj::GenlockReport on = nvj::describeGenlock(status, true);
    const nvj::GenlockReport off = nvj::describeGenlock(status, false);
    CHECK(contains(on.software, "software frame lock only"));
    CHECK(contains(on.software, "not a genlock"));
    CHECK(contains(off.software, "software frame lock is off"));
    CHECK(on.software != off.software);
    CHECK(on.reason == off.reason && on.because == off.because);
}

void testNeverSuccess() {
    constexpr std::array<const char*, 6> flagNames = {"WGL_NV_swap_group", "GLX_NV_swap_group", "WGL_I3D_genlock", "WGL_I3D_swap_frame_lock", "GLX_SGIX_swap_group", "GLX_SGIX_swap_barrier"};
    const std::array<std::pair<const char*, const char*>, 5> graphics = {{{"NVIDIA Corporation", "Quadro RTX 4000/PCIe/SSE2"}, {"ATI Technologies Inc.", "AMD FirePro W9100"}, {"Intel", "Intel(R) UHD Graphics 770"}, {"Mesa", "llvmpipe (LLVM 17.0.6, 256 bits)"}, {"", ""}}};
    int combinations = 0;
    std::array<int, 6> seen{};
    for (int mask = 0; mask < 64; ++mask) {
        for (const auto& card : graphics) {
            for (int context = 0; context < 2; ++context) {
                for (int readable = 0; readable < 2; ++readable) {
                    for (int failing = 0; failing < 2; ++failing) {
                        for (int lock = 0; lock < 2; ++lock) {
                            FakeDriver driver;
                            driver.context = context != 0;
                            driver.readable = readable != 0;
                            driver.vendor = card.first;
                            driver.renderer = card.second;
                            for (size_t bit = 0; bit < flagNames.size(); ++bit) {
                                if ((mask >> bit) & 1) {
                                    driver.names.push_back(flagNames[bit]);
                                }
                            }
                            if (failing != 0) {
                                driver.errors = {"", "driver said no"};
                            }
                            const nvj::HardwareSyncStatus status = driver.status();
                            const nvj::GenlockReport report = nvj::describeGenlock(status, lock != 0);
                            CHECK(report.state == "Not active");
                            CHECK(!report.because.empty());
                            CHECK(!report.software.empty());
                            CHECK(!contains(report.because, "is active"));
                            CHECK(!contains(report.because, "is locked"));
                            CHECK(!contains(report.because, "genlocked"));
                            CHECK(!contains(report.state, "ctive") || contains(report.state, "Not active"));
                            ++seen[static_cast<size_t>(report.reason)];
                            ++combinations;
                        }
                    }
                }
            }
        }
    }
    CHECK(combinations == 64 * 5 * 16);
    for (const int count : seen) {
        CHECK(count > 0);
    }
}

void testReasonFollowsStatus() {
    nvj::HardwareSyncStatus status;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::NotChecked);
    status.state = nvj::HardwareSyncState::Unavailable;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::DetectionImpossible);
    status.state = nvj::HardwareSyncState::Failed;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::ReadFailed);
    status.state = nvj::HardwareSyncState::NotOffered;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::NoExtensions);
    status.softwareRenderer = true;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::SoftwareRenderer);
    status.softwareRenderer = false;
    status.state = nvj::HardwareSyncState::OfferedByDriver;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::ExtensionsNotUsed);
    status.softwareRenderer = true;
    CHECK(nvj::genlockReason(status) == nvj::GenlockReason::SoftwareRenderer);
}

void testEveryLanguage() {
    FakeDriver offered;
    offered.vendor = "NVIDIA Corporation";
    offered.renderer = "Quadro RTX 4000/PCIe/SSE2";
    offered.names = {"WGL_NV_swap_group"};
    FakeDriver none;
    none.vendor = "Intel";
    none.renderer = "Intel(R) UHD Graphics 770";
    FakeDriver software;
    software.vendor = "Mesa";
    software.renderer = "llvmpipe";
    FakeDriver wayland;
    wayland.vendor = "Intel";
    wayland.renderer = "Intel(R) UHD Graphics 770";
    wayland.readable = false;
    FakeDriver failed;
    failed.vendor = "Intel";
    failed.renderer = "Intel(R) UHD Graphics 770";
    failed.errors = {"", "driver said no"};
    FakeDriver bare;
    bare.context = false;

    std::vector<nvj::HardwareSyncStatus> statuses = {offered.status(), none.status(), software.status(), wayland.status(), failed.status(), bare.status()};

    nvj::setLanguage(nvj::Language::English);
    std::vector<std::string> english;
    for (const nvj::HardwareSyncStatus& status : statuses) {
        english.push_back(nvj::describeGenlock(status, true).because);
        english.push_back(nvj::describeGenlock(status, false).software);
    }
    for (int language = 1; language < nvj::kBuiltInLanguageCount; ++language) {
        nvj::setLanguage(static_cast<nvj::Language>(language));
        size_t at = 0;
        for (const nvj::HardwareSyncStatus& status : statuses) {
            const nvj::GenlockReport report = nvj::describeGenlock(status, true);
            const nvj::GenlockReport off = nvj::describeGenlock(status, false);
            CHECK(!report.because.empty() && report.because != english[at]);
            CHECK(!off.software.empty() && off.software != english[at + 1]);
            CHECK(report.state != "Not active");
            CHECK(!contains(report.because, "%s"));
            CHECK(report.software != off.software);
            if (report.reason == nvj::GenlockReason::ReadFailed) {
                CHECK(contains(report.because, "driver said no"));
            }
            at += 2;
        }
    }
    nvj::setLanguage(nvj::Language::English);
}

}

int main() {
    nvj::setLanguage(nvj::Language::English);
    testNoContext();
    testWindowSystemCannotListNames();
    testSoftwareRendererWins();
    testNoHardware();
    testListedButNotUsed();
    testReadFailed();
    testStaleErrorIsDropped();
    testErrorBeatsEverything();
    testLongTextIsBounded();
    testMissingQueries();
    testSoftwareLockLine();
    testNeverSuccess();
    testReasonFollowsStatus();
    testEveryLanguage();
    return testing::finish();
}
