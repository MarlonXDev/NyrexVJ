#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nvj::audioplug {

constexpr int kMaxPluginFiles = 64;
constexpr int kMaxPluginsPerFile = 64;
constexpr size_t kMaxFramesPerBlock = 4096;
constexpr size_t kParamQueueSize = 256;
constexpr size_t kMaxStateBytes = 192 * 1024;

struct PluginDesc {
    std::string key;
    std::string file;
    std::string id;
    std::string name;
    std::string vendor;
    bool effect = false;
    std::string format = "CLAP";
    std::string error;
};

struct ParamDesc {
    std::uint32_t id = 0;
    std::string name;
    double low = 0.0;
    double high = 1.0;
    double fallback = 0.0;
    double value = 0.0;
    bool stepped = false;
};

std::string makeKey(const std::string& file, const std::string& id);
bool splitKey(const std::string& key, std::string& file, std::string& id);
bool isPluginFileName(const std::string& name);
std::string encodeState(const std::string& bytes);
bool decodeState(const std::string& text, std::string& bytes);
void deinterleave(const float* stereo, float* left, float* right, size_t frames);
void interleave(const float* left, const float* right, float* stereo, size_t frames);

class Instance {
public:
    ~Instance();
    bool process(float* stereo, size_t frames);
    const std::vector<ParamDesc>& params() const { return params_; }
    void setParam(std::uint32_t id, double value);
    void setBypass(bool bypass) { bypass_.store(bypass, std::memory_order_relaxed); }
    bool failed() const { return failed_.load(std::memory_order_relaxed); }
    bool saveState(std::string& encoded) const;
    bool loadState(const std::string& encoded);
    const std::string& key() const { return key_; }
    const std::string& name() const { return name_; }
    void stopProcessing();
    struct Impl;

private:
    friend class Host;
    Instance();
    std::unique_ptr<Impl> impl_;
    std::vector<ParamDesc> params_;
    std::string key_;
    std::string name_;
    std::atomic<bool> bypass_{false};
    std::atomic<bool> failed_{false};
};

class Host {
public:
    static Host& instance();

    std::filesystem::path folder() const;
    std::filesystem::path vst3Folder() const;
    void setExtraFolders(const std::vector<std::string>& folders) { extraFolders_ = folders; }
    void setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
    int scan(std::string& message);
    const std::vector<PluginDesc>& plugins() const { return plugins_; }
    std::shared_ptr<Instance> create(const std::string& key, int sampleRate, std::string& error);

private:
    std::vector<std::string> extraFolders_;
    struct Library;
    Host();
    int scanVst3(std::string& message);
    ~Host();
    std::vector<std::unique_ptr<Library>> libraries_;
    std::vector<PluginDesc> plugins_;
    bool enabled_ = false;
};

}
