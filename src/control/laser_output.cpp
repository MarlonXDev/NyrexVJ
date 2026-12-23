#include "control/laser_output.hpp"

#include "core/guarded.hpp"
#include "control/tcp_socket.hpp"
#include "control/udp_socket.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace nvj {

namespace {

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void pause(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

std::string ipText(std::uint32_t address) {
    return std::to_string((address >> 24) & 255) + "." + std::to_string((address >> 16) & 255) + "." + std::to_string((address >> 8) & 255) + "." + std::to_string(address & 255);
}

struct UsbDescriptor {
    std::uint8_t length;
    std::uint8_t type;
    std::uint16_t usb;
    std::uint8_t deviceClass;
    std::uint8_t deviceSubClass;
    std::uint8_t deviceProtocol;
    std::uint8_t maxPacket;
    std::uint16_t vendor;
    std::uint16_t product;
    std::uint16_t device;
    std::uint8_t manufacturer;
    std::uint8_t productText;
    std::uint8_t serial;
    std::uint8_t configurations;
};

struct Usb {
    using InitFn = int (*)(void**);
    using ExitFn = void (*)(void*);
    using ListFn = long (*)(void*, void***);
    using FreeListFn = void (*)(void**, int);
    using DescriptorFn = int (*)(void*, UsbDescriptor*);
    using OpenFn = int (*)(void*, void**);
    using CloseFn = void (*)(void*);
    using InterfaceFn = int (*)(void*, int);
    using AltFn = int (*)(void*, int, int);
    using TransferFn = int (*)(void*, unsigned char, unsigned char*, int, int*, unsigned int);
    using NumberFn = std::uint8_t (*)(void*);

    InitFn init = nullptr;
    ExitFn exit = nullptr;
    ListFn list = nullptr;
    FreeListFn freeList = nullptr;
    DescriptorFn descriptor = nullptr;
    OpenFn open = nullptr;
    CloseFn close = nullptr;
    InterfaceFn claim = nullptr;
    InterfaceFn release = nullptr;
    AltFn alt = nullptr;
    TransferFn interrupt = nullptr;
    TransferFn bulk = nullptr;
    NumberFn bus = nullptr;
    NumberFn address = nullptr;
    void* context = nullptr;
    bool ready = false;
    std::string error;
};

std::mutex usbMutex;

Usb& usb() {
    static Usb api;
    static bool tried = false;
    if (tried) {
        return api;
    }
    tried = true;
    std::vector<std::string> names;
    if (const char* env = std::getenv("NYREXVJ_LIBUSB_LIB")) {
        if (*env) {
            names.push_back(env);
        }
    }
#ifdef _WIN32
    names.push_back("libusb-1.0.dll");
#elif defined(__APPLE__)
    names.push_back("libusb-1.0.0.dylib");
    names.push_back("/opt/homebrew/lib/libusb-1.0.0.dylib");
    names.push_back("/usr/local/lib/libusb-1.0.0.dylib");
#else
    names.push_back("libusb-1.0.so.0");
    names.push_back("libusb-1.0.so");
#endif
    for (const std::string& name : names) {
#ifdef _WIN32
        HMODULE handle = LoadLibraryA(name.c_str());
        const auto find = [&](const char* symbol) { return reinterpret_cast<void*>(GetProcAddress(handle, symbol)); };
#else
        void* handle = dlopen(name.c_str(), RTLD_NOW | RTLD_LOCAL);
        const auto find = [&](const char* symbol) { return dlsym(handle, symbol); };
#endif
        if (!handle) {
            continue;
        }
        api.init = reinterpret_cast<Usb::InitFn>(find("libusb_init"));
        api.exit = reinterpret_cast<Usb::ExitFn>(find("libusb_exit"));
        api.list = reinterpret_cast<Usb::ListFn>(find("libusb_get_device_list"));
        api.freeList = reinterpret_cast<Usb::FreeListFn>(find("libusb_free_device_list"));
        api.descriptor = reinterpret_cast<Usb::DescriptorFn>(find("libusb_get_device_descriptor"));
        api.open = reinterpret_cast<Usb::OpenFn>(find("libusb_open"));
        api.close = reinterpret_cast<Usb::CloseFn>(find("libusb_close"));
        api.claim = reinterpret_cast<Usb::InterfaceFn>(find("libusb_claim_interface"));
        api.release = reinterpret_cast<Usb::InterfaceFn>(find("libusb_release_interface"));
        api.alt = reinterpret_cast<Usb::AltFn>(find("libusb_set_interface_alt_setting"));
        api.interrupt = reinterpret_cast<Usb::TransferFn>(find("libusb_interrupt_transfer"));
        api.bulk = reinterpret_cast<Usb::TransferFn>(find("libusb_bulk_transfer"));
        api.bus = reinterpret_cast<Usb::NumberFn>(find("libusb_get_bus_number"));
        api.address = reinterpret_cast<Usb::NumberFn>(find("libusb_get_device_address"));
        if (api.init && api.list && api.freeList && api.descriptor && api.open && api.close && api.claim && api.release && api.alt && api.interrupt && api.bulk && api.bus && api.address) {
            if (api.init(&api.context) == 0) {
                api.ready = true;
                logLine("Laser: libusb loaded from " + name);
                return api;
            }
            api.error = "libusb could not start";
            return api;
        }
        api.error = name + ": the libusb functions are missing";
    }
    if (api.error.empty()) {
        api.error = "libusb not found. Helios laser DACs need libusb-1.0";
    }
    return api;
}

constexpr std::uint16_t kHeliosVendor = 0x1209;
constexpr std::uint16_t kHeliosProduct = 0xE500;
constexpr unsigned char kHeliosBulkOut = 0x02;
constexpr unsigned char kHeliosIntOut = 0x06;
constexpr unsigned char kHeliosIntIn = 0x83;
constexpr std::uint8_t kHeliosSingleMode = 1 << 1;
constexpr double kHeliosScanSeconds = 3.0;

}

const char* laserDacKindName(LaserDacKind kind) {
    switch (kind) {
    case LaserDacKind::EtherDream:
        return "etherdream";
    case LaserDacKind::Helios:
        return "helios";
    default:
        return "none";
    }
}

LaserDacKind laserDacKindFromName(const std::string& name) {
    if (name == "etherdream") {
        return LaserDacKind::EtherDream;
    }
    if (name == "helios") {
        return LaserDacKind::Helios;
    }
    return LaserDacKind::None;
}

bool LaserPointStream::expired() const {
    const double submitted = submitted_.load();
    return submitted < 0.0 || nowSeconds() - submitted > kLaserTimeLimit;
}

bool LaserPointStream::lit() const {
    return !dark_.load() && !expired();
}

void LaserPointStream::submit(const laser::Frame& frame) {
    submitted_.store(nowSeconds());
    std::lock_guard<std::mutex> lock(mutex_);
    pending_ = frame;
    hasPending_ = !frame.points.empty();
}

void LaserPointStream::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_ = laser::Frame{};
    hasPending_ = false;
    current_ = laser::Frame{};
    index_ = 0;
    submitted_.store(-1.0);
}

size_t LaserPointStream::take(laser::Point* out, size_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!lit()) {
        return 0;
    }
    size_t written = 0;
    while (written < count) {
        if (index_ >= current_.points.size()) {
            if (hasPending_) {
                current_ = std::move(pending_);
                pending_ = laser::Frame{};
                hasPending_ = false;
            }
            index_ = 0;
            ++started_;
            if (current_.points.empty()) {
                break;
            }
        }
        const size_t n = std::min(count - written, current_.points.size() - index_);
        std::copy(current_.points.begin() + static_cast<std::ptrdiff_t>(index_), current_.points.begin() + static_cast<std::ptrdiff_t>(index_ + n), out + written);
        index_ += n;
        written += n;
    }
    return written;
}

bool LaserPointStream::takeFrame(laser::Frame& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!lit()) {
        return false;
    }
    if (hasPending_) {
        current_ = std::move(pending_);
        pending_ = laser::Frame{};
        hasPending_ = false;
    }
    if (current_.points.empty()) {
        return false;
    }
    out = current_;
    ++started_;
    return true;
}

EtherDreamFinder::~EtherDreamFinder() {
    stop();
}

bool EtherDreamFinder::start(int port, std::string& error) {
    if (thread_.joinable()) {
        return true;
    }
    auto socket = std::make_shared<UdpSocket>();
    if (!socket->openShared(port, error)) {
        return false;
    }
    stop_ = false;
    thread_ = std::thread(guarded("Laser output", [this, socket]() {
        unsigned char buffer[256];
        while (!stop_.load()) {
            std::uint32_t address = 0;
            std::uint16_t from = 0;
            const int got = socket->receiveFrom(buffer, sizeof(buffer), address, from);
            if (got <= 0) {
                pause(20);
                continue;
            }
            laser::DacBroadcast broadcast;
            if (laser::parseDacBroadcast(buffer, static_cast<size_t>(got), broadcast)) {
                note(address, broadcast);
            }
        }
    }));
    return true;
}

void EtherDreamFinder::stop() {
    stop_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
}

void EtherDreamFinder::note(std::uint32_t address, const laser::DacBroadcast& broadcast) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string ip = ipText(address);
    for (Entry& entry : entries_) {
        if (entry.info.id == ip) {
            entry.seen = nowSeconds();
            entry.info.bufferCapacity = broadcast.bufferCapacity;
            entry.info.maxPointRate = broadcast.maxPointRate;
            return;
        }
    }
    Entry entry;
    entry.info.kind = LaserDacKind::EtherDream;
    entry.info.id = ip;
    entry.info.name = "Ether Dream " + laser::macText(broadcast.mac) + " (" + ip + ")";
    entry.info.bufferCapacity = broadcast.bufferCapacity;
    entry.info.maxPointRate = broadcast.maxPointRate;
    entry.seen = nowSeconds();
    entries_.push_back(entry);
}

std::vector<LaserDacInfo> EtherDreamFinder::found() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<LaserDacInfo> list;
    const double now = nowSeconds();
    for (const Entry& entry : entries_) {
        if (now - entry.seen < 10.0) {
            list.push_back(entry.info);
        }
    }
    return list;
}

std::string libusbLoadError() {
    std::lock_guard<std::mutex> lock(usbMutex);
    Usb& api = usb();
    return api.ready ? std::string() : api.error;
}

std::vector<LaserDacInfo> listHeliosDacs(std::string& error) {
    std::lock_guard<std::mutex> lock(usbMutex);
    std::vector<LaserDacInfo> found;
    Usb& api = usb();
    if (!api.ready) {
        error = api.error;
        return found;
    }
    void** devices = nullptr;
    const long count = api.list(api.context, &devices);
    for (long i = 0; i < count; ++i) {
        UsbDescriptor descriptor{};
        if (api.descriptor(devices[i], &descriptor) != 0 || descriptor.vendor != kHeliosVendor || descriptor.product != kHeliosProduct) {
            continue;
        }
        LaserDacInfo info;
        info.kind = LaserDacKind::Helios;
        info.id = std::to_string(api.bus(devices[i])) + "-" + std::to_string(api.address(devices[i]));
        info.name = "Helios (USB " + info.id + ")";
        info.bufferCapacity = 0xFFF;
        info.maxPointRate = 0xFFFF;
        found.push_back(info);
    }
    if (devices != nullptr) {
        api.freeList(devices, 1);
    }
    return found;
}

HeliosFinder::~HeliosFinder() {
    stop();
}

void HeliosFinder::look(bool wanted) {
    wanted_ = wanted;
    if (!wanted || thread_.joinable()) {
        return;
    }
    stop_ = false;
    thread_ = std::thread(guarded("Laser output", [this]() {
        double next = 0.0;
        while (!stop_.load()) {
            if (wanted_.load() && nowSeconds() >= next) {
                std::string error;
                std::vector<LaserDacInfo> list = listHeliosDacs(error);
                std::lock_guard<std::mutex> lock(mutex_);
                list_ = std::move(list);
                error_ = std::move(error);
                next = nowSeconds() + kHeliosScanSeconds;
            }
            pause(50);
        }
    }));
}

void HeliosFinder::stop() {
    stop_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
}

std::vector<LaserDacInfo> HeliosFinder::found(std::string& error) const {
    std::lock_guard<std::mutex> lock(mutex_);
    error = error_;
    return list_;
}

LaserOutput::LaserOutput() = default;

LaserOutput::~LaserOutput() {
    stop();
}

void LaserOutput::stop() {
    stop_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
    stop_ = false;
    kind_ = LaserDacKind::None;
    id_.clear();
    armed_.store(false);
    stoppedBy_.store(LaserStop::None);
    setStatus(LaserOutputStatus{});
}

void LaserOutput::setArmed(bool armed) {
    if (armed == wanted_) {
        return;
    }
    wanted_ = armed;
    if (armed) {
        stoppedBy_.store(LaserStop::None);
    }
    armed_.store(armed);
}

void LaserOutput::disarm(LaserStop reason) {
    if (!armed_.load()) {
        return;
    }
    stoppedBy_.store(reason);
    armed_.store(false);
    logLine(reason == LaserStop::EmergencyStop ? "Laser: disarmed after an emergency stop" : "Laser: disarmed, the connection was lost");
}

void LaserOutput::configure(LaserDacKind kind, const std::string& id, int port) {
    if (kind == kind_ && id == id_ && port == port_ && (thread_.joinable() || kind == LaserDacKind::None)) {
        return;
    }
    stop();
    kind_ = kind;
    id_ = id;
    port_ = port;
    stream_.clear();
    if (kind == LaserDacKind::EtherDream && !id.empty()) {
        thread_ = std::thread(guarded("Laser output", [this, id, port]() { runEtherDream(id, port); }));
    } else if (kind == LaserDacKind::Helios && !id.empty()) {
        thread_ = std::thread(guarded("Laser output", [this, id]() { runHelios(id); }));
    }
}

void LaserOutput::rest(int ms) {
    for (int waited = 0; waited < ms && !stop_.load(); waited += 50) {
        pause(50);
    }
}

void LaserOutput::setStatus(const LaserOutputStatus& status) {
    std::lock_guard<std::mutex> lock(statusMutex_);
    status_ = status;
}

LaserOutputStatus LaserOutput::status() const {
    std::lock_guard<std::mutex> lock(statusMutex_);
    return status_;
}

void LaserOutput::runEtherDream(std::string host, int port) {
    LaserOutputStatus status;
    std::vector<laser::Point> scratch;
    const auto offline = [&](const std::string& problem, int pauseMs) {
        disarm(LaserStop::ConnectionLost);
        status = LaserOutputStatus{};
        status.error = "Ether Dream " + host + ": " + problem;
        setStatus(status);
        rest(pauseMs);
    };
    while (!stop_.load()) {
        std::string error;
        std::unique_ptr<TcpConnection> connection = tcpConnect(host, port, 2000, error, [this]() { return stop_.load(); });
        if (!connection) {
            offline(error.empty() ? std::string("Could not connect to the host") : error, 2000);
            continue;
        }
        std::vector<std::uint8_t> incoming;
        laser::DacResponse last;
        const auto readResponse = [&](int timeoutMs) -> bool {
            const double until = nowSeconds() + timeoutMs / 1000.0;
            while (incoming.size() < laser::kEtherDreamResponseBytes) {
                if (stop_.load() || nowSeconds() > until) {
                    return false;
                }
                std::uint8_t buffer[256];
                const int got = connection->receive(buffer, sizeof(buffer));
                if (got < 0) {
                    return false;
                }
                if (got == 0) {
                    std::vector<TcpPollEntry> entries(1);
                    entries[0].connection = connection.get();
                    tcpPoll(entries, 5);
                    continue;
                }
                incoming.insert(incoming.end(), buffer, buffer + got);
            }
            const bool ok = laser::parseDacResponse(incoming.data(), incoming.size(), last);
            incoming.erase(incoming.begin(), incoming.begin() + static_cast<std::ptrdiff_t>(laser::kEtherDreamResponseBytes));
            return ok;
        };
        const auto sendAll = [&](const std::vector<std::uint8_t>& bytes) -> bool {
            size_t sent = 0;
            const double until = nowSeconds() + 2.0;
            while (sent < bytes.size()) {
                const int n = connection->send(bytes.data() + sent, static_cast<int>(bytes.size() - sent));
                if (n < 0 || nowSeconds() > until || stop_.load()) {
                    return false;
                }
                if (n == 0) {
                    pause(1);
                }
                sent += static_cast<size_t>(n);
            }
            return true;
        };
        const auto command = [&](const std::vector<std::uint8_t>& bytes) -> bool { return sendAll(bytes) && readResponse(2000); };
        if (!readResponse(2000)) {
            offline("the device does not answer", 500);
            continue;
        }
        disarm(LaserStop::ConnectionLost);
        status = LaserOutputStatus{};
        status.connected = true;
        status.bufferCapacity = 1799;
        int sentRate = 0;
        bool healthy = true;
        bool stopKnown = false;
        double lastPing = nowSeconds();
        while (!stop_.load() && healthy) {
            status.bufferFullness = last.status.bufferFullness;
            status.lightEngine = last.status.lightEngine;
            status.playback = last.status.playback;
            status.playing = last.status.playback == 2;
            status.error = last.response == 'a' ? std::string() : std::string("The DAC refused a command (") + last.response + ")";
            setStatus(status);
            const bool emergency = last.status.lightEngine == kEtherDreamEmergencyStop;
            if (!armed_.load()) {
                stopKnown = emergency;
                if (last.status.playback != 0) {
                    healthy = command({'s'});
                } else if (nowSeconds() - lastPing > 0.5) {
                    healthy = command({'?'});
                    lastPing = nowSeconds();
                } else {
                    pause(20);
                }
                sentRate = 0;
                continue;
            }
            if (emergency && !stopKnown) {
                disarm(LaserStop::EmergencyStop);
                continue;
            }
            stopKnown = false;
            if (emergency) {
                healthy = command({'c'});
                continue;
            }
            if (last.status.playback == 0) {
                healthy = command({'p'});
                continue;
            }
            const int pps = std::clamp(pps_.load(), laser::kMinPps, laser::kMaxPps);
            const int room = status.bufferCapacity - last.status.bufferFullness - 100;
            if (room < 80) {
                const double wait = std::max(1.0, 1000.0 * 80.0 / static_cast<double>(pps));
                pause(static_cast<int>(std::min(wait, 20.0)));
                healthy = command({'?'});
                continue;
            }
            const size_t want = static_cast<size_t>(std::min(room, 500));
            scratch.resize(want);
            const size_t got = stream_.take(scratch.data(), want);
            if (got == 0) {
                scratch.assign(want, laser::Point{});
            }
            const bool rateChange = last.status.playback == 2 && sentRate != 0 && pps != sentRate;
            if (rateChange) {
                healthy = command(laser::etherDreamRate(static_cast<std::uint32_t>(pps)));
                if (!healthy) {
                    break;
                }
                sentRate = pps;
            }
            healthy = command(laser::etherDreamData(scratch.data(), got == 0 ? want : got, rateChange));
            status.points += got == 0 ? want : got;
            status.frames = stream_.framesStarted();
            if (healthy && last.status.playback == 1 && last.status.bufferFullness > 300) {
                healthy = command(laser::etherDreamBegin(static_cast<std::uint32_t>(pps)));
                sentRate = pps;
            }
        }
        if (healthy && !stop_.load()) {
            continue;
        }
        if (connection && connection->isOpen()) {
            sendAll({'s'});
            connection->close();
        }
        if (!stop_.load()) {
            offline("Connection lost, trying again", 500);
        }
    }
}

void LaserOutput::runHelios(std::string id) {
    LaserOutputStatus status;
    const auto offline = [&](const std::string& problem, int pauseMs) {
        disarm(LaserStop::ConnectionLost);
        status = LaserOutputStatus{};
        status.error = problem;
        setStatus(status);
        rest(pauseMs);
    };
    while (!stop_.load()) {
        void* handle = nullptr;
        std::string error;
        {
            std::lock_guard<std::mutex> lock(usbMutex);
            Usb& api = usb();
            if (!api.ready) {
                error = api.error;
            } else {
                void** devices = nullptr;
                const long count = api.list(api.context, &devices);
                for (long i = 0; i < count && handle == nullptr; ++i) {
                    UsbDescriptor descriptor{};
                    if (api.descriptor(devices[i], &descriptor) != 0 || descriptor.vendor != kHeliosVendor || descriptor.product != kHeliosProduct) {
                        continue;
                    }
                    const std::string key = std::to_string(api.bus(devices[i])) + "-" + std::to_string(api.address(devices[i]));
                    if (key != id) {
                        continue;
                    }
                    if (api.open(devices[i], &handle) != 0) {
                        error = "The Helios could not be opened. On Windows it needs the WinUSB driver";
                        handle = nullptr;
                        continue;
                    }
                    if (api.claim(handle, 0) != 0 || api.alt(handle, 0, 1) != 0) {
                        error = "The Helios is used by another program";
                        api.close(handle);
                        handle = nullptr;
                    }
                }
                if (devices != nullptr) {
                    api.freeList(devices, 1);
                }
                if (handle == nullptr && error.empty()) {
                    error = "Helios " + id + ": " + "not connected";
                }
            }
        }
        if (handle == nullptr) {
            offline(error, 2000);
            continue;
        }
        disarm(LaserStop::ConnectionLost);
        Usb& api = usb();
        const auto control = [&](std::vector<std::uint8_t> bytes) {
            int done = 0;
            return api.interrupt(handle, kHeliosIntOut, bytes.data(), static_cast<int>(bytes.size()), &done, 16) == 0;
        };
        const auto ready = [&]() -> int {
            if (!control({0x03, 0})) {
                return -1;
            }
            unsigned char answer[32] = {};
            int done = 0;
            if (api.interrupt(handle, kHeliosIntIn, answer, 32, &done, 16) != 0) {
                return -1;
            }
            return answer[0] == 0x83 ? (answer[1] != 0 ? 1 : 0) : -1;
        };
        status = LaserOutputStatus{};
        status.connected = true;
        status.bufferCapacity = 0xFFF;
        status.detail = "Helios " + id;
        setStatus(status);
        bool shutter = false;
        int errors = 0;
        while (!stop_.load() && errors < 30) {
            if (!armed_.load()) {
                if (shutter) {
                    control({0x01, 0});
                    control({0x02, 0});
                    shutter = false;
                }
                status.playing = false;
                setStatus(status);
                pause(20);
                continue;
            }
            const int state = ready();
            if (state < 0) {
                ++errors;
                pause(5);
                continue;
            }
            if (state == 0) {
                pause(1);
                continue;
            }
            laser::Frame frame;
            if (!stream_.takeFrame(frame)) {
                frame = laser::blankFrame(50);
            }
            if (!shutter) {
                control({0x02, 1});
                shutter = true;
            }
            std::vector<std::uint8_t> bytes = laser::heliosFrame(frame, std::clamp(pps_.load(), laser::kMinPps, 0xFFFF), kHeliosSingleMode);
            int done = 0;
            if (api.bulk(handle, kHeliosBulkOut, bytes.data(), static_cast<int>(bytes.size()), &done, 8 + static_cast<unsigned int>(bytes.size() >> 5)) != 0) {
                ++errors;
                continue;
            }
            errors = 0;
            status.playing = true;
            status.frames = stream_.framesStarted();
            status.points += frame.points.size();
            setStatus(status);
        }
        control({0x01, 0});
        control({0x02, 0});
        {
            std::lock_guard<std::mutex> lock(usbMutex);
            api.release(handle, 0);
            api.close(handle);
        }
        if (!stop_.load()) {
            offline("Helios " + id + ": " + "Connection lost, trying again", 500);
        }
    }
}

}
