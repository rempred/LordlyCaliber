#pragma once
#include "engine/game_rules.h"
#include "engine/shiftable_manifest.h"
#include "engine/tool_settings.h"
#include "rebuild/shiftable_composer.h"
#include <QSet>
#include <QString>

namespace lordly {

class Project;

struct WaveACompositionPlan {
    // Names of legacy GameRules builds superseded by ShiftableComposer in this export.
    QSet<QString> shiftedRuleNames;
    bool shiftedExperience = false;
    bool shiftedDisplayLuck = false;
    bool shiftedDisplayAlignment = false;
    bool shiftedReserveXpHook = false;
    bool shiftedWeaponStatus = false;
    bool shiftedDayNight = false;
};

// Inspects active ShiftableComposer scopes and migrates any overlapping Wave A built-ins
// (game-rules, experience/trainingXp, weapon-status, display-luck/display-alignment caller hooks,
// reserve-xp caller hook) into Layer::BuiltinFeature ShiftableComposer contributions, recording
// their authoritative state into manifest.
WaveACompositionPlan composeWaveAFeatures(const Project &project, ShiftableComposer &composer,
                                          ShiftableManifest &manifest, bool expandedArmies);

// Returns the retail shiftable scope ID owning a given Wave A GameRules build name (or empty).
QString waveARuleScope(const QString &ruleBuildName);

} // namespace lordly
