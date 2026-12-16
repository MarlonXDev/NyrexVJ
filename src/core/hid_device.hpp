#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct HidInfo {
    std::string path;
    std::uint16_t vendor = 0;
    std::uint16_t product = 0;
    std::string serial;
    std::string name;
};

class HidTransport {
public:
    virtual ~HidTransport() = default;
    virtual bool write(const std::vector<std::uint8_t>& report) = 0;
    virtual bool sendFeature(const std::vector<std::uint8_t>& report) = 0;
    virtual int read(std::uint8_t* buffer, int capacity, int timeoutMs) = 0;
};

std::vector<HidInfo> hidEnumerate(std::uint16_t vendor);
std::unique_ptr<HidTransport> hidOpen(const std::string& path, std::string& error);

}
