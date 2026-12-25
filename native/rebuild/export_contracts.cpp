#include "rebuild/export_contracts.h"
#include "engine/campaign_map.h"
#include "engine/class_data.h"
#include "engine/class_text.h"
#include "engine/mission_tables.h"
#include "engine/mission_runtime.h"
#include "engine/battlefield_clone.h"
#include "engine/creature_rewards.h"
#include "engine/encounter_rate.h"
#include "engine/shop_runtime.h"
#include "engine/scenario_member_runtime.h"
#include "engine/category_icons.h"
#include "engine/icon_artwork.h"
#include "engine/army_artwork.h"
#include "engine/animation_routes.h"
#include "engine/body_selection.h"
#include "engine/pose_runtime.h"
#include "engine/body_visual_policy.h"
#include "engine/body_markers.h"
#include "engine/personal_names.h"
#include "engine/persuasion.h"
#include "engine/promotion.h"
#include "engine/consumable_effects.h"
#include "engine/tool_settings.h"
#include "engine/weapon_types.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>

namespace lordly {
namespace {
const QJsonObject &catalog() {
    static const auto value = [] {
        QFile file(":/generated/export-owners.json");
        if (!file.open(QIODevice::ReadOnly)) throw Error("Missing export ownership catalog");
        const auto root = QJsonDocument::fromJson(file.readAll()).object();
        if (root["claims"].toArray().isEmpty()) throw Error("Empty export ownership catalog");
        return root;
    }();
    return value;
}
// These are ownership namespaces, not game IDs. Integrated builders retain their
// existing internal checks; separate top-level writers get separate plan steps.
const QMap<QString, QStringList> groups{
    {"class-runtime", {"classes/relocations.json", "items/relocations.json", "classes/save-owners.json",
        "classes/text-owners.json", "items/text-owners.json", "action-descriptions", "combat-affinity", "consumable-trees",
        "custom-story-flags"}},
    {"custom-encounters", {"encounters/custom-owners/catalog.json"}},
    {"save-runtime", {"classes/save-owners.json"}},
    {"consumable-trees", {"consumable-trees"}},
    {"descriptions", {"classes/text-owners.json", "items/text-owners.json", "location-descriptions", "action-descriptions"}},
    {"experience", {"tools/experience.json"}},
    {"shops", {"shops/owners.json"}},
    {"animation-routes", {"animation-routes"}},
    {"pose-runtime", {"pose-runtime"}},
    {"animation-overrides", {"art/animation-overrides.json"}},
    {"chaos-counter", {"tools/chaos.json"}},
    {"display-tools", {"display-luck", "display-alignment"}},
    {"high-attack", {"tools/high-attack.json"}},
    {"game-rules", {"tools/game-rules.json", "tools/status-effects.json"}},
    {"mission-tables", {"mission-tables"}},
    {"encounters", {"encounter-dispatcher"}},
    {"army-capacity", {"scenarios/capacity/owners.json", "capacity-references", "scenarios/capacity-bounds.json",
        "scenarios/capacity-save-owners.json", "capacity-c"}},
    {"attack-references", {"attacks/hooks.json", "attacks/relocations.json", "attacks/effect-targets.json"}},
    {"world-map-runtime", {"campaign"}},
    {"campaign-start", {"story-event-vm"}},
    {"mission-runtime", {"authored-missions"}},
    {"battlefield-loaders", {"scenario-battlefields"}},
    {"events", {"event-directory"}},
    {"cursor-boundaries", {"cursor-boundary"}},
    {"day-night-transforms", {"day-night-transforms"}},
    {"movement", {"movement"}}
};
// Only explicitly named, ordered pairs use catalogued composition ranges. The
// symmetric static audit alone never grants permission to a new writer.
void composeCatalog(ExportPlan &plan, const QString &later, const QString &earlier) {
    ExportPlan::Ranges ranges;
    const auto policies = catalog()["sharing"].toObject();
    for (const auto &a : groups.value(later)) for (const auto &b : groups.value(earlier)) {
        QStringList pair{a,b}; pair.sort();
        for (const auto &entry : policies[pair.join(" + ")].toObject()["ranges"].toArray()) {
            const auto range = entry.toArray();
            ranges.append({qsizetype(range[0].toString().toULongLong(nullptr,16)),
                           qsizetype(range[1].toString().toULongLong(nullptr,16))});
        }
    }
    if (!ranges.isEmpty()) plan.compose(later, earlier, ranges);
}
}
ExportPlan::Ranges exportOwners(const QString &step) {
    ExportPlan::Ranges result;
    if (step == "scenarios") {
        const auto member = scenarioMemberOwner();
        const auto start = qsizetype(member["start"].toInteger());
        result.append({start, start + member["size"].toInt()});
        for (int k = 0; k < 67; ++k)
            result.append({0x13c550 + k * 12 + 7, 0x13c550 + k * 12 + 8});
    }
    if (step == "encounters" || step == "custom-rewards")
        result.append({CreatureRewards::ownerOffset, CreatureRewards::ownerOffset + CreatureRewards::ownerSize});
    const auto owner = [&](qsizetype at, qsizetype size) { result.append({at, at+size}); };
    const auto jsonOwner = [&](const QJsonObject &o) {
        owner(o["start"].toInteger(), o["size"].toInt());
        for(const auto &v:o["tables"].toArray()) {
            const auto t=v.toObject(); owner(t["start"].toInteger(),t["size"].toInt());
        }
    };
    if(step=="class-runtime") owner(PersonalNames::ownerOffset,PersonalNames::ownerSize);
    if(step=="descriptions") {
        owner(0x55b28 + 2092, 4);
        owner(0x55b28 + 2100, 4);
        owner(0x66d58, 4);
        owner(ClassTextPlacement::consumableDescriptorOffset, ClassTextPlacement::descriptorSize);
    }
    if(step=="body-height") owner(0x20d590,196);
    if(step=="body-selection") {
        owner(BodySelectionImage::offset,BodySelectionImage::size);
        owner(LeaderSelectionImage::offset,LeaderSelectionImage::size);
    }
    if(step=="pose-runtime") {
        owner(PoseRuntimeImage::poseOffset,PoseRuntimeImage::poseSize);
        owner(PoseRuntimeImage::readerOffset,PoseRuntimeImage::readerSize);
        owner(PoseRuntimeImage::battleDurationOffset,PoseRuntimeImage::battleDurationSize);
        owner(PoseRuntimeImage::battleDurationDispatchOffset,PoseRuntimeImage::battleDurationDispatchSize);
        owner(PoseRuntimeImage::widthsOffset,PoseRuntimeImage::widthsSize);
        owner(PoseRuntimeImage::descriptorOffset,PoseRuntimeImage::descriptorSize);
    }
    if(step=="body-markers") jsonOwner(BodyVisualPolicyImage::owner("00205C88"));
    if(step=="body-visual-policy") {
        for(const auto &o:BodyVisualPolicyImage::owners(true)) jsonOwner(o);
        jsonOwner(BodyVisualPolicyImage::catalog()["query"].toObject());
    }
    if(step=="promotion-menus") {
        const auto c=promotionOwners();
        for(const auto *key:{"owners","expandedOwners"})
            for(const auto &v:c[key].toArray()) jsonOwner(v.toObject());
    }
    if(step=="consumable-effects") owner(ConsumableEffects::romOffset,ConsumableEffects::codeSize);
    if(step=="persuasion") owner(Persuasion::ownerOffset,Persuasion::ownerSize);
    if(step=="experience") owner(ToolSettings::experienceOwnerOffset,ToolSettings::experienceOwnerSize);
    if(step=="scene-logic") owner(0x284288,8000);
    if(step=="weapon-status") {
        QFile f(":/game/items/weapon-hit.json");
        if(!f.open(QIODevice::ReadOnly)) throw Error("Missing weapon hit owner");
        const auto o=QJsonDocument::fromJson(f.readAll()).object();
        owner(o["romOffset"].toString().toUInt(nullptr,0),o["size"].toInt());
    }
    if(step=="weapon-types") {
        // The four classification owners are the same ones authenticated by
        // removeWeaponTypes/compiledOwners; their class references are rebound.
        for(const auto &v:classRelocationCatalog()["owners"].toArray()) {
            const auto o=v.toObject(); const auto at=o["start"].toInteger();
            if(at==0x458f0||at==0x45934||at==0x19b1b0||at==0x19b800) jsonOwner(o);
        }
    }
    const auto names = groups.value(step);
    for (const auto &entry : catalog()["claims"].toArray()) {
        const auto claim = entry.toObject();
        if (names.contains(claim["group"].toString()))
            result.append({qsizetype(claim["start"].toInteger()), qsizetype(claim["end"].toInteger())});
    }
    return result;
}
void configureExportComposition(ExportPlan &plan) {
    // Class storage restores this authenticated dispatch before reusing the
    // old module. Mission linking installs the exit for the newly built module.
    plan.compose("mission-runtime", "class-runtime",
                 {{missionExitDispatch, missionExitDispatch + missionExitDispatchCode().size()}});
    // These installers refresh checksums in the class descriptor after linking
    // already allocated native data/code. Pointer/count fields remain protected.
    constexpr auto header = ClassPlacement::descriptorRomOffset;
    plan.compose("mission-tables", "class-runtime", {{header+52,header+56}, {header+112,header+116}, {header+124,header+128}});
    plan.compose("army-capacity", "class-runtime", {{header+92,header+96}, {header+124,header+128}});
    plan.compose("army-capacity", "mission-tables", {{header+124,header+128}});
    // Movement records the final pre-install hook words after capacity and
    // mission linking, then refreshes the enclosing allocation's checksums.
    for (const auto &earlier : {"class-runtime", "mission-tables", "army-capacity"})
        plan.compose("movement", earlier, {{header+52,header+56}, {header+124,header+128}});
    constexpr auto missions = MissionTables::descriptorOffset;
    // Scenarios, towns, and map edits each own disjoint columns of extended mission
    // rows and refresh the payload and descriptor CRCs in turn. Linking then sets
    // only their runtime pointer and refreshes the descriptor checksum.
    plan.compose("towns", "scenarios", {{missions+20,missions+24}, {missions+60,missions+64}});
    for (const auto *earlier : {"scenarios", "towns"})
        plan.compose("maps", earlier, {{missions+20,missions+24}, {missions+60,missions+64}});
    for (const auto *earlier : {"scenarios", "towns", "maps"})
        plan.compose("mission-tables", earlier, {{missions+16,missions+20}, {missions+60,missions+64}});
    constexpr auto fields = BattlefieldClone::descriptorOffset;
    plan.compose("battlefield-loaders", "maps", {{fields+40,fields+44}, {fields+60,fields+64}});
    // Custom encounters rebuild the same reward/dispatcher owners using the
    // configured table addresses plus their newly linked custom-squad services.
    const ExportPlan::Ranges rewardOwner{{CreatureRewards::ownerOffset, CreatureRewards::ownerOffset + CreatureRewards::ownerSize}};
    plan.compose("custom-encounters", "custom-rewards", rewardOwner);
    plan.compose("custom-encounters", "encounters", rewardOwner);
    // Movement composes only the original table-copy/storm block, preserving
    // configured rewards and artwork elsewhere in this shared setup owner.
    for (const auto &earlier : {"class-runtime", "custom-encounters", "encounters", "custom-rewards"})
        plan.compose("movement", earlier, {{0x102db0,0x102e34}});
    plan.compose("custom-encounters", "encounters", {{EncounterRate::romOffset, EncounterRate::romOffset + EncounterRate::codeSize}});
    ExportPlan::Ranges shopReferences;
    for (const auto &value : shopConsumerOwners()) {
        const auto owner = value.toObject();
        const auto start = qsizetype(owner["start"].toInteger());
        for (const auto &entry : owner["cReferences"].toArray()) {
            const auto ref = entry.toObject();
            for (const auto *word : {"high", "low"})
                shopReferences.append({start + ref[word].toInt(), start + ref[word].toInt() + 4});
        }
    }
    // Accepted shop C has a different instruction schedule from the retail
    // assembly; its declared relocation words are the authoritative locations.
    plan.compose("class-runtime", "shops", shopReferences);
    ExportPlan::Ranges promotionReferences;
    for (const auto *key : {"owners", "expandedOwners"}) {
        for (const auto &value : promotionOwners()[key].toArray()) {
            const auto owner = value.toObject();
            const auto start = qsizetype(owner["start"].toInteger());
            for (const auto &entry : owner["cReferences"].toArray()) {
                const auto ref = entry.toObject();
                for (const auto *word : {"high", "low"})
                    promotionReferences.append({start + ref[word].toInt(), start + ref[word].toInt() + 4});
            }
        }
    }
    plan.compose("class-runtime", "promotion", promotionReferences);
    // The category pack key is shared with the Army menu controller. Its
    // loader authenticates both instructions before changing their operands.
    for (const auto *earlier : {"promotion", "class-runtime"})
        plan.compose("category-icons", earlier,
                     {{CategoryIcons::ownerHigh + 2, CategoryIcons::ownerHigh + 4},
                      {CategoryIcons::ownerLow + 2, CategoryIcons::ownerLow + 4}});
    const auto member = scenarioMemberOwner();
    const qsizetype memberStart = member["start"].toInteger();
    // The maintained constructor is compiled with the already relocated class
    // table, replacing its former pointer-load schedule in the same owner.
    plan.compose("scenarios", "class-runtime", {{memberStart, memberStart + member["size"].toInt()}});
    // Capacity selects the matching independent-member constructor variant,
    // rather than bypassing it with the ordinary native constructor.
    plan.compose("army-capacity", "scenarios", {{memberStart, memberStart + member["size"].toInt()}});
    ExportPlan::Ranges rewardCapacity;
    for (auto range : exportOwners("army-capacity"))
        if ((range.begin >= CreatureRewards::ownerOffset && range.end <= CreatureRewards::ownerOffset + CreatureRewards::ownerSize) ||
            (range.begin >= EncounterRate::romOffset && range.end <= EncounterRate::romOffset + EncounterRate::codeSize))
            rewardCapacity.append(range);
    for(const auto *earlier:{"class-runtime","custom-encounters","custom-rewards","encounters"})
        plan.compose("army-capacity",earlier,rewardCapacity);
    ExportPlan::Ranges iconSites, armySites, animationSites;
    const auto addSites = [](ExportPlan::Ranges &ranges, const auto &sites) {
        for (const auto &site : sites) {
            ranges.append({site.first, site.first+4});
            ranges.append({site.second, site.second+4});
        }
    };
    for (const auto &spec : IconArtwork::specs()) addSites(iconSites, spec.sites);
    for (const auto &spec : ArmyArtwork::specs()) addSites(armySites, spec.sites);
    addSites(animationSites, AnimationRoutes::sites());
    // Resource exporters change only qualified resource-key operands in these
    // earlier owners. Their existing loaders validate each instruction/target.
    for (const auto &earlier : {"class-runtime", "custom-encounters", "encounters", "custom-rewards", "shops", "scenarios"}) {
        plan.compose("item-icons", earlier, iconSites);
        plan.compose("army-artwork", earlier, armySites);
        plan.compose("animation-routes", earlier, animationSites);
    }
    // Existing code composes relocated bindings before installing the later
    // complete function or caller. Preserve that direction, never merely order.
    for (const auto &earlier : {"descriptions", "shops", "game-rules", "class-runtime", "encounters"})
        composeCatalog(plan, "mission-tables", earlier);
    for (const auto &earlier : {"class-runtime", "custom-encounters", "shops", "mission-tables", "game-rules", "encounters", "descriptions"})
        composeCatalog(plan, "army-capacity", earlier);
    plan.compose("army-capacity", "descriptions", {{0x55b28 + 2092, 0x55b28 + 2096}, {0x55b28 + 2100, 0x55b28 + 2104}});
    for (const auto &earlier : {"class-runtime", "custom-encounters", "army-capacity", "animation-overrides", "high-attack"})
        composeCatalog(plan, "attack-references", earlier);
    for (const auto &earlier : {"class-runtime", "army-capacity", "mission-tables", "game-rules"})
        composeCatalog(plan, "movement", earlier);
    composeCatalog(plan, "day-night-transforms", "army-capacity");
    composeCatalog(plan, "army-capacity", "display-tools");
    for (const auto &earlier : {"game-rules", "mission-tables", "army-capacity"})
        composeCatalog(plan, "mission-runtime", earlier);
    // Marker-aware equipment construction is compiled into the later full C
    // owner. Body policy reads the already materialized animation directory.
    plan.compose("body-visual-policy", "body-markers", exportOwners("body-markers"));
    const ExportPlan::Ranges bodyDirectory{{BodyVisualPolicyImage::directoryOffset,BodyVisualPolicyImage::directoryOffset+4}};
    plan.compose("animation-sequences", "body-markers", bodyDirectory);
    for(const auto *earlier:{"animation-sequences","animation-routes"})
        plan.compose("body-visual-policy", earlier, bodyDirectory);
    plan.compose("weapon-status", "game-rules", exportOwners("weapon-status"));
    plan.compose("weapon-types", "class-runtime", exportOwners("weapon-types"));
    plan.compose("weapon-types", "shops", exportOwners("weapon-types"));
    // Category labels/help are pointer operands inside Army and shop owners.
    // The type installer authenticates and replaces only these exact words.
    for(const auto *earlier:{"class-runtime","shops"})
        plan.compose("weapon-types",earlier,[](const QByteArray &image) {
            ExportPlan::Ranges ranges;
            for(const auto &word:weaponTypeTextWords(Rom::fromBytes(image)))
                ranges.append({word.offset,word.offset+4});
            return ranges;
        });
    plan.compose("class-runtime", "consumable-effects", exportOwners("consumable-effects"));
    composeCatalog(plan, "class-runtime", "descriptions");
    composeCatalog(plan, "class-runtime", "shops");
    composeCatalog(plan, "custom-encounters", "class-runtime");
    composeCatalog(plan, "animation-overrides", "class-runtime");
    composeCatalog(plan, "high-attack", "animation-overrides");
    composeCatalog(plan, "army-capacity", "high-attack");
    composeCatalog(plan, "army-capacity", "pose-runtime");
    composeCatalog(plan, "high-attack", "class-runtime");
    composeCatalog(plan, "high-attack", "custom-encounters");
    composeCatalog(plan, "battlefield-loaders", "mission-tables");
    // Placing or relabeling a world-map node sets its retail label pointer; the
    // campaign runtime then binds any relocated custom location name on top.
    ExportPlan::Ranges campaignNamePointers;
    for (int id = 0; id < CampaignMap::nodeCount; ++id)
        campaignNamePointers.append({0x864a0 + id * 8 + 4, 0x864a0 + id * 8 + 8});
    plan.compose("world-map-runtime", "world-map", campaignNamePointers);
}
}
