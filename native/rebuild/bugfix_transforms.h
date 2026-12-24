#pragma once
#include "engine/shiftable_manifest.h"
#include "rebuild/shiftable_composer.h"

namespace lordly {

class Project;

// Registers Layer::Bugfix C source contributions into ShiftableComposer for every enabled
// vanilla bugfix in project.tools()->bugfixes(), and records them into manifest.bugfixes.
// When relocateAffinity is true, Tier 3.3's petrified-leader check is handled inside
// buildLeaderAffinity instead of rewriting battle_roster_rules_and_modifiers.c.
void addBugfixContributions(const Project &project, ShiftableComposer &composer,
                            ShiftableManifest &manifest, bool relocateAffinity,
                            bool relocateShops = false, bool relocatePersuasion = false,
                            bool expandedArmies = false);

} // namespace lordly
