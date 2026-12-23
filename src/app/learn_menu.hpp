#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct ShaderPlan;

struct LearnEntry {
    std::string label;
    std::string target;
};

struct LearnGroup {
    std::string title;
    std::vector<LearnEntry> entries;
};

using LearnList = std::function<std::vector<LearnGroup>()>;

struct TransformFields {
    bool fit = false;
    unsigned animated = 0;
    LearnList learn;
};

LearnList layerTransformLearn(int layer);
LearnList clipTransformLearn(int layer);
LearnList groupTransformLearn(int group);
LearnList masterTransformLearn();
LearnList sourceLearn(int layer, std::shared_ptr<const ShaderPlan> plan);

}
