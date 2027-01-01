#pragma once
#include "engine/class_data.h"
#include "engine/item_data.h"
#include "engine/consumable_data.h"
#include "rebuild/compiler.h"
#include <QMap>
#include "rebuild/save_runtime.h"
#include "rebuild/consumable_tree_runtime.h"
#include "rebuild/new_campaign_runtime.h"
#include "rebuild/movement_runtime.h"

namespace lordly {
struct CapacityRuntimeBuild;
class LeaderAffinity;
struct ClassRuntimeBuild {
    ClassDataImage data;
    QByteArray compiledData;
    CompiledModule code;
    ClassPlacement placement;
    QByteArray descriptor;
    std::optional<SaveRuntimeBuild> saves;
    std::optional<AttackPlacement> attacks;
    std::optional<ConsumableTreePlacement> consumableTrees;
    std::optional<MovementDataRuntime> movement;
    QByteArray resident, affinityOwner;
    quint32 affinityRomOffset = 0, affinityAddress = 0, affinitySize = 0;
    QByteArray affinitySha256;
    QMap<quint32, QByteArray> descriptionOwners;
    bool removeResident = false;
    quint32 dataRomOffset = 0, missionTableAddress = 0, campaignAction = 0, bodyHeight = 0, sceneLogic = 0;
    quint32 preCapacityBytes = 0;
    static constexpr quint32 codeRomOffset = 0x5db14;
    static constexpr quint32 directoryAddress = 0x80187e00;
    static constexpr int directoryCapacity = 10;
    static constexpr quint32 reclaimedStart = 0x80187f00, reclaimedEnd = 0x8018aa70;
};
struct ClassRuntimeSizeProbe {
    quint32 totalBytes = 0;
    quint32 preCapacityBytes = 0;
    quint32 postCapacityBytes = 0;
};
ClassRuntimeSizeProbe
probeClassRuntimeSizes(const ClassData &classes, const Compiler &compiler, const QString &directory,
                       quint32 dataRomOffset, bool expandedSaves = false,
                       const ItemData *items = nullptr, CapacityRuntimeBuild *capacity = nullptr,
                       const AttackData *attacks = nullptr, const LeaderAffinity *affinity = nullptr,
                       bool customStoryFlags = false, const ConsumableTreeInput *consumableTrees = nullptr,
                       const QByteArray &missionTables = {}, const NewCampaignInput *campaign = nullptr,
                       bool wideIdleHeight = false, const MovementInput *movement = nullptr,
                       bool sceneLogic = false, bool userExtension = false,
                       bool fixPetrifiedLeader = false, bool zeroSmcHighAttack = false,
                       const QByteArray &customFlagDefaults = {},
                       const ConsumableData *consumables = nullptr, int bagCapacity = 40,
                       quint32 sortNamesKey = 0, quint32 probeRamBase = 0x80243db0U,
                       quint32 captionRomOffset = 0);
// Compile the data and its initialization/reset functions. This does not install
// runtime references or produce a playable ROM on its own.
// When ramBase == 0 and capacity == nullptr, the payload is automatically anchored
// flush at the top of 4 MiB RDRAM on a 4 KiB boundary.
ClassRuntimeBuild
buildClassRuntime(const ClassData &classes, const Compiler &compiler, const QString &directory,
                  quint32 dataRomOffset, bool expandedSaves = false,
                  const std::function<QByteArray(quint32, quint32)> &residentBuilder = {},
                  const ItemData *items = nullptr, CapacityRuntimeBuild *capacity = nullptr,
                  const AttackData *attacks = nullptr, const LeaderAffinity *affinity = nullptr,
                  bool customStoryFlags = false, const ConsumableTreeInput *consumableTrees = nullptr,
                  const QByteArray &missionTables = {}, const NewCampaignInput *campaign = nullptr,
                  bool wideIdleHeight = false, const MovementInput *movement = nullptr,
                  bool sceneLogic = false,
                  bool userExtension = false, bool fixPetrifiedLeader = false,
                  bool zeroSmcHighAttack = false, const QByteArray &customFlagDefaults = {},
                  const ConsumableData *consumables = nullptr, int bagCapacity = 40,
                  quint32 sortNamesKey = 0, quint32 ramBase = 0, quint32 ramCeiling = 0x80400000U,
                  quint32 captionRomOffset = 0);
QByteArray linkClassRuntime(const Rom &rom, const ClassRuntimeBuild &build,
                            const QByteArray &expandedPromotionSlot = {});
} // namespace lordly
