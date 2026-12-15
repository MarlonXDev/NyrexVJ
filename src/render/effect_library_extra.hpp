#pragma once

#include "render/effect_library.hpp"

#include <vector>

namespace nvj {

void appendExtraEffects(std::vector<EffectDef>& fx);
void appendFeedbackEffects(std::vector<EffectDef>& fx);
void appendTransformEffects(std::vector<EffectDef>& fx);
void appendGapEffects(std::vector<EffectDef>& fx);
void appendSmoothTransformEffect(std::vector<EffectDef>& fx);
void appendPersonCutoutEffect(std::vector<EffectDef>& fx);
void appendKeyEffects(std::vector<EffectDef>& fx);
void appendLateEffects(std::vector<EffectDef>& fx);
void appendFootageEffects(std::vector<EffectDef>& fx);
void appendCrazyEffectsA(std::vector<EffectDef>& fx);
void appendCrazyEffectsB(std::vector<EffectDef>& fx);
void appendCrazyEffectsC(std::vector<EffectDef>& fx);
void appendCrazyEffectsD(std::vector<EffectDef>& fx);
void appendRound3EffectsA(std::vector<EffectDef>& fx);
void appendRound3EffectsB(std::vector<EffectDef>& fx);
void appendRound4EffectsA(std::vector<EffectDef>& fx);

}
