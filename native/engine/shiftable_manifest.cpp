#include "engine/shiftable_manifest.h"
#include "engine/promotion.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/shiftable_linker.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

namespace lordly {

namespace {
constexpr char kMagic[8] = {'L', 'C', 'B', 'F', '0', '0', '0', '1'};
constexpr quint32 kFlagCompressed = 1U;
} // namespace

bool ShiftableManifest::empty() const {
    return bugfixes.isEmpty() && gameRules.isEmpty() && !experiencePercent.has_value() &&
           !chaosCounter.has_value() && !displayLuck.has_value() && !displayAlignment.has_value() &&
           !highAttack.has_value() && !fatigueTierHud.has_value() && !fortressSiteRemap.has_value() &&
           !arena4mbLifetime.has_value() &&
           animationOverridesTable.isEmpty() && !bgmVolumePercent.has_value() &&
           !poseBattleWide.has_value() && !poseBattleDuration.has_value() &&
           !posePrivateCount.has_value() && !poseBodyPolicies.has_value() &&
           poseMappingsSha256.isEmpty() && !bodyHeightWide.has_value() &&
           !bodyMarkersWide.has_value() && !bodyVisualPolicies.has_value() &&
           !bodyConstructionPolicies.has_value() && visualPoliciesSha256.isEmpty() &&
           !animationRoutesKey && !directDescriptorKey && !waveAAttacks.has_value() &&
           battleBgm.isEmpty() && situationBgm.isEmpty() &&
           customMusic.isEmpty() && portalSpawner.isEmpty() && angelPromotion.isEmpty() &&
           autoPromotionEvolution.isEmpty() && autoPromotionAttacks.isEmpty() &&
           !weaponStatus.has_value() && encounterRate.isEmpty() &&
           encounterPools.isEmpty() && encounterRates.isEmpty() && encounterSlots.isEmpty() &&
           dayNightTransforms.isEmpty() && !scenarioMembers.has_value() &&
           !trainingConstructor.has_value() && !leaderAffinityRom &&
           consumableEffects.isEmpty() &&
           graduationOath.isEmpty() && !eventGates.has_value() && !newCampaign.has_value() &&
           !newCampaignRom && !sceneLogic.has_value() && !expandedEventDirectory.has_value() &&
           !worldMapRuntime.has_value() && !campaignDataRom && !missionRuntime.has_value() &&
           !stageSiteBounds.has_value() && !ovl08MarkerSafety.has_value() &&
           !classFlagsKey && !equipSortNamesKey && !missionTitlesKey && !missionTables.has_value() && !battlefieldLoaders.has_value() &&
           !promotionExpanded.has_value() && !promotionFamily.has_value() &&
           promotionMasks.isEmpty() && promotionFlags.isEmpty() &&
           !classRuntime.has_value() && !saveRuntime.has_value() && !customStoryFlags.has_value() &&
           !armyCapacity.has_value() &&
           cursorBoundaryKeys.isEmpty() && movementTypes.isEmpty() &&
           scenarioBgmTracks.isEmpty() && retailMissionTableRows.isEmpty() &&
           !persuasionOffset && !persuasionTable2Offset &&
           shiftedScopes.isEmpty();
}

bool ShiftableManifest::overlapsWriteSpan(quint32 start, quint32 size) const {
    if (!size)
        return false;
    const quint64 end = quint64(start) + size;
    for (const auto &[off, sz] : shiftedWriteSpans)
        if (sz && quint64(start) < quint64(off) + sz && quint64(off) < end)
            return true;
    return false;
}

QJsonObject ShiftableManifest::toJson() const {
    QStringList sortedFixes = bugfixes.values();
    sortedFixes.sort();
    QStringList sortedScopes = shiftedScopes;
    sortedScopes.sort();
    QJsonObject obj{{"version", int(formatVersion)}};
    if (!sortedFixes.isEmpty())
        obj["bugfixes"] = QJsonArray::fromStringList(sortedFixes);
    if (!gameRules.isEmpty())
        obj["gameRules"] = gameRules;
    if (experiencePercent.has_value())
        obj["experiencePercent"] = *experiencePercent;
    if (chaosCounter.has_value())
        obj["chaosCounter"] = *chaosCounter;
    if (displayLuck.has_value())
        obj["displayLuck"] = *displayLuck;
    if (displayAlignment.has_value())
        obj["displayAlignment"] = *displayAlignment;
    if (highAttack.has_value())
        obj["highAttack"] = *highAttack;
    if (fatigueTierHud.has_value())
        obj["fatigueTierHud"] = *fatigueTierHud;
    if (fortressSiteRemap.has_value())
        obj["fortressSiteRemap"] = *fortressSiteRemap;
    if (arena4mbLifetime.has_value())
        obj["arena4mbLifetime"] = *arena4mbLifetime;
    if (!animationOverridesTable.isEmpty())
        obj["animationOverridesTable"] = QString::fromLatin1(animationOverridesTable.toHex());
    if (hardwareTarget.has_value())
        obj["hardwareTarget"] = *hardwareTarget;
    if (bgmVolumePercent.has_value())
        obj["bgmVolumePercent"] = *bgmVolumePercent;
    if (poseBattleWide.has_value())
        obj["poseBattleWide"] = *poseBattleWide;
    if (poseBattleDuration.has_value())
        obj["poseBattleDuration"] = *poseBattleDuration;
    if (posePrivateCount.has_value())
        obj["posePrivateCount"] = *posePrivateCount;
    if (poseBodyPolicies.has_value())
        obj["poseBodyPolicies"] = *poseBodyPolicies;
    if (!poseMappingsSha256.isEmpty())
        obj["poseMappingsSha256"] = QString::fromLatin1(poseMappingsSha256.toHex());
    if (bodyHeightWide.has_value())
        obj["bodyHeightWide"] = *bodyHeightWide;
    if (bodyMarkersWide.has_value())
        obj["bodyMarkersWide"] = *bodyMarkersWide;
    if (bodyVisualPolicies.has_value())
        obj["bodyVisualPolicies"] = *bodyVisualPolicies;
    if (bodyConstructionPolicies.has_value())
        obj["bodyConstructionPolicies"] = *bodyConstructionPolicies;
    if (!visualPoliciesSha256.isEmpty())
        obj["visualPoliciesSha256"] = QString::fromLatin1(visualPoliciesSha256.toHex());
    if (animationRoutesKey)
        obj["animationRoutesKey"] = qint64(animationRoutesKey);
    if (directDescriptorKey)
        obj["directDescriptorKey"] = qint64(directDescriptorKey);
    if (waveAAttacks.has_value())
        obj["waveAAttacks"] = *waveAAttacks;
    if (!battleBgm.isEmpty())
        obj["battleBgm"] = battleBgm;
    if (!situationBgm.isEmpty())
        obj["situationBgm"] = situationBgm;
    if (!customMusic.isEmpty())
        obj["customMusic"] = customMusic;
    if (!portalSpawner.isEmpty())
        obj["portalSpawner"] = portalSpawner;
    if (!angelPromotion.isEmpty())
        obj["angelPromotion"] = angelPromotion;
    if (!autoPromotionEvolution.isEmpty())
        obj["autoPromotionEvolution"] = QString::fromLatin1(autoPromotionEvolution.toHex());
    if (!autoPromotionAttacks.isEmpty())
        obj["autoPromotionAttacks"] = QString::fromLatin1(autoPromotionAttacks.toHex());
    if (weaponStatus.has_value())
        obj["weaponStatus"] = *weaponStatus;
    if (!encounterRate.isEmpty())
        obj["encounterRate"] = encounterRate;
    if (!encounterPools.isEmpty())
        obj["encounterPools"] = QString::fromLatin1(encounterPools.toHex());
    if (!encounterRates.isEmpty())
        obj["encounterRates"] = QString::fromLatin1(encounterRates.toHex());
    if (!encounterSlots.isEmpty())
        obj["encounterSlots"] = QString::fromLatin1(encounterSlots.toHex());
    if (!dayNightTransforms.isEmpty())
        obj["dayNightTransforms"] = dayNightTransforms;
    if (scenarioMembers.has_value())
        obj["scenarioMembers"] = *scenarioMembers;
    if (trainingConstructor.has_value())
        obj["trainingConstructor"] = *trainingConstructor;
    if (leaderAffinityRom) {
        obj["leaderAffinityRom"] = qint64(leaderAffinityRom);
        obj["leaderAffinityAddress"] = qint64(leaderAffinityAddress);
        obj["leaderAffinitySize"] = qint64(leaderAffinitySize);
        if (!leaderAffinitySha256.isEmpty())
            obj["leaderAffinitySha256"] = QString::fromLatin1(leaderAffinitySha256.toHex());
    }
    if (!consumableEffects.isEmpty())
        obj["consumableEffects"] = consumableEffects;
    if (!graduationOath.isEmpty())
        obj["graduationOath"] = graduationOath;
    if (eventGates.has_value())
        obj["eventGates"] = *eventGates;
    if (newCampaign.has_value())
        obj["newCampaign"] = *newCampaign;
    if (newCampaignRom && newCampaignSize) {
        obj["newCampaignRom"] = qint64(newCampaignRom);
        obj["newCampaignSize"] = qint64(newCampaignSize);
    }
    if (sceneLogic.has_value())
        obj["sceneLogic"] = *sceneLogic;
    if (expandedEventDirectory.has_value())
        obj["expandedEventDirectory"] = *expandedEventDirectory;
    if (worldMapRuntime.has_value())
        obj["worldMapRuntime"] = *worldMapRuntime;
    if (campaignDataRom && campaignDataSize) {
        obj["campaignDataRom"] = qint64(campaignDataRom);
        obj["campaignDataSize"] = qint64(campaignDataSize);
        if (campaignVersion)
            obj["campaignVersion"] = campaignVersion;
    }
    if (missionRuntime.has_value())
        obj["missionRuntime"] = *missionRuntime;
    if (stageSiteBounds.has_value())
        obj["stageSiteBounds"] = *stageSiteBounds;
    if (ovl08MarkerSafety.has_value())
        obj["ovl08MarkerSafety"] = *ovl08MarkerSafety;
    if (classFlagsKey) obj["classFlagsKey"] = qint64(classFlagsKey);
    if (equipSortNamesKey) obj["equipSortNamesKey"] = qint64(equipSortNamesKey);
    if (missionTitlesKey)
        obj["missionTitlesKey"] = qint64(missionTitlesKey);
    if (missionTables.has_value())
        obj["missionTables"] = *missionTables;
    if (battlefieldLoaders.has_value())
        obj["battlefieldLoaders"] = *battlefieldLoaders;
    if (promotionExpanded.has_value())
        obj["promotionExpanded"] = *promotionExpanded;
    if (promotionFamily.has_value())
        obj["promotionFamily"] = *promotionFamily;
    if (!promotionMasks.isEmpty())
        obj["promotionMasks"] = QString::fromLatin1(promotionMasks.toHex());
    if (!promotionFlags.isEmpty())
        obj["promotionFlags"] = QString::fromLatin1(promotionFlags.toHex());
    if (classRuntime.has_value())
        obj["classRuntime"] = *classRuntime;
    if (saveRuntime.has_value())
        obj["saveRuntime"] = *saveRuntime;
    if (customStoryFlags.has_value())
        obj["customStoryFlags"] = *customStoryFlags;
    if (armyCapacity.has_value())
        obj["armyCapacity"] = *armyCapacity;
    if (!cursorBoundaryKeys.isEmpty()) {
        QList<int> sortedKeys = cursorBoundaryKeys.values();
        std::sort(sortedKeys.begin(), sortedKeys.end());
        QJsonArray arr;
        for (const int k : sortedKeys)
            arr.append(k);
        obj["cursorBoundaryKeys"] = arr;
    }
    if (!movementTypes.isEmpty())
        obj["movementTypes"] = movementTypes;
    if (!scenarioBgmTracks.isEmpty()) {
        QJsonObject tracks;
        for (auto it = scenarioBgmTracks.cbegin(); it != scenarioBgmTracks.cend(); ++it)
            tracks[QString::number(it.key())] = it.value();
        obj["scenarioBgmTracks"] = tracks;
    }
    if (!retailMissionTableRows.isEmpty()) {
        QJsonObject rows;
        for (auto it = retailMissionTableRows.cbegin(); it != retailMissionTableRows.cend(); ++it)
            rows[it.key()] = QString::fromLatin1(it.value().toHex());
        obj["retailMissionTableRows"] = rows;
    }
    if (persuasionOffset && persuasionSize) {
        obj["persuasionOffset"] = qint64(persuasionOffset);
        obj["persuasionSize"] = qint64(persuasionSize);
    }
    if (persuasionTable2Offset && persuasionTable2Size) {
        obj["persuasionTable2Offset"] = qint64(persuasionTable2Offset);
        obj["persuasionTable2Size"] = qint64(persuasionTable2Size);
    }
    if (!sortedScopes.isEmpty())
        obj["shiftedScopes"] = QJsonArray::fromStringList(sortedScopes);
    if (!shiftedWriteSpans.isEmpty()) {
        QJsonArray spans;
        for (const auto &[off, sz] : shiftedWriteSpans)
            spans.append(QJsonArray{qint64(off), qint64(sz)});
        obj["shiftedWriteSpans"] = spans;
    }
    if (overflowBootChainedTarget)
        obj["overflowBootChainedTarget"] = qint64(overflowBootChainedTarget);
    if (overflowBytes) {
        obj["overflowRomStart"] = qint64(overflowRomStart);
        obj["overflowRamBase"] = qint64(overflowRamBase);
        obj["overflowBytes"] = qint64(overflowBytes);
    }
    if (overflowBssBytes) {
        obj["overflowBssBase"] = qint64(overflowBssBase);
        obj["overflowBssBytes"] = qint64(overflowBssBytes);
    }
    if (!effectSymbols.isEmpty()) {
        QJsonObject syms;
        for (auto it = effectSymbols.cbegin(); it != effectSymbols.cend(); ++it)
            syms[it.key()] = qint64(it.value());
        obj["effectSymbols"] = syms;
    }
    if (!retailOverlayDescriptors.isEmpty()) {
        QJsonObject descs;
        for (auto it = retailOverlayDescriptors.cbegin(); it != retailOverlayDescriptors.cend(); ++it)
            descs[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
        obj["retailOverlayDescriptors"] = descs;
    }
    if (!retailGapSpans.isEmpty()) {
        QJsonObject gaps;
        for (auto it = retailGapSpans.cbegin(); it != retailGapSpans.cend(); ++it)
            gaps[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
        obj["retailGapSpans"] = gaps;
    }
    return obj;
}

ShiftableManifest ShiftableManifest::fromJson(const QJsonObject &json) {
    if (json["version"].toInt() != int(formatVersion))
        throw Error("Unsupported LCBF0001 manifest version");
    ShiftableManifest out;
    for (const auto &v : json["bugfixes"].toArray())
        out.bugfixes.insert(v.toString());
    if (json["gameRules"].isObject())
        out.gameRules = json["gameRules"].toObject();
    if (json.contains("experiencePercent"))
        out.experiencePercent = json["experiencePercent"].toInt();
    if (json.contains("chaosCounter"))
        out.chaosCounter = json["chaosCounter"].toBool();
    if (json.contains("displayLuck"))
        out.displayLuck = json["displayLuck"].toBool();
    if (json.contains("displayAlignment"))
        out.displayAlignment = json["displayAlignment"].toBool();
    if (json.contains("highAttack"))
        out.highAttack = json["highAttack"].toBool();
    if (json.contains("fatigueTierHud"))
        out.fatigueTierHud = json["fatigueTierHud"].toBool();
    if (json.contains("fortressSiteRemap"))
        out.fortressSiteRemap = json["fortressSiteRemap"].toBool();
    if (json.contains("arena4mbLifetime"))
        out.arena4mbLifetime = json["arena4mbLifetime"].toBool();
    if (json.contains("animationOverridesTable"))
        out.animationOverridesTable =
            QByteArray::fromHex(json["animationOverridesTable"].toString().toLatin1());
    if (json.contains("hardwareTarget"))
        out.hardwareTarget = json["hardwareTarget"].toString();
    if (json.contains("bgmVolumePercent"))
        out.bgmVolumePercent = json["bgmVolumePercent"].toInt();
    if (json.contains("poseBattleWide"))
        out.poseBattleWide = json["poseBattleWide"].toBool();
    if (json.contains("poseBattleDuration"))
        out.poseBattleDuration = json["poseBattleDuration"].toBool();
    if (json.contains("posePrivateCount"))
        out.posePrivateCount = json["posePrivateCount"].toInt();
    if (json.contains("poseBodyPolicies"))
        out.poseBodyPolicies = json["poseBodyPolicies"].toBool();
    if (json.contains("poseMappingsSha256"))
        out.poseMappingsSha256 = QByteArray::fromHex(json["poseMappingsSha256"].toString().toLatin1());
    if (json.contains("bodyHeightWide"))
        out.bodyHeightWide = json["bodyHeightWide"].toBool();
    if (json.contains("bodyMarkersWide"))
        out.bodyMarkersWide = json["bodyMarkersWide"].toBool();
    if (json.contains("bodyVisualPolicies"))
        out.bodyVisualPolicies = json["bodyVisualPolicies"].toBool();
    if (json.contains("bodyConstructionPolicies"))
        out.bodyConstructionPolicies = json["bodyConstructionPolicies"].toBool();
    if (json.contains("visualPoliciesSha256"))
        out.visualPoliciesSha256 = QByteArray::fromHex(json["visualPoliciesSha256"].toString().toLatin1());
    if (json.contains("animationRoutesKey"))
        out.animationRoutesKey = quint32(json["animationRoutesKey"].toInteger());
    if (json.contains("directDescriptorKey"))
        out.directDescriptorKey = quint32(json["directDescriptorKey"].toInteger());
    if (json.contains("waveAAttacks"))
        out.waveAAttacks = json["waveAAttacks"].toBool();
    if (json["battleBgm"].isObject())
        out.battleBgm = json["battleBgm"].toObject();
    if (json["situationBgm"].isObject())
        out.situationBgm = json["situationBgm"].toObject();
    if (json["customMusic"].isObject())
        out.customMusic = json["customMusic"].toObject();
    if (json["portalSpawner"].isObject())
        out.portalSpawner = json["portalSpawner"].toObject();
    if (json["angelPromotion"].isObject())
        out.angelPromotion = json["angelPromotion"].toObject();
    if (json.contains("autoPromotionEvolution"))
        out.autoPromotionEvolution =
            QByteArray::fromHex(json["autoPromotionEvolution"].toString().toLatin1());
    if (json.contains("autoPromotionAttacks"))
        out.autoPromotionAttacks =
            QByteArray::fromHex(json["autoPromotionAttacks"].toString().toLatin1());
    if (json.contains("weaponStatus"))
        out.weaponStatus = json["weaponStatus"].toBool();
    if (json["encounterRate"].isObject())
        out.encounterRate = json["encounterRate"].toObject();
    if (json.contains("encounterPools"))
        out.encounterPools = QByteArray::fromHex(json["encounterPools"].toString().toLatin1());
    if (json.contains("encounterRates"))
        out.encounterRates = QByteArray::fromHex(json["encounterRates"].toString().toLatin1());
    if (json.contains("encounterSlots"))
        out.encounterSlots = QByteArray::fromHex(json["encounterSlots"].toString().toLatin1());
    if (json["dayNightTransforms"].isObject())
        out.dayNightTransforms = json["dayNightTransforms"].toObject();
    if (json.contains("scenarioMembers"))
        out.scenarioMembers = json["scenarioMembers"].toBool();
    if (json.contains("trainingConstructor"))
        out.trainingConstructor = json["trainingConstructor"].toBool();
    if (json.contains("leaderAffinityRom"))
        out.leaderAffinityRom = quint32(json["leaderAffinityRom"].toInteger());
    if (json.contains("leaderAffinityAddress"))
        out.leaderAffinityAddress = quint32(json["leaderAffinityAddress"].toInteger());
    if (json.contains("leaderAffinitySize"))
        out.leaderAffinitySize = quint32(json["leaderAffinitySize"].toInteger());
    if (json.contains("leaderAffinitySha256"))
        out.leaderAffinitySha256 = QByteArray::fromHex(json["leaderAffinitySha256"].toString().toLatin1());
    if (json["consumableEffects"].isObject())
        out.consumableEffects = json["consumableEffects"].toObject();
    if (json["graduationOath"].isObject())
        out.graduationOath = json["graduationOath"].toObject();
    if (json.contains("eventGates"))
        out.eventGates = json["eventGates"].toBool();
    if (json.contains("newCampaign"))
        out.newCampaign = json["newCampaign"].toBool();
    if (json.contains("newCampaignRom"))
        out.newCampaignRom = quint32(json["newCampaignRom"].toInteger());
    if (json.contains("newCampaignSize"))
        out.newCampaignSize = quint32(json["newCampaignSize"].toInteger());
    if (json.contains("sceneLogic"))
        out.sceneLogic = json["sceneLogic"].toBool();
    if (json.contains("expandedEventDirectory"))
        out.expandedEventDirectory = json["expandedEventDirectory"].toBool();
    if (json.contains("worldMapRuntime"))
        out.worldMapRuntime = json["worldMapRuntime"].toBool();
    if (json.contains("campaignDataRom"))
        out.campaignDataRom = quint32(json["campaignDataRom"].toInteger());
    if (json.contains("campaignDataSize"))
        out.campaignDataSize = quint32(json["campaignDataSize"].toInteger());
    if (json.contains("campaignVersion"))
        out.campaignVersion = json["campaignVersion"].toInt();
    if (json.contains("missionRuntime"))
        out.missionRuntime = json["missionRuntime"].toBool();
    if (json.contains("stageSiteBounds"))
        out.stageSiteBounds = json["stageSiteBounds"].toBool();
    if (json.contains("ovl08MarkerSafety"))
        out.ovl08MarkerSafety = json["ovl08MarkerSafety"].toBool();
    out.classFlagsKey = quint32(json["classFlagsKey"].toInteger());
    out.equipSortNamesKey = quint32(json["equipSortNamesKey"].toInteger());
    if (json.contains("missionTitlesKey"))
        out.missionTitlesKey = quint32(json["missionTitlesKey"].toInteger());
    if (json.contains("missionTables"))
        out.missionTables = json["missionTables"].toBool();
    if (json.contains("battlefieldLoaders"))
        out.battlefieldLoaders = json["battlefieldLoaders"].toBool();
    if (json.contains("promotionExpanded"))
        out.promotionExpanded = json["promotionExpanded"].toBool();
    if (json.contains("promotionFamily"))
        out.promotionFamily = json["promotionFamily"].toBool();
    if (json.contains("promotionMasks"))
        out.promotionMasks = QByteArray::fromHex(json["promotionMasks"].toString().toLatin1());
    if (json.contains("promotionFlags"))
        out.promotionFlags = QByteArray::fromHex(json["promotionFlags"].toString().toLatin1());
    if (json.contains("classRuntime"))
        out.classRuntime = json["classRuntime"].toBool();
    if (json.contains("saveRuntime"))
        out.saveRuntime = json["saveRuntime"].toBool();
    if (json.contains("customStoryFlags"))
        out.customStoryFlags = json["customStoryFlags"].toBool();
    if (json.contains("armyCapacity"))
        out.armyCapacity = json["armyCapacity"].toBool();
    for (const auto &v : json["cursorBoundaryKeys"].toArray())
        out.cursorBoundaryKeys.insert(v.toInt());
    if (json["movementTypes"].isObject())
        out.movementTypes = json["movementTypes"].toObject();
    if (json["scenarioBgmTracks"].isObject()) {
        const auto tracks = json["scenarioBgmTracks"].toObject();
        for (auto it = tracks.begin(); it != tracks.end(); ++it)
            out.scenarioBgmTracks.insert(it.key().toInt(), it.value().toInt());
    }
    if (json["retailMissionTableRows"].isObject()) {
        const auto rows = json["retailMissionTableRows"].toObject();
        for (auto it = rows.begin(); it != rows.end(); ++it)
            out.retailMissionTableRows.insert(
                it.key(), QByteArray::fromHex(it.value().toString().toLatin1()));
    }
    if (json.contains("persuasionOffset"))
        out.persuasionOffset = quint32(json["persuasionOffset"].toInteger());
    if (json.contains("persuasionSize"))
        out.persuasionSize = quint32(json["persuasionSize"].toInteger());
    if (json.contains("persuasionTable2Offset"))
        out.persuasionTable2Offset = quint32(json["persuasionTable2Offset"].toInteger());
    if (json.contains("persuasionTable2Size"))
        out.persuasionTable2Size = quint32(json["persuasionTable2Size"].toInteger());
    for (const auto &v : json["shiftedScopes"].toArray())
        out.shiftedScopes.append(v.toString());
    for (const auto &v : json["shiftedWriteSpans"].toArray()) {
        const auto pair = v.toArray();
        if (pair.size() == 2)
            out.shiftedWriteSpans.append({quint32(pair[0].toInteger()), quint32(pair[1].toInteger())});
    }
    if (json.contains("overflowBootChainedTarget"))
        out.overflowBootChainedTarget = quint32(json["overflowBootChainedTarget"].toInteger());
    if (json.contains("overflowRomStart"))
        out.overflowRomStart = quint32(json["overflowRomStart"].toInteger());
    if (json.contains("overflowRamBase"))
        out.overflowRamBase = quint32(json["overflowRamBase"].toInteger());
    if (json.contains("overflowBytes"))
        out.overflowBytes = quint32(json["overflowBytes"].toInteger());
    if (json.contains("overflowBssBase"))
        out.overflowBssBase = quint32(json["overflowBssBase"].toInteger());
    if (json.contains("overflowBssBytes"))
        out.overflowBssBytes = quint32(json["overflowBssBytes"].toInteger());
    if (json["effectSymbols"].isObject()) {
        const auto syms = json["effectSymbols"].toObject();
        for (auto it = syms.begin(); it != syms.end(); ++it)
            out.effectSymbols.insert(it.key(), quint32(it.value().toInteger()));
    }
    if (json["retailOverlayDescriptors"].isObject()) {
        const auto descs = json["retailOverlayDescriptors"].toObject();
        for (auto it = descs.begin(); it != descs.end(); ++it)
            out.retailOverlayDescriptors.insert(it.key().toInt(), QByteArray::fromHex(it.value().toString().toLatin1()));
    }
    if (json["retailGapSpans"].isObject()) {
        const auto gaps = json["retailGapSpans"].toObject();
        for (auto it = gaps.begin(); it != gaps.end(); ++it)
            out.retailGapSpans.insert(quint32(it.key().toUInt()), QByteArray::fromHex(it.value().toString().toLatin1()));
    }
    return out;
}

QByteArray ShiftableManifest::structuralLayoutHash(const LinkedLayout &layout) {
    auto json = layout.toJson();
    json.remove("candidateSha256");
    return QByteArray::fromHex(sha256(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

std::optional<ShiftableManifest> ShiftableManifest::read(const Rom &rom) {
    const auto &b = rom.bytes();
    if (b.size() < qsizetype(descriptorOffset + headerSize) ||
        b.mid(qsizetype(descriptorOffset), 8) != QByteArray(kMagic, 8))
        return std::nullopt;
    const auto h = b.mid(qsizetype(descriptorOffset), qsizetype(headerSize));
    if (u32(h, 8) != formatVersion || crc32(h.first(92)) != u32(h, 92))
        throw Error("LCBF0001 shiftable manifest header checksum failed");
    const quint32 payloadOffset = u32(h, 12);
    const quint32 payloadSize = u32(h, 16);
    const quint32 flags = u32(h, 20);
    const quint32 expectedCrc = u32(h, 24);
    const QByteArray layoutHash = h.mid(28, 32);
    const QByteArray expectedSha = h.mid(60, 32);
    if (!payloadSize || payloadSize > 1024U * 1024U)
        throw Error("Invalid LCBF0001 shiftable manifest payload size");
    const bool isInline = (payloadOffset == descriptorOffset + headerSize);
    if (isInline) {
        if (payloadSize > inlinePayloadCapacity)
            throw Error("Inline LCBF0001 payload exceeds reserved slot");
    } else {
        if ((payloadOffset & 15U) || payloadOffset < 0x2800000U ||
            quint64(payloadOffset) + payloadSize > quint64(b.size()))
            throw Error("Spilled LCBF0001 payload is outside cartridge bounds");
    }
    const QByteArray raw = b.mid(qsizetype(payloadOffset), qsizetype(payloadSize));
    if (crc32(raw) != expectedCrc || QByteArray::fromHex(sha256(raw)) != expectedSha)
        throw Error("LCBF0001 shiftable manifest payload checksum failed");
    const QByteArray jsonBytes = (flags & kFlagCompressed) ? qUncompress(raw) : raw;
    if (jsonBytes.isEmpty())
        throw Error("Failed to decompress LCBF0001 shiftable manifest");
    const auto doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject())
        throw Error("Malformed LCBF0001 shiftable manifest JSON");
    auto manifest = fromJson(doc.object());
    manifest.structuralLayoutSha256 = layoutHash;
    if (!isInline) {
        manifest.payloadRomOffset = payloadOffset;
        manifest.payloadRomSize = (payloadSize + 15U) & ~15U;
    }
    return manifest;
}

void ShiftableManifest::remove(QByteArray &image) {
    if (image.size() < qsizetype(reservedEnd))
        return;
    if (image.mid(qsizetype(descriptorOffset), 8) != QByteArray(kMagic, 8))
        return;
    quint32 tailStart = 0, tailSize = 0;
    const auto h = image.mid(qsizetype(descriptorOffset), qsizetype(headerSize));
    if (crc32(h.first(92)) == u32(h, 92)) {
        const quint32 payloadOffset = u32(h, 12);
        const quint32 payloadSize = u32(h, 16);
        const quint32 padded = (payloadSize + 15U) & ~15U;
        if (payloadOffset >= 0x2800000U && quint64(payloadOffset) + padded <= quint64(image.size())) {
            image.replace(qsizetype(payloadOffset), qsizetype(padded), QByteArray(qsizetype(padded), char(-1)));
            tailStart = payloadOffset;
            tailSize = padded;
        }
    }
    image.replace(qsizetype(descriptorOffset), qsizetype(reservedEnd - descriptorOffset),
                  QByteArray(qsizetype(reservedEnd - descriptorOffset), char(-1)));
    if (tailStart && quint64(tailStart) + tailSize == quint64(image.size()))
        image.truncate(qsizetype(tailStart));
}

void ShiftableManifest::restoreShiftedWrites(QByteArray &image, const ShiftableManifest &manifest) {
    QVector<QPair<quint32, quint32>> tailSpans;
    for (const auto &[off, sz] : manifest.shiftedWriteSpans) {
        if (!sz || quint64(off) + sz > quint64(image.size()))
            continue;
        if (off >= 0x2800000U) {
            image.replace(qsizetype(off), qsizetype(sz), QByteArray(qsizetype(sz), char(-1)));
            tailSpans.append({off, sz});
        } else if (off == 0x25A8U && sz == 4U && manifest.overflowBootChainedTarget) {
            put32(image, 0x25A8, 0x0C000000U | ((manifest.overflowBootChainedTarget >> 2) & 0x03FFFFFFU));
        } else if (off == 0x34f70U && sz == 144U) {
            image.replace(qsizetype(off), qsizetype(sz), QByteArray(qsizetype(sz), 0));
        } else if (off >= 0x387c0U && off < 0x387c0U + 40U * 32U && ((off - 0x387c0U) % 40U) == 0 && sz == 40U) {
            const int ovlId = int((off - 0x387c0U) / 40U);
            if (manifest.retailOverlayDescriptors.contains(ovlId) &&
                manifest.retailOverlayDescriptors.value(ovlId).size() == 40)
                image.replace(qsizetype(off), 40, manifest.retailOverlayDescriptors.value(ovlId));
        } else {
            restoreAcceptedRomRange(image, off, sz);
        }
    }
    for (auto it = manifest.retailGapSpans.cbegin(); it != manifest.retailGapSpans.cend(); ++it) {
        if (quint64(it.key()) + quint64(it.value().size()) <= quint64(image.size()))
            image.replace(qsizetype(it.key()), it.value().size(), it.value());
    }
    for (auto it = manifest.scenarioBgmTracks.cbegin(); it != manifest.scenarioBgmTracks.cend(); ++it) {
        if (it.key() >= 0 && it.key() < 67 && 0x13c550 + it.key() * 12 + 8 <= image.size())
            put8(image, 0x13c550 + it.key() * 12 + 7, quint8(it.value()));
    }
    if (!manifest.retailMissionTableRows.isEmpty()) {
        struct TableMeta { int base, width, count; };
        constexpr TableMeta metas[4] = {
            {0x654a0, 9, 69}, {0x13c550, 12, 67}, {0x13c874, 4, 67}, {0x13c980, 12, 67}
        };
        for (auto it = manifest.retailMissionTableRows.cbegin();
             it != manifest.retailMissionTableRows.cend(); ++it) {
            const auto parts = it.key().split(':');
            if (parts.size() != 2) continue;
            bool okT = false, okK = false;
            const int tableIdx = parts[0].toInt(&okT);
            const int key = parts[1].toInt(&okK);
            if (!okT || !okK || tableIdx < 0 || tableIdx > 3) continue;
            const auto &m = metas[tableIdx];
            if (key < 0 || key >= m.count || it.value().size() != m.width) continue;
            const qsizetype off = qsizetype(m.base) + qsizetype(key) * m.width;
            if (off + m.width <= image.size())
                image.replace(off, m.width, it.value());
        }
    }
    remove(image);
    std::sort(tailSpans.begin(), tailSpans.end(),
              [](const auto &a, const auto &b) {
                  return quint64(a.first) + a.second > quint64(b.first) + b.second;
              });
    for (const auto &[off, sz] : std::as_const(tailSpans)) {
        if (quint64(off) + sz == quint64(image.size()))
            image.truncate(qsizetype(off));
    }
}

void ShiftableManifest::write(QByteArray &image, const ShiftableManifest &manifest) {
    if (image.size() < qsizetype(reservedEnd))
        throw Error("ROM image is too small for LCBF0001 manifest slot");
    remove(image);
    if (manifest.empty())
        return;
    const QByteArray jsonBytes = QJsonDocument(manifest.toJson()).toJson(QJsonDocument::Compact);
    const QByteArray compressed = qCompress(jsonBytes, 9);
    const bool useCompressed = !compressed.isEmpty() && compressed.size() < jsonBytes.size();
    const QByteArray payload = useCompressed ? compressed : jsonBytes;
    const quint32 flags = useCompressed ? kFlagCompressed : 0U;
    quint32 payloadOffset = descriptorOffset + headerSize;
    if (quint32(payload.size()) <= inlinePayloadCapacity) {
        image.replace(qsizetype(payloadOffset), payload.size(), payload);
    } else {
        while (image.size() % 16)
            image.append(char(-1));
        payloadOffset = quint32(image.size());
        const quint32 padded = (quint32(payload.size()) + 15U) & ~15U;
        if (quint64(payloadOffset) + padded > 0x04000000ULL)
            throw Error("LCBF0001 manifest payload exceeds 64 MiB cartridge ceiling");
        image.append(payload);
        if (padded > quint32(payload.size()))
            image.append(QByteArray(qsizetype(padded - quint32(payload.size())), char(-1)));
    }
    QByteArray h(qsizetype(headerSize), 0);
    h.replace(0, 8, QByteArray(kMagic, 8));
    put32(h, 8, formatVersion);
    put32(h, 12, payloadOffset);
    put32(h, 16, quint32(payload.size()));
    put32(h, 20, flags);
    put32(h, 24, crc32(payload));
    if (manifest.structuralLayoutSha256.size() == 32)
        h.replace(28, 32, manifest.structuralLayoutSha256);
    h.replace(60, 32, QByteArray::fromHex(sha256(payload)));
    put32(h, 92, crc32(h.first(92)));
    image.replace(qsizetype(descriptorOffset), qsizetype(headerSize), h);
}

} // namespace lordly
