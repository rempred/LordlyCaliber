#pragma once
#include "engine/game_rules.h"
#include "engine/graduation_oath.h"
#include "engine/shiftable_manifest.h"
#include "engine/tool_settings.h"
#include "rebuild/shiftable_composer.h"
#include <QSet>
#include <QString>
#include <optional>

namespace lordly {

class Project;
struct NewCampaignInput;

// Adds all built-in Wave A shiftable features to ShiftableComposer and records
// authoritative feature flags in ShiftableManifest.
struct BuiltinShiftableOptions {
    bool hasAnimationOverrides = false;
    bool relocateAttacks = false;
    bool customSquads = false;
    bool fortressSiteRemap = false;
    bool expandedArmies = false;
    bool persuasionTable2Modified = false;
    std::optional<ResolvedGraduationTemplates> graduationTemplates;
    bool relocateConsumables = false;
    int consumableCount = 45;
    int bagCapacity = 40;
    int equipmentInventoryCapacity = 278;
    bool relocateConsumableEffects = false;
    bool hasConsumableTrees = false;
    bool relocateShops = false;
    int shopCount = 36;
    bool relocatePersuasion = false;
    bool rewardsActive = false;
    int customPoolSlots = 10;
    bool relocateIcons = false;
    bool expandedClasses = false;
    bool relocateMissionTables = false;
    bool independentScenarioMembers = false;
    bool independentTraining = false;
    bool relocateLeaderAffinity = false;
    bool relocateWeaponTypes = false;
    bool relocateItemText = false;
    bool relocateClassText = false;
    bool relocateConsumableText = false;
    bool relocateActionText = false;
    bool relocateLocationText = false;
    bool relocateCategoryIcons = false;
    bool relocatePortraits = false;
    bool relocateArmyArtwork = false;
    QSet<int> cursorBoundaryKeys;
    bool movementActive = false;
    int movementRows = 8;
    int movementCount = 7;
    bool relocateClasses = false;
    bool bodyHeightWide = false;
    bool bodyMarkersWide = false;
    bool bodyVisualPolicies = false;
    bool bodyConstructionPolicies = false;
    QByteArray visualPoliciesSha256;
    bool poseWide = false;
    bool poseDuration = false;
    QByteArray poseMappings;
    bool relocateAnimationRoutes = false;
    bool relocateDirectDescriptors = false;
    bool attackCustomVisuals = false;
    bool attackVisualEdits = false;
    bool attackCustomAudio = false;
    bool attackSharedPhysical = false;
    bool retailEventGates = false;
    const NewCampaignInput *campaignStart = nullptr;
    bool customStoryFlags = false;
    bool sceneLogic = false;
    bool expandedEventDirectory = false;
    bool worldMapRuntime = false;
    bool needsMissionRuntime = false;
    bool customMissionVictory = false;
    bool relocatedBattlefieldRoots = false;
    bool relocateItems = false;
    bool hasClassDialoguePortraits = false;
    int classCount = 165;
    bool familyTabs = false;
    bool promotionFamily = false;
    bool promotionMasks = false;
    bool promotionFlags = false;
    bool waveASaveRuntime = false;
};

void composeWaveAAttacks(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

void composeWaveAPhase2A(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

void composeWaveAPhase2B(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

void composeWaveAPhase3(const Project &project, ShiftableComposer &composer,
                        ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

void composeWaveAPhase3C(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

void composeWaveAPhase4(const Project &project, ShiftableComposer &composer,
                        ShiftableManifest &manifest, const BuiltinShiftableOptions &options);

bool syncShiftedRetailMissionTables(const QByteArray &liveImage, ShiftableComposer &composer,
                                    ShiftableManifest &manifest, bool relocateMissionTables);

void addArena4mbLifetimeRules(ShiftableComposer &composer, ShiftableManifest &manifest);

void composeBuiltinShiftableFeatures(const Project &project, ShiftableComposer &composer,
                                     ShiftableManifest &manifest,
                                     QMap<QString, QByteArray> &headerOverrides,
                                     const BuiltinShiftableOptions &options);

// Returns the retail shiftable scope ID owning a given Wave A GameRules build name (or empty).
QString waveARuleScope(const QString &ruleBuildName);

} // namespace lordly
