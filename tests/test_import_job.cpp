#include "check.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/import_job.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>

namespace {

namespace fs = std::filesystem;

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void write(const fs::path& file, const std::string& text) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream(file, std::ios::binary) << text;
}

std::optional<nvj::ImportBatch> finish(nvj::ImportJob& job) {
    for (int i = 0; i < 2000 && job.running(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return job.take();
}

bool has(const std::vector<std::string>& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

void testFolderBecomesClips() {
    const fs::path source = scratch("nvj_import_job_source") / nvj::utf::toPath("B\xC3\xBChne");
    write(source / "b loop.mp4", "video");
    write(source / "a still.png", "picture");
    write(source / "deep" / "c.mov", "movie");
    write(source / "notes.txt", "text");
    write(source / "sound.wav", "RIFF");
    for (int i = 0; i < 5; ++i) {
        write(source / "Flight" / ("f_000" + std::to_string(i) + ".png"), "frame" + std::to_string(i));
    }
    nvj::ImportJob job;
    CHECK(!job.start({}));
    CHECK(job.start({nvj::utf::fromPath(source), nvj::utf::fromPath(source / "sound.wav"), nvj::utf::fromPath(source / "missing.mp4")}));
    const std::optional<nvj::ImportBatch> batch = finish(job);
    CHECK(batch.has_value());
    if (!batch) {
        return;
    }
    CHECK(!batch->cancelled && batch->folders.size() == 1 && batch->files.size() == 2);
    const nvj::FolderImport& folder = batch->folders[0];
    CHECK(folder.name == "B\xC3\xBChne" && folder.failed == 0 && !folder.truncated);
    CHECK(folder.clips.size() == 4);
    CHECK(has(folder.clips, nvj::videoClipName("b loop")) && has(folder.clips, nvj::imageClipName("a still")) && has(folder.clips, nvj::videoClipName("c")) && has(folder.clips, nvj::videoClipName("Flight")));
    const fs::path media = nvj::utf::toPath(nvj::mediaDirectory());
    CHECK(fs::exists(media / "Flight" / "f_0004.png") && fs::exists(media / "b loop.mp4"));
    CHECK(batch->files[0].added && batch->files[1].kind == nvj::ImportKind::Missing);
    CHECK(job.doneBytes() == job.totalBytes());
    CHECK(!job.take().has_value());

    CHECK(job.start({nvj::utf::fromPath(source)}));
    const std::optional<nvj::ImportBatch> again = finish(job);
    CHECK(again && again->folders.size() == 1 && again->folders[0].clips == folder.clips);
}

void testCancelAndStop() {
    const fs::path source = scratch("nvj_import_job_cancel");
    write(source / "big.mp4", std::string(24u * 1024u * 1024u, 'q'));
    nvj::ImportJob job;
    CHECK(job.start({nvj::utf::fromPath(source / "big.mp4")}));
    job.cancel();
    const std::optional<nvj::ImportBatch> batch = finish(job);
    CHECK(batch && batch->cancelled);
    std::error_code ec;
    CHECK(!fs::exists(nvj::utf::toPath(nvj::mediaDirectory()) / "big.mp4", ec));
    {
        nvj::ImportJob dropped;
        CHECK(dropped.start({nvj::utf::fromPath(source / "big.mp4")}));
    }
    CHECK(!fs::exists(nvj::utf::toPath(nvj::mediaDirectory()) / "big.mp4.nvj-part", ec));
}

}

int main() {
    const fs::path data = scratch("nvj_import_job_data");
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", data.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", data.string().c_str(), 1);
#endif
    testFolderBecomesClips();
    testCancelAndStop();
    return testing::finish();
}
