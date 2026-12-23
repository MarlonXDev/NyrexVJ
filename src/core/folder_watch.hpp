#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace nvj {

struct WatchedFolders {
    std::vector<std::filesystem::path> folders;
    int depth = 0;
    double everySeconds = 1.0;
    int maxEntries = 20000;
};

std::uint64_t folderSignature(const WatchedFolders& watched);

class FolderWatch {
public:
    FolderWatch();
    ~FolderWatch();
    FolderWatch(const FolderWatch&) = delete;
    FolderWatch& operator=(const FolderWatch&) = delete;

    int add(const WatchedFolders& watched, bool enabled = true);
    void setEnabled(int id, bool enabled);
    bool takeChange(int id);
    bool stop(double timeoutSeconds);

private:
    struct State;
    static void run(const std::shared_ptr<State>& state);
    std::shared_ptr<State> state_;
};

}
