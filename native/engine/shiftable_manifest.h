#pragma once
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <optional>

namespace lordly {

struct LinkedLayout;

// Authoritative ROM manifest for shiftable-compiled bugfixes and Wave A/B rules.
// Stored at reserved z64 0x27C5C00 (after LC06UEXT at 0x27C5B00, before Reserve XP at 0x27C6000).
// Never written on untouched US Rev 0 exports.
struct ShiftableManifest {
    static constexpr quint32 descriptorOffset = 0x27C5C00U;
    static constexpr quint32 headerSize = 96U;
    static constexpr quint32 reservedEnd = 0x27C6000U;
    static constexpr quint32 inlinePayloadCapacity = reservedEnd - descriptorOffset - headerSize; // 928 bytes
    static constexpr quint32 formatVersion = 1U;

    QSet<QString> bugfixes;
    QJsonObject gameRules;          // Key -> int for shiftable-compiled game rules
    std::optional<int> experiencePercent;
    std::optional<bool> chaosCounter;
    std::optional<bool> displayLuck;
    std::optional<bool> displayAlignment;
    std::optional<bool> highAttack;
    std::optional<bool> fatigueTierHud;
    std::optional<bool> fortressSiteRemap;
    std::optional<bool> arena4mbLifetime;
    QByteArray animationOverridesTable;
    std::optional<QString> hardwareTarget;
    std::optional<int> bgmVolumePercent;
    std::optional<bool> poseBattleWide;
    std::optional<bool> poseBattleDuration;
    std::optional<int> posePrivateCount;
    std::optional<bool> poseBodyPolicies;
    QByteArray poseMappingsSha256;
    std::optional<bool> bodyHeightWide;
    std::optional<bool> bodyMarkersWide;
    std::optional<bool> bodyVisualPolicies;
    std::optional<bool> bodyConstructionPolicies;
    QByteArray visualPoliciesSha256;
    quint32 animationRoutesKey = 0;
    quint32 directDescriptorKey = 0;
    std::optional<bool> waveAAttacks;
    QJsonObject battleBgm;
    QJsonObject situationBgm;
    QJsonObject customMusic;
    QJsonObject portalSpawner;
    QJsonObject angelPromotion;
    QByteArray autoPromotionEvolution;
    QByteArray autoPromotionAttacks;
    std::optional<bool> weaponStatus;
    QJsonObject encounterRate;
    QByteArray encounterPools;
    QByteArray encounterRates;
    QByteArray encounterSlots;
    QJsonObject dayNightTransforms;
    std::optional<bool> scenarioMembers;
    std::optional<bool> trainingConstructor;
    quint32 leaderAffinityRom = 0;
    quint32 leaderAffinityAddress = 0;
    quint32 leaderAffinitySize = 0;
    QByteArray leaderAffinitySha256;
    QJsonObject consumableEffects;
    QJsonObject graduationOath;
    std::optional<bool> eventGates;
    std::optional<bool> newCampaign;
    quint32 newCampaignRom = 0;
    quint32 newCampaignSize = 0;
    std::optional<bool> sceneLogic;
    std::optional<bool> expandedEventDirectory;
    std::optional<bool> worldMapRuntime;
    quint32 campaignDataRom = 0;
    quint32 campaignDataSize = 0;
    int campaignVersion = 0;
    std::optional<bool> missionRuntime;
    std::optional<bool> stageSiteBounds;
    std::optional<bool> ovl08MarkerSafety;
    quint32 missionTitlesKey = 0;
    quint32 classFlagsKey = 0, equipSortNamesKey = 0;
    std::optional<bool> missionTables;
    std::optional<bool> battlefieldLoaders;
    std::optional<bool> promotionExpanded;
    std::optional<bool> promotionFamily;
    QByteArray promotionMasks;
    QByteArray promotionFlags;
    std::optional<bool> classRuntime;
    std::optional<bool> saveRuntime;
    std::optional<bool> customStoryFlags;
    std::optional<bool> armyCapacity;
    QSet<int> cursorBoundaryKeys;
    QJsonObject movementTypes;
    QMap<int, int> scenarioBgmTracks;
    QMap<QString, QByteArray> retailMissionTableRows;
    quint32 persuasionOffset = 0;
    quint32 persuasionSize = 0;
    quint32 persuasionTable2Offset = 0;
    quint32 persuasionTable2Size = 0;
    QStringList shiftedScopes;
    QByteArray structuralLayoutSha256; // 32 raw bytes (or empty if no shifted layout hash)
    QVector<QPair<quint32, quint32>> shiftedWriteSpans;
    quint32 overflowBootChainedTarget = 0;
    quint32 overflowRomStart = 0;
    quint32 overflowRamBase = 0;
    quint32 overflowBytes = 0;
    quint32 overflowBssBase = 0;
    quint32 overflowBssBytes = 0;
    QMap<QString, quint32> effectSymbols;
    QMap<int, QByteArray> retailOverlayDescriptors;
    QMap<quint32, QByteArray> retailGapSpans;

    quint32 payloadRomOffset = 0; // Populated by read() if spilled to tail (>= 0x2800000)
    quint32 payloadRomSize = 0;

    bool empty() const;
    bool overlapsWriteSpan(quint32 start, quint32 size) const;
    QJsonObject toJson() const;
    static ShiftableManifest fromJson(const QJsonObject &json);

    static QByteArray structuralLayoutHash(const LinkedLayout &layout);
    static std::optional<ShiftableManifest> read(const Rom &rom);
    static void write(QByteArray &image, const ShiftableManifest &manifest);
    static void remove(QByteArray &image);
    static void restoreShiftedWrites(QByteArray &image, const ShiftableManifest &manifest);
};

} // namespace lordly
