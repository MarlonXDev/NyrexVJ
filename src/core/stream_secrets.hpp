#pragma once

#include <map>
#include <string>
#include <vector>

namespace nvj {
namespace streamsecrets {

constexpr int kInputSlots = 4;
constexpr const char* kFileName = "stream_secrets.json";
constexpr size_t kMaxFileBytes = 65536;
constexpr size_t kMaxEntries = 8;
constexpr size_t kMaxExtraEntries = 64;
constexpr size_t kMaxValues = 16;
constexpr size_t kMaxValueBytes = 1024;

struct Split {
    std::string clean;
    std::vector<std::string> values;
};

struct Entry {
    std::string address;
    std::vector<std::string> values;
};

struct Store {
    std::map<std::string, Entry> entries;
    bool present = false;
    bool damaged = false;
};

struct SaveResult {
    bool ok = true;
    std::string error;
};

std::string inputSlot(int index);
std::string outputSlot(int index = 0);
std::string keySlot(int index);
std::string filePath();

Split split(const std::string& address);
std::string join(const std::string& clean, const std::vector<std::string>& values);
bool hasSecret(const std::string& address);
std::string withoutPlaceholders(const std::string& address);

std::string toText(const std::map<std::string, Entry>& entries);
bool fromText(const std::string& text, std::map<std::string, Entry>& entries);

Store loadStore();
std::string restore(const Store& store, const std::string& slot, const std::string& cleanAddress);
std::string restoreKey(const Store& store, int index, const std::string& cleanAddress);
SaveResult save(std::map<std::string, std::string>& addresses, const std::map<int, std::string>& keys = {});

}
}
