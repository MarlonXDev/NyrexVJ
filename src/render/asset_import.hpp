#pragma once

#include <atomic>
#include <functional>
#include <string>

namespace nvj {

enum class ImportKind { Media, Model, Shader, Unsupported, Missing, TooLarge, NoSpace, Failed, Cancelled };

constexpr unsigned long long kMaxImportPictureBytes = 256ull * 1024ull * 1024ull;
constexpr unsigned long long kMaxImportVideoBytes = 512ull * 1024ull * 1024ull * 1024ull;
constexpr unsigned long long kImportReserveBytes = 512ull * 1024ull * 1024ull;

struct ImportResult {
    ImportKind kind = ImportKind::Failed;
    std::string name;
    std::string target;
    unsigned long long bytes = 0;
    bool added = false;
    std::string reason;
};

struct ImportControl {
    const std::atomic<bool>* cancel = nullptr;
    std::function<void(unsigned long long bytesJustCopied)> progress;
};

ImportResult importAsset(const std::string& sourceUtf8, const ImportControl* control = nullptr);

}
