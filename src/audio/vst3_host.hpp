#pragma once

#include "audio/audio_plugin_host.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nvj::audioplug::vst3 {

struct ClassDesc {
    std::string id;
    std::string name;
    std::string vendor;
    bool effect = false;
};

struct ParamChange {
    std::uint32_t id = 0;
    double value = 0.0;
};

bool isBundleName(const std::string& name);
std::filesystem::path binaryPath(const std::filesystem::path& bundle);

class Module {
public:
    static std::unique_ptr<Module> open(const std::filesystem::path& bundle, std::string& error);
    ~Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    const std::vector<ClassDesc>& classes() const { return classes_; }
    void* factory() const { return factory_; }

private:
    Module() = default;
    void* handle_ = nullptr;
    void* factory_ = nullptr;
    void (*exit_)() = nullptr;
    std::vector<ClassDesc> classes_;
};

class Plugin {
public:
    static std::unique_ptr<Plugin> create(Module& module, const std::string& id, int sampleRate, int maxBlock, std::string& error);
    ~Plugin();
    Plugin(const Plugin&) = delete;
    Plugin& operator=(const Plugin&) = delete;

    const std::vector<ParamDesc>& params() const { return params_; }
    void setControllerValue(std::uint32_t id, double value);
    bool process(float* left, float* right, size_t frames, const ParamChange* changes, size_t changeCount);
    bool getState(std::string& bytes);
    bool setState(const std::string& bytes);
    void stopProcessing();
    double controllerValue(std::uint32_t id) const;

    struct Impl;

private:
    Plugin();
    std::unique_ptr<Impl> impl_;
    std::vector<ParamDesc> params_;
};

}
