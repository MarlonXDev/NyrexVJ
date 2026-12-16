#include "core/hid_device.hpp"

#include <fcntl.h>
#include <linux/hidraw.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace nvj {

namespace {

class HidRaw final : public HidTransport {
public:
    explicit HidRaw(int fd) : fd_(fd) {}
    ~HidRaw() override {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }

    bool write(const std::vector<std::uint8_t>& report) override {
        size_t sent = 0;
        while (sent < report.size()) {
            const ssize_t n = ::write(fd_, report.data() + sent, report.size() - sent);
            if (n < 0) {
                if (errno == EAGAIN || errno == EINTR) {
                    pollfd entry{fd_, POLLOUT, 0};
                    ::poll(&entry, 1, 50);
                    continue;
                }
                return false;
            }
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    bool sendFeature(const std::vector<std::uint8_t>& report) override {
        return ::ioctl(fd_, HIDIOCSFEATURE(report.size()), report.data()) >= 0;
    }

    int read(std::uint8_t* buffer, int capacity, int timeoutMs) override {
        pollfd entry{fd_, POLLIN, 0};
        const int ready = ::poll(&entry, 1, timeoutMs);
        if (ready < 0) {
            return errno == EINTR ? 0 : -1;
        }
        if (ready == 0) {
            return 0;
        }
        if ((entry.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
            return -1;
        }
        const ssize_t n = ::read(fd_, buffer, static_cast<size_t>(capacity));
        if (n < 0) {
            return errno == EAGAIN || errno == EINTR ? 0 : -1;
        }
        return static_cast<int>(n);
    }

private:
    int fd_ = -1;
};

std::string readLine(const std::filesystem::path& file, const std::string& key) {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind(key + "=", 0) == 0) {
            return line.substr(key.size() + 1);
        }
    }
    return std::string();
}

}

std::vector<HidInfo> hidEnumerate(std::uint16_t vendor) {
    std::vector<HidInfo> list;
    std::error_code ec;
    const std::filesystem::path root("/sys/class/hidraw");
    if (!std::filesystem::exists(root, ec)) {
        return list;
    }
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        const std::filesystem::path uevent = entry.path() / "device" / "uevent";
        const std::string id = readLine(uevent, "HID_ID");
        unsigned bus = 0;
        unsigned vid = 0;
        unsigned pid = 0;
        if (id.empty() || std::sscanf(id.c_str(), "%x:%x:%x", &bus, &vid, &pid) != 3 || vid != vendor) {
            continue;
        }
        HidInfo info;
        info.path = "/dev/" + entry.path().filename().string();
        info.vendor = static_cast<std::uint16_t>(vid);
        info.product = static_cast<std::uint16_t>(pid);
        info.name = readLine(uevent, "HID_NAME");
        info.serial = readLine(uevent, "HID_UNIQ");
        list.push_back(info);
    }
    return list;
}

std::unique_ptr<HidTransport> hidOpen(const std::string& path, std::string& error) {
    if (path.rfind("/dev/hidraw", 0) != 0) {
        error = "Not a HID device";
        return nullptr;
    }
    const int fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        error = errno == EACCES ? "No permission to open the Stream Deck. Add a udev rule for vendor 0fd9" : std::string("The device could not be opened: ") + std::strerror(errno);
        return nullptr;
    }
    return std::make_unique<HidRaw>(fd);
}

}
