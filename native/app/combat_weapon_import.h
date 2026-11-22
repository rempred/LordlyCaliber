#pragma once
#include "engine/combat_weapon_layers.h"
class QWidget;
namespace lordly {
std::optional<Project> chooseCombatWeaponLayers(Project, CombatAnimationTarget, QWidget *);
}
