#pragma once

#include <atomic>
#include <functional>
#include <string>

namespace nvj {

enum class ImportKind { Media, Model, Shader, Unsupported, Missing, TooLarge, Failed, Cancelled };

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
