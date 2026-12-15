#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace nvj::mediasync {

constexpr unsigned long long kChunkBytes = 4ull * 1024ull * 1024ull;
constexpr unsigned long long kMaxFileBytes = 64ull * 1024ull * 1024ull * 1024ull;

struct Chunk {
    std::string data;
    unsigned long long total = 0;
    std::string fileName;
};

using Fetcher = std::function<bool(const std::string& clipName, unsigned long long offset, Chunk& chunk, std::string& error)>;
using Progress = std::function<bool(unsigned long long done, unsigned long long total)>;

std::string requestText(const std::string& host, int port, const std::string& token, const std::string& clipName, unsigned long long offset);
bool parseResponse(const std::string& raw, Chunk& chunk, std::string& error);
bool fetchChunk(const std::string& host, int port, const std::string& token, const std::string& clipName, unsigned long long offset, Chunk& chunk, std::string& error);
bool fetchFile(const Fetcher& fetcher, const std::string& clipName, const std::filesystem::path& folder, std::filesystem::path& saved, const Progress& progress, std::string& error);
std::string safeFileName(const std::string& name);

}
