#include "rebuild/training_runtime.h"
#include "rebuild/rebuild_pipeline.h"
#include "rebuild/tu_patch_compiler.h"
#include "engine/action_text.h"
#include "engine/animation_routes.h"
#include "engine/art_resource_links.h"
#include "engine/battlefield_clone.h"
#include "engine/body_markers.h"
#include "engine/body_selection.h"
#include "engine/body_visual_policy.h"
#include "engine/class_data.h"
#include "engine/class_text.h"
#include "engine/consumable_data.h"
#include "engine/consumable_tree.h"
#include "engine/cursor_boundary.h"
#include "engine/deleted_content.h"
#include "engine/dialogue_resources.h"
#include "engine/event_authoring.h"
#include "engine/item_data.h"
#include "engine/leader_affinity.h"
#include "engine/location_text.h"
#include "engine/mission_runtime.h"
#include "engine/mission_tables.h"
#include "engine/pose_runtime.h"
#include "engine/project.h"
#include "engine/retail_event_gate.h"
#include "engine/rom.h"
#include "engine/shiftable_manifest.h"
#include "engine/scenario_battlefields.h"
#include "engine/scenario_member_runtime.h"
#include "engine/scene_program_resources.h"
#include "engine/shop_runtime.h"
#include "engine/squad_members.h"
#include "engine/status_rules.h"
#include "engine/user_extension.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/attack_runtime.h"
#include "rebuild/body_markers.h"
#include "rebuild/body_selection.h"
#include "rebuild/body_visual_policy.h"
#include "rebuild/bugfix_transforms.h"
#include "rebuild/campaign.h"
#include "rebuild/capacity_runtime.h"
#include "rebuild/class_runtime.h"
#include "rebuild/compiler.h"
#include "rebuild/creature_rewards.h"
#include "rebuild/custom_encounters.h"
#include "rebuild/day_night_runtime.h"
#include "engine/display_tool.h"
#include "engine/goth_runtime.h"
#include "engine/tool_artwork.h"
#include "rebuild/elf_linker.h"
#include "rebuild/encounter_owners.h"
#include "rebuild/export_contracts.h"
#include "rebuild/export_plan.h"
#include "rebuild/high_attack.h"
#include "rebuild/mission_runtime.h"
#include "rebuild/new_campaign_runtime.h"
#include "rebuild/persuasion.h"
#include "rebuild/pose_runtime.h"
#include "engine/expanded_promotion_resource.h"
#include "rebuild/retail_event_gate_runtime.h"
#include "rebuild/scenario_members.h"
#include "rebuild/scenario_rates.h"
#include "rebuild/scene_logic.h"
#include "rebuild/shop_runtime.h"
#include "rebuild/user_patches.h"
#include "rebuild/shiftable_composer.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/shiftable_wave_a.h"
#include "rebuild/weapon_types.h"
#include <QByteArray>
#include <QChar>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtTypes>
#include <algorithm>
#include <exception>
#include <functional>
#include <optional>
#include <utility>

namespace lordly {
namespace {
class BuildReporter {
  public:
    BuildReporter(const BuildProgressCallback &callback, const QStringList &report)
        : callback_(callback), report_(report) {}
    void stage(int index, const QString &title) {
        activity({}); // Deliver the previous stage's remaining report first.
        state_ = {index, title, {}, {}};
        send({title});
    }
    void activity(const QString &text, int completed = 0, int total = 0) {
        QStringList messages;
        while (reported_ < report_.size())
            messages << report_[reported_++];
        if (!text.isEmpty()) {
            if (state_.activity != text || (total > 0 && completed == 0))
                messages << text;
            state_.activity = text;
            state_.completed = completed;
            state_.total = total;
        }
        if (!messages.isEmpty() || !text.isEmpty())
            send(messages);
    }
    void verified() {
        activity({});
        state_.activity = "ROM checks passed";
        state_.completed = state_.total = 1;
        send({state_.activity});
    }

  private:
    void send(const QStringList &messages) {
        if (!callback_)
            return;
        state_.messages = messages;
        callback_(state_);
    }
    const BuildProgressCallback &callback_;
    const QStringList &report_;
    qsizetype reported_ = 0;
    BuildProgress state_;
};

// ExportPlan defers all actions until run(). Keep their shared inputs and
// placements alive for exactly one rebuild, including the final readback.
class RebuildPipeline {
  public:
    RebuildPipeline(Project &project, Compiler &compiler, const QString &directory,
                    BuildResult &result, BuildReporter &reporter)
        : p(project), compiler(compiler), directory(directory), result(result), reporter(reporter),
          exportPlan(p.rom().bytes()) {}

    void run(QJsonArray *stepInventory, ShiftableFeatureConstraints *activeFeatures);

  private:
    void prepareProject();
    void validateRecords();
    void prepareClasses();
    void prepareRuntime();
    void addRecordsAndDescriptions();
    void addEncountersAndExperience();
    void addItemsAndPromotion();
    void addClassRuntime();
    void addScenariosAndStory();
    void addArtworkAndAnimations();
    void addGameRules();
    void addCapacityAndAttacks();
    void addWorldAndMissionRuntime();
    void configureComposition();
    ShiftableFeatureConstraints featureConstraints(const QByteArray &image) const;
    void linkPatches(QByteArray &image, const QVector<ShiftableOverride> &overrides,
                     ShiftableFeatureConstraints features,
                     ShiftableFeatureConstraints *activeFeatures);
    struct ObservedBinding {
        quint32 address = 0;
        quint32 retailRomStart = 0;
        QMap<QString, quint32> symbols;
    };
    QMap<QString, QVector<ObservedBinding>> bindings;
    void verifyExport();
    void verifyReopenedImage(const QByteArray &candidateBytes);

    Project &p;
    Compiler &compiler;
    const QString &directory;
    BuildResult &result;
    BuildReporter &reporter;
    ExportPlan exportPlan;
    QVector<QPair<qsizetype, QByteArray>> preUserPatchSnapshots;

    std::optional<UserExtensionPlacement> priorUserExt;
    std::optional<ShiftableManifest> priorShiftableManifest;
    std::optional<ClassPlacement> priorClassPlacement;
    std::optional<ShopPlacement> priorShopPlacement;
    std::optional<CustomPlacement> priorCustom;
    std::optional<Persuasion> priorPersuasion;
    PersuasionBuildInfo persuasionInfo;
    std::optional<quint32> priorRewards;
    std::optional<CampaignPlacement> priorCampaignPlacement;
    CampaignDataBuild campaignDataBuild;
    bool priorEventGates = false, priorLegacyEventGates = false, priorCampaign = false, priorSceneLogic = false;
    bool priorLegacyMissionRuntime = false;
    bool expandedEventDirectory = false, worldMapRuntime = false, relocatedBattlefieldRoots = false;
    quint32 missionTitlesKey = 0;

    ShiftableComposer shiftableComposer;
    ShiftableManifest shiftableManifest;
    QMap<QString, QByteArray> shiftableHeaderOverrides;
    WaveACompositionPlan waveAPlan;
    QVector<ExportRange> composerOwnedRanges;
    bool zeroSmcHighAttack = false;
    bool hasAnimationOverrides = false;
    bool needsBattleDuration = false;

    bool relocateAttacks = false, relocateClasses = false, relocateItems = false;
    bool relocateConsumables = false;
    int bagCapacity = 40;
    quint32 sortNamesKey = 0;
    bool hasUserExt = false, expandedArmies = false, expandedClasses = false;
    bool wideIdleHeight = false, customSquads = false, familyTabs = false;
    bool avatarEdits = false, armyRoutes = false, relocateAffinity = false;
    bool retailEventGates = false, sceneLogic = false, customStoryFlags = false;
    bool itemTrees = false, customMissionVictory = false, needsMissionRuntime = false;
    bool promotionFamily = false, promotionMasks = false, promotionFlags = false;
    bool waveASaveRuntime = false;
    QMap<QString, quint32> saveRuntimeEntries;
    ClassData runtimeClasses;
    LeaderAffinity affinity;
    NewCampaignInput campaignStart;
    QByteArray battlefieldModels, missionTables;
    QSet<int> cursorBoundaryKeys;
    std::optional<ItemData> itemData;
    std::optional<ConsumableData> consumableData;
    std::optional<ConsumableTreePlacement> builtConsumableTrees;
    std::optional<MovementInput> movementInput;
    std::optional<ConsumableTreeInput> itemTreeInput;
    std::optional<AnimationRoutes> exportAnimationRoutes;
    std::optional<ResolvedGraduationTemplates> graduationTemplates;
    QByteArray graduationEnemies;

    std::optional<CapacityRuntimeBuild> capacityRuntime;
    ExportPlan::Ranges appliedCapacityPureReferenceRanges;
    std::optional<CustomRuntimeBuild> custom;
    std::optional<MovementDataRuntime> movementRuntime;
    bool relocatePersuasion = false, relocatePersuasionTable2 = false;
    quint32 campaignAction = 0, eventGateLookup = 0, sceneLogicEntry = 0;
    quint32 battlefieldModelAddress = 0, missionTableAddress = 0, bodyHeight = 0;
    quint32 affinityRomOffset = 0, affinityAddress = 0, affinitySize = 0;
    QByteArray affinitySha256;
    bool relocatePortraits = false, waveAPanelText = false;
};

void RebuildPipeline::run(QJsonArray *stepInventory, ShiftableFeatureConstraints *activeFeatures) {
    shiftableComposer.addUserPatches(p.codePatches());
    prepareProject();
    validateRecords();
    prepareClasses();
    prepareRuntime();

    if (p.rom().revision() == 0) {
        if (!p.animationOverrides()) {
            const auto inspected = AnimationOverrideImage::inspect(p.rom());
            if (inspected.recognized() && !inspected.rows().isEmpty())
                p.loadAnimationOverrides();
        }
        if (!p.animationSequences() && priorShiftableManifest &&
            (priorShiftableManifest->poseBattleWide.value_or(false) ||
             priorShiftableManifest->poseBattleDuration.value_or(false) ||
             priorShiftableManifest->posePrivateCount.value_or(0) > 0)) {
            p.loadAnimationRoutes();
        }
        const auto currentTools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
        zeroSmcHighAttack = currentTools.highAttack().enabled();
        hasAnimationOverrides = p.animationOverrides() && !p.animationOverrides()->entries().isEmpty();
        const bool relocateShops = p.shops() && (p.shops()->modified() || priorShopPlacement.has_value());
        addBugfixContributions(p, shiftableComposer, shiftableManifest, relocateAffinity,
                               relocateShops, relocatePersuasion, expandedArmies);
        bool fortressSiteRemap = priorShiftableManifest &&
                                 priorShiftableManifest->fortressSiteRemap.value_or(false);
        if (!fortressSiteRemap) {
            for (const int fk : {39, 47, 48, 51, 60, 61}) {
                const auto [cap, nativeTotal] = ScenarioMap::fortressNativeCounts(fk);
                if (cap <= 0 || !MissionTables::hasScenario(p.rom(), fk))
                    continue;
                const int count = p.mapEdits()
                                      ? int(p.mapEdits()->points(fk).size())
                                      : int(ScenarioMap::load(p.rom(), fk).points.size());
                if (count > nativeTotal) {
                    fortressSiteRemap = true;
                    break;
                }
            }
        }
        const auto gradOath =
            p.graduationOath() ? *p.graduationOath() : GraduationOath::load(p.rom());
        if (gradOath.available() && gradOath.squadsModified()) {
            const QByteArray baseEnemies = ScenarioResources::load(p.rom()).enemyData();
            graduationTemplates = gradOath.resolveTemplates(baseEnemies, &graduationEnemies);
        }
        bool poseWide = false;
        bool poseDuration = false;
        bool bodyMarkersWide = false;
        QByteArray poseMappings;
        if (p.animationSequences()) {
            poseWide = p.animationSequences()->requiresWideStates();
            poseDuration = p.animationSequences()->requiresBattleDurationRuntime();
            bodyMarkersWide = p.animationSequences()->requiresMarkerRuntime();
            poseMappings = p.privatePoseMappings();
        } else if (priorShiftableManifest) {
            poseWide = priorShiftableManifest->poseBattleWide.value_or(false);
            poseDuration = priorShiftableManifest->poseBattleDuration.value_or(false);
            bodyMarkersWide = priorShiftableManifest->bodyMarkersWide.value_or(false);
        }
        if (p.animationOverrides()) {
            for (const auto &v : p.animationOverrides()->entries()) {
                const auto o = v.toObject();
                if (o["normalSelector"].toInt() >= 100 || o["blockedSelector"].toInt() >= 100) {
                    poseDuration = true;
                    break;
                }
            }
        }
        needsBattleDuration = poseDuration || poseWide;
        const bool bodyVisualPolicies =
            (p.animationRoutes() && p.animationRoutes()->hasVisualPolicies()) ||
            (priorShiftableManifest && priorShiftableManifest->bodyVisualPolicies.value_or(false));
        const bool bodyConstructionPolicies =
            (p.animationRoutes() && p.animationRoutes()->hasBodyPolicies()) ||
            (priorShiftableManifest &&
             priorShiftableManifest->bodyConstructionPolicies.value_or(false));
        const QByteArray visualPoliciesSha =
            p.animationRoutes() && bodyVisualPolicies
                ? QByteArray::fromHex(sha256(p.animationRoutes()->visualPolicies()))
                : (priorShiftableManifest ? priorShiftableManifest->visualPoliciesSha256
                                          : QByteArray{});
        const bool seqsWillExport =
            p.animationSequences() &&
            (p.animationSequences()->modified() || !p.animationSequences()->groups().isEmpty());
        const bool routesWillExport =
            (p.animationRoutes() && p.animationRoutes()->modified()) || seqsWillExport ||
            !poseMappings.isEmpty() || bodyVisualPolicies || bodyConstructionPolicies;
        const bool relocateAnimationRoutes =
            routesWillExport || AnimationRoutes::resourceKey(p.rom()) != AnimationRoutes::retailKey;
        const bool relocateDirectDescriptors =
            seqsWillExport || DirectDescriptors::resourceKey(p.rom()) != DirectDescriptors::retailKey;

        const bool attackCustomVisuals = relocateAttacks && p.attacks() && p.attacks()->hasCustomVisuals();
        const bool attackVisualEdits = relocateAttacks && p.attacks() && p.attacks()->hasVisualEdits();
        const bool attackCustomAudio = relocateAttacks && p.attacks() && p.attacks()->hasCustomAudio();
        const bool attackSharedPhysical = relocateAttacks && p.attacks() && p.attacks()->hasSharedPhysical();
        const int shopCount = p.shops() ? p.shops()->size()
                                        : (priorShopPlacement ? priorShopPlacement->count : 36);
        const bool rewardsActive =
            (p.encounters() && p.encounters()->rewards().modified()) || priorRewards.has_value();
        const int customPoolSlots =
            p.encounters() ? p.encounters()->slotsPerPool()
                           : (priorCustom ? priorCustom->slotCount : 10);
        const bool hasRelocatedIcons =
            (p.iconArtwork() && p.iconArtwork()->modified()) ||
            p.rom().bytes().mid(IconArtwork::descriptorOffset, 8) == "LC05ICON";
        bool independentScenarioMembers = false;
        if (p.scenarios()) {
            for (const auto &row : p.scenarios()->entries())
                for (const auto &squad : row.squads)
                    independentScenarioMembers |= independentSquad(squad);
        } else if (scenarioMemberRuntimeInstalled(p.rom())) {
            independentScenarioMembers = true;
        }
        bool independentTraining = false;
        if (p.training()) {
            for (const auto &row : p.training()->entries())
                independentTraining |= independentSquad(row.squad);
        } else if (priorShiftableManifest) {
            independentTraining = priorShiftableManifest->trainingConstructor.value_or(false);
        } else if (p.rom().bytes().size() >= 0x23a5ec + 0xa5c &&
                   sha256(p.rom().bytes().mid(0x23a5ec, 0xa5c)) !=
                       QByteArray("0c893885b08c8c8a42810d57327bd7c86fbaca2dbdd286c1599868903563721c")) {
            independentTraining = true;
        }
        const bool relocateWeaponTypes = !p.weaponTypes().empty();
        auto willRelocateText = [&](const QString &bankId, bool alreadyPlaced, int retailCount) {
            if (alreadyPlaced)
                return true;
            if (!p.textBanks().contains(bankId))
                return false;
            const auto &bank = p.textBanks()[bankId];
            if (!bank.modified())
                return false;
            if (retailCount > 0 && bank.entries.size() != retailCount)
                return true;
            return encodeLzss(bank.serialized()).size() > bank.resource.capacity;
        };
        const bool relocateItemText =
            willRelocateText("items", ClassTextPlacement::read(p.rom(), true).has_value(), 278);
        const bool relocateClassText =
            willRelocateText("classes", ClassTextPlacement::read(p.rom()).has_value(), 225);
        const bool relocateConsumableText = willRelocateText(
            "consumables", ClassTextPlacement::read(p.rom(), ClassTextKind::Consumables).has_value(),
            50);
        const bool relocateActionText =
            willRelocateText("actions", ActionTextPlacement::read(p.rom()).has_value(),
                             ActionTextPlacement::retailCount);
        const bool relocateLocationText =
            willRelocateText("locations", LocationTextPlacement::read(p.rom()).has_value(), 0);
        const bool relocateCategoryIcons =
            (p.categoryIcons() && (p.categoryIcons()->modified() || familyTabs)) ||
            p.rom().bytes().mid(CategoryIcons::descriptorOffset, 8) == "LC05CATS";
        relocatePortraits =
            avatarEdits || p.rom().bytes().mid(AvatarLibrary::descriptorOffset, 8) == "LC05AVTR";
        const bool relocateArmyArtwork =
            (p.armyArtwork() && p.armyArtwork()->pixelsModified()) ||
            p.rom().bytes().mid(ArmyArtwork::descriptorOffset, 8) == "LC05ARMY";
        waveAPanelText =
            relocateItemText || relocateClassText || relocateConsumableText || relocateActionText ||
            relocateLocationText || expandedClasses || relocateWeaponTypes;

        const bool relocateConsumableEffects =
            (p.consumableEffects() && p.consumableEffects()->needsCBuild()) || itemTrees;
        expandedEventDirectory = false;
        if (p.sceneEvents()) {
            for (int row : SceneEvents::flagRows(p.sceneEvents()->flagEdits()))
                if (row >= SceneEvents::firstCustomRow)
                    expandedEventDirectory = true;
        } else if (SceneProgramResources::eventRowCount(p.rom()) == SceneEvents::rowCapacity ||
                   (priorShiftableManifest &&
                    priorShiftableManifest->expandedEventDirectory.value_or(false))) {
            expandedEventDirectory = true;
        }
        worldMapRuntime =
            !campaignStart.settings.isEmpty() ||
            (p.campaignMap() && p.campaignMap()->changedNodes() > 0) ||
            priorCampaignPlacement.has_value();
        relocatedBattlefieldRoots =
            !battlefieldModels.isEmpty() || BattlefieldClone::hasRelocatedRoots(p.rom());
        if (!relocatedBattlefieldRoots && p.mapEdits() && p.mapEdits()->modified()) {
            const auto maps = p.mapEdits()->json()["maps"].toObject();
            for (auto it = maps.cbegin(); it != maps.cend(); ++it) {
                const auto m = it.value().toObject();
                if (!m["addedSites"].toArray().isEmpty() || !m["removedSites"].toArray().isEmpty() ||
                    !m["sites"].toObject().isEmpty()) {
                    relocatedBattlefieldRoots = true;
                    break;
                }
            }
        }
        promotionFamily = false;
        promotionMasks = false;
        promotionFlags = false;
        if (!expandedClasses) {
            if (p.promotion() && (p.promotion()->modified() || p.promotion()->expanded)) {
                const auto &promo = *p.promotion();
                promotionFamily =
                    promo.expanded || (promo.directGates && promo.modified()) ||
                    promo.families != promo.originalFamilies ||
                    (promo.modified() &&
                     encodeLzss(promo.gates).size() > promo.retailResource.capacity);
                promotionMasks =
                    promo.masks != promo.originalMasks ||
                    (priorShiftableManifest && !priorShiftableManifest->promotionMasks.isEmpty());
                promotionFlags =
                    promo.flags != promo.originalFlags ||
                    (priorShiftableManifest && !priorShiftableManifest->promotionFlags.isEmpty());
            } else {
                const bool hadLegacyFamily =
                    p.rom().bytes().size() >= 0x27d0000 + 65536 &&
                    u32(p.rom().bytes(), 0x27d0000 + 65536 - 64) == 0x4c43464dU &&
                    u32(p.rom().bytes(), 0x27d0000 + 65536 - 60) == 1U;
                promotionFamily =
                    hadLegacyFamily ||
                    (priorShiftableManifest && priorShiftableManifest->promotionFamily.value_or(false));
                if (priorShiftableManifest && (!priorShiftableManifest->promotionMasks.isEmpty() ||
                                               !priorShiftableManifest->promotionFlags.isEmpty())) {
                    p.loadPromotion();
                    promotionMasks = !priorShiftableManifest->promotionMasks.isEmpty();
                    promotionFlags = !priorShiftableManifest->promotionFlags.isEmpty();
                }
            }
        }
        const bool needExpandedSaves =
            expandedArmies || customStoryFlags || expandedClasses || relocateConsumables ||
            bagCapacity > 40 || (priorClassPlacement && priorClassPlacement->saves.installed()) ||
            p.records(Table::Classes).size() > 165;
        waveASaveRuntime = relocateClasses && needExpandedSaves;
        composeBuiltinShiftableFeatures(
            p, shiftableComposer, shiftableManifest, shiftableHeaderOverrides,
            {hasAnimationOverrides, relocateAttacks, customSquads, fortressSiteRemap,
             expandedArmies, relocatePersuasionTable2, graduationTemplates,
             relocateConsumables,
             consumableData ? int(consumableData->entries().size()) : ConsumableData::retailCount,
             bagCapacity, relocateConsumableEffects, itemTrees, relocateShops, shopCount, relocatePersuasion,
             rewardsActive, customPoolSlots, hasRelocatedIcons, expandedClasses, !missionTables.isEmpty(),
             independentScenarioMembers, independentTraining, relocateAffinity, relocateWeaponTypes,
             relocateItemText, relocateClassText, relocateConsumableText, relocateActionText,
             relocateLocationText, relocateCategoryIcons, relocatePortraits, relocateArmyArtwork,
             cursorBoundaryKeys,
             movementInput.has_value(),
             movementInput ? movementInput->types.entries().lastKey() + 1 : 8,
             movementInput ? int(movementInput->types.entries().size()) : 7,
             relocateClasses, wideIdleHeight, bodyMarkersWide, bodyVisualPolicies,
             bodyConstructionPolicies, visualPoliciesSha, poseWide, poseDuration, poseMappings,
             relocateAnimationRoutes, relocateDirectDescriptors,
             attackCustomVisuals, attackVisualEdits, attackCustomAudio, attackSharedPhysical,
             retailEventGates, !campaignStart.settings.isEmpty() ? &campaignStart : nullptr,
             customStoryFlags, sceneLogic, expandedEventDirectory,
             worldMapRuntime, needsMissionRuntime, customMissionVictory, relocatedBattlefieldRoots,
             relocateItems, p.records(Table::Classes).size() > 165,
             int(p.records(Table::Classes).size()), familyTabs, promotionFamily,
             promotionMasks, promotionFlags, waveASaveRuntime});
        if (!shiftableComposer.empty()) {
            WaveAPoseOptions poseOpts;
            poseOpts.wide = poseWide;
            poseOpts.duration = poseDuration;
            poseOpts.mappings = poseMappings;
            poseOpts.bodyPolicies = bodyConstructionPolicies;
            WaveAEncounterOptions encOpts;
            encOpts.customSquads = customSquads;
            encOpts.rewardsActive = rewardsActive;
            encOpts.relocatePersuasion = relocatePersuasion;
            encOpts.persuasionTable2Modified = relocatePersuasionTable2;
            encOpts.relocateAttacks = relocateAttacks;
            encOpts.relocateShops = relocateShops;
            encOpts.relocateConsumables = relocateConsumables;
            encOpts.consumableCount =
                consumableData ? int(consumableData->entries().size()) : ConsumableData::retailCount;
            encOpts.bagCapacity = bagCapacity;
            encOpts.hasConsumableTrees = itemTrees;
            encOpts.relocateEquipmentIcons = hasRelocatedIcons;
            encOpts.relocateConsumableIcons = hasRelocatedIcons;
            encOpts.relocateClasses = relocateClasses;
            encOpts.relocateItems = relocateItems;
            waveAPlan = composeWaveAFeatures(p, shiftableComposer, shiftableManifest, expandedArmies,
                                             poseOpts, encOpts);
            composerOwnedRanges = shiftableComposer.ownedRetailFunctionRanges();
        }
    }
    const auto overrides = shiftableComposer.empty() ? QVector<ShiftableOverride>{} : shiftableComposer.compose();
    const bool explicitShiftableLink =
        !overrides.isEmpty() || relocateClasses || relocateConsumables || bagCapacity > 40;
    const bool stock4mbClassCandidate =
        p.rom().revision() == 0 && relocateClasses &&
        (p.tools() ? p.tools()->hardwareTarget() : ToolSettings::load(p.rom()).hardwareTarget()) ==
            HardwareTarget::Stock4MiB &&
        p.expansionPakRequirements().isEmpty();
    const bool needsShiftableLink = explicitShiftableLink || stock4mbClassCandidate;
    if (needsShiftableLink || activeFeatures) {
        compiler.observeBindings([this](quint32 address, quint32 retailRomStart, const QMap<QString, quint32> &symbols) {
            bindings[exportPlan.currentStep()].append({address, retailRomStart, symbols});
        });
    }

    addRecordsAndDescriptions();
    addEncountersAndExperience();
    addItemsAndPromotion();
    addClassRuntime();
    addScenariosAndStory();
    addArtworkAndAnimations();
    addGameRules();
    addCapacityAndAttacks();
    addWorldAndMissionRuntime();
    configureComposition();
    const auto extension = addUserExpansionPak(exportPlan, p.codePatches(), compiler, directory, result.report);
    if (needsShiftableLink) {
        QStringList dependencies{"scene-logic", "mission-runtime", "persuasion",
                                 "encounters", "custom-rewards", "custom-encounters",
                                 "shops", "army-capacity", "item-icons",
                                 "army-artwork", "category-icons", "dialogue",
                                 "animation-sequences", "animation-routes",
                                 "descriptions", "portraits", "weapon-types",
                                 "day-night-transforms", "scenarios",
                                 "world-map-runtime", "battlefield-loaders",
                                 "battlefield-metadata", "deleted-content"};
        if (extension.moduleCount) dependencies << "user-extension";
        exportPlan.add("shiftable-scopes", dependencies,
                       [this, overrides, activeFeatures, explicitShiftableLink](QByteArray &image) {
            auto features = featureConstraints(image);
            QVector<ShiftableOverride> activeOverrides = overrides;
            if (features.require4mbOverflow && !shiftableManifest.arena4mbLifetime.value_or(false) &&
                features.arenaCeiling < 0x803B4000U) {
                addArena4mbLifetimeRules(shiftableComposer, shiftableManifest);
                activeOverrides = shiftableComposer.compose();
                features = featureConstraints(image);
            }
            if (p.rom().revision() == 0 &&
                syncShiftedRetailMissionTables(image, shiftableComposer, shiftableManifest,
                                               missionTableAddress != 0U)) {
                activeOverrides = shiftableComposer.compose();
                features = featureConstraints(image);
            }
            if (!explicitShiftableLink && activeOverrides.isEmpty()) {
                if (activeFeatures) *activeFeatures = std::move(features);
                if (!shiftableManifest.empty()) {
                    ShiftableManifest::write(image, shiftableManifest);
                    result.report << "Wrote LCBF0001 shiftable manifest";
                }
                return;
            }
            linkPatches(image, activeOverrides, std::move(features), activeFeatures);
        });
        // Earlier tail-allocating steps may shrink/truncate freed ROM-tail allocations when
        // content is removed; allow shiftable-scopes to append into space strictly past image.size().
        for (const auto *earlier :
             {"animation-sequences", "animation-routes", "item-icons", "army-artwork",
              "category-icons", "portraits", "class-runtime", "custom-encounters", "shops",
              "persuasion", "encounters", "scenarios", "towns", "maps", "events", "dialogue",
              "descriptions", "world-map-runtime", "mission-tables", "mission-runtime",
              "battlefield-loaders", "battlefield-metadata", "deleted-content"}) {
            exportPlan.compose("shiftable-scopes", earlier, [](const QByteArray &image) {
                ExportPlan::Ranges ranges;
                if (image.size() < 0x4000000)
                    ranges.append({image.size(), 0x4000000});
                return ranges;
            });
        }
        // Allow shiftable overflow boot loader to chain the cold-boot heap-init call.
        exportPlan.compose("shiftable-scopes", "class-runtime", [](const QByteArray &image) {
            ExportPlan::Ranges ranges;
            if (ClassPlacement::read(Rom::fromBytes(image)))
                ranges.append({0x25A8, 0x25AC});
            return ranges;
        });
        exportPlan.compose("shiftable-scopes", "attack-references", [](const QByteArray &image) {
            ExportPlan::Ranges ranges;
            const auto ap = AttackPlacement::read(Rom::fromBytes(image));
            if (!ap || ap->waveA) return ranges;
            const auto attackRelocs =
                QJsonDocument::fromJson(readBuildFile(":/game/attacks/relocations.json")).object();
            for (const auto &ov : attackRelocs["owners"].toArray()) {
                const auto o = ov.toObject();
                const qsizetype start = qsizetype(o["start"].toInteger());
                for (const auto &rv : o["references"].toArray()) {
                    const auto ref = rv.toObject();
                    const auto hi = start + ref["high"].toInt(), lo = start + ref["low"].toInt();
                    ranges.append({hi, hi + 4});
                    ranges.append({lo, lo + 4});
                }
            }
            return ranges;
        });
        if (waveAPlan.shiftedPersuasion || waveAPlan.shiftedPersuasionTable2) {
            exportPlan.compose("shiftable-scopes", "persuasion",
                               {{Persuasion::ownerOffset, Persuasion::ownerOffset + Persuasion::ownerSize}});
        }
        if (waveAPlan.shiftedCustomBattlePhases || waveAPlan.shiftedCapacityBattlePhases) {
            ExportPlan::Ranges phasesRanges{
                {0x2142c4, 0x2142c4 + 668},
                {0x21495c, 0x21495c + 640},
                {0x214bdc, 0x214bdc + 340},
                {0x2159d0, 0x2159d0 + 800},
                {0x215cf0, 0x215cf0 + 3400}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", phasesRanges);
            exportPlan.compose("shiftable-scopes", "army-capacity", phasesRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", phasesRanges);
        }
        if (waveAPlan.shiftedCustomTalkSeq || waveAPlan.shiftedCapacityTalkSeq) {
            ExportPlan::Ranges talkRanges{{0x219a14, 0x219a14 + 1272}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", talkRanges);
            exportPlan.compose("shiftable-scopes", "army-capacity", talkRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", talkRanges);
        }
        if (waveAPlan.shiftedCustomRound) {
            ExportPlan::Ranges roundRanges{{0x21ebbc, 0x21ebbc + 10272}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", roundRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", roundRanges);
        }
        if (waveAPlan.shiftedCustomMaterializer || waveAPlan.shiftedCapacityMaterializer) {
            ExportPlan::Ranges matRanges{{0x23b048, 0x23b048 + 456}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", matRanges);
            exportPlan.compose("shiftable-scopes", "army-capacity", matRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", matRanges);
        }
        if (waveAPlan.shiftedCustomCardMessage) {
            ExportPlan::Ranges msgRanges{{0x10ddb4, 0x10ddb4 + 9128}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", msgRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", msgRanges);
        }
        if (waveAPlan.shiftedEncounterRewards) {
            ExportPlan::Ranges rewRanges{
                {CreatureRewards::ownerOffset, CreatureRewards::ownerOffset + CreatureRewards::ownerSize}};
            for (const auto *earlier : {"encounters", "custom-rewards", "custom-encounters",
                                        "class-runtime", "army-capacity", "mission-tables"})
                exportPlan.compose("shiftable-scopes", earlier, rewRanges);
        }
        if (waveAPlan.shiftedCustomCardText) {
            ExportPlan::Ranges txtRanges{{0xe5968, 0xe5968 + 3124}};
            exportPlan.compose("shiftable-scopes", "custom-encounters", txtRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", txtRanges);
        }
        if (waveAPlan.shiftedShopPurchase) {
            ExportPlan::Ranges shopPurchaseRanges{{0x1977e0, 0x1977e0 + 4580}, {0x19c5c0, 0x19c5c0 + 64}};
            exportPlan.compose("shiftable-scopes", "shops", shopPurchaseRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", shopPurchaseRanges);
            exportPlan.compose("shiftable-scopes", "army-capacity", shopPurchaseRanges);
        }
        if (waveAPlan.shiftedShopStockList) {
            ExportPlan::Ranges shopStockRanges{{0x1989c4, 0x1989c4 + 2800}, {0x1994b4, 0x1994b4 + 3320}};
            exportPlan.compose("shiftable-scopes", "shops", shopStockRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", shopStockRanges);
        }
        if (waveAPlan.shiftedShopTotals) {
            ExportPlan::Ranges shopTotalsRanges{{0x19a294, 0x19a294 + 1904}};
            exportPlan.compose("shiftable-scopes", "shops", shopTotalsRanges);
            exportPlan.compose("shiftable-scopes", "class-runtime", shopTotalsRanges);
        }
        if (waveAPlan.shiftedEquipmentIcons || waveAPlan.shiftedConsumableIcons) {
            ExportPlan::Ranges iconRanges;
            for (const auto &[hi, lo] : waveAIconSitesForUnits(0, waveAPlan.shiftedEquipmentIconUnits)) {
                iconRanges.append({hi, hi + 4});
                iconRanges.append({lo, lo + 4});
            }
            for (const auto &[hi, lo] : waveAIconSitesForUnits(1, waveAPlan.shiftedConsumableIconUnits)) {
                iconRanges.append({hi, hi + 4});
                iconRanges.append({lo, lo + 4});
            }
            if (!iconRanges.isEmpty())
                exportPlan.compose("shiftable-scopes", "item-icons", iconRanges);
        }
        exportPlan.compose("shiftable-scopes", "mission-tables", [](const QByteArray &image) {
            return MissionTables::referenceSites(image);
        });
        {
            const ExportPlan::Ranges retailMissionRanges{
                {0x654a0, 0x654a0 + 69 * 9},
                {0x13c550, 0x13c550 + 67 * 12},
                {0x13c874, 0x13c874 + 67 * 4},
                {0x13c980, 0x13c980 + 67 * 12},
            };
            for (const auto *earlier :
                 {"scenarios", "towns", "maps", "battlefield-loaders", "mission-tables"})
                exportPlan.compose("shiftable-scopes", earlier, retailMissionRanges);
        }
        exportPlan.compose("shiftable-scopes", "army-capacity", [this](const QByteArray &) {
            ExportPlan::Ranges ranges = appliedCapacityPureReferenceRanges;
            if (waveAPanelText)
                ranges.append({0x55b28, 0x55b28 + 2444});
            if (expandedClasses)
                ranges.append({0x15e498, 0x15e498 + 468});
            if (waveAPlan.shiftedCapacityFatigue) {
                ranges.append({0x132d30, 0x132d30 + 528});
                ranges.append({0x133028, 0x133028 + 524});
                ranges.append({0x133234, 0x133234 + 604});
                ranges.append({0x133a8c, 0x133a8c + 340});
                ranges.append({0x133be0, 0x133be0 + 704});
            }
            if (waveAPlan.shiftedCapacityEset) {
                ranges.append({0x123458, 0x123458 + 920});
                ranges.append({0x1237f0, 0x1237f0 + 1608});
                ranges.append({0x123e38, 0x123e38 + 480});
                ranges.append({0x124018, 0x124018 + 784});
                ranges.append({0x124328, 0x124328 + 504});
            }
            return ranges;
        });
    } else if (!shiftableManifest.empty()) {
        QStringList dependencies{"scene-logic", "mission-runtime", "persuasion",
                                 "encounters", "custom-rewards", "custom-encounters",
                                 "shops", "army-capacity"};
        if (extension.moduleCount) dependencies << "user-extension";
        exportPlan.add("shiftable-manifest", dependencies, [this](QByteArray &image) {
            ShiftableManifest::write(image, shiftableManifest);
            result.report << "Wrote LCBF0001 shiftable manifest";
        });
    }
    addUserPatches(exportPlan, p.codePatches(), compiler, directory, result.report, extension, p.rom().bytes(),
                   &preUserPatchSnapshots);
    result.image = exportPlan.run(stepInventory);
    if (activeFeatures && !needsShiftableLink) *activeFeatures = featureConstraints(result.image);
    compiler.verifyProjectModules(result.report);
    result.report << QString("Checked write ownership across %1 changed export steps")
                         .arg(exportPlan.changedSteps());
    verifyExport();
}

ShiftableFeatureConstraints RebuildPipeline::featureConstraints(const QByteArray &image) const {
    ShiftableFeatureConstraints features;
    const auto &owners = exportPlan.activeOwners();
    const auto &cat = shift::catalog();
    QSet<QPair<QString, quint32>> seen;
    auto record = [&](const QString &scope, quint32 address) {
        if (!cat.metadata.value(scope)["shiftable"].toBool()) return;
        const auto s = cat.retail.value(scope);
        if (address < s.start || address >= s.bssEnd) return;
        if (seen.contains({scope, address})) return;
        seen.insert({scope, address});
        features.fixedRamBindings.append({scope, address, 1});
    };
    static const QHash<quint32, QSet<QString>> exactSymbolScopes = [&]() {
        QHash<quint32, QSet<QString>> map;
        for (auto it = cat.symbolOwners.cbegin(); it != cat.symbolOwners.cend(); ++it) {
            const quint32 addr = cat.fallback.value(it.key());
            if (addr && cat.metadata.value(it.value())["shiftable"].toBool())
                map[addr].insert(it.value());
        }
        return map;
    }();
    auto recordByAddress = [&](quint32 address, const QStringList &contextScopes) {
        auto coexistsWithContext = [&](const QString &scopeId) {
            for (const auto &ctx : contextScopes)
                if (!cat.coexist(ctx, scopeId))
                    return false;
            return true;
        };
        QStringList candidates;
        const auto exact = exactSymbolScopes.value(address);
        if (!exact.isEmpty()) {
            QStringList exactAll, exactCoexist;
            for (const auto &s : cat.retail) {
                if (!exact.contains(s.id)) continue;
                if (address < s.start || address >= s.bssEnd) continue;
                exactAll.append(s.id);
                if (coexistsWithContext(s.id))
                    exactCoexist.append(s.id);
            }
            candidates = !exactCoexist.isEmpty() ? std::move(exactCoexist) : std::move(exactAll);
        }
        if (candidates.isEmpty()) {
            for (const auto &s : cat.retail) {
                if (!cat.metadata.value(s.id)["shiftable"].toBool()) continue;
                if (address < s.start || address >= s.bssEnd) continue;
                if (coexistsWithContext(s.id))
                    candidates.append(s.id);
            }
        }
        for (const auto &c : std::as_const(candidates))
            record(c, address);
    };
    const auto liveRom = Rom::fromBytes(image);
    const auto classPlacement = ClassPlacement::read(liveRom);
    features.headerOverrides = shiftableHeaderOverrides;
    if (persuasionInfo.offset) {
        features.externalSymbols.append(
            {"lc_persuasion_key", persuasionInfo.offset - 0x594280U, "slab:resource-loader-00213b10"});
    }
    if (persuasionInfo.table2Offset) {
        features.externalSymbols.append(
            {"lc_persuasion_table2_key", persuasionInfo.table2Offset - 0x594280U,
             "slab:resource-loader-00213b10"});
    }
    if (image.mid(CreatureRewards::descriptorOffset, 8) == "LC05REWD") {
        const quint32 rewOff = u32(image, CreatureRewards::descriptorOffset + 12);
        features.externalSymbols.append({"lc_reward_rows", rewOff, "ovl_07"});
    }
    if (const auto sr = ScenarioRates::placement(liveRom)) {
        features.externalSymbols.append({"lc_scenario_rates_rom", sr->offset, "ovl_07"});
    }
    if (custom) {
        features.externalSymbols.append({"lc_custom_state", custom->stateAddress, {}});
        features.externalSymbols.append({"lc_custom_index", custom->indexRomOffset, "ovl_07"});
        const int poolSlots = p.encounters() ? p.encounters()->slotsPerPool() : 10;
        if (poolSlots > 10) {
            const quint32 pairsRom =
                custom->indexRomOffset + quint32(256 * poolSlots * 4) +
                quint32(p.encounters()->customSquads().profiles().size()) * CustomPlacement::profileBytes;
            features.externalSymbols.append({"lc_custom_pairs_rom", pairsRom, "ovl_07"});
        }
    }
    if (const auto sp = ShopPlacement::read(liveRom)) {
        features.externalSymbols.append({"lc_shop_rows", sp->offset, "slab:scenario-loader-001977e0"});
    }
    if (waveAPlan.shiftedCapacityBattlePhases && capacityRuntime) {
        features.supersedableFixedWrites.append({0x2142c4, 0x2142c4 + 668});
        features.externalSymbols.append(
            {"lc_capacity_talk_target", capacityRuntime->entries.value("lc_capacity_talk_target"),
             "slab:resource-loader-00213b10"});
    }
    if (waveAPlan.shiftedCapacityTalkSeq && capacityRuntime) {
        features.supersedableFixedWrites.append({0x219a14, 0x219a14 + 1272});
        features.externalSymbols.append(
            {"lc_capacity_persuasion", capacityRuntime->entries.value("lc_capacity_persuasion"),
             "slab:resource-loader-00213b10"});
        if (!waveAPlan.shiftedCapacityBattlePhases) {
            features.externalSymbols.append(
                {"lc_capacity_talk_target", capacityRuntime->entries.value("lc_capacity_talk_target"),
                 "slab:resource-loader-00213b10"});
        }
    }
    if (waveAPlan.shiftedCapacityMaterializer && capacityRuntime) {
        features.supersedableFixedWrites.append({0x23b048, 0x23b048 + 456});
        features.externalSymbols.append(
            {"lc_capacity_neutral_construct",
             capacityRuntime->entries.value("lc_capacity_neutral_construct"),
             "slab:cold-boot-loader-0023a3a0"});
    }
    if (builtConsumableTrees) {
        features.externalSymbols.append({"lc_tree_has", builtConsumableTrees->treeHasEntry, {}});
        features.externalSymbols.append({"lc_tree_context", builtConsumableTrees->treeContextEntry, {}});
        features.externalSymbols.append({"lc_tree_allowed", builtConsumableTrees->treeAllowedEntry, {}});
        features.externalSymbols.append({"lc_tree_prepare", builtConsumableTrees->treePrepareEntry, {}});
        features.externalSymbols.append({"lc_tree_effect", builtConsumableTrees->treeEffectEntry, {}});
        features.externalSymbols.append({"lc_fixed_heal", builtConsumableTrees->fixedHealEntry, {}});
        features.externalSymbols.append({"lc_item_visual_select", builtConsumableTrees->visualSelectEntry, {}});
        features.externalSymbols.append({"lc_effect_parameters", builtConsumableTrees->effectParamsAddress, {}});
        features.externalSymbols.append({"lc_item_map_pixels", 0x80214a6cU, "slab:scenario-loader-001a9290"});
        features.externalSymbols.append({"lc_item_map_palettes", 0x80214eacU, "slab:scenario-loader-001a9290"});
    }
    if (image.mid(IconArtwork::descriptorOffset, 8) == "LC05ICON") {
        const auto icons = IconArtwork::load(liveRom);
        features.externalSymbols.append({"lc_equipment_icon_key", icons.packKey(0), {}});
        features.externalSymbols.append({"lc_consumable_icon_key", icons.packKey(1), {}});
    }
    if (affinityAddress) {
        features.externalSymbols.append(
            {"lc_affinity_data", affinityAddress, "slab:battle-loader-0022a280"});
    }
    if (const auto bank = ClassTextPlacement::read(liveRom, ClassTextKind::Items)) {
        features.externalSymbols.append(
            {"lc_text_key_items", bank->offset - ClassTextPlacement::keyBase,
             "slab:cold-boot-loader-00040e80"});
    }
    if (const auto bank = ClassTextPlacement::read(liveRom, ClassTextKind::Classes)) {
        features.externalSymbols.append(
            {"lc_text_key_classes", bank->offset - ClassTextPlacement::keyBase,
             "slab:cold-boot-loader-00040e80"});
    }
    if (const auto bank = ClassTextPlacement::read(liveRom, ClassTextKind::Consumables)) {
        features.externalSymbols.append(
            {"lc_text_key_consumables", bank->offset - ClassTextPlacement::keyBase,
             "slab:cold-boot-loader-00040e80"});
    }
    if (const auto bank = ActionTextPlacement::read(liveRom)) {
        features.externalSymbols.append(
            {"lc_text_key_actions", bank->offset - ActionTextPlacement::keyBase,
             "slab:cold-boot-loader-00040e80"});
    }
    if (const auto bank = LocationTextPlacement::read(liveRom)) {
        features.externalSymbols.append(
            {"lc_text_key_locations", bank->offset - LocationTextPlacement::keyBase,
             "slab:cold-boot-loader-00040e80"});
    }
    if (image.mid(CategoryIcons::descriptorOffset, 8) == "LC05CATS") {
        const quint32 catKey = u32(image, CategoryIcons::descriptorOffset + 12) - 0x594280U;
        features.externalSymbols.append(
            {"lc_category_icon_key", catKey, "slab:loader-dma-00087200"});
    }
    if (image.mid(AvatarLibrary::descriptorOffset, 8) == "LC05AVTR") {
        const quint32 avKey =
            u32(image, AvatarLibrary::descriptorOffset + 12) - AvatarLibrary::resourceBase;
        features.externalSymbols.append(
            {"lc_portrait_dir_key", avKey, "slab:cold-boot-loader-00040e80"});
    }
    if (image.mid(ArmyArtwork::descriptorOffset, 8) == "LC05ARMY") {
        const quint32 baseOff = u32(image, ArmyArtwork::descriptorOffset + 12);
        for (int i = 0; i < 6; ++i) {
            const quint32 key = baseOff + u32(image, ArmyArtwork::descriptorOffset + 32 + i * 4) -
                                ArmyArtwork::resourceBase;
            features.externalSymbols.append({QString("lc_army_atlas_key_%1").arg(i), key, {}});
        }
    }
    if (!campaignStart.settings.isEmpty()) {
        const quint32 squadsRam = capacityRuntime ? (capacityRuntime->base + 0x3800U) : 0x801971f0U;
        const quint32 squadOrderRam = capacityRuntime ? (capacityRuntime->base + 0x3e00U) : 0x801977d8U;
        const quint32 itemsRam = (classPlacement && classPlacement->layout.itemInventory)
                                     ? classPlacement->layout.itemInventory
                                     : 0x80193ac0U;
        features.externalSymbols.append(
            {"lc_campaign_squads", squadsRam, "slab:cold-boot-loader-00040e80"});
        features.externalSymbols.append(
            {"lc_campaign_squad_order", squadOrderRam, "slab:cold-boot-loader-00040e80"});
        features.externalSymbols.append(
            {"lc_campaign_items", itemsRam, "slab:cold-boot-loader-00040e80"});
    }
    if (sceneLogic) {
        if (!classPlacement || !classPlacement->customFlagsGetter || !classPlacement->customFlagsSetter)
            throw Error("Cutscene story logic requires saved story-flag services");
        features.externalSymbols.append(
            {"lc_scene_flag_get", classPlacement->customFlagsGetter, "ovl_14"});
        features.externalSymbols.append(
            {"lc_scene_flag_set", classPlacement->customFlagsSetter, "ovl_14"});
    }
    if (classPlacement)
        features.supersedableFixedWrites.append({0x25A8, 0x25AC});
    auto isSupersededObs = [&](quint32 romStart) {
        if (!romStart) return false;
        for (const auto &r : std::as_const(features.supersedableFixedWrites))
            if (qsizetype(romStart) >= r.begin && qsizetype(romStart) < r.end)
                return true;
        return false;
    };
    auto ingestObs = [&](const QString &step, quint32 address, quint32 retailRomStart,
                         const QMap<QString, quint32> &symbols) {
        if (isSupersededObs(retailRomStart))
            return;
        QString callerScope = retailRomStart ? cat.scopeForRom(retailRomStart) : QString{};
        if (callerScope.isEmpty()) {
            const auto exactCaller = exactSymbolScopes.value(address);
            if (exactCaller.size() == 1)
                callerScope = *exactCaller.cbegin();
        }
        QStringList contextScopes;
        if (!callerScope.isEmpty())
            contextScopes.append(callerScope);
        for (auto it = symbols.cbegin(); it != symbols.cend(); ++it) {
            const auto owner = cat.symbolOwners.value(it.key());
            if (!owner.isEmpty() && (!cat.fallback.contains(it.key()) || cat.fallback.value(it.key()) == it.value())) {
                if (!contextScopes.contains(owner))
                    contextScopes.append(owner);
            }
        }
        bool consistent = true;
        for (int i = 0; i < contextScopes.size() && consistent; ++i) {
            for (int j = i + 1; j < contextScopes.size(); ++j) {
                if (!cat.coexist(contextScopes[i], contextScopes[j])) {
                    consistent = false;
                    break;
                }
            }
        }
        if (!consistent) {
            contextScopes.clear();
            if (!callerScope.isEmpty())
                contextScopes.append(callerScope);
        }
        // Opportunistically refine contextScopes using renamed Wave C symbols (e.g. lc_*)
        // whose address uniquely identifies a single shiftable symbol owner coexisting with
        // all already-established context scopes.
        for (auto it = symbols.cbegin(); it != symbols.cend(); ++it) {
            if (cat.symbolOwners.contains(it.key()))
                continue;
            const auto exact = exactSymbolScopes.value(it.value());
            if (exact.size() != 1)
                continue;
            const QString owner = *exact.cbegin();
            if (contextScopes.contains(owner))
                continue;
            bool ok = true;
            for (const auto &ctx : std::as_const(contextScopes)) {
                if (!cat.coexist(ctx, owner)) {
                    ok = false;
                    break;
                }
            }
            if (ok)
                contextScopes.append(owner);
        }
        if (!callerScope.isEmpty() && address >= cat.retail.value(callerScope).start &&
            address < cat.retail.value(callerScope).bssEnd) {
            record(callerScope, address);
        } else {
            recordByAddress(address, contextScopes);
        }
        for (auto it = symbols.cbegin(); it != symbols.cend(); ++it) {
            // chaos.json's lc_roster_owner (0x801F1550) is Army Org (00087200) runtime
            // arena memory, never ovl_07 unowned BSS.
            if (step == "chaos-counter" && it.key() == "lc_roster_owner" && it.value() == 0x801F1550U)
                continue;
            const auto owner = cat.symbolOwners.value(it.key());
            if (!owner.isEmpty() && (!cat.fallback.contains(it.key()) || cat.fallback.value(it.key()) == it.value()))
                record(owner, it.value());
            else
                recordByAddress(it.value(), contextScopes);
        }
    };
    auto ingestStep = [&](const QString &step) {
        if (step.startsWith("remove-") || step == "persuasion")
            return;
        for (const auto &obs : bindings.value(step))
            ingestObs(step, obs.address, obs.retailRomStart, obs.symbols);
    };
    // The extension is compiled at registration time. Deferred builders are grouped by step.
    // Ingest every non-restoration compiled step (even when its bytes already match a reopened ROM)
    // so Pass 1 (clean ROM) and Pass 2 (reopened ROM) produce identical fixedRamBindings.
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it)
        ingestStep(it.key());
    {
        const auto wh = QJsonDocument::fromJson(readBuildFile(":/game/items/weapon-hit.json")).object();
        const quint32 whOff = wh["romOffset"].toString().toUInt(nullptr, 0);
        const quint32 whAddr = wh["ramAddress"].toString().toUInt(nullptr, 0);
        const int whSize = wh["size"].toInt();
        if (whOff && whAddr && whSize > 0 && quint64(whOff) + quint64(whSize) <= quint64(image.size()) &&
            sha256(canonicalWeaponRecovery(image.mid(qsizetype(whOff), whSize))) ==
                wh["compiledSha256"].toString().toLatin1()) {
            QMap<QString, quint32> syms;
            const auto defs = wh["symbols"].toObject();
            for (auto it = defs.begin(); it != defs.end(); ++it)
                syms[it.key()] = it.value().toString().toUInt(nullptr, 0);
            ingestObs("weapon-status", whAddr, whOff, syms);
        }
    }
    // persuasion-lookup.c calls only fixed early-boot resource_dma_read/resource_free and reads
    // its own lc_persuasion_key footer; pin only its own entry address consistently on Pass 1 & 2.
    if (persuasionInfo.offset && !waveAPlan.shiftedPersuasion)
        record("slab:resource-loader-00213b10", Persuasion::ownerAddress);
    for (auto it = owners.begin(); it != owners.end(); ++it) {
        for (const auto &r : it.value()) {
            // Earlier steps (e.g. AnimationSequences/Routes removal) may have freed and truncated
            // their own ROM-tail allocations; bytes past image.size() are no longer live.
            if (r.begin >= image.size()) continue;
            features.fixedRomWrites.append({r.begin, std::min(r.end, image.size())});
        }
    }
    bool relocatedAnimKeys = false;
    if (p.rom().revision() == 0) {
        const quint32 arKey = AnimationRoutes::resourceKey(liveRom);
        const quint32 ddKey = DirectDescriptors::resourceKey(liveRom);
        features.externalSymbols.append({"lc_animation_routes_key", arKey, {}});
        features.externalSymbols.append({"lc_direct_descriptors_key", ddKey, {}});
        relocatedAnimKeys =
            (arKey != AnimationRoutes::retailKey) || (ddKey != DirectDescriptors::retailKey);
    }
    features.expandedArenaDirectory = classPlacement.has_value();
    features.allowOverflowArena =
        !shiftableManifest.empty() || relocatedAnimKeys || !shiftableComposer.empty() ||
        persuasionInfo.offset != 0 || persuasionInfo.table2Offset != 0;
    if (classPlacement && classPlacement->layout.indexBase > 0x80243DB0U) {
        // Top-of-RAM permanent placement: Arena 0 runs unbroken from 0x80243DB0 up to
        // classPlacement->layout.indexBase, and 4 MiB shiftable overflow stacks below it.
        features.arenaFloor = 0x80243DB0U;
        features.arenaCeiling = classPlacement->layout.indexBase;
    } else {
        features.arenaFloor = classPlacement ? std::max(0x80243DB0U, classPlacement->layout.end) : 0x80243DB0U;
        if (capacityRuntime && capacityRuntime->codeAddress) {
            features.arenaFloor = std::max(
                features.arenaFloor,
                capacityRuntime->codeAddress + quint32(capacityRuntime->code.size()));
        }
        features.arenaCeiling = 0x80400000U;
    }
    if (p.rom().revision() == 0) {
        const auto tools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
        const auto expReqs = p.expansionPakRequirements();
        features.require4mbOverflow =
            (tools.hardwareTarget() == HardwareTarget::Stock4MiB && expReqs.isEmpty());
    }
    if (features.expandedArenaDirectory)
        features.fixedRamBindings.append({"slab:cold-boot-loader-00040e80", 0x80187c14, 0x8018fec0 - 0x80187c14});
    // Inject Wave C relocated data symbols into ShiftableLinker and mark pure data-reference
    // patch words as supersedable when freshly compiled shiftable C binds them natively.
    auto injectRangeSymbols = [&](quint32 lo, quint32 hi, quint32 newBase, const QString &coexistScope = {}) {
        for (auto it = cat.fallback.cbegin(); it != cat.fallback.cend(); ++it) {
            const auto &name = it.key();
            if (name.startsWith("__ob64_")) continue;
            const auto addr = it.value();
            if (addr < lo || addr >= hi) continue;
            const auto symOwner = cat.symbolOwners.value(name);
            if (!symOwner.isEmpty() && symOwner != "slab:cold-boot-loader-00040e80" && symOwner != "ovl_07")
                continue;
            features.externalSymbols.append({name, newBase + (addr - lo), coexistScope});
        }
    };
    auto injectRebindSymbols = [&](quint32 lo, quint32 hi, quint32 newBase, const QString &coexistScope = {}) {
        for (auto it = cat.fallback.cbegin(); it != cat.fallback.cend(); ++it) {
            const auto &name = it.key();
            if (name.startsWith("__ob64_")) continue;
            const auto addr = it.value();
            if (addr < lo || addr >= hi) continue;
            const auto symOwner = cat.symbolOwners.value(name);
            if (!symOwner.isEmpty() && symOwner != "slab:cold-boot-loader-00040e80" && symOwner != "ovl_07")
                continue;
            features.rebindExternalSymbols.append({name, newBase + (addr - lo), coexistScope});
        }
    };
    if (classPlacement) {
        const auto &l = classPlacement->layout;
        features.externalSymbols.append({"lc_class_records", l.records, {}});
        features.externalSymbols.append(
            {"lc_class_sprite_table", l.appearances, "slab:cold-boot-loader-00040e80"});
        features.externalSymbols.append(
            {"lc_dialogue_sprite_table", l.dialogueAppearances(), "slab:cold-boot-loader-00040e80"});
        features.externalSymbols.append({"lc_secondary_reset", classPlacement->secondaryEntry, {}});
        features.externalSymbols.append({"lc_heap_reset", classPlacement->heapEntry, {}});
        features.externalSymbols.append(
            {"lc_identity_names", l.names + PersonalNames::pointerOffset,
             "slab:cold-boot-loader-00040e80"});
        injectRebindSymbols(0x80187bccU, 0x8018aa70U, l.indexBase);
        injectRebindSymbols(0x8018ece0U, 0x8018f0beU, l.appearances);
        if (l.items) {
            features.externalSymbols.append({"lc_equipment_table", l.items + 12U, {}});
            injectRebindSymbols(0x8018c400U, 0x8018e6ccU, l.items);
            const auto liveItems = ItemData::load(liveRom);
            if (!liveItems.weaponTypes().empty()) {
                const quint32 metaAddr = l.items + quint32(liveItems.weaponTypesOffset());
                const quint32 metaRom = classPlacement->dataRomOffset + (metaAddr - l.indexBase);
                const quint32 helpRom = metaRom + u32(image, metaRom + 20);
                features.externalSymbols.append(
                    {"lc_type_groups", metaAddr + WeaponTypes::groupOffset,
                     "slab:scenario-loader-001977e0"});
                features.externalSymbols.append(
                    {"lc_weapon_type_labels", metaAddr + WeaponTypes::labelOffset, {}});
                features.externalSymbols.append(
                    {"lc_weapon_type_help_key", helpRom - WeaponTypes::helpKeyBase,
                     "slab:cold-boot-loader-00040e80"});
            }
        }
        if (l.fieldSprites() != ClassDataLayout::retailFieldSprites) {
            features.externalSymbols.append({"lc_field_sprites", l.fieldSprites(), "ovl_08"});
        }
        if (l.customFlags) {
            features.externalSymbols.append({"lc_custom_story_flags", l.customFlags, {}});
            features.externalSymbols.append(
                {"lc_event_story_flag_get", classPlacement->customFlagsGetter,
                 "slab:cold-boot-loader-00040e80"});
            features.externalSymbols.append(
                {"lc_event_story_flag_set", classPlacement->customFlagsSetter,
                 "slab:cold-boot-loader-00040e80"});
        }
        if (expandedClasses) {
            features.externalSymbols.append(
                {"lc_named_class_map", l.aliases, "slab:loader-dma-00087200"});
            features.externalSymbols.append(
                {"lc_discovery_flags", l.discovery, "slab:loader-dma-00087200"});
            features.rebindExternalSymbols.append(
                {"D_801EF3B8", l.aliases, "slab:loader-dma-00087200"});
        }
        if (waveASaveRuntime && !saveRuntimeEntries.isEmpty()) {
            features.externalSymbols.append(
                {"lc_pak_import", saveRuntimeEntries.value("lc_pak_import"),
                 "slab:cold-boot-loader-00071280"});
            features.externalSymbols.append(
                {"lc_pak_export", saveRuntimeEntries.value("lc_pak_export"),
                 "slab:cold-boot-loader-00071280"});
            features.externalSymbols.append(
                {"lc_clear_game_state", saveRuntimeEntries.value("lc_clear_game_state"),
                 "slab:cold-boot-loader-00040e80"});
            features.externalSymbols.append(
                {"lc_save_suspend_menu", saveRuntimeEntries.value("lc_save_suspend_menu"),
                 "ovl_03"});
        }
        if (l.consumables) {
            features.externalSymbols.append({"lc_consumable_table", l.consumables, {}});
            features.rebindExternalSymbols.append({"D_8018E6CC", l.consumables, {}});
            features.rebindExternalSymbols.append({"D_8018E6D2", l.consumables + 6U, {}});
        }
        if (l.itemInventory) {
            features.rebindExternalSymbols.append({"g_item_inventory", l.itemInventory, {}});
            features.rebindExternalSymbols.append({"D_80193AC2", l.itemInventory + 2U, {}});
            features.rebindExternalSymbols.append({"D_80193AC3", l.itemInventory + 3U, {}});
        }
        if (l.sortNamesKey) {
            features.externalSymbols.append(
                {"lc_consumable_sort_names_key", l.sortNamesKey, "slab:loader-dma-00087200"});
        }
    }
    if (const auto attackPlacement = AttackPlacement::read(liveRom)) {
        if (attackPlacement->waveA) {
            features.rebindExternalSymbols.append({"g_attack_table", attackPlacement->records, {}});
            features.rebindExternalSymbols.append({"g_battle_action_table", attackPlacement->records + 4U, {}});
            features.rebindExternalSymbols.append({"D_8018AA81", attackPlacement->records + 5U, {}});
            features.rebindExternalSymbols.append({"D_8018AA83", attackPlacement->records + 7U, {}});
            features.externalSymbols.append({"lc_attack_records", attackPlacement->records, {}});
            features.externalSymbols.append({"lc_attack_settings", attackPlacement->settings, {}});
            features.externalSymbols.append(
                {"lc_attack_scratch", attackPlacement->address + AttackData::scratchOffset, {}});
            features.externalSymbols.append({"lc_caption_data", attackPlacement->address, {}});
            features.externalSymbols.append({"lc_caption_state", attackPlacement->captionState, {}});
            features.externalSymbols.append({"lc_strike_state", attackPlacement->strikeState, {}});
            if (attackPlacement->effectState)
                features.externalSymbols.append({"lc_effect_state", attackPlacement->effectState, {}});
            if (attackPlacement->audioState)
                features.externalSymbols.append({"lc_audio_state", attackPlacement->audioState, {}});
            if (attackPlacement->audioSubmitEntry)
                features.externalSymbols.append({"lc_audio_submit", attackPlacement->audioSubmitEntry, {}});
        } else {
            injectRangeSymbols(AttackData::retailBase, AttackData::retailBase + AttackData::retailCount * 16U,
                               attackPlacement->records);
            const auto attackRelocs =
                QJsonDocument::fromJson(readBuildFile(":/game/attacks/relocations.json")).object();
            for (const auto &ov : attackRelocs["owners"].toArray()) {
                const auto o = ov.toObject();
                const qsizetype start = qsizetype(o["start"].toInteger());
                for (const auto &rv : o["references"].toArray()) {
                    const auto ref = rv.toObject();
                    const auto hi = start + ref["high"].toInt(), lo = start + ref["low"].toInt();
                    features.supersedableFixedWrites.append({hi, hi + 4});
                    features.supersedableFixedWrites.append({lo, lo + 4});
                }
            }
        }
    }
    if (capacityRuntime) {
        const auto b = capacityRuntime->base;
        injectRangeSymbols(0x80195560U, 0x80195560U + 0x1450U, b + 0x0000U);
        injectRangeSymbols(0x8019532cU, 0x8019532dU, b + 0x3500U);
        injectRangeSymbols(0x80195480U, 0x80195481U, b + 0x3700U);
        injectRangeSymbols(0x801971f0U, 0x801971f0U + 1250U, b + 0x3800U);
        injectRangeSymbols(0x801977d8U, 0x801977d8U + 50U, b + 0x3e00U);
        injectRangeSymbols(0x801936b8U, 0x801936b8U + 40U, b + 0x6e80U);
        features.externalSymbols.append({"D_8019367C", b + 0x6e80U - 60U, "ovl_07"});
        injectRangeSymbols(0x801910f0U, 0x801910f0U + 50U * 192U, b + 0x6f00U);
        // Stage-map BSS arrays in 0x801Fxxxx share address space with mutually exclusive battle overlays;
        // bind only their exact named stage-map symbols and restrict to scopes coexisting with ovl_07.
        const QVector<QPair<QString, quint32>> ovl07CapSymbols{
            {"g_map_unit_pool", b + 0x3e40U},
            {"D_801F2700", b + 0x3e40U + (0x801f2700U - 0x801f1080U)},
            {"g_map_unit_ptrs", b + 0x6c00U},
            {"D_801F0D28", b + 0x6c00U + (0x801f0d28U - 0x801f0cb0U)},
            {"D_801F0D2C", b + 0x6c00U + (0x801f0d2cU - 0x801f0cb0U)},
            {"D_801F0D30", b + 0x6c00U + (0x801f0d30U - 0x801f0cb0U)},
            {"D_801F0D54", b + 0x6c00U + (0x801f0d54U - 0x801f0cb0U)},
            {"D_801F0BD8", b + 0x6d00U},
            {"D_801F0C3C", b + 0x6d00U + (0x801f0c3cU - 0x801f0bd8U)},
        };
        for (const auto &[symName, symAddr] : ovl07CapSymbols)
            features.externalSymbols.append({symName, symAddr, "ovl_07"});
        features.externalSymbols.append(
            {"lc_enemy_types", capacityRuntime->symbols.value("lc_enemy_types"), {}});
        features.externalSymbols.append(
            {"lc_enemy_is_soldier", capacityRuntime->entries.value("lc_enemy_is_soldier"), {}});
        features.supersedableFixedWrites += appliedCapacityPureReferenceRanges;
        if (waveAPanelText)
            features.supersedableFixedWrites.append({0x55b28, 0x55b28 + 2444});
        if (expandedClasses)
            features.supersedableFixedWrites.append({0x15e498, 0x15e498 + 468});
        if (waveAPlan.shiftedCapacityFatigue) {
            features.externalSymbols.append(
                {"lc_member_is_soldier", capacityRuntime->entries.value("lc_member_is_soldier"), "ovl_07"});
            features.externalSymbols.append(
                {"lc_capacity_availability", capacityRuntime->symbols.value("lc_capacity_availability"), "ovl_07"});
            features.externalSymbols.append(
                {"lc_enemy_soldier_max_hp", capacityRuntime->symbols.value("lc_enemy_soldier_max_hp"), "ovl_07"});
            features.supersedableFixedWrites.append({0x132d30, 0x132d30 + 528});
            features.supersedableFixedWrites.append({0x133028, 0x133028 + 524});
            features.supersedableFixedWrites.append({0x133234, 0x133234 + 604});
            features.supersedableFixedWrites.append({0x133a8c, 0x133a8c + 340});
            features.supersedableFixedWrites.append({0x133be0, 0x133be0 + 704});
        }
        if (waveAPlan.shiftedCapacityEset) {
            if (!waveAPlan.shiftedCapacityFatigue) {
                features.externalSymbols.append(
                    {"lc_enemy_soldier_max_hp", capacityRuntime->symbols.value("lc_enemy_soldier_max_hp"), "ovl_07"});
            }
            features.supersedableFixedWrites.append({0x123458, 0x123458 + 920});
            features.supersedableFixedWrites.append({0x1237f0, 0x1237f0 + 1608});
            features.supersedableFixedWrites.append({0x123e38, 0x123e38 + 480});
            features.supersedableFixedWrites.append({0x124018, 0x124018 + 784});
            features.supersedableFixedWrites.append({0x124328, 0x124328 + 504});
        }
    }
    if (movementRuntime) {
        features.externalSymbols.append({"lc_movement_kind", movementRuntime->kindEntry, {}});
        features.externalSymbols.append({"lc_movement_rule", movementRuntime->ruleEntry, {}});
        features.externalSymbols.append({"lc_movement_factor", movementRuntime->factorEntry, {}});
        features.externalSymbols.append(
            {"lc_movement_profile_selector", movementRuntime->profileSelectorEntry, {}});
        features.externalSymbols.append(
            {"lc_movement_refresh_saved", movementRuntime->refreshSavedEntry, {}});
        features.externalSymbols.append({"lc_movement_raw", movementRuntime->rawEntry, {}});
        features.externalSymbols.append({"lc_movement_setup", movementRuntime->setupEntry, {}});
        features.externalSymbols.append({"lc_movement_priority", movementRuntime->priorityAddr, {}});
        features.externalSymbols.append({"lc_movement_curve", movementRuntime->curveAddr, "ovl_07"});
        features.rebindExternalSymbols.append({"D_801F36D8", movementRuntime->workingAddr, "ovl_07"});
        features.rebindExternalSymbols.append(
            {"D_801F3706", movementRuntime->workingAddr + 0x2EU, "ovl_07"});
        features.rebindExternalSymbols.append(
            {"D_801F3758", movementRuntime->workingAddr + 0x80U, "ovl_07"});
    }
    if (missionTableAddress) {
        const quint32 world = MissionTables::worldAddress(missionTableAddress);
        features.rebindExternalSymbols.append({"g_map_resources", missionTableAddress, {}});
        features.rebindExternalSymbols.append({"D_801E7E10", world, "ovl_07"});
        features.rebindExternalSymbols.append(
            {"D_801E8134", world + quint32(MissionTables::keyCount) * 12U, "ovl_07"});
        features.rebindExternalSymbols.append(
            {"D_801E8240", world + quint32(MissionTables::keyCount) * 16U, "ovl_07"});
    }
    if (!battlefieldModels.isEmpty() && battlefieldModelAddress) {
        features.rebindExternalSymbols.append({"D_8018F810", battlefieldModelAddress, {}});
    }
    if (relocatedBattlefieldRoots) {
        const auto bfKeys = BattlefieldClone::resourceKeys(liveRom);
        for (int i = 0; i < 5; ++i)
            features.externalSymbols.append({QString("lc_bf_root_%1").arg(i), bfKeys[i], {}});
    }
    if (campaignDataBuild.active) {
        features.externalSymbols.append(
            {"lc_campaign_data_rom", campaignDataBuild.payloadRom, "slab:cold-boot-loader-00079730"});
        features.externalSymbols.append(
            {"lc_campaign_data_size", campaignDataBuild.payloadSize, "slab:cold-boot-loader-00079730"});
    }
    if (customMissionVictory && missionTitlesKey) {
        features.externalSymbols.append(
            {"lc_mission_titles_key", missionTitlesKey, "slab:resource-dispatcher-00286bd0"});
    }
    {
        const auto scopes = shiftableComposer.touchedScopes();
        if (scopes.contains("slab:cold-boot-loader-00040e80"))
            features.supersedableFixedWrites.append({0x654a0, 0x654a0 + 69 * 9});
        if (scopes.contains("ovl_07")) {
            features.supersedableFixedWrites.append({0x13c550, 0x13c550 + 67 * 12});
            features.supersedableFixedWrites.append({0x13c874, 0x13c874 + 67 * 4});
            features.supersedableFixedWrites.append({0x13c980, 0x13c980 + 67 * 12});
        }
    }
    const auto nonComposable = exportPlan.nonComposableClaimsFor("shiftable-scopes");
    if (!nonComposable.isEmpty())
        features.supersedableFixedWrites =
            RomWriter::subtractRanges(features.supersedableFixedWrites, nonComposable);
    return features;
}

void RebuildPipeline::linkPatches(QByteArray &image, const QVector<ShiftableOverride> &overrides,
                                  ShiftableFeatureConstraints features,
                                  ShiftableFeatureConstraints *activeFeatures) {
    quint32 portalTableRom = 0;
    quint32 portalTableBytes = 0;
    quint32 newCampaignRom = 0;
    quint32 newCampaignSize = 0;
    CustomMusicRomLayout customMusicLayout;
    if (p.rom().revision() == 0) {
        if (!campaignStart.settings.isEmpty()) {
            writeNewCampaignData(image, campaignStart, &newCampaignRom, &newCampaignSize);
            if (newCampaignRom && newCampaignSize) {
                features.externalSymbols.append(
                    {"lc_campaign_table_rom", newCampaignRom, "slab:cold-boot-loader-00040e80"});
                result.report << QString("Wrote ROM-streamed starting armies table (%1 bytes at 0x%2)")
                                     .arg(newCampaignSize)
                                     .arg(newCampaignRom, 0, 16);
            }
        }
        const auto ps = p.portalSpawner() ? *p.portalSpawner() : PortalSpawner::load(p.rom());
        if (ps.hasActiveGeneralizedPortals()) {
            const QByteArray blob = ps.buildRomTable();
            if (!blob.isEmpty()) {
                while (image.size() < 0x2800000)
                    image.append(char(-1));
                while (image.size() % 16)
                    image.append(char(-1));
                portalTableRom = quint32(image.size());
                portalTableBytes = quint32(blob.size());
                if (quint64(portalTableRom) + portalTableBytes > 0x04000000ULL)
                    throw Error("Portal spawner ROM table exceeds 64 MiB cartridge ceiling");
                image.append(blob);
                features.externalSymbols.append({"lc_portal_table_rom", portalTableRom, "ovl_07"});
                result.report << QString("Wrote ROM-streamed portal table (%1 bytes at 0x%2)")
                                     .arg(portalTableBytes)
                                     .arg(portalTableRom, 0, 16);
            }
        }
        const auto cm = p.customMusic() ? *p.customMusic() : CustomMusicLibrary::load(p.rom());
        if (!cm.isEmpty()) {
            customMusicLayout = cm.appendToRom(image);
            features.externalSymbols.append({"lc_custom_bgm_table_rom",
                                             customMusicLayout.tableRomOffset,
                                             "slab:boot-resource-loader-0003f1b0"});
            shiftableManifest.customMusic = customMusicLayout.manifestMeta;
            result.report << QString("Wrote %1 custom music track(s) (%2 bytes at 0x%3)")
                                 .arg(cm.tracks().size())
                                 .arg(customMusicLayout.totalSpanBytes)
                                 .arg(customMusicLayout.totalSpanStart, 0, 16);
        }
    }
    if (activeFeatures)
        *activeFeatures = features;
    const auto before = image;
    quint32 preLinkArKey = AnimationRoutes::retailKey;
    quint32 preLinkDdKey = DirectDescriptors::retailKey;
    if (p.rom().revision() == 0) {
        const auto preLinkRom = Rom::fromBytes(before);
        preLinkArKey = AnimationRoutes::resourceKey(preLinkRom);
        preLinkDdKey = DirectDescriptors::resourceKey(preLinkRom);
    }
    // The final checksum belongs to verifyExport, after any compatible fixed and tail patches.
    auto linked = ShiftableLinker(compiler.toolsRoot()).link(
        p.rom().bytes(), image, overrides, features, false,
        [this](const QString &activity, int completed, int total) {
            reporter.activity(activity, completed, total);
        });
    if (features.require4mbOverflow && !shiftableManifest.arena4mbLifetime.value_or(false)) {
        const quint32 effectiveCeiling =
            (linked.layout.overflow.romStart && linked.layout.overflow.arenaInitHookRom)
                ? linked.layout.overflow.ramBase
                : features.arenaCeiling;
        if (effectiveCeiling < 0x803B4000U) {
            addArena4mbLifetimeRules(shiftableComposer, shiftableManifest);
            const auto retryOverrides = shiftableComposer.compose();
            image = before;
            linked = ShiftableLinker(compiler.toolsRoot()).link(
                p.rom().bytes(), image, retryOverrides, features, false,
                [this](const QString &activity, int completed, int total) {
                    reporter.activity(activity, completed, total);
                });
        }
    }
    result.invalidatedRetailSpans = linked.invalidatedRetailSpans;
    if (!linked.skippedWaveCSymbols.isEmpty()) {
        result.report << QString("Preserved %1 Wave C hook symbol(s) during shiftable overflow linking: %2")
                             .arg(linked.skippedWaveCSymbols.size())
                             .arg(linked.skippedWaveCSymbols.join(", "));
    }
    for (const auto &range : enabledUserPatchRanges(p.codePatches()))
        for (const auto &span : std::as_const(result.invalidatedRetailSpans))
            if (range.begin < span.end && span.begin < range.end)
                throw Error("Fixed user patch writes into an abandoned retail overlay slot");
    for (const auto &w : std::as_const(linked.writes))
        if (w.offset < before.size())
            preUserPatchSnapshots.append({w.offset, before.mid(w.offset, w.bytes.size())});
    QMap<QString, QJsonArray> targets;
    for (const auto &v : p.codePatches()) {
        const auto patch = v.toObject();
        if (!isShiftablePatch(patch) || !patch["enabled"].toBool(true)) continue;
        const auto target = shiftableTarget(patch);
        QJsonObject edit{{"id", patch["id"]}, {"unit", target.unit}};
        if (!target.symbol.isEmpty()) edit["owner"] = target.symbol;
        targets[target.scope].append(edit);
    }
    QStringList shiftedScopeNames;
    for (const auto &s : std::as_const(linked.layout.scopes)) {
        if (s.mode == "retail") continue;
        shiftedScopeNames << s.id;
        result.shiftedScopes.append(QJsonObject{
            {"scope", s.id}, {"patches", targets.value(s.id)}, {"linkMode", s.mode}, {"relocatedToTail", linked.relocatedToTail.contains(s.id)},
            {"overlayDescriptor", s.overlayId < 0 ? QJsonValue() : QJsonValue(QString::fromLatin1(s.descriptor().toHex()))},
            {"romStart", qint64(s.romStart)}, {"romEnd", qint64(s.romEnd)}, {"vramStart", qint64(s.start)},
            {"movedSymbolCount", linked.movedSymbolCounts.value(s.id)},
            {"cascadedScopes", QJsonArray::fromStringList(linked.cascadedScopes)}});
        result.report << QString("Linked %1 (%2), %3 moved symbols").arg(s.id, s.mode)
                             .arg(linked.movedSymbolCounts.value(s.id));
    }

    if (campaignDataBuild.active) {
        for (const auto &s : std::as_const(linked.layout.scopes)) {
            if (s.id == "slab:cold-boot-loader-00079730" && s.bssEnd > CampaignPlacement::dataRamBase)
                throw Error("World-map code exceeds its memory allocation below campaign data (0x801B0000)");
        }
        shiftableManifest.campaignDataRom = campaignDataBuild.descriptor;
        shiftableManifest.campaignDataSize = campaignDataBuild.totalSize;
        shiftableManifest.campaignVersion = campaignDataBuild.version;
    }
    if (customMissionVictory && missionTitlesKey)
        shiftableManifest.missionTitlesKey = missionTitlesKey;
    // Write authoritative LCBF0001 manifest (structural layout hash excludes candidateSha256).
    if (p.rom().revision() == 0) {
        shiftableManifest.animationRoutesKey =
            (preLinkArKey != AnimationRoutes::retailKey) ? preLinkArKey : 0U;
        shiftableManifest.directDescriptorKey =
            (preLinkDdKey != DirectDescriptors::retailKey) ? preLinkDdKey : 0U;
    }
    if (persuasionInfo.offset || persuasionInfo.table2Offset) {
        shiftableManifest.persuasionOffset = persuasionInfo.offset;
        shiftableManifest.persuasionSize = persuasionInfo.size;
        shiftableManifest.persuasionTable2Offset = persuasionInfo.table2Offset;
        shiftableManifest.persuasionTable2Size = persuasionInfo.table2Size;
    }
    const bool hasBuiltinShift =
        !shiftableManifest.empty() || !shiftedScopeNames.isEmpty() || !linked.writes.isEmpty();
    if (hasBuiltinShift) {
        if (p.rom().revision() == 0) {
            const auto tools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
            if (tools.hardwareTargetExplicit()) {
                shiftableManifest.hardwareTarget =
                    (tools.hardwareTarget() == HardwareTarget::ExpansionPak8MiB) ? QStringLiteral("8mb")
                                                                                 : QStringLiteral("4mb");
            }
        }
        if (linked.layout.overflow.romStart) {
            const auto &ov = linked.layout.overflow;
            const quint32 ovfBytes = ov.romEnd - ov.romStart;
            if (ov.arenaInitHookRom) {
                result.report << QString("Placed shiftable overflow in 4 MiB Stock N64 top-of-RAM slice at 0x%1 (%2 bytes code, %3 bytes BSS)")
                                     .arg(ov.ramBase, 8, 16, QChar('0'))
                                     .arg(ovfBytes)
                                     .arg(ov.bssBytes);
            } else {
                result.report << QString("Placed shiftable overflow in 8 MiB Expansion Pak RAM at 0x%1 (%2 bytes code, %3 bytes BSS)")
                                     .arg(ov.ramBase, 8, 16, QChar('0'))
                                     .arg(ovfBytes)
                                     .arg(ov.bssBytes);
            }
        }
        shiftableManifest.shiftedScopes = shiftedScopeNames;
        shiftableManifest.shiftedWriteSpans.clear();
        if (newCampaignRom && newCampaignSize) {
            shiftableManifest.newCampaignRom = newCampaignRom;
            shiftableManifest.newCampaignSize = newCampaignSize;
            shiftableManifest.shiftedWriteSpans.append({newCampaignRom, newCampaignSize});
        }
        if (portalTableRom && portalTableBytes)
            shiftableManifest.shiftedWriteSpans.append({portalTableRom, portalTableBytes});
        if (customMusicLayout.totalSpanStart && customMusicLayout.totalSpanBytes)
            shiftableManifest.shiftedWriteSpans.append(
                {customMusicLayout.totalSpanStart, customMusicLayout.totalSpanBytes});
        shiftableManifest.retailOverlayDescriptors.clear();
        shiftableManifest.retailGapSpans.clear();
        shiftableManifest.overflowBootChainedTarget = linked.layout.overflow.chainedTarget;
        shiftableManifest.overflowRomStart = linked.layout.overflow.romStart;
        shiftableManifest.overflowRamBase = linked.layout.overflow.ramBase;
        shiftableManifest.overflowBytes =
            linked.layout.overflow.romEnd > linked.layout.overflow.romStart
                ? (linked.layout.overflow.romEnd - linked.layout.overflow.romStart)
                : 0U;
        shiftableManifest.overflowBssBase = linked.layout.overflow.bssBase;
        shiftableManifest.overflowBssBytes = linked.layout.overflow.bssBytes;
        shiftableManifest.effectSymbols.clear();
        if (shiftedScopeNames.contains("ovl_10") || shiftedScopeNames.contains("ovl_11") ||
            shiftedScopeNames.contains("ovl_12")) {
            static const QSet<QString> kEffectSyms{
                "func_0024E9BC", "func_00208DC8", "battle_call_callback_f4", "battle_actor_get_pose_y_offset",
                "func_00260F30", "func_00263400", "func_00263120", "func_002625AC", "func_00261F84",
                "func_00262DD4", "func_00262F50", "func_001F3790", "func_0024BF04",
                "g_battle_scene_context", "g_battle_command_stream", "D_801D0810", "D_801D0770",
                "D_80220D80", "D_80220D84", "D_80220D88", "D_80220D8C", "D_80220D90", "D_80220D94",
                "D_80220E8E", "D_80220D68", "D_80220D6C", "D_80220D64", "D_80220D70",
                "D_80220DA0", "D_80220DA4", "D_80220DA8", "D_80220DAC",
                "D_80220D50", "D_80220D54", "D_80220D58", "D_80220E10", "D_80220E14",
                "D_80220CA0", "D_80220CA4", "D_80220CA8", "D_80220CAC", "D_80220CB0",
                "D_80220F20", "D_80220EE0", "D_80220FF0", "D_80220E90", "D_80220E20", "D_80220DB8"};
            for (const auto &sym : std::as_const(linked.layout.symbols)) {
                if ((sym.scope == "ovl_10" || sym.scope == "ovl_11" || sym.scope == "ovl_12") &&
                    kEffectSyms.contains(sym.name) && sym.vram) {
                    shiftableManifest.effectSymbols.insert(sym.name, sym.vram);
                }
            }
        }
        for (const auto &w : std::as_const(linked.writes)) {
            if (w.offset == 16 && w.bytes.size() == 8) continue;
            shiftableManifest.shiftedWriteSpans.append({w.offset, quint32(w.bytes.size())});
            if (w.offset >= 0x387c0U && w.offset < 0x387c0U + 40U * 32U && ((w.offset - 0x387c0U) % 40U) == 0 && w.bytes.size() == 40) {
                const int ovlId = int((w.offset - 0x387c0U) / 40U);
                shiftableManifest.retailOverlayDescriptors.insert(ovlId, before.mid(qsizetype(w.offset), 40));
            } else if (w.offset < 0x2800000U && !(w.offset == 0x25A8U && w.bytes.size() == 4) &&
                       !(w.offset == 0x34f70U && w.bytes.size() == 144) &&
                       quint64(w.offset) + quint64(w.bytes.size()) <= quint64(before.size())) {
                // Record any bytes inside the write span that are not covered by accepted-rom.bin
                // (e.g., unclaimed overlay padding or pre-existing Wave C bytes) so restoreShiftedWrites
                // can reconstruct the exact pre-shiftable ROM image.
                QByteArray probe = image.mid(qsizetype(w.offset), w.bytes.size());
                QByteArray simulated = image;
                restoreAcceptedRomRange(simulated, w.offset, quint32(w.bytes.size()));
                const QByteArray afterRestore = simulated.mid(qsizetype(w.offset), w.bytes.size());
                const QByteArray preBytes = before.mid(qsizetype(w.offset), w.bytes.size());
                int pos = 0;
                while (pos < preBytes.size()) {
                    if (afterRestore.at(pos) == preBytes.at(pos)) {
                        ++pos;
                        continue;
                    }
                    const int runStart = pos;
                    while (pos < preBytes.size() && afterRestore.at(pos) != preBytes.at(pos))
                        ++pos;
                    shiftableManifest.retailGapSpans.insert(w.offset + quint32(runStart),
                                                            preBytes.mid(runStart, pos - runStart));
                }
            }
        }
        shiftableManifest.structuralLayoutSha256 = ShiftableManifest::structuralLayoutHash(linked.layout);
        ShiftableManifest::write(image, shiftableManifest);
        result.report << QString("Wrote LCBF0001 shiftable manifest covering %1 scope(s)")
                             .arg(shiftedScopeNames.size());
    }
    result.linkedLayout = std::move(linked.layout);
}

void RebuildPipeline::prepareProject() {
    priorShiftableManifest = ShiftableManifest::read(p.rom());
    exportPlan.restore("remove-shiftable-manifest", [this](QByteArray &image) {
        if (priorShiftableManifest) {
            ShiftableManifest::restoreShiftedWrites(image, *priorShiftableManifest);
            if (const auto priorCap = CapacityPlacement::read(p.runtimeRom())) {
                for (const auto &patch : priorCap->patches) {
                    if (image.mid(patch.site, patch.after.size()) == patch.after)
                        image.replace(patch.site, patch.before.size(), patch.before);
                }
            }
        }
    });
    if (priorShiftableManifest) {
        ExportPlan::Ranges restoredRanges;
        for (const auto &[off, sz] : priorShiftableManifest->shiftedWriteSpans)
            if (sz) restoredRanges.append({qsizetype(off), qsizetype(off + sz)});
        for (auto it = priorShiftableManifest->retailGapSpans.cbegin();
             it != priorShiftableManifest->retailGapSpans.cend(); ++it)
            if (!it.value().isEmpty())
                restoredRanges.append({qsizetype(it.key()), qsizetype(it.key() + quint32(it.value().size()))});
        if (!restoredRanges.isEmpty()) {
            for (const auto *later : {"remove-weapon-types", "remove-item-trees", "remove-attack-references",
                                      "remove-high-attack", "remove-user-extension", "remove-custom-encounters",
                                      "consumable-effects", "item-icons",
                                      "encounters", "custom-rewards", "custom-encounters", "persuasion",
                                      "shops", "class-runtime", "army-capacity",
                                      "animation-overrides", "body-markers", "body-selection",
                                      "pose-runtime", "body-visual-policy", "game-rules",
                                      "descriptions", "portraits", "weapon-types", "scenarios",
                                      "category-icons", "army-artwork", "day-night-transforms"})
                exportPlan.compose(later, "remove-shiftable-manifest", restoredRanges);
        }
    }
    exportPlan.restore("remove-weapon-types", [this](QByteArray &image) {
        image = removeWeaponTypes(Rom::fromBytes(image), compiler, directory);
    });
    const auto priorItemTrees = ConsumableTreePlacement::read(p.rom());
    if (priorItemTrees ||
        (priorShiftableManifest && !priorShiftableManifest->consumableEffects.isEmpty()) ||
        p.rom().bytes().mid(ConsumableEffects::romOffset + 1300, 8) == "LCCONS01")
        p.loadConsumableEffects();
    exportPlan.restore("remove-item-trees", [priorItemTrees](QByteArray &image) {
        if (priorItemTrees)
            image = priorItemTrees->remove(Rom::fromBytes(image));
    });
    const auto priorAttacks = AttackPlacement::read(p.rom());
    if (priorAttacks)
        p.loadAttacks();
    relocateAttacks = p.attacks() && (p.attacks()->modified() || priorAttacks.has_value());
    exportPlan.restore("remove-attack-references", [this](QByteArray &image) {
        image = removeAttackReferences(Rom::fromBytes(image));
    });
    priorUserExt = UserExtensionPlacement::read(p.rom());
    exportPlan.restore("remove-high-attack", [this](QByteArray &image) {
        const auto priorHa = HighAttack::load(Rom::fromBytes(image));
        if (!priorHa.isLegacyV23())
            return;
        BuildResult staged{image, {}};
        rebuildHighAttack(p, compiler, directory, staged, 0, true);
        image = std::move(staged.image);
        result.report += staged.report;
    });
    exportPlan.restore("remove-legacy-8mb-tools", [this](QByteArray &image) {
        if (p.rom().revision() != 0)
            return;
        const auto romNow = Rom::fromBytes(image);
        // Cleanly strip any legacy 8 MiB installs before 4 MiB shiftable C runs, without
        // touching unrecognized foreign bytes.
        if (image.mid(0x27C1000, 4) != QByteArray(4, char(-1)) &&
            ChaosCounter::load(romNow).installation() == ChaosCounter::Installation::Native &&
            !(priorShiftableManifest && priorShiftableManifest->chaosCounter.has_value())) {
            for (const auto &v : ChaosCounter::sites()) {
                const auto site = v.toObject();
                const int at = site["rom"].toInt(), size = site["size"].toInt();
                const auto name = site["name"].toString();
                if (name == "native-hook")
                    image.replace(at, size, acceptedRomBytes(at, size));
                else
                    image.replace(at, size, QByteArray(size, name == "source-module" ? char(-1) : 0));
            }
        }
        for (auto kind : {ToolLabel::Luck, ToolLabel::Alignment}) {
            const auto def = DisplayTool::definition(kind);
            const auto sites = def["sites"].toArray();
            const int modRom = sites.last().toObject()["rom"].toInt();
            const bool hasManifest =
                priorShiftableManifest &&
                (kind == ToolLabel::Alignment ? priorShiftableManifest->displayAlignment.has_value()
                                              : priorShiftableManifest->displayLuck.has_value());
            if (image.mid(modRom, 4) != QByteArray(4, char(-1)) && !hasManifest &&
                DisplayTool::load(Rom::fromBytes(image), kind).installation() == DisplayTool::Installation::Native) {
                for (const auto &v : sites) {
                    const auto site = v.toObject();
                    const int at = site["rom"].toInt(), size = site["size"].toInt();
                    const auto name = site["name"].toString();
                    if (name == "native-hook")
                        image.replace(at, size, acceptedRomBytes(at, size));
                    else
                        image.replace(at, size, QByteArray(size, name == "source-module" ? char(-1) : 0));
                }
            }
        }
        if (image.mid(0x27B0000, 4) == "OBSO") {
            const auto inspected = AnimationOverrideImage::inspect(Rom::fromBytes(image));
            if (inspected.recognized() && inspected.version() == 3) {
                const auto def = AnimationOverrideImage::definition();
                const auto layout = def["layout"].toObject();
                for (const auto &v : def["sites"].toArray()) {
                    const auto site = v.toObject();
                    const int at = site["offset"].toInt(), size = site["size"].toInt();
                    image.replace(at, size, AnimationOverrideImage::retailOwner(at, size));
                }
                image.replace(layout["bootstrapZ64"].toInt(), layout["bootstrapSize"].toInt(),
                              QByteArray(layout["bootstrapSize"].toInt(), 0));
                image.replace(layout["moduleZ64"].toInt(), layout["moduleSize"].toInt(),
                              QByteArray(layout["moduleSize"].toInt(), char(-1)));
            }
        }
        if (image.mid(0x27C6000, 8) == "LCRESXP1") {
            const auto gr = GameRules::load(Rom::fromBytes(image));
            if (gr.unavailable("reserve").isEmpty()) {
                image.replace(0x27C6000, 4096, QByteArray(4096, char(-1)));
                if (GothRuntime::read(Rom::fromBytes(image))) {
                    const auto retailOwner = GothRuntime::definition()["retail"].toObject();
                    const auto orig = compiler.compileQualifiedOwner(retailOwner, directory, "settlement_retail_strip");
                    image.replace(GothRuntime::offset, GothRuntime::size, orig.code);
                }
            }
        }
        // Cleanly strip any legacy Wave C body/pose/animation runtime installs before Wave A links.
        auto restoreRange = [&](int offset, int size) {
            image.replace(offset, size, acceptedRomBytes(offset, size));
        };
        if (poseHeightRuntimeAddress(p.rom(), priorClassPlacement))
            restoreRange(0x20d590, 196);
        const bool hadLegacyVpol =
            image.mid(BodyVisualPolicyImage::descriptorOffset, 8) == "LC05VPOL";
        if (hadLegacyVpol ||
            (!priorShiftableManifest && BodyMarkerImage::mode(Rom::fromBytes(image)) == 1)) {
            for (const auto &o : BodyVisualPolicyImage::owners(true)) {
                const int at = o["start"].toInt(), sz = o["size"].toInt();
                if (hadLegacyVpol || o["id"].toString() == "00205C88") {
                    restoreRange(at, sz);
                    for (const auto &tv : o["tables"].toArray()) {
                        const auto t = tv.toObject();
                        restoreRange(t["start"].toInt(), t["size"].toInt());
                    }
                }
            }
            if (hadLegacyVpol) {
                const auto q = BodyVisualPolicyImage::catalog()["query"].toObject();
                restoreRange(q["start"].toInt(), q["size"].toInt());
                restoreRange(BodyVisualPolicyImage::settingsOffset, 4);
                restoreRange(BodyVisualPolicyImage::directoryOffset, 4);
                image.replace(BodyVisualPolicyImage::descriptorOffset,
                              BodyVisualPolicyImage::descriptorSize,
                              QByteArray(BodyVisualPolicyImage::descriptorSize, char(-1)));
            }
        }
        if (image.mid(PoseRuntimeImage::descriptorOffset, 8) == "LC05POSE") {
            restoreRange(PoseRuntimeImage::poseOffset, PoseRuntimeImage::poseSize);
            restoreRange(PoseRuntimeImage::readerOffset, PoseRuntimeImage::readerSize);
            restoreRange(PoseRuntimeImage::battleTransferOffset,
                         PoseRuntimeImage::battleTransferSize);
            restoreRange(PoseRuntimeImage::battleDispatchOffset,
                         PoseRuntimeImage::battleDispatchSize);
            restoreRange(PoseRuntimeImage::battleDurationOffset,
                         PoseRuntimeImage::battleDurationSize);
            restoreRange(PoseRuntimeImage::battleDurationDispatchOffset,
                         PoseRuntimeImage::battleDurationDispatchSize);
            restoreRange(PoseRuntimeImage::widthsOffset, PoseRuntimeImage::widthsSize);
            image.replace(PoseRuntimeImage::descriptorOffset, PoseRuntimeImage::descriptorSize,
                          QByteArray(PoseRuntimeImage::descriptorSize, char(-1)));
        }
        if (image.mid(BodySelectionImage::descriptorOffset, 8) == "LC05BSEL") {
            restoreRange(BodySelectionImage::offset, BodySelectionImage::size);
            image.replace(BodySelectionImage::descriptorOffset, BodySelectionImage::descriptorSize,
                          QByteArray(BodySelectionImage::descriptorSize, char(-1)));
        }
        if (image.mid(LeaderSelectionImage::descriptorOffset, 8) == "LC05LEAD") {
            restoreRange(LeaderSelectionImage::offset, LeaderSelectionImage::size);
            image.replace(LeaderSelectionImage::descriptorOffset,
                          LeaderSelectionImage::descriptorSize,
                          QByteArray(LeaderSelectionImage::descriptorSize, char(-1)));
        }
        if (image.mid(DirectDescriptors::descriptorOffset, 8) == "LC05DRTE" &&
            u32(image, DirectDescriptors::descriptorOffset + 8) == 1) {
            for (const auto &[hi, lo] : DirectDescriptors::sites()) {
                restoreRange(hi, 4);
                restoreRange(lo, 4);
            }
            put32(image, DirectDescriptors::descriptorOffset + 8, 2U);
        }
        if (image.mid(AnimationRoutes::descriptorOffset, 8) == "LC05ARTE") {
            const quint32 arVer = u32(image, AnimationRoutes::descriptorOffset + 8);
            if (arVer >= 1 && arVer <= 4) {
                restoreRange(0x6e810, 152);
                restoreRange(0x1b902c, 244);
                for (const auto &[hi, lo] : AnimationRoutes::sites()) {
                    restoreRange(hi, 4);
                    restoreRange(lo, 4);
                }
                put32(image, AnimationRoutes::descriptorOffset + 8, arVer + 4U);
            }
        }
        // Cleanly strip legacy Wave C Phase 2A code installs when upgrading older ROMs.
        if (image.mid(Persuasion::ownerOffset + Persuasion::descriptorOffset, 8) == "LCPERS02")
            restoreRange(Persuasion::ownerOffset, Persuasion::ownerSize);
        if (image.mid(CreatureRewards::descriptorOffset, 8) == "LC05REWD" &&
            u32(image, CreatureRewards::descriptorOffset + 8) == 1U) {
            restoreRange(CreatureRewards::ownerOffset, CreatureRewards::ownerSize);
            put32(image, CreatureRewards::descriptorOffset + 8, 2U);
            put32(image, CreatureRewards::descriptorOffset + 32, 0U);
            put32(image, CreatureRewards::descriptorOffset + 60,
                  crc32(image.mid(CreatureRewards::descriptorOffset, 60)));
        }
        if (image.mid(IconArtwork::descriptorOffset, 8) == "LC05ICON" &&
            u32(image, IconArtwork::descriptorOffset + 8) == 1U) {
            for (const auto &spec : IconArtwork::specs())
                for (const auto &[hi, lo] : spec.sites) {
                    restoreRange(hi, 4);
                    restoreRange(lo, 4);
                }
            put32(image, IconArtwork::descriptorOffset + 8, 2U);
        }
        if (image.mid(ShopPlacement::descriptorOffset, 8) == "LC05SHOP") {
            const quint32 sVer = u32(image, ShopPlacement::descriptorOffset + 8);
            if (sVer >= 1 && sVer <= 5) {
                for (const auto &v : shopRuntimeCatalog()["owners"].toArray()) {
                    const auto o = v.toObject();
                    restoreRange(o["start"].toInt(), o["size"].toInt());
                }
                for (const auto &v : shopConsumerOwners())
                    for (const auto &t : v.toObject()["tables"].toArray()) {
                        const auto tb = t.toObject();
                        restoreRange(tb["start"].toInt(), tb["size"].toInt());
                    }
                put32(image, ShopPlacement::descriptorOffset + 8, 6U);
                put32(image, ShopPlacement::descriptorOffset + 32, 0U);
                image.replace(ShopPlacement::descriptorOffset + 36, 24, QByteArray(24, 0));
                put32(image, ShopPlacement::descriptorOffset + 60,
                      crc32(image.mid(ShopPlacement::descriptorOffset, 60)));
            }
        }
        if (image.mid(ScenarioRates::descriptorOffset, 8) == "LC05RATE" &&
            u32(image, ScenarioRates::descriptorOffset + 8) == 1U) {
            restoreRange(EncounterRate::romOffset, EncounterRate::codeSize);
            put32(image, ScenarioRates::descriptorOffset + 8, 2U);
            put32(image, ScenarioRates::descriptorOffset + 32, 0U);
            put32(image, ScenarioRates::descriptorOffset + 60,
                  crc32(image.mid(ScenarioRates::descriptorOffset, 60)));
        } else if (EncounterRate::hasPolicy(image)) {
            restoreRange(EncounterRate::romOffset, EncounterRate::codeSize);
        }
        if (ToolSettings::readCompiledExperience(Rom::fromBytes(image)))
            restoreRange(ToolSettings::experienceOwnerOffset, ToolSettings::experienceOwnerSize);
        if (GothRuntime::read(Rom::fromBytes(image))) {
            restoreRange(GothRuntime::offset, GothRuntime::size);
            for (const auto &v : GothRuntime::definition()["retail"].toObject()["tables"].toArray()) {
                const auto tb = v.toObject();
                restoreRange(tb["start"].toInt(), tb["size"].toInt());
            }
        }
        // Cleanly strip recognized legacy Wave C game/status rule patches so Wave A
        // compiles from canonical accepted C (and resetting a rule to retail yields a clean ROM).
        {
            const auto grNow = GameRules::load(Rom::fromBytes(image));
            const auto ruleSites =
                QJsonDocument::fromJson(readBuildFile(":/game/tools/game-rules.json")).object();
            for (auto it = ruleSites.begin(); it != ruleSites.end(); ++it) {
                const QString rName = it.key();
                if (rName == "bgmVolume" || rName == "reserve" || rName == "trainingXp" || rName == "goth")
                    continue;
                const QString grp = rName.startsWith("deployment") ? QStringLiteral("deployment") : rName;
                if (!grNow.unavailable(grp).isEmpty())
                    continue;
                const auto site = it->toObject();
                const int at = site["offset"].toInt(), sz = site["size"].toInt();
                if (at > 0 && sz > 0 && at + sz <= image.size()) {
                    const QByteArray retail = acceptedRomBytes(at, sz);
                    if (image.mid(at, sz) != retail)
                        image.replace(at, sz, retail);
                }
            }
            const auto statusSites =
                QJsonDocument::fromJson(readBuildFile(":/game/tools/status-effects.json")).object();
            for (auto it = statusSites.begin(); it != statusSites.end(); ++it) {
                const QString sName = it.key();
                const QString grp = sName == "statusWake" ? QStringLiteral("statusSleep") : sName;
                if (!grNow.unavailable(grp).isEmpty())
                    continue;
                const auto site = it->toObject();
                const int at = site["offset"].toInt(), sz = site["size"].toInt();
                if (at > 0 && sz > 0 && at + sz <= image.size()) {
                    const QByteArray retail = acceptedRomBytes(at, sz);
                    if (image.mid(at, sz) != retail)
                        image.replace(at, sz, retail);
                }
            }
            // Strip legacy Wave C encounter table writes in ovl_07 so Wave A owns D_801ED740/D_801ED760.
            if (image.size() >= Encounters::poolOffset + Encounters::poolCount * Encounters::slotCount * 2) {
                const QByteArray retailTables = acceptedRomBytes(Encounters::rateOffset, 0x3d8);
                if (image.mid(Encounters::rateOffset, 0x3d8) != retailTables) {
                    if (!p.encounters())
                        p.loadEncounters();
                    image.replace(Encounters::rateOffset, 0x3d8, retailTables);
                }
            }
            // Strip legacy Wave C Phase 2B/2C installs when upgrading older ROMs to Wave A.
            if (image.mid(ConsumableEffects::romOffset + 1300, 8) == "LCCONS01")
                restoreRange(ConsumableEffects::romOffset, ConsumableEffects::codeSize);
            if (image.mid(LeaderAffinity::offset + LeaderAffinity::directoryOffset, 8) == "LCAF0003")
                restoreRange(LeaderAffinity::offset, LeaderAffinity::size);
            if (!(priorShiftableManifest && priorShiftableManifest->classRuntime.value_or(false)) &&
                image.mid(0x19554c, 0x284) != acceptedRomBytes(0x19554c, 0x284) &&
                scenarioMemberRuntimeInstalled(Rom::fromBytes(image))) {
                restoreRange(0x19554c, 0x284);
            }
            if (image.size() >= 0x23a5ec + 0xa5c &&
                image.mid(0x23a5ec, 0xa5c) != acceptedRomBytes(0x23a5ec, 0xa5c) &&
                !(priorShiftableManifest && priorShiftableManifest->trainingConstructor.value_or(false))) {
                restoreRange(0x23a5ec, 0xa5c);
            }
            if (image.mid(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize) !=
                    acceptedRomBytes(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize) &&
                image.mid(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize) !=
                    acceptedRomBytes(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize)) {
                restoreRange(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize);
                restoreRange(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize);
            }
            if (priorClassPlacement && priorClassPlacement->descriptionEntry) {
                restoreRange(0x564d0, 428);
                restoreRange(0x15e498, 468);
                const qsizetype cOff = ClassPlacement::descriptorRomOffset;
                if (u32(image, cOff + 8) == 3U)
                    put32(image, cOff + 8, 2U);
                put32(image, cOff + 100, 0U);
                put32(image, cOff + 124, crc32(image.mid(cOff, 124)));
            }
            auto stripTextV1 = [&](qsizetype descOff, const char *magic) {
                if (image.mid(descOff, 8) == magic && u32(image, descOff + 8) == 1U) {
                    restoreRange(ActionTextPlacement::funcOwnerOffset, ActionTextPlacement::funcOwnerSize);
                    restoreRange(ActionTextPlacement::directoryOwnerOffset,
                                 ActionTextPlacement::directoryOwnerSize);
                    put32(image, descOff + 8, 2U);
                    put32(image, descOff + 60, crc32(image.mid(descOff, 60)));
                }
            };
            stripTextV1(ClassTextPlacement::descriptorOffsetFor(ClassTextKind::Classes), "LC05TEXT");
            stripTextV1(ClassTextPlacement::descriptorOffsetFor(ClassTextKind::Items), "LC05TEXT");
            stripTextV1(ClassTextPlacement::descriptorOffsetFor(ClassTextKind::Consumables), "LC05TEXT");
            stripTextV1(ActionTextPlacement::descriptorOffset, "LCACTX01");
            stripTextV1(LocationTextPlacement::descriptorOffset, "LCLOCT01");
            if (image.mid(CategoryIcons::descriptorOffset, 8) == "LC05CATS" &&
                u32(image, CategoryIcons::descriptorOffset + 8) == 1U) {
                restoreRange(CategoryIcons::ownerHigh, 4);
                restoreRange(CategoryIcons::ownerLow, 4);
                if (!(p.categoryIcons() && (p.categoryIcons()->modified() || familyTabs)))
                    put32(image, CategoryIcons::descriptorOffset + 8, 2U);
            }
            if (image.mid(AvatarLibrary::descriptorOffset, 8) == "LC05AVTR" &&
                u32(image, AvatarLibrary::descriptorOffset + 8) == 1U) {
                for (const auto &[hi, lo] : AvatarLibrary::sites()) {
                    restoreRange(hi, 4);
                    restoreRange(lo, 4);
                }
                if (!avatarEdits)
                    put32(image, AvatarLibrary::descriptorOffset + 8, 2U);
            }
            if (image.mid(ArmyArtwork::descriptorOffset, 8) == "LC05ARMY" &&
                u32(image, ArmyArtwork::descriptorOffset + 8) == 1U) {
                for (const auto &spec : ArmyArtwork::specs())
                    for (const auto &[hi, lo] : spec.sites) {
                        restoreRange(hi, 4);
                        restoreRange(lo, 4);
                    }
                if (!(p.armyArtwork() && p.armyArtwork()->pixelsModified()))
                    put32(image, ArmyArtwork::descriptorOffset + 8, 2U);
            }
            // Strip legacy Wave C Phase 3A installs (LCEVTVM1, LC05SCPT v7 refs, LCSCLOG1)
            // when upgrading older ROMs to Wave A.
            if (eventVmFeatures(image) != 0) {
                restoreRange(0x46854, 4672);
                restoreRange(0x66638, 1308);
            }
            if (image.mid(SceneProgramResources::descriptorOffset, 8) == "LC05SCPT" &&
                u32(image, SceneProgramResources::descriptorOffset + 8) == 7U) {
                for (const int at : {0x47f40, 0x47f44, 0x480c4, 0x480cc, 0x483a4, 0x483ac, 0x48448, 0x48458})
                    restoreRange(at, 4);
                put32(image, SceneProgramResources::descriptorOffset + 8, 8U);
                put32(image, SceneProgramResources::descriptorOffset + 92,
                      crc32(image.mid(SceneProgramResources::descriptorOffset, 92)));
            }
            if ((u32(image, 0x284288) >> 26) == 2U && hasSceneLogicRuntime(p.rom())) {
                restoreRange(0x284288, 8);
                restoreRange(0x2a0738, 4);
            }
            // Strip legacy Wave C Phase 3B installs (LCCAMP01, LCMISN01/02, LC08FLDS v1-v3)
            // when upgrading older ROMs to Wave A.
            if (priorCampaignPlacement && !priorCampaignPlacement->isWaveA) {
                restoreRange(0x514ec, 0xc4);
                restoreRange(0x48a68, 0x88);
                restoreRange(0x858e4, 80);
                restoreRange(0x86040, 1120);
                restoreRange(0x864a0, 320);
            }
            if (priorLegacyMissionRuntime) {
                restoreRange(0x1390f0, 0xb20);
                for (int at : missionBriefingCalls)
                    restoreRange(at, 8);
                restoreRange(missionExitDispatch, 16);
                restoreRange(0x289404, 8);
            }
            if (image.mid(BattlefieldClone::descriptorOffset, 8) == "LC08FLDS" &&
                u32(image, BattlefieldClone::descriptorOffset + 8) < 4U) {
                BattlefieldClone::restoreLegacyCodeSites(image);
            }
            // Strip legacy Wave C Phase 3C installs (class-runtime shiftable owners,
            // personal-names, custom story flag slots, save-runtime shiftable owners,
            // and legacy promotion code owners) when upgrading older ROMs to Wave A.
            if (priorClassPlacement &&
                !(priorShiftableManifest && priorShiftableManifest->classRuntime.value_or(false))) {
                restoreRange(PersonalNames::ownerOffset, PersonalNames::ownerSize);
                if (priorClassPlacement->layout.customFlags) {
                    restoreRange(ClassPlacement::flagGetterSlot, 4);
                    restoreRange(ClassPlacement::flagSetterSlot, 4);
                }
                const auto relocCatalog = classRelocationCatalog();
                for (const auto &ov : relocCatalog["owners"].toArray()) {
                    const auto o = ov.toObject();
                    const int st = o["start"].toInt(), sz = o["size"].toInt();
                    if (st >= 0x39810)
                        restoreRange(st, sz);
                }
                if (priorClassPlacement->saves.installed() &&
                    priorClassPlacement->saves.version < 7) {
                    const auto sc = saveRuntimeCatalog();
                    for (const auto *key : {"pakOwners", "lifecycleOwners", "suspendMenuOwners"}) {
                        for (const auto &v : sc[key].toArray()) {
                            const auto o = v.toObject();
                            restoreRange(o["start"].toInt(), o["size"].toInt());
                        }
                    }
                    const quint32 newSaveVer = priorClassPlacement->saves.version == 6 ? 8U : 7U;
                    const quint32 newOwnerCrc = saveRuntimeOwnerChecksum(image, newSaveVer);
                    const qsizetype cOff = ClassPlacement::descriptorRomOffset;
                    put32(image, cOff + 92, newOwnerCrc);
                    put32(image, cOff + 96, newSaveVer);
                    put32(image, cOff + 124, crc32(image.mid(cOff, 124)));
                }
            }
            if (!(priorShiftableManifest &&
                  (priorShiftableManifest->promotionExpanded.value_or(false) ||
                   priorShiftableManifest->promotionFamily.value_or(false)))) {
                if (priorClassPlacement && !priorClassPlacement->runtimeInventory.isEmpty()) {
                    for (const auto &v : expandedPromotionOwners()) {
                        const auto o = v.toObject();
                        restoreRange(o["start"].toInt(), o["size"].toInt());
                    }
                } else if (image.size() >= 0x27d0000 + 65536 &&
                           u32(image, 0x27d0000 + 65536 - 64) == 0x4c43464dU &&
                           u32(image, 0x27d0000 + 65536 - 60) == 1U) {
                    for (const auto &v : promotionOwners()["owners"].toArray()) {
                        const auto o = v.toObject();
                        restoreRange(o["start"].toInt(), o["size"].toInt());
                    }
                }
            }
            if ((promotionFamily || expandedClasses) && p.promotion() && p.promotion()->directGates &&
                p.promotion()->modified()) {
                for (const auto &v : promotionOwners()["owners"].toArray()) {
                    const auto o = v.toObject();
                    if (o.contains("keySite"))
                        restoreRange(o["keySite"].toInt(), 8);
                }
            }
        }
    });
    exportPlan.restore("remove-user-extension", [this](QByteArray &image) {
        if (priorUserExt)
            image = UserExtensionPlacement::remove(Rom::fromBytes(image));
    });
    hasUserExt = hasEnabledExpansionPakPatches(p.codePatches());
    if (hasUserExt && p.rom().revision() != 0)
        throw Error("User Expansion Pak modules require a US Rev 0 ROM");
    expandedArmies = p.expandedArmies();
    const auto deploymentRules = p.tools() ? p.tools()->gameRules() : GameRules::load(p.rom());
    if (!p.consumableEffects() && !p.rom().revision()) {
        try {
            if (ConsumableEffects::load(p.rom()).needsCBuild())
                p.loadConsumableEffects();
        } catch (const Error &) {
            // An unrelated mod's unknown consumable implementation stays intact.
            // Explicit editing still requires the normal complete-owner check.
        }
    }
    if (!p.tools() && p.rom().revision() == 0 &&
        (!deploymentRules.builds().isEmpty() || GothRuntime::read(p.rom()).has_value() ||
         ChaosCounter::load(p.rom()).enabled() || HighAttack::load(p.rom()).enabled()))
        p.loadTools(); // Upgrade recognized C-backed adapters even if Tools was never opened.
    if (p.rom().revision() == 0) {
        const auto tools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
        if (tools.hardwareTargetExplicit() && tools.hardwareTarget() == HardwareTarget::Stock4MiB) {
            const auto expReqs = p.expansionPakRequirements();
            if (!expReqs.isEmpty()) {
                throw Error(QString("Target hardware is set to 4 MiB Stock N64, but these enabled features require an 8 MiB Expansion Pak: %1. "
                                    "Disable them or switch Target N64 Hardware to 8 MiB Expansion Pak.")
                                .arg(expReqs.join(", ")));
            }
        }
    }
    if (deploymentRules.value("deploymentLimit") > 20)
        throw Error("At most 20 player squads may be deployed. Set Maximum deployed squads to 20 "
                    "or less in Tools before exporting; all 30 organized squads remain saved.");
    if (p.rom().revision() == 0)
        p.loadAnimationOverrides();
}

void RebuildPipeline::validateRecords() {
    for (const auto &r : p.records(Table::Classes))
        if (r.original.size() == r.bytes.size() &&
            (r.original[ClassData::unitSizeOffset] != r.bytes[ClassData::unitSizeOffset] ||
             r.original[ClassData::itemCapacityOffset] != r.bytes[ClassData::itemCapacityOffset])) {
            p.loadScenarios();
            break;
        }
    if (p.scenarios())
        p.scenarios()->validateForExport(p.classData());
    if (p.rom().revision() == 0) {
        QVector<int> changedLanes;
        for (const auto &row : p.records(Table::Classes))
            if ((u8(row.bytes, ClassData::unitSizeOffset) == 2) !=
                (u8(row.original, ClassData::unitSizeOffset) == 2))
                changedLanes.append(row.id);
        if (!changedLanes.isEmpty()) {
            p.loadArmyArtwork();
            const auto classes = p.classData();
            for (const auto id : changedLanes) {
                const auto &asset = classes.entries()[id];
                const auto lane = ArmyArtwork::classLane(asset),
                           model = ArmyArtwork::classModel(asset);
                for (int side = 0; side < 2; ++side)
                    if (!p.armyArtwork()->present(lane * 2 + side, model))
                        throw Error(
                            QString("Class %1's new unit size selects a missing %2 Army model "
                                    "0x%3; assign a compatible model or create that plane")
                                .arg(id)
                                .arg(side ? "player-facing" : "front-facing")
                                .arg(model, 2, 16, QChar('0')));
            }
        }
    }
    if (p.rom().revision() == 0) {
        bool zeroPriceEdited = false;
        for (const auto &row : p.records(Table::Items))
            if (row.id > 0 && row.id != 250 && row.bytes != row.original && u16(row.bytes, 8) == 0)
                zeroPriceEdited = true;
        for (const auto &row : p.records(Table::Consumables))
            if (row.id > 0 && row.bytes != row.original && u16(row.bytes, 6) == 0)
                zeroPriceEdited = true;
        if (p.shops() || zeroPriceEdited) {
            const auto shops = p.shops() ? *p.shops() : Shops::load(p.rom());
            for (int shopId = 1; shopId < shops.size(); ++shopId) {
                if (p.contentDeleted("shops", shopId))
                    continue;
                const auto &stock = shops.stock(shopId);
                for (const auto itemId : stock.equipment) {
                    if (itemId == 250 || itemId >= p.records(Table::Items).size())
                        continue;
                    if (u16(p.record(Table::Items, itemId).bytes, 8) == 0)
                        throw Error(QString("Shop %1 stocks %2 (Item %3) with a 0 Goth price, "
                                            "which crashes the game in shops. Set a positive "
                                            "price in Items or remove it from the shop.")
                                        .arg(shopId)
                                        .arg(p.record(Table::Items, itemId).name.simplified())
                                        .arg(itemId));
                }
                for (const auto itemId : stock.consumables) {
                    if (itemId >= p.records(Table::Consumables).size())
                        continue;
                    if (u16(p.record(Table::Consumables, itemId).bytes, 6) == 0)
                        throw Error(QString("Shop %1 stocks %2 (Consumable %3) with a 0 Goth "
                                            "price, which crashes the game in shops. Set a "
                                            "positive price in Consumables or remove it from "
                                            "the shop.")
                                        .arg(shopId)
                                        .arg(p.record(Table::Consumables, itemId).name.simplified())
                                        .arg(itemId));
                }
            }
        }
    }
}

void RebuildPipeline::prepareClasses() {
    priorClassPlacement = ClassPlacement::read(p.rom());
    if (p.rom().revision() == 0 &&
        (p.rom().bytes().mid(AnimationSequences::descriptorOffset, 8) == "LC05ASEQ" ||
         p.rom().bytes().mid(BodyVisualPolicyImage::descriptorOffset, 8) == "LC05VPOL" ||
         p.rom().bytes().mid(AnimationRoutes::descriptorOffset, 8) == "LC05ARTE" ||
         p.rom().bytes().mid(DirectDescriptors::descriptorOffset, 8) == "LC05DRTE" ||
         p.rom().bytes().mid(PoseRuntimeImage::descriptorOffset, 8) == "LC05POSE" ||
         p.rom().bytes().mid(BodySelectionImage::descriptorOffset, 8) == "LC05BSEL" ||
         (priorShiftableManifest &&
          (priorShiftableManifest->bodyHeightWide.value_or(false) ||
           priorShiftableManifest->bodyMarkersWide.value_or(false) ||
           priorShiftableManifest->bodyVisualPolicies.value_or(false) ||
           priorShiftableManifest->animationRoutesKey ||
           priorShiftableManifest->directDescriptorKey))))
        p.loadAnimationRoutes();
    wideIdleHeight =
        poseHeightRuntimeAddress(p.rom(), priorClassPlacement) ||
        (priorShiftableManifest && priorShiftableManifest->bodyHeightWide.value_or(false)) ||
        (p.animationSequences() && p.animationSequences()->requiresBodyHeightRuntime());
    priorShopPlacement = ShopPlacement::read(p.rom());
    priorCustom = CustomPlacement::read(p.rom());
    if (p.rom().revision() == 0) {
        priorRewards = CreatureRewards::placement(p.rom());
        priorPersuasion = Persuasion::load(p.rom());
        if (priorPersuasion && priorPersuasion->unavailable().isEmpty()) {
            persuasionInfo = {priorPersuasion->installedOffset(), priorPersuasion->installedSize(),
                              priorPersuasion->installedTable2Offset(),
                              priorPersuasion->installedTable2Size()};
        }
        const bool persModified = p.encounters() && p.encounters()->persuasion().modified();
        relocatePersuasion = persModified || persuasionInfo.offset != 0;
        relocatePersuasionTable2 =
            persModified ? p.encounters()->persuasion().table2Modified()
                         : (persuasionInfo.table2Offset != 0);
    }
    if (priorCustom)
        p.loadEncounters();
    customSquads = p.encounters() && (p.encounters()->customSquads().hasProfiles() ||
                                      p.encounters()->slotsPerPool() > 10);
    if (customSquads)
        p.encounters()->customSquads().validateFormations(p.classData());
    exportPlan.restore("remove-custom-encounters", [this](QByteArray &image) {
        if (priorCustom)
            image =
                removeCustomInstallation(Rom::fromBytes(image), *priorCustom, compiler, directory);
    });
    if (priorShopPlacement && priorShopPlacement->version < 4)
        p.loadShops();
    if (p.rom().revision() == 0 &&
        p.rom().bytes().mid(CategoryIcons::descriptorOffset, 8) == "LC05CATS")
        p.loadCategoryIcons();
    familyTabs = p.categoryIcons() &&
                 (p.categoryIcons()->hasFamilyTabs() || p.categoryIcons()->hasTabRuntime());
    if (familyTabs) {
        p.loadPromotion();
        auto promotion = *p.promotion();
        promotion.growToClassCount(p.records(Table::Classes).size());
        p.setPromotion(promotion.json());
        p.categoryIcons()->validateFamilies(*p.promotion());
    }
    expandedClasses = p.records(Table::Classes).size() > 165 ||
                      (p.promotion() && p.promotion()->classCount() != 81) ||
                      (priorClassPlacement && (priorClassPlacement->waveAPromotion ||
                                               !priorClassPlacement->runtimeInventory.isEmpty()));
    if (expandedClasses) {
        p.loadPromotion();
        p.loadTexts();
        if (p.promotion()->classCount() != p.records(Table::Classes).size() ||
            p.textBanks()["classes"].entries.size() != p.records(Table::Classes).size() + 60)
            throw Error("Expanded class records, promotion data and descriptions must have "
                        "matching counts");
    }
    avatarEdits = p.avatarArtwork() && p.avatarArtwork()->modified();
    armyRoutes = p.armyArtwork() && !p.armyArtwork()->routes().isEmpty();
    if (armyRoutes)
        p.armyArtwork()->validateRoutes(p.classData());
    relocateItems =
        p.itemNamesModified() || (priorClassPlacement && priorClassPlacement->layout.items);
    if (relocateItems) {
        itemData = p.itemData();
        p.loadTexts();
        p.loadIconArtwork();
        p.loadAnimationRoutes();
        const int count = int(itemData->entries().size());
        if (p.textBanks()["items"].entries.size() != count ||
            p.iconArtwork()->equipmentCount() != count - 1 ||
            p.animationRoutes()->section(2).size() < count)
            throw Error("Item records, descriptions, icons and weapon appearances must have "
                        "matching counts");
    }
    if (p.rom().revision() == 0) {
        const auto rules = p.tools() ? p.tools()->gameRules() : GameRules::load(p.rom());
        bagCapacity = std::clamp(rules.value("consumableBagCapacity"), 40, 254);
    }
    relocateConsumables =
        p.records(Table::Consumables).size() > ConsumableData::retailCount ||
        p.consumableNamesModified() ||
        (priorClassPlacement && priorClassPlacement->layout.consumables);
    if (relocateConsumables) {
        if (p.rom().revision() != 0)
            throw Error("Custom consumables and renamed consumable tables require US revision zero");
        consumableData = p.consumableData();
        p.loadTexts();
        p.loadIconArtwork();
        const int count = int(consumableData->entries().size());
        if (p.textBanks()["consumables"].entries.size() < count ||
            p.iconArtwork()->consumableCount() < count - 1)
            throw Error("Consumable records, descriptions and icons must have matching counts");
    }
    affinity = p.tools() ? p.tools()->leaderAffinity() : LeaderAffinity::load(p.rom());
    relocateAffinity = affinity.modified() || affinity.extended();
    if (relocateAffinity)
        affinity.validateClasses(int(p.records(Table::Classes).size()));
}

void RebuildPipeline::prepareRuntime() {
    if (!p.rom().revision()) {
        priorCampaignPlacement = CampaignPlacement::read(p.rom().bytes());
        if (priorCampaignPlacement && !p.campaignMap())
            p.loadCampaignMap();
        if (priorClassPlacement && priorClassPlacement->residentBytes) {
            const auto res = p.rom().bytes().mid(
                priorClassPlacement->residentAddress - ClassPlacement::residentDelta,
                priorClassPlacement->residentBytes);
            priorLegacyMissionRuntime = res.contains("LCMISN0");
        }
    }
    const auto priorVm = p.rom().revision() ? 0 : eventVmFeatures(p.rom().bytes());
    priorLegacyEventGates = (priorVm & 1) != 0;
    priorEventGates = priorLegacyEventGates ||
                      (priorShiftableManifest && priorShiftableManifest->eventGates.value_or(false));
    priorCampaign = ((priorVm & 2) != 0) ||
                    (priorShiftableManifest && priorShiftableManifest->newCampaign.value_or(false));
    if (priorEventGates || priorCampaign) p.loadSceneEvents();
    campaignStart = prepareNewCampaign(p);
    retailEventGates =
        p.sceneEvents() && RetailEventGate::needsRuntime(p.sceneEvents()->flagEdits());
    priorSceneLogic = hasSceneLogicRuntime(p.rom());
    if (priorSceneLogic) {
        p.loadScenePrograms();
        p.loadSceneEvents();
    }
    sceneLogic = needsSceneLogic(p);
    const bool portalCustomFlags = p.portalSpawner() && p.portalSpawner()->usesCustomStoryFlags();
    bool consumableCustomFlags = false;
    if (p.consumableEffects()) {
        for (const auto &v : p.consumableEffects()->trees())
            if (ConsumableTree::usesCustomStoryFlags(v.toArray())) {
                consumableCustomFlags = true;
                break;
            }
    }
    const auto gradOath =
        p.graduationOath() ? *p.graduationOath() : GraduationOath::load(p.rom());
    if (gradOath.available() && gradOath.sceneOrDialogueModified()) {
        p.loadDialogues();
        p.loadScenePrograms();
        auto syncedDlgs = *p.dialogues();
        auto syncedScenes = *p.scenePrograms();
        GraduationOath::syncSceneAndDialogue(gradOath, syncedDlgs, syncedScenes);
        p.setDialogues(syncedDlgs.json());
        p.setScenePrograms(syncedScenes.json());
    }
    const bool oathCustomFlags = gradOath.available() && gradOath.usesExpandedArchetypes();
    if (oathCustomFlags && p.sceneEvents()) {
        for (const auto &v : p.sceneEvents()->customFlags()) {
            const auto f = v.toObject();
            if (!f["deleted"].toBool() &&
                f["id"].toInt(-1) >= GraduationOath::reservedArchetypeRankFlagStart)
                throw Error(QString("Custom story flags %1..767 are reserved for Graduation Oath extra archetype persistence")
                                .arg(GraduationOath::reservedArchetypeRankFlagStart));
        }
    }
    customStoryFlags = sceneLogic || portalCustomFlags || consumableCustomFlags || oathCustomFlags ||
                       (p.sceneEvents() && p.sceneEvents()->hasCustomFlags()) ||
                       (priorClassPlacement && priorClassPlacement->layout.customFlags);
    // The battlefield panel has independent retail constants for Heal Leaf and Heal Seed.
    const auto &itemEffects = p.consumableEffects();
    const bool needsBagRuntime = relocateConsumables || bagCapacity > 40;
    itemTrees =
        itemEffects && (itemEffects->hasTrees() || itemEffects->hasVisuals() ||
                        (needsBagRuntime && itemEffects->needsCBuild()) ||
                        itemEffects->models()["healLeaf"].toObject()["magnitude"].toInt() != 100 ||
                        itemEffects->models()["healSeed"].toObject()["magnitude"].toInt() != 300);
    // An imported project can remove scenario metadata while the opened ROM
    // still owns private map assets. Keep their native loaders and model table
    // valid when rebuilding another resident feature or removing its last hook.
    const bool privateBattlefields =
        p.rom().bytes().mid(BattlefieldClone::descriptorOffset, 8) == "LC08FLDS";
    battlefieldModels = p.scenarioBattlefields().isEmpty() && !privateBattlefields
                            ? QByteArray{}
                            : BattlefieldClone::modelTable(p.rom());
    missionTables = MissionTables::runtimeData(p.rom());
    customMissionVictory = !p.scenarioBattlefields().isEmpty();
    needsMissionRuntime =
        customMissionVictory || (p.sceneEvents() && p.sceneEvents()->hasMissionCompletion());
    if (!p.rom().revision()) {
        if (priorShiftableManifest && !priorShiftableManifest->cursorBoundaryKeys.isEmpty())
            cursorBoundaryKeys = priorShiftableManifest->cursorBoundaryKeys;
        else if (const auto installed = CursorBoundary::read(p.runtimeRom()))
            cursorBoundaryKeys = installed->keys;
        if (p.mapEdits()) {
            const auto maps = p.mapEdits()->json()["maps"].toObject();
            for (int key = 1; key < MissionTables::keyCount; ++key) {
                if (key == 39 || !MissionTables::hasScenario(p.rom(), key))
                    continue;
                const int model = u8(MissionTables::row(p.rom(), MissionTables::Scenario, key), 3);
                if (maps[QString::number(model)].toObject().contains("boundary"))
                    cursorBoundaryKeys.insert(key);
            }
        }
    }
    bool movementAssignmentsChanged = false;
    if (!p.rom().revision())
        for (const auto &r : p.records(Table::Classes))
            if ((r.original.size() > 44 && u8(r.original, 44) != u8(r.bytes, 44)) ||
                (r.romOffset < 0 &&
                 p.movementTypes().entries().value(u8(r.bytes, 44)).rules.airborne))
                movementAssignmentsChanged = true;
    if (!p.rom().revision() && (p.movementTypes().requiresRuntime() || movementAssignmentsChanged))
        movementInput = MovementInput{p.movementTypes(), p.rom(), expandedArmies, {}};
    relocateClasses =
        hasUserExt || movementInput.has_value() ||
        !missionTables.isEmpty() || !battlefieldModels.isEmpty() ||
        itemTrees || customStoryFlags || relocateAffinity || relocateItems ||
        relocateConsumables || bagCapacity > 40 ||
        priorClassPlacement.has_value() || p.classNamesModified() || p.personalNamesModified() ||
        (p.nameTables() && p.nameTables()->expandedRandom()) || expandedClasses || customSquads ||
        avatarEdits || armyRoutes || expandedArmies || relocateAttacks;
    if (relocateAttacks && !p.rom().revision() && p.attacks() &&
        p.attacks()->entries().size() > ActionTextPlacement::retailCount)
        p.loadTexts();
    // Retained sections must become actual native owners before they can enter an export.
    const auto pending = p.pendingLegacySections();
    if (!pending.isEmpty())
        throw Error("Imported sections still need native export support: " + pending.join(", "));
    runtimeClasses = p.classData();
}

void RebuildPipeline::addRecordsAndDescriptions() {
    exportPlan.derived({{0x10, 0x18}}); // CIC checksum is recalculated after all writers.
    exportPlan.add("records", {}, [this](QByteArray &image) {
        reporter.stage(1, "Building classes, items and encounters");
        for (auto table : {Table::Classes, Table::Items, Table::Consumables}) {
            if ((table == Table::Classes && relocateClasses) ||
                (table == Table::Items && relocateItems) ||
                (table == Table::Consumables && relocateConsumables))
                continue;
            const auto &records = p.records(table);
            bool changed = false;
            for (const auto &r : records)
                if (r.bytes != r.original)
                    changed = true;
            if (!changed)
                continue;
            QByteArray data;
            for (const auto &r : records)
                data += r.bytes;
            auto compiled = compiler.compileData(data, directory, tableKey(table) + "_records");
            auto offset = records.front().romOffset;
            if (offset < 0 || offset + compiled.size() > image.size())
                throw Error("Built records exceed their ROM allocation");
            image.replace(offset, compiled.size(), compiled);
            result.report << QString("Compiled %1 records from generated C (%2 bytes)")
                                 .arg(tableKey(table))
                                 .arg(compiled.size());
        }
    }, exportOwners("records"));
    exportPlan.add("descriptions", {"remove-shiftable-manifest", "records"}, [this](QByteArray &image) {
        for (const auto &bank : p.textBanks()) {
            if (!bank.modified())
                continue;
            auto compiled =
                compiler.compileData(bank.serialized(), directory, "descriptions_" + bank.spec.id);
            if (bank.spec.id == "classes" && p.rom().revision() == 0 &&
                (ClassTextPlacement::read(p.rom()) || bank.entries.size() != 225 ||
                 encodeLzss(compiled).size() > bank.resource.capacity)) {
                image =
                    linkClassText(Rom::fromBytes(image), compiled, int(bank.entries.size()));
            } else if (bank.spec.id == "items" && !p.rom().revision() &&
                       (ClassTextPlacement::read(p.rom(), true) || bank.entries.size() != 278 ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkClassText(Rom::fromBytes(image), compiled,
                                             int(bank.entries.size()), true);
            } else if (bank.spec.id == "consumables" && !p.rom().revision() &&
                       (ClassTextPlacement::read(p.rom(), ClassTextKind::Consumables) ||
                        bank.entries.size() != 50 ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkClassText(Rom::fromBytes(image), compiled, int(bank.entries.size()),
                                      ClassTextKind::Consumables);
            } else if (bank.spec.id == "actions" && !p.rom().revision() &&
                       (ActionTextPlacement::read(p.rom()) ||
                        bank.entries.size() != ActionTextPlacement::retailCount ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkActionText(Rom::fromBytes(image), compiled, int(bank.entries.size()));
            } else if (bank.spec.id == "locations" && !p.rom().revision() &&
                       (LocationTextPlacement::read(p.rom()) ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkLocationText(Rom::fromBytes(image), compiled);
            } else {
                QByteArray container;
                try {
                    container = bank.resource.container(compiled);
                } catch (const std::exception &e) {
                    throw Error(QString("Text bank \"%1\" (%2): %3")
                                    .arg(bank.spec.label, bank.spec.id,
                                         QString::fromUtf8(e.what())));
                }
                image.replace(bank.resource.romOffset, container.size(), container);
            }
            result.report << "Rebuilt " + bank.spec.label + " from edited C data";
        }
    }, exportOwners("descriptions"));
}

void RebuildPipeline::addEncountersAndExperience() {
    exportPlan.add("encounters", {"remove-shiftable-manifest", "records"}, [this](QByteArray &image) {
        if (p.encounters() && p.encounters()->modified()) {
            if (p.encounters()->rewards().modified()) {
                image = rebuildCreatureRewards(Rom::fromBytes(image),
                                                      p.encounters()->rewards(), compiler, directory);
                result.report << "Compiled weighted creature rewards for every byte-sized class ID; "
                                 "selection stays inside its original function and stack frame";
            }
            Encounters::verifyReader(p.rom());
            if (p.encounters()->scenarioRates().modified() ||
                (p.encounters()->globalRate().modified() && ScenarioRates::placement(p.rom()))) {
                image =
                    rebuildScenarioRates(Rom::fromBytes(image), p.encounters()->scenarioRates(),
                                         p.encounters()->globalRate(), compiler, directory);
                result.report << "Rebuilt independent scenario rates in Wave A shiftable C";
            } else if (p.encounters()->globalRate().modified()) {
                result.report << "Compiled global encounter rate in Wave A shiftable C";
            }
            result.report << "Compiled the 45 scenario groups and 30 terrain rates/assignments in Wave A shiftable C";
        }
    }, exportOwners("encounters"));
    exportPlan.add("custom-rewards", {"encounters"}, [this](QByteArray &image) {
        if (customSquads && !CreatureRewards::placement(Rom::fromBytes(image))) {
            image = rebuildCreatureRewards(Rom::fromBytes(image),
                                                  p.encounters()->rewards(), compiler, directory);
            result.report << "Rebuilt class reward rows alongside custom encounter rewards";
        }
    }, exportOwners("custom-rewards"));
    exportPlan.add("experience", {}, [this](QByteArray &) {
        if (p.tools() &&
            (p.tools()->experienceModified() ||
             p.tools()->gameRules().value("trainingBonus") !=
                 p.tools()->gameRules().loaded("trainingBonus"))) {
            result.report << QString("Compiled battle XP in shiftable C (scale %1%, training bonus +%2)")
                                 .arg(p.tools()->experiencePercent())
                                 .arg(p.tools()->gameRules().value("trainingBonus"));
        }
    }, exportOwners("experience"));
}

void RebuildPipeline::addItemsAndPromotion() {
    exportPlan.add("consumable-effects", {"remove-shiftable-manifest", "records"}, [this](QByteArray &) {
        if (p.consumableEffects() && p.consumableEffects()->needsCBuild()) {
            ConsumableEffects::load(p.rom()); // Authenticate the complete owner and dispatch table.
            result.report << "Compiled consumable effects from accepted-derived C with all ten authored models in Wave A shiftable C";
        }
    }, exportOwners("consumable-effects"));
    exportPlan.add("shops", {"remove-shiftable-manifest", "descriptions"}, [this](QByteArray &image) {
        if (p.shops() &&
            (p.shops()->modified() || priorShopPlacement)) {
            // Recompile owned shop code even when stock is unchanged. Reopening an
            // older export must receive current runtime fixes without a dummy edit.
            image = rebuildShops(Rom::fromBytes(image), *p.shops(), compiler, directory);
            result.report << "Compiled shop stock, producer and halfword readers; retained original "
                             "RAM allocations";
        }
    }, exportOwners("shops"));
    exportPlan.add("promotion", {"consumable-effects", "shops"}, [this](QByteArray &image) {
        if(itemTrees)itemTreeInput=ConsumableTreeInput{*p.consumableEffects(),Rom::fromBytes(image)};
        if (!expandedClasses && p.promotion() && p.promotion()->modified()) {
            const auto &promotion = *p.promotion();
            if (promotion.classCount() != 81)
                throw Error("Expanded promotion data must use the coordinated class runtime builder");
            if (promotionFamily) {
                const auto &bytes = p.rom().bytes();
                if (!promotion.expanded) {
                    auto free = bytes.mid(0x27d0000, 65536);
                    if (free.size() != 65536 ||
                        std::any_of(free.begin(), free.end(), [](char c) { return quint8(c) != 255; }))
                        throw Error("Promotion rebuild allocation is occupied");
                }
                const auto legacy = bytes.mid(0x27b0800, 1024);
                if (!promotion.directGates &&
                    std::any_of(legacy.begin(), legacy.end(), [](char c) { return quint8(c) != 255; }))
                    throw Error("Legacy promotion allocation needs migration before this export");
                if (promotion.directGates)
                    image.replace(0x27b0800, 1024, QByteArray(1024, char(-1)));
                auto compiled =
                    compiler.compileData(promotion.decodedFamilies(), directory, "class_families");
                image.replace(0x27d0000, 65536, promotion.familyContainer(compiled));
                result.report << "Compiled promotion data, menu, selection, discovery and class-row C in Wave A shiftable C";
            } else if (promotion.gates != promotion.originalGates) {
                auto compiled = compiler.compileData(promotion.gates, directory, "promotion_gates");
                auto container = promotion.retailResource.container(compiled);
                image.replace(promotion.retailResource.romOffset, container.size(), container);
                result.report << "Compiled promotion requirements into the retail resource";
            }
            if (promotionMasks || promotionFlags) {
                result.report << "Compiled class-line compatibility data and C readers in Wave A shiftable C";
            }
        }
    }, exportOwners("promotion"));
    exportPlan.add("automatic-promotion", {"promotion"}, [this](QByteArray &) {
        if (p.promotion() && p.promotion()->automatic.modified()) {
            result.report << "Updated automatic class-change requirements in Wave A shiftable C";
        }
    }, exportOwners("automatic-promotion"));
    exportPlan.add("portraits", {"descriptions"}, [this](QByteArray &image) {
        if (relocateClasses && avatarEdits) {
            auto &classData = runtimeClasses;
            if (avatarEdits) {
                auto bundles = p.avatarArtwork()->decodedBundles();
                for (auto it = bundles.begin(); it != bundles.end(); ++it)
                    it.value() = compiler.compileData(it.value(), directory,
                                                      QString("portrait_%1").arg(it.key()));
                image =
                    p.avatarArtwork()->rebuild(Rom::fromBytes(image), classData, bundles);
                result.report << QString(
                                     "Compiled %1 independent portraits and rebuilt their directory "
                                     "and class selectors")
                                     .arg(bundles.size());
            }
        }
    }, exportOwners("portraits"));
}

void RebuildPipeline::addClassRuntime() {
    exportPlan.add("class-runtime", {"portraits", "promotion", "automatic-promotion", "custom-rewards"}, [this](QByteArray &image) {
        if (relocateClasses) {
            auto &classData = runtimeClasses;
            if (relocateConsumables && consumableData) {
                const QByteArray sortContainer = consumableData->buildSortNames(p.rom());
                constexpr quint32 resourceBase = 0x594280U;
                bool reused = false;
                if (priorClassPlacement && priorClassPlacement->layout.sortNamesKey) {
                    const qsizetype prevAt = qsizetype(resourceBase) + priorClassPlacement->layout.sortNamesKey;
                    if (prevAt >= 0x2800000 && prevAt + sortContainer.size() <= image.size() &&
                        image.mid(prevAt, sortContainer.size()) == sortContainer) {
                        sortNamesKey = priorClassPlacement->layout.sortNamesKey;
                        reused = true;
                    }
                }
                if (!reused) {
                    while (image.size() < 0x2800000)
                        image.append(char(-1));
                    while (image.size() % 16)
                        image.append(char(-1));
                    const quint32 sortRom = quint32(image.size());
                    if (quint64(sortRom) + sortContainer.size() > 0x04000000ULL)
                        throw Error("Consumable sort-name resource exceeds 64 MiB cartridge ceiling");
                    image.append(sortContainer);
                    sortNamesKey = sortRom - resourceBase;
                }
            }
            auto offset = priorClassPlacement ? priorClassPlacement->dataRomOffset
                                              : quint32((image.size() + 15) & ~qsizetype(15));
            const auto &data = classData;
            const auto classImage = data.build(0x80243db0);
            auto dataSize = classImage.bytes.size() +
                                  (itemData ? itemData->build(classImage.layout.end).size() : 0) +
                                  (consumableData ? consumableData->build(classImage.layout.end).size() : 0) +
                                  ((relocateConsumables || bagCapacity > 40) ? ((bagCapacity * 4 + 15) & ~15) : 0);
            if (relocateAttacks)
                dataSize += p.attacks()->build(classImage.layout.indexBase + quint32(dataSize)).size() +
                            p.attacks()->waveAStorageEstimate();
            // Capacity authenticates the whole member panel. Its attack table
            // reference and any prior shiftable writes may be present on a repeat export.
            QByteArray armyBytes = p.rom().bytes();
            if (priorShiftableManifest) {
                ShiftableManifest::restoreShiftedWrites(armyBytes, *priorShiftableManifest);
                if (const auto priorCap = CapacityPlacement::read(p.runtimeRom())) {
                    for (const auto &patch : priorCap->patches) {
                        if (armyBytes.mid(patch.site, patch.after.size()) == patch.after)
                            armyBytes.replace(patch.site, patch.before.size(), patch.before);
                    }
                }
            }
            if (expandedArmies && AttackPlacement::read(Rom::fromBytes(armyBytes)))
                armyBytes = removeAttackReferences(Rom::fromBytes(armyBytes));
            const auto armySource = Rom::fromBytes(armyBytes);
            const auto prepareArmy = [&](quint32 base) {
                auto army = prepareCapacityRuntime(base, armySource);
                const auto descriptions = Rom::fromBytes(image);
                if (const auto bank = ActionTextPlacement::read(descriptions))
                    army.actionTextKey = bank->offset - ActionTextPlacement::keyBase;
                if (const auto bank = ClassTextPlacement::read(descriptions))
                    army.classTextKey = bank->offset - ClassTextPlacement::keyBase;
                if (const auto bank = ClassTextPlacement::read(descriptions, true))
                    army.itemTextKey = bank->offset - ClassTextPlacement::keyBase;
                if (const auto bank = ClassTextPlacement::read(descriptions, ClassTextKind::Consumables))
                    army.consumableTextKey = bank->offset - ClassTextPlacement::keyBase;
                const auto currentTools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
                const auto &rules = currentTools.gameRules();
                army.selectionAlignment = currentTools.displayTool(ToolLabel::Alignment).enabled();
                if (army.selectionAlignment) {
                    const auto alignDef = DisplayTool::definition(ToolLabel::Alignment);
                    const auto alignMod = alignDef["sites"].toArray().last().toObject();
                    const int alignRom = alignMod["rom"].toInt();
                    army.alignmentTexture =
                        (p.rom().bytes().mid(alignRom, 4) != QByteArray(4, char(-1)) &&
                         p.rom().bytes().size() >= alignRom + 0x520 + 512)
                            ? p.rom().bytes().mid(alignRom + 0x520, 512)
                            : displayToolTexture(Rom::fromBytes(image), ToolLabel::Alignment);
                }
                army.restHealing = rules.value("restHealing");
                army.wideStatus = rules.value("poisonStrength") != 10 ||
                                  rules.value("powerUpStrength") != 10 || rules.value("powerDownStrength") != 10;
                return army;
            };
            const bool fixPetrifiedLeader =
                p.tools() && p.tools()->bugfixes().isEnabled("fix_leader_affinity_fallthrough_and_petrify");
            const QByteArray customFlagDefaults =
                p.sceneEvents() ? p.sceneEvents()->customFlagDefaultBytes() : QByteArray(64, 0);
            const bool needExpandedSaves =
                customStoryFlags || expandedClasses || relocateConsumables || bagCapacity > 40 ||
                (priorClassPlacement && priorClassPlacement->saves.installed());
            quint32 classRamBase = 0;
            if (expandedArmies) {
                const auto probeCapBase = (classImage.layout.indexBase + quint32(dataSize) + 65535U) & ~65535U;
                auto probeCap = prepareArmy(probeCapBase);
                const auto probe = probeClassRuntimeSizes(
                    data, compiler, directory, offset, needExpandedSaves,
                    itemData ? &*itemData : nullptr, &probeCap,
                    relocateAttacks ? &*p.attacks() : nullptr,
                    relocateAffinity ? &affinity : nullptr, customStoryFlags,
                    itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart,
                    wideIdleHeight, movementInput ? &*movementInput : nullptr, sceneLogic,
                    hasUserExt, fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults,
                    consumableData ? &*consumableData : nullptr, bagCapacity, sortNamesKey,
                    0x80243db0U);
                if (probe.postCapacityBytes + 64U > 0x80400000U - 0x80250000U)
                    throw Error("Expanded army permanent storage exceeds 4 MiB RAM");
                const quint32 targetCapacityBase =
                    (0x80400000U - (probe.postCapacityBytes + 64U)) & ~0xFFFFU;
                if (targetCapacityBase < 0x80250000U ||
                    probe.preCapacityBytes + 64U > targetCapacityBase - 0x80243db0U)
                    throw Error("Expanded army and class permanent storage exceed 4 MiB RAM");
                classRamBase = (targetCapacityBase - (probe.preCapacityBytes + 64U)) & ~0x3FFFU;
                if (classRamBase < 0x80243db0U)
                    throw Error("Expanded army and class permanent storage exceed available 4 MiB RAM");
                capacityRuntime = prepareArmy(targetCapacityBase);
            }
            if (priorClassPlacement &&
                dataSize > priorClassPlacement->layout.end - priorClassPlacement->layout.indexBase &&
                quint64(priorClassPlacement->dataRomOffset) + priorClassPlacement->layout.end -
                        priorClassPlacement->layout.indexBase !=
                    quint64(image.size()))
                offset = quint32((image.size() + 15) & ~qsizetype(15));
            quint32 customIndex=0;
            std::function<QByteArray(quint32, quint32)> residentBuilder;
            if (customSquads) {
                const auto classEnd = quint64(offset) + (expandedArmies?0x40000:dataSize);
                const auto prospectiveEnd = qMax(quint64(image.size()), classEnd);
                auto index = quint32((prospectiveEnd + 15) & ~quint64(15));
                const int poolSlots = p.encounters()->slotsPerPool();
                const auto bytes = p.encounters()->customSquads().bytes(0x2800000, poolSlots).size() +
                                   (poolSlots > 10 ? (45 * poolSlots * 2 + 3) & ~3 : 0);
                if (priorCustom) {
                    const auto before = priorCustom->dataOffset;
                    const bool separate = quint64(before) + bytes <= offset || before >= classEnd;
                    const bool append = before >= prospectiveEnd;
                    const bool reuse = bytes <= priorCustom->dataSize &&
                                       quint64(before) + bytes <= quint64(image.size()) &&
                                       image.mid(before, bytes) == QByteArray(bytes, char(-1));
                    if (separate && (append || reuse))
                        index = before;
                }
                customIndex=index;
                residentBuilder = [&](quint32 address, quint32 capacity) {
                    custom = buildCustomRuntime(compiler, directory, address, capacity, customIndex,
                                                p.encounters()->slotsPerPool(),
                                                int(p.encounters()->customSquads().profiles().size()),
                                                capacityRuntime?capacityRuntime->symbols:QMap<QString,quint32>{},
                                                zeroSmcHighAttack);
                    if(capacityRuntime) {
                        capacityRuntime->custom.clear();
                        capacityRuntime->custom["lc_custom_state"]=custom->stateAddress;
                    }
                    return custom->bytes;
                };
            }
            if (!battlefieldModels.isEmpty()) {
                const auto priorBuilder = residentBuilder;
                residentBuilder = [&, priorBuilder](quint32 address, quint32 capacity) {
                    const quint32 tableSize = (quint32(battlefieldModels.size()) + 15U) & ~15U;
                    const quint32 lead = address < 0x80188000 ? 0x80188000 - address : 0;
                    if (capacity < lead + tableSize)
                        throw Error("The independent battlefield model table exceeds resident storage");
                    auto bytes = priorBuilder ? priorBuilder(address, capacity - tableSize) : QByteArray{};
                    const auto tableAt = qMax(lead, (quint32(bytes.size()) + 15U) & ~15U);
                    if (tableAt + tableSize > capacity)
                        throw Error("The independent battlefield model table overlaps resident code");
                    bytes += QByteArray(tableAt - bytes.size(), 0);
                    battlefieldModelAddress = address + tableAt;
                    bytes += battlefieldModels;
                    bytes += QByteArray(tableSize - battlefieldModels.size(), 0);
                    return bytes;
                };
            }
            auto classes = buildClassRuntime(
                data, compiler, directory, offset, needExpandedSaves,
                residentBuilder, itemData ? &*itemData : nullptr, capacityRuntime ? &*capacityRuntime : nullptr,
                relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, sceneLogic, hasUserExt, fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults,
                consumableData ? &*consumableData : nullptr, bagCapacity, sortNamesKey, classRamBase);
            classRamBase = classes.data.layout.indexBase;
            // Codec/adapters can grow independently of the class records. Once the
            // complete linked size is known, move a growing non-tail allocation as
            // a whole and relink its ROM loader and optional encounter library.
            if(priorClassPlacement && offset==priorClassPlacement->dataRomOffset &&
               classes.data.bytes.size()>priorClassPlacement->layout.end-priorClassPlacement->layout.indexBase &&
               quint64(offset)+priorClassPlacement->layout.end-priorClassPlacement->layout.indexBase!=quint64(image.size())) {
                offset=quint32((image.size()+15)&~qsizetype(15));
                customIndex=quint32((quint64(offset)+std::max<qsizetype>(classes.data.bytes.size(),expandedArmies?0x40000:0)+15)&~quint64(15));
                if(capacityRuntime)capacityRuntime=prepareArmy(capacityRuntime->base);
                classes=buildClassRuntime(data,compiler,directory,offset,
                    needExpandedSaves,residentBuilder,
                    itemData?&*itemData:nullptr,capacityRuntime?&*capacityRuntime:nullptr,
                    relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, sceneLogic, hasUserExt, fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults,
                    consumableData ? &*consumableData : nullptr, bagCapacity, sortNamesKey, classRamBase);
            }
            // The save codec/adapters also grow a newly appended class allocation.
            // Reserve the squad library after the complete linked data, not just
            // the initial record/name estimate used before compilation.
            if (custom && custom->indexRomOffset >= offset &&
                custom->indexRomOffset < quint64(offset) + classes.data.bytes.size()) {
                customIndex = quint32((qMax(quint64(image.size()),
                    quint64(offset) + std::max<qsizetype>(classes.data.bytes.size(), expandedArmies ? 0x40000 : 0)) + 15) & ~quint64(15));
                if (capacityRuntime) capacityRuntime = prepareArmy(capacityRuntime->base);
                classes = buildClassRuntime(data, compiler, directory, offset,
                    needExpandedSaves,
                    residentBuilder, itemData ? &*itemData : nullptr, capacityRuntime ? &*capacityRuntime : nullptr,
                    relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, sceneLogic, hasUserExt, fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults,
                    consumableData ? &*consumableData : nullptr, bagCapacity, sortNamesKey, classRamBase);
            }
            if (p.rom().revision() == 0) {
                const auto currentTools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
                if (currentTools.hardwareTarget() == HardwareTarget::Stock4MiB &&
                    p.expansionPakRequirements().isEmpty() &&
                    classes.data.layout.indexBase < 0x80243DB0U + 0x00150000U) {
                    throw Error(QString("4 MiB Stock N64 target has insufficient free Arena 0 heap headroom "
                                        "(permanent class/item/attack/save data anchored at 0x%1 leaves %2 KiB "
                                        "above 0x80243db0; need at least 1344 KiB). Switch Target N64 Hardware "
                                        "to 8 MiB Expansion Pak or reduce permanent features.")
                                    .arg(classes.data.layout.indexBase, 0, 16)
                                    .arg((classes.data.layout.indexBase - 0x80243DB0U) / 1024U));
                }
            }
            if(custom && custom->indexRomOffset >= offset && quint64(offset)+classes.data.bytes.size()>custom->indexRomOffset)
                throw Error("Expanded army data overlaps the custom encounter library");
            builtConsumableTrees = classes.consumableTrees;
            movementRuntime = classes.movement;
            if (movementRuntime)
                result.report << "Compiled movement types, terrain costs, speeds and squad priorities";
            missionTableAddress = classes.missionTableAddress;
            campaignAction=classes.campaignAction;
            sceneLogicEntry=classes.sceneLogic;
            affinityRomOffset = classes.affinityRomOffset;
            affinityAddress = classes.affinityAddress;
            affinitySize = classes.affinitySize;
            affinitySha256 = classes.affinitySha256;
            if (affinityAddress) {
                shiftableManifest.leaderAffinityRom = affinityRomOffset;
                shiftableManifest.leaderAffinityAddress = affinityAddress;
                shiftableManifest.leaderAffinitySize = affinitySize;
                shiftableManifest.leaderAffinitySha256 = affinitySha256;
            }
            classes.removeResident = (priorCustom.has_value() && !customSquads) ||
                                     priorLegacyEventGates || priorLegacyMissionRuntime;
            saveRuntimeEntries =
                classes.saves ? classes.saves->code.entries : QMap<QString, quint32>{};
            QByteArray expandedPromoSlot;
            if (expandedClasses) {
                const auto promoData = p.promotion()->buildExpandedData();
                const auto tables = compiler.compileData(promoData.bytes, directory,
                                                         "expanded_promotion_tables");
                expandedPromoSlot = ExpandedPromotionResource::encodeWaveA(*p.promotion(), tables);
            }
            image = linkClassRuntime(Rom::fromBytes(image), classes, expandedPromoSlot);
            bodyHeight = classes.bodyHeight;
            if (!expandedPromoSlot.isEmpty())
                result.report
                    << QString(
                           "Compiled expanded promotion, selection and category menus for %1 classes "
                           "in Wave A shiftable C; rebuilt description routing and SRAM/Controller Pak conversion")
                           .arg(classes.data.layout.count);
            result.report << QString("Rebuilt %1 classes with relocated names, appearance data and "
                                     "source-built initialization (%2 bytes of RAM)")
                                 .arg(classes.data.layout.count)
                                 .arg(classes.data.bytes.size());
        }
    }, exportOwners("class-runtime") + (expandedClasses ? exportOwners("promotion-menus") : ExportPlan::Ranges{}));
    exportPlan.add("body-height", {"class-runtime"}, [this](QByteArray &) {
        if (wideIdleHeight)
            result.report << "Compiled body-height lookup for wide idle frames in shiftable C";
    }, exportOwners("body-height"));
    exportPlan.add("custom-encounters", {"class-runtime"}, [this](QByteArray &image) {
        if (custom) {
            image = installCustomEncounters(Rom::fromBytes(image), p.encounters()->customSquads(),
                *custom, compiler, directory, priorCustom, p.encounters()->poolBytes(), p.encounters()->slotsPerPool());
            result.report << QString("Compiled %1 custom squads and their battle behavior; %2 bytes reserved in reclaimed resident storage within 4 MB RAM")
                .arg(p.encounters()->customSquads().profiles().size()).arg(custom->bytes.size());
        } else if (priorCustom) {
            result.report << "Removed custom squad callers and returned their resident allocation to the heap";
        }
    }, exportOwners("custom-encounters"));
    exportPlan.add("class-family", {"class-runtime"}, [this](QByteArray &) {
        if (relocateItems)
            result.report << QString("Rebuilt %1 equipment records, names and their runtime references "
                                     "within 4 MB RAM")
                                 .arg(itemData->entries().size());
    }, exportOwners("class-family"));
}

void RebuildPipeline::addScenariosAndStory() {
    exportPlan.add("scenarios", {"custom-encounters", "body-height"}, [this](QByteArray &image) {
        reporter.stage(2, "Building scenarios and story");
        const bool hasSoloRecruits =
            p.sceneEvents() && EventAuthoring::hasSoloRecruitNodes(p.sceneEvents()->flagEdits());
        const bool hasGradSquads = graduationTemplates.has_value();
        if (!p.scenarioBattlefields().isEmpty() || (p.scenarios() && p.scenarios()->modified()) ||
            (p.training() && p.training()->modified()) || hasSoloRecruits || hasGradSquads) {
            p.loadScenarios();
            auto plan = p.scenarios()->plan(p.classData(), hasGradSquads ? &graduationEnemies : nullptr);
            QByteArray trainingTable;
            if(p.training() && p.training()->modified()) {
                p.training()->validate(p.classData(),int(p.records(Table::Items).size()));
                trainingTable=p.training()->plan(plan.enemies);
            }
            if (hasSoloRecruits) {
                EventAuthoring::validateSoloRecruitReferences(
                    p.sceneEvents()->flagEdits(),
                    int(p.records(Table::Classes).size()),
                    int(p.records(Table::Items).size()));
                EventAuthoring::appendSoloRecruitTemplates(p.sceneEvents()->flagEdits(), plan.enemies);
            }
            const auto resources = ScenarioResources::load(Rom::fromBytes(image));
            // The user-authored library and each scenario compile during this export.
            if (plan.enemies != resources.enemyData())
                plan.enemies = compiler.compileData(plan.enemies, directory, "scenario_squads");
            for (auto it = plan.esets.begin(); it != plan.esets.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("scenario_%1").arg(it.key()));
            image = resources.rebuild(Rom::fromBytes(image), plan.enemies, plan.esets);
            for (auto it = plan.bgmTracks.cbegin(); it != plan.bgmTracks.cend(); ++it) {
                auto worldRow = MissionTables::row(Rom::fromBytes(image), MissionTables::World, it.key());
                put8(worldRow, 7, quint8(it.value()));
                MissionTables::replace(image, MissionTables::World, it.key(), worldRow);
            }
            if (!plan.bgmTracks.isEmpty())
                result.report << QString("Updated stage map music tracks for %1 scenario(s)")
                                     .arg(plan.bgmTracks.size());
            bool independent = false;
            for (const auto &row : p.scenarios()->entries())
                for (const auto &squad : row.squads) independent |= independentSquad(squad);
            if (independent)
                result.report << "Compiled independent scenario members in Wave A shiftable C";
            if(!trainingTable.isEmpty()) {
                if(image.mid(Training::tableOffset,Training::tableSize)!=p.rom().bytes().mid(Training::tableOffset,Training::tableSize))
                    throw Error("Another owner overlaps the training table");
                image.replace(Training::tableOffset,Training::tableSize,compiler.compileData(trainingTable,directory,"training_opponents"));
                if(Training::load(Rom::fromBytes(image)).json()!=p.training()->json())
                    throw Error("Training export failed readback");
                result.report<<"Compiled training opponents and price factors; retained special story entries.";
            }
            result.report << QString("Rebuilt %1 scenarios and %2 squad templates through original "
                                     "resource links; shared scenarios retain independent edits")
                                 .arg(plan.esets.size())
                                 .arg(plan.enemies.size() / 35);
        }
    }, exportOwners("scenarios"));
    exportPlan.add("towns", {"scenarios", "shops"}, [this](QByteArray &image) {
        if ((p.world() && p.world()->modified()) || (p.mapEdits() && p.mapEdits()->modified())) {
            const auto worldRom = Rom::fromBytes(image);
            QSet<int> checkKeys;
            for (const auto &entry : p.scenarioBattlefields())
                checkKeys.insert(entry.toObject()["key"].toInt());
            if (p.world()) {
                for (int key = 1; key < MissionTables::keyCount; ++key) {
                    if (key == 54 || !MissionTables::hasScenario(worldRom, key))
                        continue;
                    if (u8(MissionTables::row(worldRom, MissionTables::Scenario, key), 3) < 4)
                        continue;
                    if (p.world()->scenario(key).sites != p.world()->original(key).sites ||
                        (p.mapEdits() && !p.mapEdits()->changes(key).addedSites.isEmpty()))
                        checkKeys.insert(key);
                }
            }
            for (const int key : checkKeys) {
                const int worldSites = p.world() ? p.world()->siteCount(key)
                                                 : ScenarioWorld::load(worldRom).siteCount(key);
                const int mapSites =
                    p.mapEdits()
                        ? p.mapEdits()->siteCount(key)
                        : std::max(0, int(ScenarioMap::load(worldRom, key).points.size()) -
                                          ScenarioMap::fortressExtraPoints(key));
                if (worldSites != mapSites)
                    throw Error(QString("Scenario %1 site count (%2) differs from map site positions (%3); "
                                        "use world.scenario.set addSite/removeSiteRow to keep them aligned")
                                    .arg(key).arg(worldSites).arg(mapSites));
            }
        }
        if (p.world() && p.world()->modified()) {
            p.loadShops();
            for (int id = 1; id <= ScenarioWorld::townCount; ++id)
                if (u8(p.world()->town(id), 27) >= p.shops()->size())
                    throw Error(QString("Stronghold %1 references a missing shop").arg(id));
            auto plan = p.world()->plan();
            const auto worldRom = Rom::fromBytes(image);
            const auto resources = WorldResources::load(worldRom);
            if (plan.towns != resources.towns(worldRom))
                plan.towns = compiler.compileData(plan.towns, directory, "scenario_towns");
            for (auto it = plan.treasures.begin(); it != plan.treasures.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("treasure_%1").arg(it.key()));
            for (auto it = plan.sites.begin(); it != plan.sites.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("sites_%1").arg(it.key()));
            image = resources.rebuild(worldRom, plan.towns, plan.treasures, plan.sites);
            result.report << QString("Rebuilt global sites, %1 treasure lists and %2 allegiance lists "
                                     "through original resource links")
                                 .arg(plan.treasures.size())
                                 .arg(plan.sites.size());
        }
    }, exportOwners("towns"));
    exportPlan.add("maps", {"towns"}, [this](QByteArray &image) {
        if(p.mapEdits() && p.mapEdits()->modified()){
            image=p.mapEdits()->rebuild(Rom::fromBytes(image));
            result.report << QString("Rebuilt %1 shared battlefield maps: geometry, terrain grids and site placements").arg(p.mapEdits()->changedMaps());
        }
    }, exportOwners("maps"));
    exportPlan.add("events", {"class-runtime", "maps"}, [this](QByteArray &image) {
        const bool scenesChanged = (p.scenePrograms() && p.scenePrograms()->modified()) ||
                                   (p.sceneEvents() && p.sceneEvents()->modified());
        const bool dialoguesOrClassesChanged =
            (p.dialogues() && p.dialogues()->modified()) || relocateClasses ||
            p.changedRecords() > 0;
        if (p.rom().revision() == 0 && (scenesChanged || dialoguesOrClassesChanged)) {
            const auto currentRom = Rom::fromBytes(image);
            const auto scenes =
                p.scenePrograms() ? *p.scenePrograms() : ScenePrograms::load(currentRom);
            scenes.validateReferences(currentRom, p.dialogues() ? &*p.dialogues() : nullptr,
                                      &runtimeClasses,
                                      p.sceneEvents() ? &*p.sceneEvents() : nullptr);
        }
        if (scenesChanged) {
            auto plan = p.scenePrograms()->plan();
            for (auto it = plan.begin(); it != plan.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("scene_%1").arg(it.key()));
            auto authored = p.scenePrograms()->authoredPlan();
            for (auto &scene : authored)
                scene.program = compiler.compileData(scene.program, directory, "scene_" + scene.id);
            const auto events = p.sceneEvents() ? *p.sceneEvents() : SceneEvents::load(p.rom());
            events.validate(*p.scenePrograms());
            QByteArray enemyData;
            const bool hasSoloRecruits = EventAuthoring::hasSoloRecruitNodes(events.flagEdits());
            if (hasSoloRecruits)
                enemyData = ScenarioResources::load(Rom::fromBytes(image)).enemyData();
            auto eventPlan = events.plan(hasSoloRecruits ? &enemyData : nullptr);
            for (auto it = eventPlan.rows.begin(); it != eventPlan.rows.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("event_%1").arg(it.key()));
            image = SceneProgramResources::rebuild(Rom::fromBytes(image), plan, authored,
                                                          &eventPlan);
            result.report
                << QString("Compiled and rebuilt %1 event script rows").arg(eventPlan.rows.size());
            result.report
                << QString("Compiled and rebuilt %1 scene programs through original resource links")
                       .arg(plan.size());
        }
    }, exportOwners("events"));
    exportPlan.add("dialogue", {"events"}, [this](QByteArray &image) {
        if (p.dialogues() && p.dialogues()->modified()) {
            auto plan = p.dialogues()->plan();
            for (auto it = plan.begin(); it != plan.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("dialogue_%1").arg(it.key()));
            image = DialogueResources::rebuild(Rom::fromBytes(image), plan);
            result.report
                << QString("Compiled and rebuilt %1 dialogue archives through original resource links")
                       .arg(plan.size());
        }
    }, exportOwners("dialogue"));
}

void RebuildPipeline::addArtworkAndAnimations() {
    exportPlan.add("category-icons", {"promotion", "class-runtime"}, [this](QByteArray &image) {
        reporter.stage(3, "Building artwork and animations");
        if (p.categoryIcons() && (p.categoryIcons()->modified() || familyTabs)) {
            auto pack = p.categoryIcons()->decodedPack(p.promotion() ? &*p.promotion() : nullptr);
            pack = compiler.compileData(pack, directory, "class_category_icons");
            image = p.categoryIcons()->rebuild(Rom::fromBytes(image), pack);
            result.report << "Compiled class category icons and family tab assignments";
        }
    }, exportOwners("category-icons"));
    exportPlan.add("item-icons", {"class-runtime", "scenarios"}, [this](QByteArray &image) {
        if(p.iconArtwork() && p.iconArtwork()->modified()) {
            auto packs=p.iconArtwork()->decodedPacks();
            for(int i=0;i<2;++i)packs[i]=compiler.compileData(packs[i],directory,QString("icon_pack_%1").arg(i));
            image=p.iconArtwork()->rebuild(Rom::fromBytes(image),packs);
            result.report << "Compiled and rebuilt both shared item-icon packs through their original resource loaders";
        }
    }, exportOwners("item-icons"));
    exportPlan.add("army-artwork", {"class-runtime", "scenarios"}, [this](QByteArray &image) {
        if(p.armyArtwork() && p.armyArtwork()->pixelsModified()) {
            auto packs=p.armyArtwork()->decodedPacks();
            for(int i=0;i<6;++i)packs[i]=compiler.compileData(packs[i],directory,QString("army_atlas_%1").arg(i));
            image=p.armyArtwork()->rebuild(Rom::fromBytes(image),packs);
            result.report << "Compiled all six Army/formation atlases and retained shared front/back resource operands";
        }
    }, exportOwners("army-artwork"));
    exportPlan.add("animation-overrides", {"remove-shiftable-manifest", "custom-encounters", "body-height"}, [this](QByteArray &) {
        if (p.animationOverrides() && p.animationOverrides()->available() &&
            (p.animationOverrides()->modified() || !p.animationOverrides()->entries().isEmpty())) {
            const auto classes = p.classData();
            auto overrides = *p.animationOverrides();
            if (!overrides.entries().isEmpty()) {
                p.loadAnimationRoutes();
                overrides.setEntries(overrides.entries(), p.rom(), classes, *p.animationRoutes());
            }
            if (overrides.needsRebuild(classes) || !overrides.entries().isEmpty()) {
                result.report << (overrides.entries().isEmpty()
                                      ? "Removed animation overrides and restored source-built "
                                        "original instructions"
                                      : QString(
                                            "Compiled %1 Normal/Blocked animation overrides in "
                                            "shiftable C (4 MiB Stock N64 compatible)")
                                            .arg(overrides.entries().size()));
            }
        }
    }, exportOwners("animation-overrides"));
    exportPlan.add("body-markers", {"animation-overrides"}, [this](QByteArray &) {
        if (p.animationSequences() &&
            (p.animationSequences()->modified() || !p.animationSequences()->groups().isEmpty())) {
            p.loadAnimationRoutes();
            if (p.animationSequences()->requiresMarkerRuntime())
                result.report << "Compiled wide-frame equipment marker scans in shiftable C";
        }
    }, exportOwners("body-markers"));
    exportPlan.add("animation-sequences", {"body-markers"}, [this](QByteArray &image) {
        exportAnimationRoutes=p.animationRoutes();
        if(p.animationSequences()&&(p.animationSequences()->modified()||!p.animationSequences()->groups().isEmpty())) {
            p.loadAnimationRoutes();
            const auto &sequences=*p.animationSequences();
            p.validateAnimationAssignments();
            sequences.validate(*p.animationRoutes(),p.records(Table::Classes).size());
            const auto plan=sequences.plan(Rom::fromBytes(image));
            const auto compiled=plan.payload.isEmpty()?QByteArray{}:compiler.compileData(plan.payload,directory,"private_animation_resources");
            image=sequences.materialize(Rom::fromBytes(image),plan,compiled);
            const auto root=compiler.compileData(plan.directory.decoded(),directory,"private_animation_directory");
            image=plan.directory.rebuild(Rom::fromBytes(image),root,true);
            exportAnimationRoutes=sequences.exportRoutes(*p.animationRoutes(),plan);
            result.report<<QString("Compiled %1 private class/body animation descriptors and isolated their controls and sprites").arg(sequences.groups().size());
        }
    }, exportOwners("animation-sequences"));
    exportPlan.add("animation-routes", {"animation-sequences", "scenarios"}, [this](QByteArray &image) {
        if (exportAnimationRoutes && p.animationSequences())
            exportAnimationRoutes->setPrivatePoses(p.privatePoseMappings());
        if (exportAnimationRoutes && exportAnimationRoutes->modified()) {
            const auto compiled = compiler.compileData(exportAnimationRoutes->decodedResource(),
                                                       directory, "class_animation_routes");
            image = exportAnimationRoutes->rebuild(Rom::fromBytes(image), compiled, {}, true);
            result.report << QString("Compiled class-animation routes for %1 table rows in shiftable C "
                                     "and preserved the other compound-resource sections")
                                 .arg(exportAnimationRoutes->rowCount());
        }
    }, exportOwners("animation-routes"));
    exportPlan.add("body-selection", {"animation-routes"}, [this](QByteArray &) {
        if (exportAnimationRoutes && !exportAnimationRoutes->privatePoses().isEmpty())
            result.report << "Compiled linked-body and leader selection in shiftable C";
    }, exportOwners("body-selection"));
    exportPlan.add("pose-runtime", {"body-selection"}, [this](QByteArray &) {
        if (exportAnimationRoutes || needsBattleDuration) {
            const bool wide = p.animationSequences() && p.animationSequences()->requiresWideStates();
            const bool mappings = exportAnimationRoutes && !exportAnimationRoutes->privatePoses().isEmpty();
            const bool bodyPolicies = exportAnimationRoutes && exportAnimationRoutes->hasBodyPolicies();
            if (wide || needsBattleDuration || mappings || bodyPolicies)
                result.report << "Compiled private-pose execution and class record lookup in shiftable C";
        }
    }, exportOwners("pose-runtime"));
    exportPlan.add("body-visual-policy", {"pose-runtime"}, [this](QByteArray &) {
        if (exportAnimationRoutes && exportAnimationRoutes->hasVisualPolicies())
            result.report << "Compiled body/equipment visual policy in shiftable C";
    }, exportOwners("body-visual-policy"));
    exportPlan.add("combat-artwork", {"body-visual-policy"}, [this](QByteArray &image) {
        if (p.combatArtwork() && p.combatArtwork()->modified()) {
            auto resources = p.combatArtwork()->decodedResources();
            int ordinal = 0;
            for (auto it = resources.begin(); it != resources.end(); ++it)
                it.value() = compiler.compileData(it.value(), directory, QString("combat_art_%1").arg(ordinal++));
            image = p.combatArtwork()->rebuild(Rom::fromBytes(image), resources);
            result.report << QString("Compiled %1 combat artwork resources and preserved descriptor-local sharing").arg(resources.size());
        }
    }, exportOwners("combat-artwork"));
}

void RebuildPipeline::addGameRules() {
    exportPlan.add("chaos-counter", {"class-runtime"}, [this](QByteArray &) {
        reporter.stage(4, "Building attacks and game rules");
        if (!p.tools()) return;
        const auto &setting = p.tools()->chaosCounter();
        if (!setting.enabled() && !setting.modified()) return;
        const auto original = ChaosCounter::load(p.rom());
        if (!original.available()) throw Error(original.unavailableReason());
        result.report << (setting.enabled()
                              ? "Compiled Chaos Frame counter directly in Army Org renderer (4 MiB Stock N64 compatible)"
                              : "Restored native Army Org rendering");
    }, exportOwners("chaos-counter"));
    exportPlan.add("display-tools", {"chaos-counter"}, [this](QByteArray &) {
        if (!p.tools()) return;
        for (auto kind : {ToolLabel::Luck, ToolLabel::Alignment}) {
            const auto &setting = p.tools()->displayTool(kind);
            if (!setting.enabled() && !setting.modified()) continue;
            const auto original = DisplayTool::load(p.rom(), kind);
            if (!original.available()) throw Error(original.unavailableReason());
            const auto name = DisplayTool::definition(kind)["name"].toString();
            result.report << (setting.enabled()
                                  ? "Compiled " + name + " display directly in shiftable C (4 MiB Stock N64 compatible)"
                                  : "Restored native " + name + " display");
        }
    }, exportOwners("display-tools"));
    exportPlan.add("high-attack", {"events", "animation-overrides", "class-runtime"}, [this](QByteArray &) {
        // Zero-SMC High Attack is compiled cleanly via ShiftableComposer in shiftable-scopes;
        // legacy v23 removal is handled by remove-high-attack above.
    }, exportOwners("high-attack"));
    exportPlan.add("persuasion", {"class-runtime"}, [this](QByteArray &image) {
        if (relocateAffinity)
            result.report << "Compiled combat-affinity groups and leader strengths into permanent storage";
        if (p.encounters() && p.encounters()->persuasion().modified()) {
            image = rebuildPersuasion(Rom::fromBytes(image), p.encounters()->persuasion(), compiler,
                                      directory, &persuasionInfo,
                                      priorPersuasion ? &*priorPersuasion : nullptr);
            result.report << "Compiled the persuasion starting-score table in Wave A shiftable C";
        }
    }, exportOwners("persuasion"));
    exportPlan.add("game-rules", {"remove-shiftable-manifest", "class-runtime"}, [this](QByteArray &image) {
        // All 22 shiftable game rules compile unconditionally in Wave A (composeWaveAPhase2A);
        // only bgmVolume lives in non-shiftable early boot (0x012f64).
        const auto allRuleBuilds = p.tools() ? p.tools()->gameRules().builds() : QVector<RuleBuild>{};
        for (const auto &owner : allRuleBuilds) {
            if (owner.name != "bgmVolume")
                continue;
            if (image.mid(owner.offset, owner.size) != p.rom().bytes().mid(owner.offset, owner.size))
                throw Error("Another rebuild owner overlaps the bgmVolume rule");
            const int percent = p.tools()->gameRules().value("bgmVolume");
            QByteArray bytes;
            if (percent == 100) {
                bytes = acceptedRomBytes(owner.offset, owner.size);
            } else {
                const auto sites = QJsonDocument::fromJson(readBuildFile(":/game/tools/game-rules.json")).object();
                const auto recipe = sites["bgmVolume"].toObject()["compiled"].toObject();
                bytes = compiler.compileQualifiedOwner(recipe, directory, "rule_bgm_volume").code;
                const int scale = int(std::round(percent * 128.0 / 100.0));
                bytes.append('L').append('B').append(char(percent)).append(char(scale));
            }
            if (bytes.size() != owner.size)
                throw Error("Compiled bgmVolume rule exceeds its authored allocation");
            image.replace(owner.offset, owner.size, bytes);
            const auto reopenedRules = GameRules::load(Rom::fromBytes(image));
            if (reopenedRules.value("bgmVolume") != percent)
                throw Error("Rebuilt bgmVolume rule differs from the project");
            result.report << "Compiled bgmVolume rule within its original early-boot allocation";
        }
    }, exportOwners("game-rules"));
}

void RebuildPipeline::addCapacityAndAttacks() {
    exportPlan.add("mission-tables", {"class-runtime", "shops", "game-rules", "maps"}, [this](QByteArray &image) {
        if (!missionTables.isEmpty()) {
            if (!missionTableAddress) throw Error("Expanded mission tables were not allocated");
            MissionTables::linkRuntime(image, missionTableAddress);
            result.report << "Linked expanded mission, battlefield and world resource tables";
        }
    }, exportOwners("mission-tables"));
    exportPlan.add("army-capacity", {"high-attack", "mission-tables", "body-visual-policy", "scenarios", "shops", "display-tools"}, [this](QByteArray &image) {
        if(capacityRuntime) {
            auto runtime = *capacityRuntime;
            if (p.dayNightTransforms().modified() || waveAPanelText || expandedClasses ||
                !composerOwnedRanges.isEmpty()) {
                // Omit overlapping capacity instruction patches inside functions replaced
                // by day-night-transforms or ShiftableComposer so LC07CAPA stays authentic.
                auto dropOwner = [&](quint32 base, quint32 size) {
                    for (auto at = base; at < base + size; at += 4) {
                        runtime.expected.remove(at);
                        runtime.words.remove(at);
                        runtime.pureReferenceSites.remove(at);
                    }
                };
                if (p.dayNightTransforms().modified()) {
                    dropOwner(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize);
                    dropOwner(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize);
                }
                if (waveAPanelText)
                    dropOwner(0x55b28, 2444);
                if (expandedClasses)
                    dropOwner(0x15e498, 468);
                if (waveAPlan.shiftedCapacityBattlePhases)
                    dropOwner(0x2142c4, 668);
                if (waveAPlan.shiftedCapacityTalkSeq)
                    dropOwner(0x219a14, 1272);
                if (waveAPlan.shiftedCapacityMaterializer)
                    dropOwner(0x23b048, 456);
                if (waveAPlan.shiftedCapacityFatigue) {
                    dropOwner(0x132d30, 528);
                    dropOwner(0x133028, 524);
                    dropOwner(0x133234, 604);
                    dropOwner(0x133a8c, 340);
                    dropOwner(0x133be0, 704);
                }
                if (waveAPlan.shiftedCapacityEset) {
                    dropOwner(0x123458, 920);
                    dropOwner(0x1237f0, 1608);
                    dropOwner(0x123e38, 480);
                    dropOwner(0x124018, 784);
                    dropOwner(0x124328, 504);
                }
                for (const auto &r : std::as_const(composerOwnedRanges)) {
                    for (auto at = quint32(r.begin); at < quint32(r.end); at += 4) {
                        if (runtime.entryGuards.contains(at))
                            continue;
                        runtime.expected.remove(at);
                        runtime.words.remove(at);
                        runtime.pureReferenceSites.remove(at);
                    }
                }
            }
            appliedCapacityPureReferenceRanges = runtime.pureReferenceRanges(image);
            image=installCapacityRuntime(Rom::fromBytes(image),runtime,
                                               CapacityPlacement::read(p.runtimeRom()));
            result.report<<"Compiled 30 enemy/allied squad slots and a separate temporary encounter slot; retained the 99-character player roster, all 30 organized player squads and 32 KB battery saves.";
        }
    }, exportOwners("army-capacity"));
    exportPlan.add("weapon-status", {"army-capacity", "game-rules"}, [this](QByteArray &) {
        if (shiftableManifest.weaponStatus.value_or(false))
            result.report << "Compiled Poison, Power Up and Power Down weapon hits in Wave A shiftable C";
    }, exportOwners("weapon-status"));
    exportPlan.add("weapon-types", {"army-capacity", "class-runtime", "shops"}, [this](QByteArray &image) {
        if (p.weaponTypes().empty()) return;
        const auto rom = Rom::fromBytes(image);
        const auto placement = ClassPlacement::read(rom);
        if (!placement || !placement->layout.items) throw Error("Weapon types need relocated equipment data");
        const auto data = ItemData::load(rom);
        if (data.weaponTypes().names() != p.weaponTypes().names())
            throw Error("Exported weapon type names differ from the project");
        result.report << QString("Compiled %1 named weapon types, weapon selection, shop categories and category text in Wave A shiftable C")
                             .arg(p.weaponTypes().names().size());
    }, exportOwners("weapon-types"));
    exportPlan.add("attack-references", {"army-capacity", "high-attack", "body-visual-policy", "class-runtime"}, [this](QByteArray &image) {
        if (relocateAttacks) {
            const auto placement = AttackPlacement::read(Rom::fromBytes(image));
            if (!placement) throw Error("Missing compiled attack allocation");
            image = installAttackReferences(Rom::fromBytes(image), *placement);
            result.report << QString("Compiled %1 attack records and independent names into permanent storage")
                                 .arg(p.attacks()->entries().size() - 1);
        }
    }, exportOwners("attack-references"));
    exportPlan.add("name-tables", {"class-runtime", "records"}, [this](QByteArray &image) {
        reporter.stage(5, "Finishing world map and game code");
        if(p.nameTables() && p.nameTables()->modified()) {
            reporter.activity("Building name tables");
            image=p.nameTables()->rebuild(image,[&](const QByteArray &bytes,const QString &name) {
                return compiler.compileData(bytes,directory,name);
            }, relocateConsumables);
            result.report << "Compiled random-name lists and consumable names";
        }
    }, exportOwners("name-tables"));
    exportPlan.add("accepted-baseline", {"attack-references", "name-tables"}, [this](QByteArray &image) {
        if (p.rom().revision() == 0) {
            const auto coverage = applyAcceptedRom(image);
            result.report << QString("Applied the accepted C baseline: %1 code regions and %2 read-only regions; retained %3 modified regions")
                                 .arg(coverage.codeRegions).arg(coverage.dataRegions).arg(coverage.retainedRegions);
        }
    }, exportOwners("accepted-baseline"));
}

void RebuildPipeline::addWorldAndMissionRuntime() {
    exportPlan.add("day-night-transforms", {"army-capacity", "class-runtime", "accepted-baseline"}, [this](QByteArray &) {
        if (p.rom().revision() == 0 && p.dayNightTransforms().modified()) {
            result.report << QString("Compiled %1 day/night class transformation rule(s) in Wave A shiftable C")
                                 .arg(p.dayNightTransforms().rules().size());
        }
    }, exportOwners("day-night-transforms"));
    exportPlan.add("world-map", {"accepted-baseline"}, [this](QByteArray &image) {
        if (p.campaignMap() && p.rom().revision() != 0) {
            image = p.campaignMap()->rebuild(image);
        }
    }, exportOwners("world-map"));
    exportPlan.add("world-map-runtime", {"world-map", "events", "day-night-transforms"}, [this](QByteArray &image) {
        if (!p.rom().revision() && worldMapRuntime) {
            campaignDataBuild = buildCampaignDataPack(p, image, priorCampaignPlacement);
            if (campaignDataBuild.active)
                result.report << QString("Built Wave A world-map data pack (%1 bytes at 0x%2)")
                                     .arg(campaignDataBuild.payloadSize)
                                     .arg(campaignDataBuild.payloadRom, 0, 16);
        }
    }, exportOwners("world-map-runtime"));
    exportPlan.add("campaign-start", {"class-runtime", "world-map-runtime"}, [this](QByteArray &) {
        if (retailEventGates || !campaignStart.settings.isEmpty())
            result.report << "Compiled story event interpreter extensions in Wave A shiftable C";
    }, exportOwners("campaign-start"));
    exportPlan.add("mission-runtime", {"army-capacity", "mission-tables", "game-rules", "campaign-start"}, [this](QByteArray &image) {
        if (customMissionVictory) {
            const quint32 priorKey = priorShiftableManifest ? priorShiftableManifest->missionTitlesKey : 0U;
            missionTitlesKey = installMissionEntryTitlesData(image, priorKey);
            result.report << "Compiled native victory, briefing and title checks for independently created scenarios in Wave A shiftable C";
        }
        if (needsMissionRuntime)
            result.report << "Compiled authored mission victory returns to the world map in Wave A shiftable C";
    }, exportOwners("mission-runtime"));
    exportPlan.add("battlefield-loaders", {"class-runtime", "mission-tables", "mission-runtime"}, [this](QByteArray &image) {
        if (!battlefieldModels.isEmpty()) {
            if (!battlefieldModelAddress) throw Error("Independent battlefield model table was not allocated");
            BattlefieldClone::linkRuntime(image, battlefieldModelAddress);
            result.report << "Linked independent battlefield models to the native resource loaders";
        } else if (BattlefieldClone::linkPointsRuntime(image)) {
            result.report << "Linked relocated scenario site placement points to native loaders";
        }
    }, exportOwners("battlefield-loaders"));
    exportPlan.add("battlefield-metadata", {"battlefield-loaders", "maps"}, [this](QByteArray &image) {
        if (!p.rom().revision()) {
            image = writeScenarioBattlefields(Rom::fromBytes(image), p.scenarioBattlefields());
            if (!p.scenarioBattlefields().isEmpty())
                result.report << "Preserved independent battlefield snapshots and scenario identities";
        }
    }, exportOwners("battlefield-metadata"));
    exportPlan.add("deleted-content", {"battlefield-metadata"}, [this](QByteArray &image) {
        if (image != p.rom().bytes() || p.deletedContent()!=readDeletedContent(p.rom()))
            image=writeDeletedContent(image,p.deletedContent());
    }, exportOwners("deleted-content"));
    exportPlan.add("scene-logic", {"class-runtime", "campaign-start"}, [this](QByteArray &) {
        if (sceneLogic)
            result.report << "Compiled cutscene choices and sprite motion in Wave A shiftable C";
    }, exportOwners("scene-logic"));
}

void RebuildPipeline::configureComposition() {
    configureExportComposition(exportPlan);
    exportPlan.compose("mission-tables", "class-runtime", [this](const QByteArray &image) {
        ExportPlan::Ranges ranges;
        if (missionTableAddress) {
            const auto placement = ClassPlacement::read(Rom::fromBytes(image));
            if (!placement) throw Error("Mission tables require the prepared class allocation");
            const auto start = qsizetype(placement->dataRomOffset) + missionTableAddress - placement->layout.indexBase;
            ranges.append({start, start + missionTables.size()});
        }
        return ranges;
    });
}

void RebuildPipeline::verifyReopenedImage(const QByteArray &candidateBytes) {
    auto reopened = Project::fromRom(Rom::fromBytes(candidateBytes), p.catalog());
    if (hasUserExt && !UserExtensionPlacement::read(reopened.rom()))
        throw Error("Exported User Expansion Pak descriptor failed readback");
    if (!hasUserExt && priorUserExt && UserExtensionPlacement::read(reopened.rom()))
        throw Error("Removed User Expansion Pak descriptor remained active");
    if (exportAnimationRoutes) {
        reopened.loadAnimationRoutes();
        if (needsBattleDuration && PoseRuntimeImage::battleDurationMode(reopened.rom()) < 1)
            throw Error("Exported battle pose duration handler failed authentication");
    }
    if (p.animationSequences() &&
        (p.animationSequences()->modified() || !p.animationSequences()->groups().isEmpty())) {
        const auto &sequences = *p.animationSequences();
        const auto actual = AnimationSequences::load(reopened.rom());
        if (actual.groups().size() != sequences.groups().size())
            throw Error("Private sequence count differs after export");
        for (auto it = sequences.groups().cbegin(); it != sequences.groups().cend(); ++it) {
            const auto *loadedSeq = actual.find(it.key() / 4, it.key() % 4);
            if (!loadedSeq || loadedSeq->controls() != it->descriptor.controls() ||
                loadedSeq->members().size() != it->descriptor.members().size())
                throw Error("Private animation controls differ after export");
            for (int art = 0; art < loadedSeq->members().size() - 4; ++art)
                if (it->descriptor.members()[art + 4] &&
                    loadedSeq->sprite(art) != it->descriptor.sprite(art))
                    throw Error("Private animation pixels differ after export");
        }
    }
    if (p.rom().revision() == 0 && reopened.movementTypes().json() != p.movementTypes().json())
        throw Error("Exported movement types differ from the project");
    if (reopened.scenarioBattlefields() != p.scenarioBattlefields())
        throw Error("Exported custom battlefield snapshots differ from the project");
    if (!p.rom().revision()) {
        // Recheck even tools the user never opened: another feature must not
        // silently disable an existing setting or damage an original owner.
        const auto intended = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
        reopened.loadTools();
        intended.validateExport(*reopened.tools());
    }
    if (p.rom().revision() == 0 && p.customMusic() && !p.customMusic()->isEmpty()) {
        reopened.loadCustomMusic();
        if (!reopened.customMusic() || reopened.customMusic()->json() != p.customMusic()->json())
            throw Error("Exported custom music tracks differ from the project");
    }
    if (p.rom().revision() == 0 && p.graduationOath() && p.graduationOath()->modified()) {
        reopened.loadGraduationOath();
        if (!reopened.graduationOath() ||
            reopened.graduationOath()->json() != p.graduationOath()->json())
            throw Error("Exported graduation oath settings differ from the project");
    }
    if (p.nameTables()) {
        reopened.loadNameTables();
        for (int pool = 0; pool < 3; ++pool) {
            if (reopened.nameTables()->randomCount(pool) != p.nameTables()->randomCount(pool))
                throw Error("Exported random-name count differs from the project");
            for (int id = 0; id < p.nameTables()->randomCount(pool); ++id)
                if (reopened.nameTables()->randomName(pool, id) !=
                    p.nameTables()->randomName(pool, id))
                    throw Error("Exported random name differs from the project");
        }
        for (int id = 1; id < p.records(Table::Consumables).size(); ++id)
            if (reopened.record(Table::Consumables, id).name !=
                p.record(Table::Consumables, id).name)
                throw Error("Exported consumable name differs from the project");
    }
    if (reopened.deletedContent() != p.deletedContent())
        throw Error("Exported deleted entries differ from the project");
    if (p.campaignMap()) {
        reopened.loadCampaignMap();
        if (reopened.campaignMap()->backgroundBytes() != p.campaignMap()->backgroundBytes() ||
            reopened.campaignMap()->iconCatalog() != p.campaignMap()->iconCatalog() ||
            reopened.campaignMap()->iconAssignments() != p.campaignMap()->iconAssignments())
            throw Error("Exported world-map artwork differs from the project");
        for (int id = 1; id <= CampaignMap::nodeCount; ++id)
            if (reopened.campaignMap()->position(id) != p.campaignMap()->position(id) ||
                reopened.campaignMap()->name(id) != p.campaignMap()->name(id))
                throw Error("Exported world-map node differs from the project");
        for (int id = 1; id <= p.campaignMap()->totalRoads(); ++id)
            if (reopened.campaignMap()->road(id) != p.campaignMap()->road(id) ||
                reopened.campaignMap()->roadDots(id) != p.campaignMap()->roadDots(id))
                throw Error("Exported world-map road differs from the project");
    }
    if (relocateAttacks &&
        (!reopened.attacks() || reopened.attacks()->json() != p.attacks()->json()))
        throw Error("Exported attacks differ from the project");
    if (reopened.weaponTypes().names() != p.weaponTypes().names())
        throw Error("Exported weapon type names differ from the project");
    if (p.world()) {
        reopened.loadWorld();
        if (reopened.world()->json() != p.world()->json())
            throw Error("Exported site and treasure data differ from the project");
    }
    if (p.scenarios()) {
        reopened.loadScenarios();
        if (reopened.scenarios()->json() != p.scenarios()->json())
            throw Error("Exported scenarios differ from the project");
    }
    if (p.encounters()) {
        reopened.loadEncounters();
        if (reopened.encounters()->json() != p.encounters()->json())
            throw Error("Exported encounters differ from the project");
    }
    if (p.consumableEffects()) {
        reopened.loadConsumableEffects();
        if (reopened.consumableEffects()->json() != p.consumableEffects()->json())
            throw Error("Exported consumable effects differ from the project");
    }
    if (p.shops()) {
        reopened.loadShops();
        if (reopened.shops()->json() != p.shops()->json())
            throw Error("Exported shop stock differs from the project");
    }
    if (p.promotion()) {
        reopened.loadPromotion();
        if (reopened.promotion()->json() != p.promotion()->json())
            throw Error("Exported promotion data differs from the project");
    }
    if (!p.textBanks().isEmpty()) {
        reopened.loadTexts();
        for (auto bank = p.textBanks().begin(); bank != p.textBanks().end(); ++bank)
            if (reopened.textBanks().value(bank.key()).serialized() != bank->serialized())
                throw Error("Exported descriptions differ from project");
    }
    for (auto table : {Table::Classes, Table::Items, Table::Consumables})
        for (int row = 0; row < p.records(table).size(); ++row)
            if (((table == Table::Classes && relocateClasses) ||
                 (table == Table::Items && relocateItems) ||
                 (table == Table::Consumables && relocateConsumables))
                    ? (reopened.record(table, row).bytes.sliced(4) !=
                           p.record(table, row).bytes.sliced(4) ||
                       (table == Table::Classes
                            ? reopened.classNameBytes(row) != p.classNameBytes(row)
                            : table == Table::Items
                                  ? reopened.itemNameBytes(row) != p.itemNameBytes(row)
                                  : reopened.consumableNameBytes(row) != p.consumableNameBytes(row)))
                    : reopened.record(table, row).bytes != p.record(table, row).bytes)
                throw Error("Export reopen differs from the project");
    if (relocateClasses && reopened.personalNames().json() != p.personalNames().json())
        throw Error("Reopened personal-name assignments differ from the project");
    if (avatarEdits) {
        const auto actual = AvatarLibrary::load(reopened.rom());
        const auto actualClasses = reopened.classData(), intended = p.classData();
        for (int id = 0; id < intended.entries().size(); ++id) {
            if (actualClasses.entries()[id].appearance.mid(4) !=
                intended.entries()[id].appearance.mid(4))
                throw Error("Portrait export changed the Army appearance bytes");
            for (int selector = 0; selector < 2; ++selector)
                if (actual.words(u16(actualClasses.entries()[id].appearance, selector * 2)) !=
                    p.avatarArtwork()->words(intended, id, selector))
                    throw Error("Reopened portrait selector differs from the project");
        }
    }
    if (armyRoutes) {
        const auto actual = reopened.classData(), intended = p.classData();
        for (int id = 0; id < intended.entries().size(); ++id)
            if (actual.entries()[id].appearance.mid(4) !=
                intended.entries()[id].appearance.mid(4))
                throw Error("Reopened Army class selectors differ from the project");
        result.report << "Rebuilt Army class selectors with the source-built appearance table";
    }
}

void RebuildPipeline::verifyExport() {
    reporter.stage(6, "Verifying ROM");
    reporter.activity("Updating checksum and reopening the rebuilt ROM");
    Rom::updateChecksum(result.image);
    if (result.linkedLayout) {
        result.linkedLayout->candidateSha256 = sha256(result.image);
        validateShiftedRomImage(result.image, *result.linkedLayout);
    }
    const auto userRanges = enabledUserPatchRanges(p.codePatches());
    if (userRanges.isEmpty() && preUserPatchSnapshots.isEmpty()) {
        verifyReopenedImage(result.image);
    } else {
        try {
            verifyReopenedImage(result.image);
        } catch (const Error &reopenErr) {
            // Enabled low-level user patches may intentionally modify in-place code or tables
            // authenticated by reverse-reopen domain readers. Verify all structured domains
            // with non-composed user-patch spans masked back to source ROM bytes.
            QByteArray unpatched = result.image;
            if (!preUserPatchSnapshots.isEmpty()) {
                for (int i = preUserPatchSnapshots.size() - 1; i >= 0; --i) {
                    const auto &[at, orig] = preUserPatchSnapshots[i];
                    if (at >= 0 && at + orig.size() <= unpatched.size())
                        unpatched.replace(at, orig.size(), orig);
                }
            } else {
                for (const auto &r : userRanges) {
                    if (r.begin >= 0 && r.end > r.begin && r.end <= p.rom().bytes().size() &&
                        r.end <= unpatched.size())
                        unpatched.replace(r.begin, r.end - r.begin,
                                          p.rom().bytes().mid(r.begin, r.end - r.begin));
                }
            }
            Rom::updateChecksum(unpatched);
            try {
                verifyReopenedImage(unpatched);
            } catch (const Error &unpatchedErr) {
                throw Error(QString("%1 (fallback reopen also failed: %2)")
                                .arg(QString::fromUtf8(reopenErr.what()),
                                     QString::fromUtf8(unpatchedErr.what())));
            }
            result.report << QString("Verified structured domains cleanly; user patch span bypassed "
                                     "reverse-reopen reader (%1)")
                                 .arg(QString::fromUtf8(reopenErr.what()));
        }
    }
    result.report << "Reopened every class, equipment and consumable record; CIC-6102 checksum "
                     "updated when required";
    if (compiler.reusedUnits() || compiler.compiledUnits())
        result.report << QString("Reused %1 unchanged C units; compiled %2 C units. ROM checks ran normally.")
                             .arg(compiler.reusedUnits()).arg(compiler.compiledUnits());
    reporter.verified();
}
} // namespace

BuildResult rebuild(const Project &input, const QString &toolsRoot, const QString &directory,
                    const BuildProgressCallback &progress, QJsonArray *moduleInventory, QJsonArray *stepInventory,
                    ShiftableFeatureConstraints *activeFeatures) {
    BuildResult result{input.rom().bytes(), {}};
    BuildReporter reporter(progress, result.report);
    reporter.stage(0, "Preparing project");
    auto p = input;
    p.validateItemReferences();
    Compiler compiler(toolsRoot, [&](const QString &text, int completed, int total) {
        reporter.activity(text, completed, total);
    });
    compiler.authenticate();
    compiler.collectModuleInventory(moduleInventory);
    compiler.setProjectModules(p.codePatches());
    RebuildPipeline(p, compiler, directory, result, reporter).run(stepInventory, activeFeatures);
    return result;
}

void exportRom(const Project &p, const BuildResult &result, const QString &path,
               const BuildProgressCallback &progress) {
    if (progress) progress({7, "Saving ROM", "Writing " + QFileInfo(path).fileName(),
                            {"Saving " + path}});
    auto source = QFileInfo(p.rom().sourcePath()).canonicalFilePath();
    auto output = QFileInfo(path).canonicalFilePath();
    if (!source.isEmpty() && (output == source || QFileInfo(path).absoluteFilePath().compare(
                                                      source, Qt::CaseInsensitive) == 0))
        throw Error("Choose an output path different from the source ROM");
    const auto sidecar = path + ".layout.json";
    if (result.linkedLayout && !source.isEmpty() &&
        (QFileInfo(sidecar).canonicalFilePath().compare(source, Qt::CaseInsensitive) == 0 ||
         QFileInfo(sidecar).absoluteFilePath().compare(source, Qt::CaseInsensitive) == 0))
        throw Error("Choose a layout destination different from the source ROM");
    atomicWrite(path, p.rom().serialize(result.image));
    if (result.linkedLayout)
        atomicWrite(sidecar, QJsonDocument(result.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
    if (progress) progress({BuildProgress::stageCount, "ROM exported", "Saved " + path,
                            {"ROM saved successfully"}, 1, 1});
}
} // namespace lordly
