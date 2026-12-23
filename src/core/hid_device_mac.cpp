#include "core/hid_device.hpp"

#include "core/guarded.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDDevice.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <IOKit/hid/IOHIDManager.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

int numberProperty(IOHIDDeviceRef device, CFStringRef key) {
    CFTypeRef value = IOHIDDeviceGetProperty(device, key);
    int out = 0;
    if (value != nullptr && CFGetTypeID(value) == CFNumberGetTypeID()) {
        CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &out);
    }
    return out;
}

std::string stringProperty(IOHIDDeviceRef device, CFStringRef key) {
    CFTypeRef value = IOHIDDeviceGetProperty(device, key);
    if (value == nullptr || CFGetTypeID(value) != CFStringGetTypeID()) {
        return std::string();
    }
    char buffer[256] = {};
    if (!CFStringGetCString(static_cast<CFStringRef>(value), buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
        return std::string();
    }
    return std::string(buffer);
}

std::string pathFor(IOHIDDeviceRef device) {
    io_service_t service = IOHIDDeviceGetService(device);
    uint64_t id = 0;
    if (service == MACH_PORT_NULL || IORegistryEntryGetRegistryEntryID(service, &id) != KERN_SUCCESS) {
        return std::string();
    }
    return "mac:" + std::to_string(id);
}

template <typename Visit>
void eachDevice(std::uint16_t vendor, Visit visit) {
    IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    if (manager == nullptr) {
        return;
    }
    CFMutableDictionaryRef matching = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int vendorValue = vendor;
    CFNumberRef vendorNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &vendorValue);
    CFDictionarySetValue(matching, CFSTR(kIOHIDVendorIDKey), vendorNumber);
    CFRelease(vendorNumber);
    IOHIDManagerSetDeviceMatching(manager, matching);
    CFRelease(matching);
    CFSetRef set = IOHIDManagerCopyDevices(manager);
    if (set != nullptr) {
        const CFIndex count = CFSetGetCount(set);
        std::vector<const void*> values(static_cast<size_t>(count), nullptr);
        CFSetGetValues(set, values.data());
        for (const void* value : values) {
            if (visit(reinterpret_cast<IOHIDDeviceRef>(const_cast<void*>(value)))) {
                break;
            }
        }
        CFRelease(set);
    }
    CFRelease(manager);
}

class MacHid final : public HidTransport {
public:
    MacHid(IOHIDDeviceRef device, int inputLength) : device_(device) {
        CFRetain(device_);
        report_.assign(static_cast<size_t>(inputLength > 0 ? inputLength : 64), 0);
        thread_ = std::thread(guarded("HID device", [this]() { run(); }));
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait_for(lock, std::chrono::seconds(2), [this]() { return loop_ != nullptr || failed_; });
    }

    ~MacHid() override {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            if (loop_ != nullptr) {
                CFRunLoopStop(loop_);
            }
        }
        if (thread_.joinable()) {
            thread_.join();
        }
        IOHIDDeviceClose(device_, kIOHIDOptionsTypeNone);
        CFRelease(device_);
    }

    bool opened() const { return !failed_; }

    bool write(const std::vector<std::uint8_t>& report) override {
        if (report.empty()) {
            return false;
        }
        return IOHIDDeviceSetReport(device_, kIOHIDReportTypeOutput, report[0], report.data(), static_cast<CFIndex>(report.size())) == kIOReturnSuccess;
    }

    bool sendFeature(const std::vector<std::uint8_t>& report) override {
        if (report.empty()) {
            return false;
        }
        return IOHIDDeviceSetReport(device_, kIOHIDReportTypeFeature, report[0], report.data(), static_cast<CFIndex>(report.size())) == kIOReturnSuccess;
    }

    int read(std::uint8_t* buffer, int capacity, int timeoutMs) override {
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this]() { return !queue_.empty() || failed_; });
        if (failed_) {
            return -1;
        }
        if (queue_.empty()) {
            return 0;
        }
        std::vector<std::uint8_t> report = std::move(queue_.front());
        queue_.pop_front();
        const int n = std::min(static_cast<int>(report.size()), capacity);
        std::copy(report.begin(), report.begin() + n, buffer);
        return n;
    }

private:
    static void onReport(void* context, IOReturn result, void*, IOHIDReportType, uint32_t reportId, uint8_t* data, CFIndex length) {
        auto* self = static_cast<MacHid*>(context);
        if (result != kIOReturnSuccess || length <= 0) {
            return;
        }
        std::vector<std::uint8_t> report;
        report.reserve(static_cast<size_t>(length) + 1);
        if (length > 0 && data[0] != reportId && reportId != 0) {
            report.push_back(static_cast<std::uint8_t>(reportId));
        }
        report.insert(report.end(), data, data + length);
        std::lock_guard<std::mutex> lock(self->mutex_);
        if (self->queue_.size() > 64) {
            self->queue_.pop_front();
        }
        self->queue_.push_back(std::move(report));
        self->ready_.notify_all();
    }

    static void onRemoved(void* context, IOReturn, void*) {
        auto* self = static_cast<MacHid*>(context);
        std::lock_guard<std::mutex> lock(self->mutex_);
        self->failed_ = true;
        self->ready_.notify_all();
    }

    void run() {
        if (IOHIDDeviceOpen(device_, kIOHIDOptionsTypeNone) != kIOReturnSuccess) {
            std::lock_guard<std::mutex> lock(mutex_);
            failed_ = true;
            ready_.notify_all();
            return;
        }
        IOHIDDeviceRegisterInputReportCallback(device_, report_.data(), static_cast<CFIndex>(report_.size()), &MacHid::onReport, this);
        IOHIDDeviceRegisterRemovalCallback(device_, &MacHid::onRemoved, this);
        IOHIDDeviceScheduleWithRunLoop(device_, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            loop_ = CFRunLoopGetCurrent();
            ready_.notify_all();
            if (stop_) {
                return;
            }
        }
        while (true) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.25, false);
            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_) {
                break;
            }
        }
        IOHIDDeviceUnscheduleFromRunLoop(device_, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        IOHIDDeviceRegisterInputReportCallback(device_, report_.data(), static_cast<CFIndex>(report_.size()), nullptr, nullptr);
    }

    IOHIDDeviceRef device_ = nullptr;
    std::vector<std::uint8_t> report_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<std::vector<std::uint8_t>> queue_;
    CFRunLoopRef loop_ = nullptr;
    bool stop_ = false;
    bool failed_ = false;
};

}

std::vector<HidInfo> hidEnumerate(std::uint16_t vendor) {
    std::vector<HidInfo> list;
    eachDevice(vendor, [&](IOHIDDeviceRef device) {
        HidInfo info;
        info.path = pathFor(device);
        info.vendor = static_cast<std::uint16_t>(numberProperty(device, CFSTR(kIOHIDVendorIDKey)));
        info.product = static_cast<std::uint16_t>(numberProperty(device, CFSTR(kIOHIDProductIDKey)));
        info.name = stringProperty(device, CFSTR(kIOHIDProductKey));
        info.serial = stringProperty(device, CFSTR(kIOHIDSerialNumberKey));
        if (!info.path.empty()) {
            list.push_back(info);
        }
        return false;
    });
    return list;
}

std::unique_ptr<HidTransport> hidOpen(const std::string& path, std::string& error) {
    std::unique_ptr<HidTransport> result;
    eachDevice(0x0FD9, [&](IOHIDDeviceRef device) {
        if (pathFor(device) != path) {
            return false;
        }
        const int input = numberProperty(device, CFSTR(kIOHIDMaxInputReportSizeKey));
        auto hid = std::make_unique<MacHid>(device, input);
        if (!hid->opened()) {
            error = "The Stream Deck could not be opened. Close the Elgato Stream Deck software first";
        } else {
            result = std::move(hid);
        }
        return true;
    });
    if (!result && error.empty()) {
        error = "The Stream Deck is not connected";
    }
    return result;
}

}
