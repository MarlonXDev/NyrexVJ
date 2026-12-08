#include "core/genlock_status.hpp"

#include "core/i18n.hpp"

namespace nvj {

namespace {

std::string withValue(const char* pattern, const std::string& value) {
    std::string text = pattern;
    const size_t at = text.find("%s");
    if (at != std::string::npos) {
        text.replace(at, 2, value);
    }
    return text;
}

}

GenlockReason genlockReason(const HardwareSyncStatus& status) {
    switch (status.state) {
    case HardwareSyncState::Unavailable:
        return GenlockReason::DetectionImpossible;
    case HardwareSyncState::Failed:
        return GenlockReason::ReadFailed;
    case HardwareSyncState::OfferedByDriver:
        return status.softwareRenderer ? GenlockReason::SoftwareRenderer : GenlockReason::ExtensionsNotUsed;
    case HardwareSyncState::NotOffered:
        return status.softwareRenderer ? GenlockReason::SoftwareRenderer : GenlockReason::NoExtensions;
    case HardwareSyncState::Unknown:
        break;
    }
    return GenlockReason::NotChecked;
}

const char* genlockReasonName(GenlockReason reason) {
    switch (reason) {
    case GenlockReason::DetectionImpossible:
        return "detection impossible";
    case GenlockReason::ReadFailed:
        return "read failed";
    case GenlockReason::SoftwareRenderer:
        return "software renderer";
    case GenlockReason::NoExtensions:
        return "no extensions";
    case GenlockReason::ExtensionsNotUsed:
        return "extensions not used";
    case GenlockReason::NotChecked:
        break;
    }
    return "not checked";
}

GenlockReport describeGenlock(const HardwareSyncStatus& status, bool softwareFrameLock) {
    GenlockReport report;
    report.reason = genlockReason(status);
    report.state = tr("Not active");
    switch (report.reason) {
    case GenlockReason::NotChecked:
        report.because = tr("The graphics driver was not asked, because no graphics context was available when the program started.");
        report.warning = true;
        break;
    case GenlockReason::DetectionImpossible:
        report.because = tr("It cannot be detected here: this window system (Wayland or EGL) does not list the swap group extensions, so the program cannot tell whether the graphics card offers them.");
        report.warning = true;
        break;
    case GenlockReason::ReadFailed:
        report.because = withValue(tr("Reading the graphics driver failed (%s), so the program cannot tell whether the graphics card offers hardware frame lock."), status.error.empty() ? std::string("unknown error") : status.error);
        report.warning = true;
        break;
    case GenlockReason::SoftwareRenderer:
        report.because = tr("This computer draws with a software renderer, so there is no sync hardware to use.");
        break;
    case GenlockReason::NoExtensions:
        report.because = tr("The graphics driver lists no swap group or genlock extension, so this graphics card offers no hardware frame lock.");
        break;
    case GenlockReason::ExtensionsNotUsed:
        report.because = tr("The driver lists swap group extensions. NyrexVJ joins a swap group only when it is turned on below, and changes no driver setting.");
        break;
    }
    report.extensions = joinExtensionNames(status.names);
    report.software = softwareFrameLock ? tr("Outputs are kept together by the software frame lock only. It is not a genlock.") : tr("The software frame lock is off: each output swaps as soon as it is drawn, and nothing keeps the outputs together.");
    return report;
}

}
