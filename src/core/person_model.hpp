#pragma once

#include "core/person_mask.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace nvj::person {

struct ModelInfo {
    std::string id;
    std::string title;
    std::string licence;
    std::string licenceUrl;
    std::string projectUrl;
    std::string downloadUrl;
    std::string sha256;
    std::string fileName;
    unsigned long long sizeBytes = 0;
};

const ModelInfo& modelInfo();

enum class ModelStatus { Missing = 0, Ready = 1, Damaged = 2 };

std::filesystem::path modelFolder();
std::filesystem::path modelFile();
ModelStatus checkModelFile(const std::filesystem::path& file, std::string& problem);

struct ModelCounters {
    unsigned long long fileChecks = 0;
    unsigned long long loads = 0;
    unsigned long long runs = 0;
    unsigned long long heldBytes = 0;
};

ModelCounters modelCounters();
void resetModelCounters();

constexpr int kModelMinWidth = 160;
constexpr std::size_t kModelMemoryLimit = 96u * 1024u * 1024u;
constexpr int kModelFailuresBeforeFallback = 3;

void setModelFileForTesting(const std::filesystem::path& file, bool verifyChecksum);
void clearModelFileForTesting();
void setModelDelayForTesting(double milliseconds);

std::unique_ptr<Backend> makeModelBackend(std::unique_ptr<Backend> fallback, const std::filesystem::path& file = std::filesystem::path(), bool verifyChecksum = true);

}
