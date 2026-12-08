#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj::resoport_pack {

enum class Container { Unknown, Zip, Tar, TarXz, Xml };

enum class Extension { Archive, Composition, Unverified, Unknown };

enum class Stage { Scanning, Unpacking, Verifying };

enum class Signature { Unknown, Empty, Zip, Tar, Xz, Xml, Gzip, Bzip2, SevenZip, Rar, Zstd, Sqlite };

enum class NoticeKind { None, UnverifiedName, Archive };

enum class ErrorKind {
    None,
    Cancelled,
    Unreadable,
    UnverifiedFormat,
    NotAnArchive,
    Unsupported,
    Damaged,
    UnsafePath,
    LinkEntry,
    SpecialEntry,
    DuplicateEntry,
    TooManyEntries,
    TooLarge,
    CompressionRatio,
    NoSpace,
    StagingFailed,
    ExtractFailed,
    NoComposition,
    SeveralCompositions,
    Internal
};

struct Limits {
    unsigned long long maxTotalBytes = 1024ull * 1024ull * 1024ull;
    unsigned long long maxEntryBytes = 512ull * 1024ull * 1024ull;
    size_t maxEntries = 20000;
    size_t maxDepth = 16;
    size_t maxPathBytes = 240;
    size_t maxComponentBytes = 200;
#ifdef _WIN32
    size_t maxFullPathBytes = 259;
#else
    size_t maxFullPathBytes = 4000;
#endif
    double maxRatio = 200.0;
    unsigned long long ratioMinBytes = 16ull * 1024ull * 1024ull;
    unsigned long long minFreeBytes = 64ull * 1024ull * 1024ull;
    size_t maxFindings = 32;
};

struct Options {
    Limits limits;
    std::function<bool(Stage stage, unsigned long long done, unsigned long long total)> progress;
    const std::atomic<bool>* cancel = nullptr;
    bool requireComposition = false;
};

struct Finding {
    ErrorKind kind = ErrorKind::None;
    std::string entry;
    std::string reason;
};

class Staging {
public:
    Staging() = default;
    Staging(const Staging&) = delete;
    Staging& operator=(const Staging&) = delete;
    ~Staging();

    bool create(const std::filesystem::path& parent, std::string& error);
    void remove();
    void keep();
    bool active() const { return active_; }
    const std::filesystem::path& directory() const { return directory_; }
    const std::filesystem::path& root() const { return root_; }

private:
    std::filesystem::path directory_;
    std::filesystem::path root_;
    bool active_ = false;
};

struct Result {
    bool ok = false;
    bool cancelled = false;
    bool listed = false;
    ErrorKind error = ErrorKind::None;
    std::string message;
    Container container = Container::Unknown;
    std::vector<Finding> findings;
    std::vector<std::string> files;
    std::vector<std::string> compositions;
    size_t entryCount = 0;
    unsigned long long archiveBytes = 0;
    unsigned long long unpackedBytes = 0;
    double ratio = 0.0;
    std::shared_ptr<Staging> staging;

    std::filesystem::path root() const { return staging ? staging->root() : std::filesystem::path(); }
};

struct FileExam {
    bool readable = false;
    std::string fileName;
    unsigned long long bytes = 0;
    Extension extension = Extension::Unknown;
    Signature signature = Signature::Unknown;
    NoticeKind notice = NoticeKind::None;
    std::string firstBytes;
    std::string firstElement;
};

struct EntryInfo {
    std::string path;
    unsigned long long size = 0;
    bool directory = false;
};

struct Investigation {
    FileExam exam;
    bool listed = false;
    bool ok = false;
    bool cancelled = false;
    ErrorKind error = ErrorKind::None;
    std::string message;
    std::vector<Finding> findings;
    std::vector<EntryInfo> entries;
    std::vector<std::string> compositions;
    size_t entryCount = 0;
    unsigned long long archiveBytes = 0;
    unsigned long long unpackedBytes = 0;
    double ratio = 0.0;
    bool viaStaging = false;
};

Extension classifyExtension(const std::filesystem::path& file);
Container detectContainer(const std::filesystem::path& file);
Signature sniffSignature(const std::filesystem::path& file);
FileExam examineFile(const std::filesystem::path& file);

bool checkEntryName(const std::string& name, const Limits& limits, std::string& reason);
std::string foldName(const std::string& name);
std::vector<std::string> findCompositions(const std::filesystem::path& root);

Result inspect(const std::filesystem::path& archive, const std::filesystem::path& stagingParent, const Options& options);
Result unpack(const std::filesystem::path& archive, const std::filesystem::path& stagingParent, const Options& options);

bool importableContainer(Container container);
bool importableArchive(const FileExam& exam, Container container);

struct ArchiveImport {
    Result unpacked;
    std::filesystem::path composition;
    std::string compositionName;
};

ArchiveImport unpackForImport(const std::filesystem::path& archive, const std::filesystem::path& stagingParent, const Options& options);

Investigation investigate(const std::filesystem::path& file, const std::filesystem::path& stagingParent, const Options& options);
std::string formatInvestigation(const Investigation& investigation, size_t maxEntries = 400);
int inspectCommand(const std::filesystem::path& file, const std::filesystem::path& stagingParent, std::FILE* out);

size_t cleanupStaging(const std::filesystem::path& stagingParent, std::chrono::seconds olderThan);

const char* errorKey(ErrorKind kind);
const char* containerKey(Container container);
const char* signatureKey(Signature signature);
std::string describe(ErrorKind kind);

}
