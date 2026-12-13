#pragma once
#include "engine/attack_data.h"
#include "engine/attack_visual.h"
#include "engine/project.h"
#include "engine/sprite_library.h"
#include <utility>

namespace lordly {
inline bool canAssignAttackEffect(const Project &project, int id) {
    return !project.contentDeleted("attacks", id) &&
           !AttackData::isTemplate(project.attacks()->entry(id).behavior);
}

inline constexpr auto visualReplacementNotice =
    "Using these frames clears native color, size, position, movement and artwork edits.";

inline AttackVisual replaceVisualSource(const AttackVisual &current, SpriteAsset frames) {
    AttackVisual result;
    result.audio = current.audio;
    result.delay = current.delay;
    frames.id = SpriteLibrary::newId();
    result.frames = std::move(frames);
    result.validate();
    return result;
}
} // namespace lordly
