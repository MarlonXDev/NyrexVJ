#pragma once

#include "core/transition_names.hpp"
#include "core/video_transition.hpp"
#include "render/shader_source.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

constexpr size_t kMaxCustomTransitions = 512;
constexpr const char* kCollectionFolder = "gl/";
constexpr const char* kVideoFolder = "video/";

enum class TransitionOrigin { Folder, Collection, Video };

struct TransitionDef {
    std::string name;
    std::string title;
    TransitionOrigin origin = TransitionOrigin::Folder;
    std::string path;
    long long stamp = 0;
    unsigned long long bytes = 0;
    unsigned long long version = 1;
    bool shadertoy = false;
    bool gone = false;
    std::string error;
    std::shared_ptr<const ShaderPlan> plan;
    std::shared_ptr<const videotrans::Doc> video;
    ShaderInfo about;

    bool usable() const { return error.empty() && (plan || video || origin == TransitionOrigin::Collection); }
};

struct TransitionScan {
    int added = 0;
    std::vector<size_t> changed;
};

using FileStamp = std::pair<long long, unsigned long long>;

struct TransitionSnapshot {
    struct Known {
        std::string name;
        std::string path;
        FileStamp stamp;
        bool gone = false;
    };
    std::vector<std::string> folders;
    std::vector<Known> known;
    std::map<std::string, FileStamp> others;
};

struct TransitionNews {
    std::vector<TransitionDef> read;
    std::vector<std::string> gone;
    std::map<std::string, FileStamp> others;
    bool any() const { return !read.empty() || !gone.empty() || !others.empty(); }
};

std::string transitionClipName(const std::string& stem);
std::string videoTransitionName(const std::string& stem);
std::string transitionDirectory();
const std::vector<TransitionDef>& transitionLibrary();
std::string transitionTitle(const std::string& name);
int customTransitionIndex(const std::string& name);
bool loadTransitionPlan(size_t index);
const std::string& collectionTransitionText(size_t index);

bool fileIsTransition(const std::string& pathUtf8);
bool addVideoTransition(const std::string& stem, const videotrans::Doc& doc);
bool setVideoTransition(const std::string& name, const videotrans::Doc& doc);
TransitionScan forgetTransition(const std::string& name);

TransitionSnapshot transitionSnapshot();
TransitionNews readTransitionNews(const TransitionSnapshot& snapshot);
TransitionScan adoptTransitionNews(TransitionNews news);
TransitionScan refreshCustomTransitions();

const char* exampleTransitionText();
std::string createExampleTransition();

}
