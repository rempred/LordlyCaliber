#pragma once
#include "engine/combat_animation_edit.h"
namespace lordly {
struct CombatWeaponTrack {
    QVector<int> items;
    SpriteAsset art; // Game ticks, from importCombatLayerFiles.
};
struct CombatWeaponLayers {
    std::optional<SpriteAsset> body;
    QVector<CombatWeaponTrack> weapons;
    bool loop = false;
    bool behind = false;
};
Project importCombatWeaponLayers(Project, CombatAnimationTarget, const CombatWeaponLayers &);
} // namespace lordly
