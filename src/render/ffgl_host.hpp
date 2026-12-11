#pragma once

#include "render/ffgl_params.hpp"
#include "render/gl_util.hpp"

#include <filesystem>
#include <memory>

namespace nvj::ffgl {

int refreshFfglEffects(std::string& message);
std::string& ffglMessage();

class Host {
public:
    static Host& instance();

    std::filesystem::path folder() const;
    void setExtraFolders(const std::vector<std::string>& folders) { extraFolders_ = folders; }
    void setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
    int scan(std::string& message);
    const std::vector<PluginInfo>& plugins() const { return infos_; }
    const PluginInfo* find(const std::string& key) const;

    bool process(const std::string& key, const void* owner, GLuint inputTexture, int width, int height, const std::array<float, kMaxMappedParams>& params, double seconds, float bpm, float barPhase, GLuint& outputTexture);
    void collect(std::uint64_t frame);
    void releaseAll();
    size_t instanceCount() const;

private:
    std::vector<std::string> extraFolders_;
    struct Module;
    struct Instance;
    Host();
    ~Host();
    std::vector<std::unique_ptr<Module>> modules_;
    std::vector<PluginInfo> infos_;
    std::vector<std::unique_ptr<Instance>> instances_;
    std::uint64_t frame_ = 0;
    bool enabled_ = false;
};

}
