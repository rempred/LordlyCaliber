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

struct WaveACompositionPlan {
    // Names of legacy GameRules builds superseded by ShiftableComposer in this export.
    QSet<QString> shiftedRuleNames;
    bool shiftedExperience = false;
    bool shiftedChaosCounter = false;
    bool shiftedDisplayLuck = false;
    bool shiftedDisplayAlignment = false;
    bool shiftedAnimationOverrides = false;
    bool shiftedReserveXpHook = false;
    bool shiftedWeaponStatus = false;
    bool shiftedDayNight = false;
    bool shiftedScenarioBgm = false;
    bool shiftedPoseRuntime = false;
    bool shiftedAngelPromotion = false;
    bool shiftedPersuasion = false;
    bool shiftedPersuasionTable2 = false;
    bool shiftedEncounterRewards = false;
    bool shiftedCustomBattlePhases = false;
    bool shiftedCapacityBattlePhases = false;
    bool shiftedCustomTalkSeq = false;
    bool shiftedCapacityTalkSeq = false;
    bool shiftedCustomRound = false;
    bool shiftedCustomMaterializer = false;
    bool shiftedCapacityMaterializer = false;
    bool shiftedCustomCardMessage = false;
    bool shiftedCustomCardText = false;
    bool shiftedShopPurchase = false;
    bool shiftedShopStockList = false;
    bool shiftedShopTotals = false;
    bool shiftedConsumables = false;
    bool shiftedEquipmentIcons = false;
    bool shiftedConsumableIcons = false;
    QSet<QString> shiftedEquipmentIconUnits;
    QSet<QString> shiftedConsumableIconUnits;
    bool shiftedCapacityFatigue = false;
    bool shiftedCapacityEset = false;
};

struct WaveAEncounterOptions {
    bool customSquads = false;
    bool rewardsActive = false;
    bool relocatePersuasion = false;
    bool persuasionTable2Modified = false;
    bool relocateAttacks = false;
    bool relocateShops = false;
    bool relocateConsumables = false;
    int consumableCount = 45;
    int bagCapacity = 40;
    bool relocateConsumableEffects = false;
    bool hasConsumableTrees = false;
    bool relocateEquipmentIcons = false;
    bool relocateConsumableIcons = false;
    bool relocateClasses = false;
    bool relocateItems = false;
};

struct WaveAPoseOptions {
    bool wide = false;
    bool duration = false;
    bool bodyPolicies = false;
    QByteArray mappings;
};

// Adds built-in shiftable features that originate shiftable compilation themselves
// (Zero-SMC High Attack, Battle BGM overrides, Stage-Map Fatigue Tier HUD).
// Must run before composeWaveAFeatures() so Wave A features see all touched scopes.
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

bool syncShiftedRetailMissionTables(const QByteArray &liveImage, ShiftableComposer &composer,
                                    ShiftableManifest &manifest, bool relocateMissionTables);

void addArena4mbLifetimeRules(ShiftableComposer &composer, ShiftableManifest &manifest);

void composeBuiltinShiftableFeatures(const Project &project, ShiftableComposer &composer,
                                     ShiftableManifest &manifest,
                                     QMap<QString, QByteArray> &headerOverrides,
                                     const BuiltinShiftableOptions &options);

// Inspects active ShiftableComposer scopes and migrates any overlapping Wave A built-ins
// (game-rules, experience/trainingXp, weapon-status, display-luck/display-alignment caller hooks,
// reserve-xp caller hook) into Layer::BuiltinFeature ShiftableComposer contributions, recording
// their authoritative state into manifest.
WaveACompositionPlan composeWaveAFeatures(const Project &project, ShiftableComposer &composer,
                                          ShiftableManifest &manifest, bool expandedArmies,
                                          const WaveAPoseOptions &pose = {},
                                          const WaveAEncounterOptions &encounters = {});

// Returns the retail shiftable scope ID owning a given Wave A GameRules build name (or empty).
QString waveARuleScope(const QString &ruleBuildName);

// Returns only the IconArtwork hi/lo ROM sites belonging to the shifted icon consumer TUs.
QVector<QPair<int, int>> waveAIconSitesForUnits(int packIndex, const QSet<QString> &units);

} // namespace lordly
