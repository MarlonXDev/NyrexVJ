#include "core/hid_device.hpp"

namespace nvj {

std::vector<HidInfo> hidEnumerate(std::uint16_t) {
    return {};
}

std::unique_ptr<HidTransport> hidOpen(const std::string&, std::string& error) {
    error = "HID devices are not supported on this system";
    return nullptr;
}

}
