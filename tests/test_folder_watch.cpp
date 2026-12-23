#include "check.hpp"

#include "core/folder_watch.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

using namespace nvj;
namespace fs = std::filesystem;

namespace {

void writeFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

bool waitForChange(FolderWatch& watch, int id, int milliseconds = 4000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < deadline) {
        if (watch.takeChange(id)) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

bool becomesQuiet(FolderWatch& watch, int id) {
    for (int i = 0; i < 10; ++i) {
        if (!waitForChange(watch, id, 200)) {
            return true;
        }
    }
    return false;
}

void testSignature(const fs::path& root) {
    WatchedFolders flat;
    flat.folders = {root};
    const std::uint64_t empty = folderSignature(flat);
    CHECK(empty != 0 && empty == folderSignature(flat));
    writeFile(root / "a.glsl", "one");
    const std::uint64_t one = folderSignature(flat);
    CHECK(one != empty);
    writeFile(root / "a.glsl", "longer");
    CHECK(folderSignature(flat) != one);
    fs::create_directories(root / "inner");
    const std::uint64_t before = folderSignature(flat);
    writeFile(root / "inner" / "b.glsl", "deep");
    CHECK(folderSignature(flat) == before);
    WatchedFolders deep = flat;
    deep.depth = 3;
    const std::uint64_t deepBefore = folderSignature(deep);
    writeFile(root / "inner" / "b.glsl", "deeper");
    CHECK(folderSignature(deep) != deepBefore);
    WatchedFolders missing;
    missing.folders = {root / "nothing here"};
    CHECK(folderSignature(missing) == folderSignature(missing));
    fs::rename(root / "a.glsl", root / "c.glsl");
    CHECK(folderSignature(flat) != before);
}

void testWatching(const fs::path& root) {
    FolderWatch watch;
    WatchedFolders watched;
    watched.folders = {root};
    watched.everySeconds = 0.05;
    const int id = watch.add(watched);
    CHECK(waitForChange(watch, id));
    CHECK(becomesQuiet(watch, id));
    const fs::path arriving = root.parent_path() / (root.filename().string() + " arriving");
    writeFile(arriving, "text");
    fs::rename(arriving, root / "new.glsl");
    CHECK(waitForChange(watch, id));
    CHECK(becomesQuiet(watch, id));
    watch.setEnabled(id, false);
    writeFile(root / "ignored.glsl", "text");
    CHECK(!waitForChange(watch, id, 200));
    watch.setEnabled(id, true);
    CHECK(waitForChange(watch, id));
    CHECK(!watch.takeChange(99) && !watch.takeChange(-1));
    CHECK(watch.stop(2.0));
    CHECK(watch.stop(2.0));
}

}

int main() {
    const fs::path root = fs::temp_directory_path() / "nvj_folder_watch_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    testSignature(root);
    testWatching(root);
    fs::remove_all(root, ec);
    return testing::finish();
}
