#include "engine/project_references.h"
#include "engine/consumable_tree.h"
#include "engine/new_campaign.h"
#include "engine/event_context.h"
#include "engine/event_flag_links.h"
#include "engine/actor_art.h"
#include "engine/squad_members.h"
#include "engine/squad_route.h"
#include <QJsonArray>
#include <functional>

namespace lordly {
namespace {
int classAction(const Project &p, int id, int row) {
    const auto bytes = p.record(Table::Classes, id).bytes;
    int action = u8(bytes, 55 + 2 * row), owner = u8(bytes, 69);
    if (action == 255 && owner && owner < p.records(Table::Classes).size())
        action = u8(p.record(Table::Classes, owner).bytes, 55 + 2 * row);
    return action;
}

struct EquipmentFinding {
    QString identity;
    ProjectChange warning;
};
QVector<EquipmentFinding> equipmentFindings(Project p) {
    QVector<EquipmentFinding> warnings;
    if (p.rom().revision() != 0) return warnings;
    p.loadScenarios(); p.loadTraining(); p.loadEncounters();
    QMap<int, QSet<int>> compatible;
    const auto inspect = [&](const QVector<CustomMember> &members, const QString &label,
                             EditLocation location, int owner) {
        for (int member = 0; member < members.size(); ++member) {
            const auto &value = members[member];
            if (value.classId < 1 || value.classId >= p.records(Table::Classes).size()) continue;
            if (!compatible.contains(value.classId)) compatible[value.classId] = squadEquipmentTypes(p, value.classId);
            for (int slot = 0; slot < 2; ++slot) {
                const int id = value.equipment[slot];
                // Missing references already have their own export validation.
                if (id <= 0 || id >= p.records(Table::Items).size()) continue;
                const auto &item = p.record(Table::Items, id);
                if (compatible[value.classId].contains(u8(item.bytes, 4))) continue;
                const auto cls = p.record(Table::Classes, value.classId).name.simplified();
                const auto subject = label + QString(" · %1 · %2 · equipment %3")
                    .arg(member ? QString("member %1").arg(member + 1) : "leader", cls).arg(slot + 1);
                location.key = QString("equipment:%1:%2").arg(member).arg(slot);
                // Match the actual incompatible assignment, not its label or formation position.
                // The deployment ID remains stable when another squad row is removed/reordered.
                const auto identity = QString("%1:%2:%3:%4:%5:%6")
                    .arg(location.editor).arg(location.id).arg(owner).arg(value.classId).arg(slot).arg(id);
                warnings << EquipmentFinding{identity, ProjectChange{"Equipment warning", subject,
                    {QString("Incompatible assignment: equipment choice %1 stores %2 (item ID %3).").arg(slot + 1).arg(item.name.simplified()).arg(id),
                     QString("%1 (class ID %2) cannot use this equipment type. The game ignores this override.").arg(cls).arg(value.classId),
                     "Choose a compatible item, or None — keep class default. This warning does not prevent export."}, location}};
            }
        }
    };
    for (const auto &scenario : p.scenarios()->entries())
        for (int squad = 0; squad < scenario.squads.size(); ++squad)
            inspect(squadMembers(scenario.squads[squad]),
                QString("%1 · %2 · squad %3").arg(scenario.key).arg(scenario.name)
                    .arg(u8(scenario.layout.deployments[squad], 0) & 127), {"scenarios", scenario.key, squad},
                u8(scenario.layout.deployments[squad], 0) & 127);
    for (const auto &row : p.training()->entries())
        inspect(squadMembers(row.squad), QString("%1 · training opponent %2").arg(row.name).arg(row.slot + 1),
                {"training", row.node, row.slot}, row.slot);
    for (const auto &squad : p.encounters()->customSquads().profiles())
        inspect(squad.members, QString("Scenario %1 · custom encounter %2").arg(squad.scenarioKey).arg(squad.terrainSlot + 1),
                {"customEncounter", squad.scenarioKey, squad.terrainSlot}, squad.terrainSlot);
    return warnings;
}
} // namespace
QVector<ProjectChange> equipmentWarnings(Project p) {
    QVector<ProjectChange> warnings;
    for (const auto &finding : equipmentFindings(std::move(p))) warnings << finding.warning;
    return warnings;
}
EquipmentWarningReview reviewEquipmentWarnings(Project p, const Rom *reference) {
    EquipmentWarningReview result;
    if (p.rom().revision() != 0) return result;
    QMap<QString, int> original;
    for (const auto &finding : equipmentFindings(Project::fromRom(reference ? *reference : p.rom())))
        ++original[finding.identity];
    for (auto finding : equipmentFindings(std::move(p))) {
        if (original.value(finding.identity) > 0) {
            // Counts keep an additional copy of an incompatible member visible as a new warning.
            --original[finding.identity];
            finding.warning.area = "Existing ROM warning";
            finding.warning.details.prepend(reference
                ? "Already present in the comparison ROM; this is not a newly introduced incompatibility."
                : "Already present in the opened ROM; this is not a newly introduced incompatibility.");
            result.existing << finding.warning;
        } else result.introduced << finding.warning;
    }
    return result;
}
QVector<ProjectReference> projectReferences(Project p) {
    QVector<ProjectReference> uses;
    if (p.rom().revision() == 0) {
        p.loadShops(); p.loadTraining(); p.loadScenarios(); p.loadWorld(); p.loadEncounters(); p.loadAnimationRoutes(); p.loadTools(); p.loadSceneEvents(); p.loadGraduationOath();
    }
    const QMap<QString, int> counts{{"classes", int(p.records(Table::Classes).size())},
        {"items", int(p.records(Table::Items).size())},
        {"consumables", int(p.records(Table::Consumables).size())},
        {"shops", p.shops() ? p.shops()->size() : 0}};
    auto add = [&](QString kind, int id, QString description, EditLocation location, bool changed) {
        if (id <= 0) return;
        uses << ProjectReference{kind, id, description, location, id < counts.value(kind) && !p.contentDeleted(kind,id), changed};
    };
    auto reward = [&](int value, const QString &label, EditLocation location, bool changed) {
        add(value & 0x8000 ? "items" : "consumables", value & 0x7fff, label, location, changed);
    };
    for (const auto &row : p.records(Table::Classes)) {
        if (row.id == 0 || p.contentDeleted("classes",row.id)) continue; // The None placeholder contains sentinel values, not references.
        for (const auto &field : fields(Table::Classes)) {
            if (field.choices != "ITEM_NAMES" && field.choices != "CLASS_NAMES") continue;
            const int value = field.width == 2 ? u16(row.bytes, field.offset) : u8(row.bytes, field.offset);
            const int before = row.romOffset < 0 ? -1 : field.width == 2 ? u16(row.original, field.offset) : u8(row.original, field.offset);
            add(field.choices == "ITEM_NAMES" ? "items" : "classes", value,
                row.name + " / " + field.label, {"classes", row.id, -1, field.key}, value != before);
        }
    }
    if (p.rom().revision() == 0 && p.dayNightTransforms().modified()) {
        const auto &rules = p.dayNightTransforms().rules();
        for (int i = 0; i < rules.size(); ++i) {
            const auto &r = rules[i];
            const auto label = QString("Day / Night Transforms / Rule %1").arg(i + 1);
            add("classes", r.dayClass, label + " (Day Class)", {"dayNightTransforms", i}, true);
            add("classes", r.nightClass, label + " (Night Class)", {"dayNightTransforms", i}, true);
        }
    }
    if (p.shops()) for (int shop = 1; shop < p.shops()->size(); ++shop) {
        if(p.contentDeleted("shops",shop))continue;
        const auto &stock = p.shops()->stock(shop), &original = p.shops()->originalStock(shop);
        for (int item : stock.equipment)
            add("items", item, QString("Shop %1 / equipment stock").arg(shop), {"shops", shop}, !original.equipment.contains(item));
        for (int item : stock.consumables)
            add("consumables", item, QString("Shop %1 / consumable stock").arg(shop), {"shops", shop}, !original.consumables.contains(item));
    }
    if (p.scenarios()) for (const auto &scenario : p.scenarios()->entries()) {
        const auto &original = p.scenarios()->original(scenario.key);
        for (int squad = 0; squad < scenario.squads.size(); ++squad) {
            const bool changed = squad >= original.squads.size() || scenario.squads[squad] != original.squads[squad];
            const auto members = squadMembers(scenario.squads[squad]);
            const auto location = EditLocation{"scenarios", scenario.key, squad};
            for (int i = 0; i < members.size(); ++i) {
                const auto &member = members[i];
                const auto label = QString("%1 / squad %2 / member %3").arg(scenario.name).arg(squad + 1).arg(i + 1);
                add("classes", member.classId, label, location, changed);
                for (int slot = 0; slot < 2; ++slot)
                    add("items", member.equipment[slot], label + QString(" / equipment %1").arg(slot + 1), location, changed);
            }
            const auto &deployment = scenario.layout.deployments[squad];
            const bool deploymentChanged = squad >= original.layout.deployments.size() || deployment != original.layout.deployments[squad];
            reward(u16(deployment, 11) | (u8(deployment, 10) ? 0x8000 : 0),
                   QString("%1 / squad %2 / dropped item").arg(scenario.name).arg(squad + 1), location, deploymentChanged);
        }
    }
    if(p.training()) for(int i=0;i<p.training()->entries().size();++i) {
        const auto &row=p.training()->entries()[i];
        const bool changed=row.squad!=p.training()->original(i).squad;
        const auto members=squadMembers(row.squad);
        for(int m=0;m<members.size();++m) {
            const auto label=QString("%1 / training opponent %2 / member %3").arg(row.name).arg(row.slot+1).arg(m+1);
            const EditLocation where{"training",row.node,row.slot};
            add("classes",members[m].classId,label,where,changed);
            for(int item:members[m].equipment) add("items",item,label,where,changed);
        }
    }
    if (p.world()) {
        const auto original = ScenarioWorld::load(p.rom());
        for (int town = 1; town <= ScenarioWorld::townCount; ++town) {
            const auto record = p.world()->town(town), before = original.town(town);
            if (u8(record, 25) & 1)
                add("shops", u8(record, 27), p.world()->townName(town) + " / shop", {"town", town},
                    u8(record, 27) != u8(before, 27) || !(u8(before, 25) & 1));
        }
        for (int key = 1; key < ScenarioResources::keyCount; ++key) {
            if(!ScenarioResources::hasScenario(p.rom(),key))continue;
            const auto &data = p.world()->scenario(key).treasures;
            const auto &before = p.world()->original(key).treasures;
            for (int row = 0; row < ScenarioWorld::treasureCount(data); ++row) {
                const auto item = ScenarioWorld::treasureRecord(data, row);
                bool changed = true;
                for (int old = 0; old < ScenarioWorld::treasureCount(before); ++old)
                    if (ScenarioWorld::treasureRecord(before, old) == item) changed = false;
                add(u8(item, 3) == 1 ? "items" : "consumables", u16(item, 4),
                    QString("Scenario %1 / treasure %2").arg(key).arg(row + 1), {"map", key, row, "treasure"}, changed);
            }
        }
    }
    if (p.tools()) {
        const auto &affinity = p.tools()->leaderAffinity();
        const auto rows = affinity.json()["rows"].toObject();
        for (auto it = rows.begin(); it != rows.end(); ++it)
            add("classes", it.key().toInt(), "Combat leader affinity", {"classes",it.key().toInt(),-1,"section:Combat"}, affinity.modified());
        for (const auto &group : affinity.groups())
            for (int member : group.members)
                add("classes", member, "Combat affinity / " + group.name,
                    {"classes",member,-1,"section:Combat"}, affinity.modified());
    }
    if (p.encounters()) {
        const auto original = Encounters::load(p.rom(), int(p.records(Table::Classes).size()));
        const auto &persuasion = p.encounters()->persuasion();
        for (int leader : persuasion.leaders())
            add("classes", leader, "Persuasion / leader row", {"encounters"}, persuasion.modified());
        for (const auto &group : persuasion.groups())
            for (int member : group.members)
                add("classes", member, "Persuasion / " + group.name, {"encounters"}, persuasion.modified());
        for (int pool = 1; pool <= Encounters::poolCount; ++pool)
            for (int slot = 0; slot < p.encounters()->slotsPerPool(); ++slot)
                for (int side = 0; side < 2; ++side) {
                    const int value = p.encounters()->classAt(pool, slot, side);
                    add("classes", value, p.encounters()->label(pool) + QString(" / encounter slot %1 / member %2").arg(slot + 1).arg(side + 1),
                        {"encounters", pool}, slot >= original.slotsPerPool() || value != original.classAt(pool, slot, side));
                }
        for (int cls = 0; cls < CreatureRewards::count; ++cls)
            for (int slot = 0; slot < 3; ++slot) {
                const auto &row = p.encounters()->rewards().row(cls);
                if (!row.weights[slot]) continue;
                reward(row.outcomes[slot], QString("Class %1 / encounter reward %2").arg(cls).arg(slot + 1),
                       {"encounterReward", cls}, row != original.rewards().row(cls));
            }
        for (const auto &squad : p.encounters()->customSquads().profiles()) {
            const auto label = QString("Scenario %1 / custom encounter %2").arg(squad.scenarioKey).arg(squad.terrainSlot + 1);
            const auto location = EditLocation{"customEncounter", squad.scenarioKey, squad.terrainSlot};
            for (int i = 0; i < squad.members.size(); ++i) {
                const auto &member = squad.members[i];
                add("classes", member.classId, label + QString(" / member %1").arg(i + 1), location, true);
                for (int item : member.equipment) add("items", item, label + QString(" / member %1 equipment").arg(i + 1), location, true);
            }
            for (int slot = 0; slot < 3; ++slot) if (squad.rewards.weights[slot])
                reward(squad.rewards.outcomes[slot], label + QString(" / reward %1").arg(slot + 1), location, true);
        }
    }
    if (p.animationRoutes()) for (const auto &cls : p.records(Table::Classes)) {
        const auto &routes = *p.animationRoutes();
        if (cls.id >= routes.rowCount() || p.contentDeleted("classes",cls.id)) continue;
        const int item = routes.entry(cls.id).equipmentArt;
        add("items", item, cls.name + " / fixed equipment artwork", {"animation", cls.id}, routes.edits().contains(cls.id));
    }
    if(p.sceneEvents()) {
        const auto settings=NewCampaign::settings(*p.sceneEvents());
        for(const auto &value:settings["armies"].toArray()) {
            const auto army=value.toObject();const int armyId=army["id"].toInt();
            const auto document=SaveDocument::open(p.runtimeRom(),NewCampaign::armyBytes(settings,armyId),p.records(Table::Classes).size());
            const auto &memory=document.memory();const auto label="Starting army · "+army["name"].toString();
            const EditLocation location{"story-event",1};
            for(int id=1;id<100;++id) {
                const int at=0x193bc0+id*56;if(!u8(memory,at+17))continue;
                add("classes",u8(memory,at+17),label+QString(" / character %1 identity").arg(id),location,true);
                add("classes",u8(memory,at+18),label+QString(" / character %1 class").arg(id),location,true);
                for(int slot=0;slot<4;++slot)add("items",u16(memory,at+42+slot*2),label+QString(" / character %1 equipment").arg(id),location,true);
            }
            for(int i=0;i<278;++i)if(u8(memory,0x196b03+i*4))add("items",u16(memory,0x196b00+i*4),label+" / inventory",location,true);
            for(int row:document.rows(SaveTable::Consumables)) {
                const int cid = document.value(SaveTable::Consumables, row, "id").toInt();
                const int cnt = document.value(SaveTable::Consumables, row, "count").toInt();
                if (cid > 0 && cnt > 0)
                    add("consumables", cid, label + " / consumable inventory", location, true);
            }
            for(const auto &unit:document.units())
                for(int sup:unit.supplies)
                    if(sup > 0)
                        add("consumables", sup, label + QString(" / squad %1 supplies").arg(unit.label), location, true);
        }
    }
    if (p.graduationOath() && p.graduationOath()->available()) {
        const auto &oath = *p.graduationOath();
        const EditLocation loc{"story-event", 1};
        const bool giftsChanged = oath.giftsModified();
        for (int a = 0; a < oath.archetypeCount(); ++a) {
            const QString archLabel = oath.archetypeDisplayName(a);
            for (int t = 0; t < GraduationOath::rankTierCount; ++t) {
                const auto &gifts = oath.rankGifts(a, t);
                for (int c = 0; c < gifts.size(); ++c) {
                    if (gifts[c] != GraduationOath::emptyGift)
                        add("items", gifts[c],
                            QString("Graduation oath / %1 %2 gift %3")
                                .arg(archLabel, GraduationOath::rankOrdinal(t))
                                .arg(c + 1),
                            loc, giftsChanged);
                }
            }
            const auto &bonuses = oath.bonusGifts(a);
            for (int c = 0; c < bonuses.size(); ++c) {
                if (bonuses[c] != GraduationOath::emptyGift)
                    add("items", bonuses[c],
                        QString("Graduation oath / %1 bonus gift %2")
                            .arg(archLabel)
                            .arg(c + 1),
                        loc, giftsChanged);
            }
        }
        auto addSquadRefs = [&](const QByteArray &rec, const QString &label, bool changed) {
            if (rec.isEmpty()) return;
            const auto members = squadMembers(rec);
            for (int i = 0; i < members.size(); ++i) {
                const auto &m = members[i];
                add("classes", m.classId, label + QString(" / member %1").arg(i + 1), loc, changed);
                for (int eq : m.equipment)
                    add("items", eq, label + QString(" / member %1 equipment").arg(i + 1), loc, changed);
            }
        };
        for (const auto &tpl : oath.customTemplates())
            addSquadRefs(tpl.record, "Recruitment template / " + tpl.name, true);
        if (!oath.magnusSlot().editedRecord.isEmpty())
            addSquadRefs(oath.magnusSlot().editedRecord, "Graduation oath / Magnus starting squad", true);
        for (int a = 0; a < oath.archetypeCount(); ++a)
            for (int s = 0; s < GraduationOath::oathSquadSlots; ++s)
                if (!oath.oathSlot(s, a).editedRecord.isEmpty())
                    addSquadRefs(oath.oathSlot(s, a).editedRecord,
                                 QString("Graduation oath / %1 (%2)")
                                     .arg(GraduationOath::oathSlotName(s), oath.archetypeDisplayName(a)),
                                 true);
        for (const auto &extra : oath.extraStartingSquads())
            if (!extra.slot.editedRecord.isEmpty())
                addSquadRefs(extra.slot.editedRecord,
                             QString("Graduation oath / Extra squad '%1'").arg(extra.name), true);
    }
    return uses;
}
QVector<AttackClassUse> attackClassUses(const Project &project, int attack) {
    QVector<AttackClassUse> rows;
    QSet<int> arrays;
    const auto &data = *project.attacks();
    for (int id = 1; id < data.entries().size(); ++id)
        if (!project.contentDeleted("attacks", id) && AttackData::isTemplate(data.entry(id).behavior) &&
            data.resolvedTargets(id).values().contains(attack))
            arrays.insert(id);
    for (const auto &record : project.records(Table::Classes)) {
        if (!record.id || project.contentDeleted("classes", record.id))
            continue;
        bool direct = false, via = false;
        for (int rank = 0; rank < 3; ++rank) {
            const int action = classAction(project, record.id, rank);
            direct |= action == attack;
            via |= arrays.contains(action);
        }
        if (direct || via)
            rows.append({record.id, via});
    }
    return rows;
}

QVector<ProjectChange> findProjectUses(Project p, const QString &kind, int id, const QString &key) {
    QVector<ProjectChange> result;
    if (kind == "attacks") {
        p.loadAttacks();
        for (const auto &use : attackClassUses(p, id))
            result.append({"Class attacks", p.record(Table::Classes, use.id).name.simplified(),
                           {use.indirect ? "Used via a spell array" : "Assigned to a rank"},
                           {"classes", use.id, -1, "section:Combat"}});
        return result;
    }
    if (kind == "story-event") {
        p.loadSceneEvents();
        p.loadCampaignMap();
        const EventContexts contexts(p.rom(), *p.sceneEvents());
        for (int location : contexts.locationsForProgram(id))
            result.append({"World entry", p.campaignMap()->name(location),
                           {QString("Can launch event row %1").arg(id)}, {"story-branch", location}});
        for (int scenario : contexts.scenarioKeys(id))
            result.append({"Mission", QString("Scenario %1").arg(scenario),
                           {QString("Used by event row %1").arg(id)}, {"map", scenario}});
        return result;
    }
    if (kind == "story-flag" || kind == "scene") {
        p.loadSceneEvents();
        p.loadScenePrograms();
        if (kind == "story-flag") {
            const auto references = EventFlagLinks::references(p.rom(), *p.sceneEvents(),
                                                                *p.scenePrograms(), -1, id);
            for (const auto &ref : references)
                result.append({ref.read ? "Flag check" : "Flag change", ref.title, {ref.detail}, ref.location});
        } else {
            const auto scene = key.isEmpty() ? SceneId(quint32(id)) : SceneId::authored(key);
            const auto selectors = p.scenePrograms()->resource(scene).selectors;
            for (const auto &ref : p.sceneEvents()->sceneReferences())
                if (selectors.contains(ref.selector))
                    result.append({"Scene launch", QString("Row %1 · %2").arg(ref.row).arg(ref.name),
                                   {QString("Selector %1").arg(ref.selector)},
                                   {"story-event", ref.row, ref.offset, ref.ruleId}});
        }
        return result;
    }
    if (kind == "town" || kind == "map" || kind == "routeStep") {
        p.loadScenarios();
        auto mission = [&](int key) { return p.scenarios()->entries().contains(key) ? p.scenarios()->scenario(key).name : QString("Scenario %1").arg(key); };
        if (kind == "town") {
            p.loadWorld();
            for (int scenario = 1; scenario < ScenarioResources::keyCount; ++scenario)
                if(ScenarioResources::hasScenario(p.rom(),scenario))
                for (int row = 0; row < p.world()->siteCount(scenario); ++row)
                    if (u16(p.world()->scenario(scenario).sites, 1 + row * 4) == id) {
                        result << ProjectChange{"Town details", QString("%1 · %2").arg(scenario).arg(mission(scenario)), {}, {"map", scenario, row, "site"}};
                        break;
                    }
        } else if (kind == "map") {
            p.loadMapEdits();
            for (int scenario : p.mapEdits()->sharedScenarios(id))
                result << ProjectChange{"Shared battlefield", QString("%1 · %2").arg(scenario).arg(mission(scenario)), {}, {"map", scenario}};
        } else {
            const auto &s = p.scenarios()->scenario(id);
            const int node = key.toInt();
            for (int squad = 0; squad < s.squads.size(); ++squad)
                if (SquadRoute::read(s, squad).rows.contains(node))
                    result << ProjectChange{"Route step", QString("Squad %1 · %2").arg(u8(s.layout.deployments[squad], 0) & 127)
                        .arg(p.record(Table::Classes, u8(s.squads[squad], 0)).name.simplified()), {}, {"scenarios", id, squad}};
        }
        return result;
    }
    if (kind == "encounterPool") {
        p.loadEncounters();
        for (int scenario : p.encounters()->scenarioKeys(id))
            result << ProjectChange{"Encounter creatures", QString("%1 · %2").arg(scenario).arg(p.encounters()->scenarioLabel(scenario)), {}, {"encounterMap", id, scenario}};
        return result;
    }
    if (kind == "sprites") {
        const auto &asset = p.sprites().asset(key);
        if (asset.provenance.contains("classId"))
            result << ProjectChange{"Original artwork source", asset.name,
                {"Imported from this class. Art Library assignments copy artwork; they are not live links."},
                {"combatAnimation", asset.provenance["classId"].toInt(), asset.provenance["bodyFlags"].toInt()}};
        return result;
    }
    if (kind == "armySprite") {
        p.loadArmyArtwork(); bool valid=false; const int model=key.toInt(&valid);
        if(!valid) throw Error("Choose an army sprite model.");
        for(int cls:p.armyArtwork()->consumers(p.classData(),id,model))
            result << ProjectChange{"Army artwork",p.record(Table::Classes,cls).name,
                {QString("Uses %1 / model %2. Shared pixel edits affect these classes until a class receives an independent copy.").arg(ArmyArtwork::specs()[id].label).arg(model)}, {"armyClass",cls}};
        return result;
    }
    if (kind == "combatSprite") {
        p.loadCombatArtwork();
        const auto &binding = p.combatArtwork()->binding(key);
        const auto body = p.bodyAnimationData();
        for (const auto &cls : p.records(Table::Classes)) {
            const int link = u8(cls.bytes, 69), owner = link ? link : cls.id;
            if (owner >= p.records(Table::Classes).size()) continue;
            for (int flags = 0; flags < 4; ++flags) {
                const int handle = body->handle(cls.id, owner, flags >> 1, flags & 1);
                if (!binding.handles.contains(handle)) continue;
                const bool independent = body->descriptor(cls.id, owner, flags >> 1, flags & 1) != nullptr;
                result << ProjectChange{"Combat artwork", cls.name,
                    {QString("%1 / %2 artwork%3").arg(flags & 1 ? "Enemy" : "Player", flags & 2 ? "Alternate" : "Base",
                        independent ? " (independent animation copy)" : "")}, {"combatAnimation", cls.id, flags}};
            }
        }
        return result;
    }
    for (const auto &use : projectReferences(std::move(p)))
        if (use.kind == kind && use.id == id)
            result << ProjectChange{"Used by", use.description, {QString("References %1 ID %2").arg(kind).arg(id)}, use.location};
    return result;
}
QVector<ExportIssue> exportIssues(Project p) {
    QVector<ExportIssue> issues;
    if (p.rom().revision() == 0) { p.loadScenarios(); p.loadEncounters(); }
    bool brokenItem = false;
    for (const auto &ref : projectReferences(p))
        if (!ref.valid)
        {
            brokenItem |= ref.changed && ref.kind == "items";
            const QMap<QString, QString> nouns{{"items", "item"}, {"classes", "class"},
                                               {"consumables", "consumable"}, {"shops", "shop"}};
            issues << ExportIssue{ref.description + QString(" points to missing %1 ID %2.").arg(nouns.value(ref.kind, ref.kind)).arg(ref.id), ref.location, ref.changed};
        }
    const auto check = [&](const EditLocation &location, const std::function<void()> &validate) {
        try { validate(); } catch (const std::exception &e) { issues << ExportIssue{QString::fromUtf8(e.what()), location, true}; }
    };
    if (!brokenItem) check({"items"}, [&] { p.validateItemReferences(); });
    check({"training"},[&] { if(p.training()) p.training()->validate(p.classData(),int(p.records(Table::Items).size())); });
    check({"scenarios"}, [&] { if (p.scenarios()) p.scenarios()->validateForExport(p.classData()); });
    if (p.rom().revision() == 0 && p.scenarios() && p.hasClassData()) {
        const auto classes = p.classData();
        const auto &entries = classes.entries();
        for (const auto &s : p.scenarios()->entries()) {
            const auto &base = p.scenarios()->original(s.key);
            if (s.squads == base.squads)
                continue;
            for (int row = 0; row < s.squads.size(); ++row) {
                if (row < base.squads.size() && s.squads[row] == base.squads[row])
                    continue;
                const auto members = squadMembers(s.squads[row]);
                if (members.isEmpty())
                    continue;
                const int leader = members.first().classId;
                if (leader > 0 && leader < entries.size() && entries[leader].fieldSpriteSlot == 0) {
                    const QString clsName = p.record(Table::Classes, leader).name;
                    issues << ExportIssue{
                        QString("Scenario %1 (%2), squad %3: leader class \"%4\" has no stage-map "
                                "field sprite. On the stage map, the game will display a squadmate's "
                                "sprite or a Knight marker unless you assign a field sprite or choose "
                                "a leader-capable class.")
                            .arg(s.key)
                            .arg(s.name)
                            .arg(row + 1)
                            .arg(clsName),
                        {"scenarios", s.key, row},
                        false};
                }
            }
        }
    }
    check({"Neutral encounters"}, [&] { if (p.encounters()) p.encounters()->customSquads().validateFormations(p.classData()); });
    check({"Animation assignments"}, [&] { p.validateAnimationAssignments(); });
    check({"Cutscenes"}, [&] {
        if (p.scenePrograms() || (p.dialogues() && p.dialogues()->modified())) {
            const auto progs =
                p.scenePrograms() ? *p.scenePrograms() : ScenePrograms::load(p.rom());
            QVector<SceneValidationWarning> warnings;
            const auto classes =
                p.hasClassData() ? std::optional<ClassData>(p.classData()) : std::nullopt;
            progs.validateReferences(p.rom(), p.dialogues() ? &*p.dialogues() : nullptr,
                                     classes ? &*classes : nullptr,
                                     p.sceneEvents() ? &*p.sceneEvents() : nullptr, &warnings);
            for (const auto &w : warnings)
                issues << ExportIssue{QString("Scene %1 (word %2): %3")
                                          .arg(w.scene.label())
                                          .arg(w.word)
                                          .arg(w.message),
                                      {"scene", int(w.scene.nativeKey), -1, w.scene.authoredId},
                                      false};
        }
    });
    check({"Scenario events"}, [&] { if (p.sceneEvents() && p.scenePrograms()) p.sceneEvents()->validate(*p.scenePrograms()); });
    check({"Graduation oath"}, [&] {
        if (p.graduationOath() && p.graduationOath()->available() && p.hasClassData()) {
            QSet<int> delC, delI;
            for (const auto &v : p.deletedContent().value("classes").toArray()) delC.insert(v.toInt());
            for (const auto &v : p.deletedContent().value("items").toArray()) delI.insert(v.toInt());
            p.graduationOath()->validate(p.classData(), int(p.records(Table::Items).size()), delC, delI);
        }
    });
    if (p.rom().revision() == 0) {
        p.loadSceneEvents();
        p.loadConsumableEffects();
        p.loadPortalSpawner();
        p.loadGraduationOath();
        issues << reservedOathStoryFlagIssues(p);
    }
    if (p.rom().revision() == 0) {
        const auto tools = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
        if (tools.hardwareTarget() == HardwareTarget::Stock4MiB) {
            const auto reqs = p.expansionPakRequirements();
            if (!reqs.isEmpty()) {
                issues << ExportIssue{
                    QString("Target hardware is set to 4 MiB Stock N64, but these enabled features require an 8 MiB Expansion Pak: %1. "
                            "Disable them or switch Target N64 Hardware to 8 MiB Expansion Pak in Rules and Balance -> Display and options.")
                        .arg(reqs.join(", ")),
                    {"tools"},
                    true};
            } else {
                const auto budget = p.estimate4MiBBudget();
                if (budget.exceedsHardFloor) {
                    issues << ExportIssue{budget.summary, {"tools"}, true};
                } else if (budget.tightWarning) {
                    issues << ExportIssue{budget.summary, {"tools"}, false};
                }
            }
        }
    }
    for (const auto &bank : p.textBanks()) {
        if (!bank.modified())
            continue;
        const bool relocates =
            p.rom().revision() == 0 &&
            (bank.spec.id == "classes" || bank.spec.id == "items" ||
             bank.spec.id == "consumables" || bank.spec.id == "actions" ||
             bank.spec.id == "locations");
        check({"Text"}, [&] {
            const auto payload = bank.serialized();
            if (!relocates) {
                try {
                    (void)bank.resource.container(payload);
                } catch (const std::exception &e) {
                    throw Error(QString("Text bank \"%1\" (%2): %3")
                                    .arg(bank.spec.label, bank.spec.id,
                                         QString::fromUtf8(e.what())));
                }
            }
        });
    }
    return issues;
}

QVector<ExportIssue> reservedOathStoryFlagIssues(const Project &project) {
    QVector<ExportIssue> issues;
    if (project.rom().revision() != 0)
        return issues;
    const auto oath = project.graduationOath() ? *project.graduationOath()
                                               : GraduationOath::load(project.rom());
    if (!oath.available() || !oath.usesExpandedArchetypes())
        return issues;
    constexpr int firstReserved = GraduationOath::reservedArchetypeRankFlagStart;
    if (project.sceneEvents()) {
        for (const auto &v : project.sceneEvents()->customFlags()) {
            const auto f = v.toObject();
            const int id = f["id"].toInt(-1);
            if (!f["deleted"].toBool() && id >= firstReserved) {
                issues << ExportIssue{
                    QString("Custom story flag %1 is in the reserved range %2..767 used by Graduation Oath "
                            "extra archetype persistence. Move this custom flag to 256..%3.")
                        .arg(id)
                        .arg(firstReserved)
                        .arg(firstReserved - 1),
                    {"story-event", 1},
                    true};
            }
        }
    }
    if (project.consumableEffects()) {
        const auto &trees = project.consumableEffects()->trees();
        for (auto it = trees.cbegin(); it != trees.cend(); ++it) {
            const int itemId = it.key().toInt();
            QSet<int> seen;
            for (int flagId : ConsumableTree::referencedStoryFlags(it.value().toArray())) {
                if (flagId >= firstReserved && !seen.contains(flagId)) {
                    seen.insert(flagId);
                    const QString itemName =
                        (itemId > 0 && itemId < project.records(Table::Consumables).size())
                            ? project.record(Table::Consumables, itemId).name.simplified()
                            : QString("Consumable #%1").arg(itemId);
                    issues << ExportIssue{
                        QString("Consumable \"%1\" (ID %2) effect tree uses story flag %3, which is in the "
                                "reserved range %4..767 used by Graduation Oath extra archetype persistence. "
                                "Use a story flag below %4 instead.")
                            .arg(itemName)
                            .arg(itemId)
                            .arg(flagId)
                            .arg(firstReserved),
                        {"consumables", itemId},
                        true};
                }
            }
        }
    }
    if (project.portalSpawner()) {
        for (int i = 0; i < project.portalSpawner()->portals().size(); ++i) {
            const auto &portal = project.portalSpawner()->portals()[i];
            const QString pName =
                portal.name.isEmpty() ? QString("Portal #%1").arg(i + 1) : portal.name;
            if (portal.startCondition == PortalStartCondition::StoryFlagSet &&
                portal.startParam >= firstReserved) {
                issues << ExportIssue{
                    QString("Scenario %1 portal \"%2\" start condition uses story flag %3, which is in the "
                            "reserved range %4..767 used by Graduation Oath extra archetype persistence. "
                            "Use a story flag below %4 instead.")
                        .arg(portal.scenarioKey)
                        .arg(pName)
                        .arg(portal.startParam)
                        .arg(firstReserved),
                    {"map", portal.scenarioKey, i},
                    true};
            }
            if (portal.stopCondition == PortalStopCondition::StoryFlagSet &&
                portal.stopParam >= firstReserved) {
                issues << ExportIssue{
                    QString("Scenario %1 portal \"%2\" stop condition uses story flag %3, which is in the "
                            "reserved range %4..767 used by Graduation Oath extra archetype persistence. "
                            "Use a story flag below %4 instead.")
                        .arg(portal.scenarioKey)
                        .arg(pName)
                        .arg(portal.stopParam)
                        .arg(firstReserved),
                    {"map", portal.scenarioKey, i},
                    true};
            }
        }
    }
    return issues;
}
} // namespace lordly
