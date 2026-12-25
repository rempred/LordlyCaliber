#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include "engine/project_references.h"

namespace lordly {
namespace {
QJsonValue content(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "rename") {
        const QString kind = agentReqStr(o, "kind");
        const QString name = agentReqStr(o, "name");
        if (kind == "classes") {
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(Table::Classes).size() - 1);
            p.setClassNameBytes(id, encodeClassName(name));
            edited = true;
            return p.record(Table::Classes, id).name.simplified();
        }
        if (kind == "items") {
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(Table::Items).size() - 1);
            ItemNameFont font = itemNameFont(p.itemNameBytes(id));
            if (o.contains("smallFont"))
                font = o["smallFont"].toBool() ? ItemNameFont::Small : ItemNameFont::Normal;
            p.setItemNameBytes(id, encodeItemName(name, font));
            edited = true;
            return p.record(Table::Items, id).name.simplified();
        }
        if (kind == "consumables") {
            agentRequireRev0(p, op);
            const int id =
                agentBoundedInt(o["id"], "id", 1, p.records(Table::Consumables).size() - 1);
            if (id < 45 && !o.contains("smallFont") &&
                (!p.hasConsumableData() || !p.consumableNameModified(id))) {
                p.loadNameTables();
                auto nt = *p.nameTables();
                try {
                    QJsonArray shared;
                    for (int sid : nt.sharingConsumableName(id))
                        shared.append(sid);
                    nt.setConsumableName(id, name);
                    p.setNameTables(nt.json());
                    edited = true;
                    return QJsonObject{{"id", id}, {"name", name}, {"sharedConsumableIds", shared}};
                } catch (const Error &) {
                    if (!p.hasConsumableData())
                        throw;
                }
            }
            if (!p.hasConsumableData())
                throw Error("Consumable renaming beyond retail capacity requires US Rev 0");
            ItemNameFont font = itemNameFont(p.consumableNameBytes(id));
            if (o.contains("smallFont"))
                font = o["smallFont"].toBool() ? ItemNameFont::Small : ItemNameFont::Normal;
            p.setConsumableNameBytes(id, encodeItemName(name, font));
            edited = true;
            return QJsonObject{{"id", id},
                               {"name", p.record(Table::Consumables, id).name.simplified()},
                               {"sharedConsumableIds", QJsonArray{}}};
        }
        if (kind == "consumables") {
        agentRequireRev0(p, op);
        const auto name = agentReqStr(o, "name");
        int id;
        if (o.contains("template")) {
            const int from = agentBoundedInt(o["template"], "template", 1,
                                             int(p.records(Table::Consumables).size()) - 1);
            id = p.appendConsumable(from, name);
        } else {
            id = p.createConsumable(name);
        }
        edited = true;
        return id;
    }
    if (kind == "attacks") {
            agentRequireRev0(p, op);
            p.loadAttacks();
            auto attacks = *p.attacks();
            const int id = agentBoundedInt(o["id"], "id", 1, attacks.entries().size() - 1);
            attacks.rename(id, name, o["sharedName"].toBool(false));
            p.setAttacks(attacks.json());
            edited = true;
            return AttackData::displayName(p.attacks()->entry(id));
        }
        if (kind == "movementTypes") {
            agentRequireRev0(p, op);
            auto mv = p.movementTypes();
            const int id = agentBoundedInt(o["id"], "id", 0, MovementTypes::maximumId);
            if (!mv.entries().contains(id))
                throw Error("Unknown movement type ID");
            auto row = mv.entries().value(id);
            row.name = name;
            mv.set(id, row);
            p.setMovementTypes(mv.json());
            edited = true;
            return name;
        }
        if (kind == "weaponTypes") {
            const int id = agentBoundedInt(o["id"], "id", 1, 254);
            auto names = p.weaponTypes().names();
            names[QString::number(id)] = name;
            p.setWeaponTypes(names);
            edited = true;
            return name;
        }
        if (kind == "personalNames") {
            auto pn = p.personalNames();
            const int id = agentBoundedInt(o["id"], "id", 0, pn.names().size() - 1);
            pn.rename(id, name);
            p.setPersonalNames(pn.json());
            edited = true;
            return name;
        }
        if (kind == "categoryIcons") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            const int id = agentBoundedInt(o["id"], "id", 9, 255);
            auto json = p.categoryIcons()->json();
            auto custom = json["custom"].toObject();
            const QString key = QString::number(id);
            if (!custom.contains(key))
                throw Error("Unknown custom category icon ID: " + key +
                            " (retail icons 1..8 have fixed names)");
            auto entry = custom[key].toObject();
            entry["name"] = name;
            custom[key] = entry;
            json["custom"] = custom;
            p.setCategoryIcons(json);
            edited = true;
            return name;
        }
        if (kind == "campaignIcons") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            cm.renameIcon(agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1), name);
            p.setCampaignMap(cm.json());
            edited = true;
            return name;
        }
        if (kind == "campaignNodes") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            const int id = agentBoundedInt(o["id"], "id", 1, CampaignMap::nodeCount);
            cm.setName(id, name);
            p.setCampaignMap(cm.json());
            edited = true;
            return cm.name(id);
        }
        if (kind == "towns") {
            agentRequireRev0(p, op);
            p.loadWorld();
            auto world = *p.world();
            const int id = agentBoundedInt(o["id"], "id", 1, ScenarioWorld::townCount);
            auto rec = world.town(id);
            auto bytes = name.toLatin1();
            if (QString::fromLatin1(bytes) != name || bytes.size() > 20)
                throw Error("Town name must be at most 20 printable ASCII characters");
            bytes.resize(20, char(0));
            rec.replace(1, 20, bytes);
            world.setTown(id, rec);
            p.setWorld(world.json());
            edited = true;
            return world.townName(id);
        }
        if (kind == "families") {
            agentRequireRev0(p, op);
            p.loadPromotion();
            auto promo = *p.promotion();
            const int id = agentBoundedInt(o["id"], "id", 1, 65534);
            auto rows = promo.families["families"].toArray();
            bool found = false;
            for (int i = 0; i < rows.size(); ++i) {
                auto f = rows[i].toObject();
                if (f["id"].toInt() == id) {
                    f["name"] = name;
                    rows[i] = f;
                    found = true;
                }
            }
            if (!found)
                throw Error("Unknown promotion family ID");
            promo.families["families"] = rows;
            p.setPromotion(promo.json());
            edited = true;
            return name;
        }
        if (kind == "scenes") {
            agentRequireRev0(p, op);
            p.loadScenePrograms();
            auto sp = *p.scenePrograms();
            SceneId sid;
            if (o["id"].isString())
                sid = SceneId::authored(o["id"].toString());
            else {
                const int sel =
                    agentBoundedInt(o["id"], "id", 0, int(sp.original().selectors().size()) - 1);
                sid = SceneId(sp.original().selectors()[sel]);
            }
            sp.renameScene(sid, name);
            p.setScenePrograms(sp.json());
            edited = true;
            return name;
        }
        if (kind == "storyFlags") {
            agentRequireRev0(p, op);
            p.loadSceneEvents();
            auto ev = *p.sceneEvents();
            ev.renameFlag(agentBoundedInt(o["id"], "id", SceneEvents::firstCustomFlag, 2048), name);
            p.setSceneEvents(ev.json());
            edited = true;
            return name;
        }
        if (kind == "randomNames") {
            agentRequireRev0(p, op);
            p.loadNameTables();
            auto nt = *p.nameTables();
            const int pool = agentBoundedInt(o["pool"], "pool", 0, 2);
            const int id = agentBoundedInt(o["id"], "id", 0, nt.randomCount(pool) - 1);
            nt.setRandomName(pool, id, name);
            p.setNameTables(nt.json());
            edited = true;
            return name;
        }
        throw Error("Unsupported rename kind: " + kind);
    }

    if (op == "delete") {
        const QString kind = agentReqStr(o, "kind");
        if (kind == "sprites") {
            auto lib = p.sprites();
            lib.remove(agentReqStr(o, "id"));
            p.setSprites(lib);
            edited = true;
            return true;
        }
        if (kind == "scenes") {
            agentRequireRev0(p, op);
            p.loadScenePrograms();
            auto sp = *p.scenePrograms();
            sp.removeScene(SceneId::authored(agentReqStr(o, "id")));
            p.setScenePrograms(sp.json());
            edited = true;
            return true;
        }
        if (kind == "storyFlags") {
            agentRequireRev0(p, op);
            p.loadSceneEvents();
            auto ev = *p.sceneEvents();
            ev.removeFlag(agentBoundedInt(o["id"], "id", SceneEvents::firstCustomFlag, 2048));
            p.setSceneEvents(ev.json());
            edited = true;
            return true;
        }
        if (kind == "movementTypes") {
            agentRequireRev0(p, op);
            p.deleteMovementType(agentBoundedInt(o["id"], "id", 0, MovementTypes::maximumId));
            edited = true;
            return true;
        }
        if (kind == "campaignIcons") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            cm.removeIcon(agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1));
            p.setCampaignMap(cm.json());
            edited = true;
            return true;
        }
        const int id = agentBoundedInt(o["id"], "id", 0, 65535);
        if (kind == "categoryIcons") {
            p.loadCategoryIcons();
            auto icons = p.categoryIcons()->json();
            auto custom = icons["custom"].toObject();
            if (!custom.contains(QString::number(id)))
                throw Error("Only custom category icons can be deleted");
            const auto families = icons["families"].toObject();
            for (const auto &assigned : families)
                if (assigned.toInt() == id)
                    throw Error("Unassign the category icon from its promotion families first");
            custom.remove(QString::number(id));
            icons["custom"] = custom;
            p.setCategoryIcons(icons);
            edited = true;
            return true;
        }
        const auto engineKind = kind == "encounterPools" ? QString("pools") : kind;
        const auto uses = p.deletionUses(engineKind, id);
        if (!uses.isEmpty())
            throw Error("Cannot delete " + kind + " " + QString::number(id) +
                        " while referenced by: " + uses.mid(0, 6).join("; "));
        p.deleteCustomContent(engineKind, id);
        edited = true;
        return true;
    }

    if (op == "restore") {
        const QString kind = agentReqStr(o, "kind");
        const int id = agentBoundedInt(o["id"], "id", 0, 65535);
        const auto engineKind = kind == "encounterPools" ? QString("pools") : kind;
        if (kind == "categoryIcons" ||
            (p.contentDeleted(engineKind, id) &&
             (engineKind == "pools" || kind == "shops" || kind == "attacks")))
            throw Error("Deleted " + kind +
                        " content cannot be recovered. Recreate the entry instead.");
        if (p.contentDeleted(engineKind, id)) {
            p.markContentDeleted(engineKind, id, false);
            edited = true;
            return QJsonObject{{"kind", kind}, {"id", id}, {"restoredDeleted", true}};
        }
        if (kind == "classes" || kind == "items" || kind == "consumables") {
            const Table t = kind == "classes" ? Table::Classes
                            : kind == "items" ? Table::Items
                                              : Table::Consumables;
            if (id < 0 || id >= p.records(t).size())
                throw Error("Unknown record ID");
            const auto &rec = p.record(t, id);
            if (rec.original.isEmpty())
                throw Error("This record has no baseline to restore");
            p.replaceBytes(t, id, rec.original);
            edited = true;
            return QJsonObject{{"kind", kind}, {"id", id}, {"restoredBaseline", true}};
        }
        throw Error("Nothing to restore for " + kind + " " + QString::number(id));
    }
    throw Error("No domain handler for " + op);
}

QJsonValue create(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const QString kind = o.contains("kind") ? agentReqStr(o, "kind") : agentReqStr(o, "table");
    if (kind == "classes" || kind == "items") {
        const Table t = kind == "classes" ? Table::Classes : Table::Items;
        const auto name = agentReqStr(o, "name");
        int id;
        if (o.contains("template")) {
            const int from = agentBoundedInt(o["template"], "template", t == Table::Classes ? 1 : 0,
                                             int(p.records(t).size()) - 1);
            // Default promotable=false when copying a class to match GUI Copy Class.
            const bool promotable = o["promotable"].toBool(false);
            const std::optional<bool> equipSetListed =
                o.contains("equipmentSetListed") ? std::optional<bool>(o["equipmentSetListed"].toBool())
                                                 : std::nullopt;
            id = t == Table::Classes ? p.appendClass(from, name, promotable, equipSetListed)
                                     : p.appendItem(from, name);
        } else {
            id = t == Table::Classes ? p.createClass(name) : p.createItem(name);
            if (t == Table::Classes && o["promotable"].toBool(false) &&
                p.runtimeRom().revision() == 0) {
                p.loadPromotion();
                auto promo = *p.promotion();
                promo.assign(id, 1);
                promo.setMask(id, 1);
                promo.setEquipmentSetListed(id, true);
                p.setPromotion(promo.json());
            }
        }
        edited = true;
        return id;
    }
    if (kind == "consumables") {
        agentRequireRev0(p, op);
        const auto name = agentReqStr(o, "name");
        int id;
        if (o.contains("template")) {
            const int from = agentBoundedInt(o["template"], "template", 1,
                                             int(p.records(Table::Consumables).size()) - 1);
            id = p.appendConsumable(from, name);
        } else {
            id = p.createConsumable(name);
        }
        edited = true;
        return id;
    }
    if (kind == "attacks") {
        agentRequireRev0(p, op);
        const int tpl =
            o.contains("template") ? agentBoundedInt(o["template"], "template", 1, 254) : 5;
        const int id = p.createAttack(agentReqStr(o, "name"), tpl);
        edited = true;
        return id;
    }
    if (kind == "shops") {
        agentRequireRev0(p, op);
        const int id = p.createShop();
        edited = true;
        return id;
    }
    if (kind == "encounterPools") {
        agentRequireRev0(p, op);
        const int id = p.createEncounterPool();
        edited = true;
        return id;
    }
    if (kind == "movementTypes") {
        agentRequireRev0(p, op);
        const int tpl =
            o.contains("template") ? agentBoundedInt(o["template"], "template", 0, 254) : 2;
        const int id = p.createMovementType(agentReqStr(o, "name"), tpl);
        edited = true;
        return id;
    }
    if (kind == "weaponTypes") {
        const int id = p.createWeaponType(agentReqStr(o, "name"));
        edited = true;
        return id;
    }
    if (kind == "personalNames") {
        auto pn = p.personalNames();
        const int id = pn.create(agentReqStr(o, "name"));
        p.setPersonalNames(pn.json());
        edited = true;
        return id;
    }
    if (kind == "categoryIcons") {
        agentRequireRev0(p, op);
        p.loadCategoryIcons();
        auto cats = *p.categoryIcons();
        const int tpl =
            o.contains("template") ? agentBoundedInt(o["template"], "template", 0, 255) : 0;
        const int id = cats.create(agentReqStr(o, "name"), tpl);
        p.setCategoryIcons(cats.json());
        edited = true;
        return id;
    }
    if (kind == "campaignIcons") {
        agentRequireRev0(p, op);
        p.loadCampaignMap();
        auto cm = *p.campaignMap();
        const int tpl =
            o.contains("template") ? agentBoundedInt(o["template"], "template", 0, 63) : 0;
        const int id = cm.createIcon(agentReqStr(o, "name"), tpl);
        p.setCampaignMap(cm.json());
        edited = true;
        return id;
    }
    if (kind == "storyFlags") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        auto ev = *p.sceneEvents();
        const int id = ev.createFlag(agentReqStr(o, "name"));
        p.setSceneEvents(ev.json());
        edited = true;
        return id;
    }
    if (kind == "scenes") {
        agentRequireRev0(p, op);
        p.loadScenePrograms();
        auto sp = *p.scenePrograms();
        const int srcSel = o.contains("template")
                               ? agentBoundedInt(o["template"], "template", 0,
                                                 int(sp.original().selectors().size()) - 1)
                               : 22;
        const bool blank = o.contains("blank") ? o["blank"].toBool() : !o.contains("template");
        const SceneId created = sp.createScene(agentReqStr(o, "name"),
                                               SceneId(sp.original().selectors()[srcSel]), blank);
        p.setScenePrograms(sp.json());
        edited = true;
        return created.authoredId;
    }
    if (kind == "scenarios") {
        agentRequireRev0(p, op);
        const auto avail = p.availableScenarioBattlefields();
        const int targetKey = o.contains("targetKey")
                                  ? agentBoundedInt(o["targetKey"], "targetKey", 1, 255)
                                  : (avail.isEmpty() ? -1 : avail.first());
        if (targetKey < 0)
            throw Error("No free scenario battlefield slots remain");
        const int sourceKey =
            o.contains("template") ? agentBoundedInt(o["template"], "template", 1, 255) : 1;
        QString mode = o.contains("mode") ? o["mode"].toString() : "exact";
        if (mode == "clone")
            mode = "exact";
        p.createScenarioBattlefield(targetKey, sourceKey, mode, agentReqStr(o, "name"));
        edited = true;
        return targetKey;
    }
    throw Error("Unsupported create kind/table: " + kind);
}
} // namespace

void registerContentOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const QStringList createKinds{"classes",        "items",         "consumables", "attacks",
                                  "shops",          "encounterPools", "movementTypes", "weaponTypes",
                                  "personalNames",  "categoryIcons", "campaignIcons", "storyFlags",
                                  "scenes",         "scenarios"};
    const QJsonObject classes{{"const", "classes"}};
    const auto createsClass =
        either({shape({{"kind", classes}}, {"kind"}), shape({{"table", classes}}, {"table"})});
    const auto classTemplate =
        shape({{"template", QJsonObject{{"format", "intOrHex"}, {"minimum", 1}}}});
    registry.add(
        "create", create, writesProject, noPage,
        "create custom classes, items, consumables, attacks, shops, encounterPools, movementTypes, "
        "weaponTypes, personalNames, categoryIcons, campaignIcons, storyFlags, scenes or "
        "scenarios",
        {{"table", options(createKinds)},
         {"kind", options(createKinds)},
         {"name", text()},
         {"template", intOrHex()},
         {"promotable", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"equipmentSetListed", type("boolean")},
         {"blank", type("boolean")},
         {"targetKey", intOrHex()},
         {"mode", options({"exact", "mapOnly", "blank", "clone"})}},
        {}, either({number(), text()}),
        {{"table", "classes"}, {"name", "Custom Paladin"}, {"template", 1}},
        "Create custom content. Copying a class defaults promotable:false (clearing family, "
        "compatibility mask, and Buy Equipment Set listing unless overridden with promotable:true "
        "or equipmentSetListed:true).",
        {{"if", createsClass}, {"then", classTemplate}});
    registry.add(
        "rename", content, writesProject, noPage,
        "rename classes, items, consumables, attacks, movementTypes, weaponTypes, "
        "personalNames, categoryIcons, campaignIcons, campaignNodes, towns, families, scenes, "
        "storyFlags or randomNames",
        {{"kind",
          options({"classes", "items", "consumables", "attacks", "movementTypes", "weaponTypes",
                   "personalNames", "categoryIcons", "campaignIcons", "campaignNodes", "towns",
                   "families", "scenes", "storyFlags", "randomNames"})},
         {"id", either({intOrHex(), text()})},
         {"pool", intOrHex()},
         {"name", text()},
         {"smallFont", type("boolean")},
         {"sharedName", type("boolean")}},
        {"kind", "id", "name"}, either({text(), object()}),
        {{"kind", "classes"}, {"id", 6}, {"name", "Vanguard"}});
    registry.add(
        "delete", content, writesProject, noPage,
        "delete or soft-delete unreferenced custom content",
        {{"kind",
          options({"classes", "items", "consumables", "attacks", "shops", "encounterPools",
                   "movementTypes", "categoryIcons", "campaignIcons", "scenes", "storyFlags",
                   "sprites"})},
         {"id", either({intOrHex(), text()})}},
        {"kind", "id"}, type("boolean"), {{"kind", "classes"}, {"id", 165}},
        "Deletes or soft-deletes unreferenced custom content; fails with reference list if in use.");
    registry.add(
        "restore", content, writesProject, noPage,
        "restore soft-deleted custom content or reset a record to its retail baseline",
        {{"kind", options({"classes", "items", "consumables", "attacks", "shops", "encounterPools",
                           "categoryIcons"})},
         {"id", intOrHex()}},
        {"kind", "id"}, object(), {{"kind", "classes"}, {"id", 6}},
        "Restores class and item records or retail baseline bytes. Cleared attacks, shops, pools and custom icons cannot be recovered.");
}
} // namespace lordly
