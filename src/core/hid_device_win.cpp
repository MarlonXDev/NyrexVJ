#include "core/hid_device.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>

#include <algorithm>
#include <vector>

namespace nvj {

namespace {

std::string narrow(const wchar_t* text) {
    if (text == nullptr || *text == 0) {
        return std::string();
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) {
        return std::string();
    }
    std::string out(static_cast<size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
    return out;
}

class WinHid final : public HidTransport {
public:
    WinHid(HANDLE handle, USHORT output, USHORT input, USHORT feature) : handle_(handle), output_(output), input_(input), feature_(feature) {
        readEvent_ = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        writeEvent_ = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    }

    ~WinHid() override {
        if (pending_) {
            CancelIoEx(handle_, &readOverlapped_);
            DWORD done = 0;
            GetOverlappedResult(handle_, &readOverlapped_, &done, TRUE);
        }
        CloseHandle(handle_);
        CloseHandle(readEvent_);
        CloseHandle(writeEvent_);
    }

    bool write(const std::vector<std::uint8_t>& report) override {
        std::vector<std::uint8_t> buffer = report;
        if (output_ > 0) {
            buffer.resize(std::max<size_t>(buffer.size(), output_), 0);
        }
        OVERLAPPED overlapped{};
        overlapped.hEvent = writeEvent_;
        ResetEvent(writeEvent_);
        DWORD written = 0;
        if (!WriteFile(handle_, buffer.data(), static_cast<DWORD>(buffer.size()), &written, &overlapped)) {
            if (GetLastError() != ERROR_IO_PENDING) {
                return false;
            }
            if (WaitForSingleObject(writeEvent_, 1000) != WAIT_OBJECT_0) {
                CancelIoEx(handle_, &overlapped);
                GetOverlappedResult(handle_, &overlapped, &written, TRUE);
                return false;
            }
            if (!GetOverlappedResult(handle_, &overlapped, &written, FALSE)) {
                return false;
            }
        }
        return written > 0;
    }

    bool sendFeature(const std::vector<std::uint8_t>& report) override {
        std::vector<std::uint8_t> buffer = report;
        if (feature_ > 0) {
            buffer.resize(std::max<size_t>(buffer.size(), feature_), 0);
        }
        return HidD_SetFeature(handle_, buffer.data(), static_cast<ULONG>(buffer.size())) != FALSE;
    }

    int read(std::uint8_t* buffer, int capacity, int timeoutMs) override {
        const size_t length = input_ > 0 ? input_ : static_cast<size_t>(capacity);
        if (!pending_) {
            readBuffer_.assign(length, 0);
            readOverlapped_ = OVERLAPPED{};
            readOverlapped_.hEvent = readEvent_;
            ResetEvent(readEvent_);
            DWORD got = 0;
            if (ReadFile(handle_, readBuffer_.data(), static_cast<DWORD>(readBuffer_.size()), &got, &readOverlapped_)) {
                return copyOut(buffer, capacity, got);
            }
            if (GetLastError() != ERROR_IO_PENDING) {
                return -1;
            }
            pending_ = true;
        }
        if (WaitForSingleObject(readEvent_, static_cast<DWORD>(std::max(timeoutMs, 0))) != WAIT_OBJECT_0) {
            return 0;
        }
        pending_ = false;
        DWORD got = 0;
        if (!GetOverlappedResult(handle_, &readOverlapped_, &got, FALSE)) {
            return -1;
        }
        return copyOut(buffer, capacity, got);
    }

private:
    int copyOut(std::uint8_t* buffer, int capacity, DWORD got) {
        const int n = std::min(static_cast<int>(got), capacity);
        std::copy(readBuffer_.begin(), readBuffer_.begin() + n, buffer);
        return n;
    }

    HANDLE handle_ = INVALID_HANDLE_VALUE;
    USHORT output_ = 0;
    USHORT input_ = 0;
    USHORT feature_ = 0;
    HANDLE readEvent_ = nullptr;
    HANDLE writeEvent_ = nullptr;
    OVERLAPPED readOverlapped_{};
    std::vector<std::uint8_t> readBuffer_;
    bool pending_ = false;
};

}

std::vector<HidInfo> hidEnumerate(std::uint16_t vendor) {
    std::vector<HidInfo> list;
    GUID guid;
    HidD_GetHidGuid(&guid);
    HDEVINFO set = SetupDiGetClassDevsA(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) {
        return list;
    }
    for (DWORD index = 0;; ++index) {
        SP_DEVICE_INTERFACE_DATA data{};
        data.cbSize = sizeof(data);
        if (!SetupDiEnumDeviceInterfaces(set, nullptr, &guid, index, &data)) {
            break;
        }
        DWORD required = 0;
        SetupDiGetDeviceInterfaceDetailA(set, &data, nullptr, 0, &required, nullptr);
        if (required == 0) {
            continue;
        }
        std::vector<std::uint8_t> storage(required, 0);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A*>(storage.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!SetupDiGetDeviceInterfaceDetailA(set, &data, detail, required, nullptr, nullptr)) {
            continue;
        }
        HANDLE handle = CreateFileA(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            continue;
        }
        HIDD_ATTRIBUTES attributes{};
        attributes.Size = sizeof(attributes);
        if (HidD_GetAttributes(handle, &attributes) && attributes.VendorID == vendor) {
            HidInfo info;
            info.path = detail->DevicePath;
            info.vendor = attributes.VendorID;
            info.product = attributes.ProductID;
            wchar_t text[128] = {};
            if (HidD_GetProductString(handle, text, sizeof(text))) {
                info.name = narrow(text);
            }
            wchar_t serial[128] = {};
            if (HidD_GetSerialNumberString(handle, serial, sizeof(serial))) {
                info.serial = narrow(serial);
            }
            list.push_back(info);
        }
        CloseHandle(handle);
    }
    SetupDiDestroyDeviceInfoList(set);
    return list;
}

std::unique_ptr<HidTransport> hidOpen(const std::string& path, std::string& error) {
    HANDLE handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        error = "The Stream Deck could not be opened. Close the Elgato Stream Deck software first";
        return nullptr;
    }
    PHIDP_PREPARSED_DATA parsed = nullptr;
    HIDP_CAPS caps{};
    if (HidD_GetPreparsedData(handle, &parsed)) {
        HidP_GetCaps(parsed, &caps);
        HidD_FreePreparsedData(parsed);
    }
    return std::make_unique<WinHid>(handle, caps.OutputReportByteLength, caps.InputReportByteLength, caps.FeatureReportByteLength);
}

}
