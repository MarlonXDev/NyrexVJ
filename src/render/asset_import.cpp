#include "render/asset_import.hpp"

#include "audio/clip_audio_source.hpp"
#include "core/log.hpp"
#include "media/media_image.hpp"
#include "render/clip_library.hpp"
#include "render/shader_source.hpp"
#include "render/transition_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

bool sameFile(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    const auto sizeA = fs::file_size(a, ec);
    if (ec) {
        return false;
    }
    const auto sizeB = fs::file_size(b, ec);
    if (ec || sizeA != sizeB) {
        return false;
    }
    std::error_code timeEc;
    return fs::last_write_time(a, timeEc) == fs::last_write_time(b, timeEc) || sizeA == 0;
}

fs::path freeName(const fs::path& directory, const fs::path& file) {
    std::error_code ec;
    const std::string stem = pathToUtf8(file.stem());
    const std::string extension = pathToUtf8(file.extension());
    for (int i = 2; i < 1000; ++i) {
        const fs::path candidate = directory / pathFromUtf8(stem + " (" + std::to_string(i) + ")" + extension);
        if (!fs::exists(candidate, ec)) {
            return candidate;
        }
    }
    return fs::path();
}

enum class CopyOutcome { Done, Cancelled, Failed };

CopyOutcome copyInChunks(const fs::path& from, const fs::path& to, const ImportControl& control, unsigned long long expected, std::string& reason) {
    fs::path partial = to;
    partial += ".nvj-part";
    std::ifstream in(from, std::ios::binary);
    if (!in) {
        reason = "the file could not be opened";
        return CopyOutcome::Failed;
    }
    std::ofstream out(partial, std::ios::binary | std::ios::trunc);
    if (!out) {
        reason = "The file could not be created";
        return CopyOutcome::Failed;
    }
    std::vector<char> buffer(1024 * 1024);
    unsigned long long total = 0;
    CopyOutcome outcome = CopyOutcome::Done;
    while (true) {
        if (control.cancel != nullptr && control.cancel->load()) {
            outcome = CopyOutcome::Cancelled;
            break;
        }
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = in.gcount();
        if (got > 0) {
            out.write(buffer.data(), got);
            if (!out) {
                reason = "The file could not be written, the disk may be full";
                outcome = CopyOutcome::Failed;
                break;
            }
            total += static_cast<unsigned long long>(got);
            if (control.progress) {
                control.progress(static_cast<unsigned long long>(got));
            }
        }
        if (in.eof()) {
            break;
        }
        if (!in) {
            reason = "the file could not be read";
            outcome = CopyOutcome::Failed;
            break;
        }
    }
    out.flush();
    const bool wrote = static_cast<bool>(out);
    out.close();
    if (outcome == CopyOutcome::Done && (!wrote || total != expected)) {
        reason = wrote ? "the file could not be written completely" : "The file could not be written, the disk may be full";
        outcome = CopyOutcome::Failed;
    }
    std::error_code ec;
    if (outcome == CopyOutcome::Done) {
        fs::rename(partial, to, ec);
        if (ec) {
            reason = "the file could not be replaced";
            outcome = CopyOutcome::Failed;
        }
    }
    if (outcome != CopyOutcome::Done) {
        fs::remove(partial, ec);
    }
    return outcome;
}

}

ImportResult importAsset(const std::string& sourceUtf8, const ImportControl* control) {
    ImportResult result;
    const fs::path source = pathFromUtf8(sourceUtf8);
    result.name = pathToUtf8(source.filename());
    std::error_code ec;
    if (!fs::is_regular_file(source, ec) || ec) {
        result.kind = ImportKind::Missing;
        result.reason = "The file was not found";
        return result;
    }
    const std::string name = result.name;
    std::string directoryText;
    const bool streamed = isVideoFileName(name) || isAudioFileName(name);
    if (streamed || isImageFileName(name)) {
        result.kind = ImportKind::Media;
        directoryText = mediaDirectory();
    } else if (isModelAssetName(name)) {
        result.kind = ImportKind::Model;
        directoryText = modelDirectory();
    } else if (isShaderFileName(name)) {
        result.kind = ImportKind::Shader;
        directoryText = fileIsTransition(pathToUtf8(source)) ? transitionDirectory() : shaderDirectory();
    } else if (source.extension() == videotrans::kExtension) {
        result.kind = ImportKind::Shader;
        directoryText = transitionDirectory();
    } else {
        result.kind = ImportKind::Unsupported;
        result.reason = "This kind of file is not supported";
        return result;
    }
    const auto size = fs::file_size(source, ec);
    if (ec) {
        result.kind = ImportKind::Failed;
        result.reason = ec.message();
        return result;
    }
    const bool shaderFile = result.kind == ImportKind::Shader;
    const unsigned long long most = shaderFile ? kMaxShaderFileBytes : (streamed ? kMaxImportVideoBytes : kMaxImportPictureBytes);
    if (size > most) {
        result.kind = ImportKind::TooLarge;
        result.reason = shaderFile ? "The shader file is larger than 256 KiB" : (streamed ? "file is larger than 512 GiB" : "file is larger than 256 MiB");
        return result;
    }
    const fs::path directory = pathFromUtf8(directoryText);
    fs::create_directories(directory, ec);
    fs::path target = directory / source.filename();
    if (fs::exists(target, ec)) {
        if (sameFile(source, target)) {
            result.added = false;
            result.target = pathToUtf8(target);
            result.bytes = static_cast<unsigned long long>(size);
            return result;
        }
        target = freeName(directory, source.filename());
        if (target.empty()) {
            result.kind = ImportKind::Failed;
            result.reason = "A file with this name already exists";
            return result;
        }
    }
    const fs::space_info space = fs::space(directory, ec);
    if (!ec && space.available < size + (streamed ? kImportReserveBytes : 0)) {
        result.kind = ImportKind::NoSpace;
        result.reason = "There is not enough free space in that folder.";
        logLine("Import of '" + name + "' failed: " + result.reason);
        return result;
    }
    if (control != nullptr) {
        std::string reason;
        const CopyOutcome copied = copyInChunks(source, target, *control, static_cast<unsigned long long>(size), reason);
        if (copied == CopyOutcome::Cancelled) {
            result.kind = ImportKind::Cancelled;
            result.reason = "cancelled";
            return result;
        }
        if (copied == CopyOutcome::Failed) {
            result.kind = ImportKind::Failed;
            result.reason = reason;
            logLine("Import of '" + name + "' failed: " + result.reason);
            return result;
        }
    } else {
        fs::copy_file(source, target, fs::copy_options::none, ec);
        if (ec) {
            result.kind = ImportKind::Failed;
            result.reason = ec.message();
            logLine("Import of '" + name + "' failed: " + result.reason);
            return result;
        }
    }
    std::error_code timeEc;
    const fs::file_time_type stamp = fs::last_write_time(source, timeEc);
    if (!timeEc) {
        fs::last_write_time(target, stamp, timeEc);
    }
    result.name = pathToUtf8(target.filename());
    result.target = pathToUtf8(target);
    result.bytes = static_cast<unsigned long long>(size);
    result.added = true;
    logLine("Imported '" + result.name + "' into " + directoryText);
    return result;
}

}
