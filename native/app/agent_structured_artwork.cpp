#include "app/agent_commands.h"
#include "app/agent_structured.h"
#include "engine/battlefield.h"
#include "engine/scenario_map.h"
#include <QColor>

namespace lordly {

bool tryStructuredArtworkOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited,
                         AgentCommandFiles &files) {
    const QString op = o["op"].toString();

    if (op == "rename") {
        const QString kind = agentReqStr(o, "kind");
        const QString name = agentReqStr(o, "name");
        if (kind == "classes") {
            const int id =
                agentBoundedInt(o["id"], "id", 1, p.records(Table::Classes).size() - 1);
            p.setClassNameBytes(id, encodeClassName(name));
            edited = true;
            out = p.record(Table::Classes, id).name.simplified();
            return true;
        }
        if (kind == "items") {
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(Table::Items).size() - 1);
            ItemNameFont font = itemNameFont(p.itemNameBytes(id));
            if (o.contains("smallFont"))
                font = o["smallFont"].toBool() ? ItemNameFont::Small : ItemNameFont::Normal;
            p.setItemNameBytes(id, encodeItemName(name, font));
            edited = true;
            out = p.record(Table::Items, id).name.simplified();
            return true;
        }
        if (kind == "consumables") {
            agentRequireRev0(p, op);
            p.loadNameTables();
            const int id =
                agentBoundedInt(o["id"], "id", 1, p.records(Table::Consumables).size() - 1);
            auto nt = *p.nameTables();
            QJsonArray shared;
            for (int sid : nt.sharingConsumableName(id))
                shared.append(sid);
            nt.setConsumableName(id, name);
            p.setNameTables(nt.json());
            edited = true;
            out = QJsonObject{{"id", id}, {"name", name}, {"sharedConsumableIds", shared}};
            return true;
        }
        if (kind == "attacks") {
            agentRequireRev0(p, op);
            p.loadAttacks();
            auto attacks = *p.attacks();
            const int id = agentBoundedInt(o["id"], "id", 1, attacks.entries().size() - 1);
            attacks.rename(id, name, o["sharedName"].toBool(false));
            p.setAttacks(attacks.json());
            edited = true;
            out = AttackData::displayName(p.attacks()->entry(id));
            return true;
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
            out = name;
            return true;
        }
        if (kind == "weaponTypes") {
            const int id = agentBoundedInt(o["id"], "id", 1, 254);
            auto names = p.weaponTypes().names();
            names[QString::number(id)] = name;
            p.setWeaponTypes(names);
            edited = true;
            out = name;
            return true;
        }
        if (kind == "personalNames") {
            auto pn = p.personalNames();
            const int id = agentBoundedInt(o["id"], "id", 0, pn.names().size() - 1);
            pn.rename(id, name);
            p.setPersonalNames(pn.json());
            edited = true;
            out = name;
            return true;
        }
        if (kind == "categoryIcons") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            const int id = agentBoundedInt(o["id"], "id", 9, 255);
            auto json = p.categoryIcons()->json();
            auto custom = json["custom"].toObject();
            const QString key = QString::number(id);
            if (!custom.contains(key))
                throw Error("Unknown custom category icon ID: " + key + " (retail icons 1..8 have fixed names)");
            auto entry = custom[key].toObject();
            entry["name"] = name;
            custom[key] = entry;
            json["custom"] = custom;
            p.setCategoryIcons(json);
            edited = true;
            out = name;
            return true;
        }
        if (kind == "campaignIcons") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            cm.renameIcon(agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1), name);
            p.setCampaignMap(cm.json());
            edited = true;
            out = name;
            return true;
        }
        if (kind == "campaignNodes") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            const int id = agentBoundedInt(o["id"], "id", 1, CampaignMap::nodeCount);
            cm.setName(id, name);
            p.setCampaignMap(cm.json());
            edited = true;
            out = cm.name(id);
            return true;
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
            out = world.townName(id);
            return true;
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
            out = name;
            return true;
        }
        if (kind == "scenes") {
            agentRequireRev0(p, op);
            p.loadScenePrograms();
            auto sp = *p.scenePrograms();
            SceneId sid;
            if (o["id"].isString())
                sid = SceneId::authored(o["id"].toString());
            else {
                const int sel = agentBoundedInt(o["id"], "id", 0,
                                                int(sp.original().selectors().size()) - 1);
                sid = SceneId(sp.original().selectors()[sel]);
            }
            sp.renameScene(sid, name);
            p.setScenePrograms(sp.json());
            edited = true;
            out = name;
            return true;
        }
        if (kind == "storyFlags") {
            agentRequireRev0(p, op);
            p.loadSceneEvents();
            auto ev = *p.sceneEvents();
            ev.renameFlag(agentBoundedInt(o["id"], "id", SceneEvents::firstCustomFlag, 2048), name);
            p.setSceneEvents(ev.json());
            edited = true;
            out = name;
            return true;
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
            out = name;
            return true;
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
            out = true;
            return true;
        }
        if (kind == "scenes") {
            agentRequireRev0(p, op);
            p.loadScenePrograms();
            auto sp = *p.scenePrograms();
            sp.removeScene(SceneId::authored(agentReqStr(o, "id")));
            p.setScenePrograms(sp.json());
            edited = true;
            out = true;
            return true;
        }
        if (kind == "storyFlags") {
            agentRequireRev0(p, op);
            p.loadSceneEvents();
            auto ev = *p.sceneEvents();
            ev.removeFlag(agentBoundedInt(o["id"], "id", SceneEvents::firstCustomFlag, 2048));
            p.setSceneEvents(ev.json());
            edited = true;
            out = true;
            return true;
        }
        if (kind == "movementTypes") {
            agentRequireRev0(p, op);
            p.deleteMovementType(agentBoundedInt(o["id"], "id", 0, MovementTypes::maximumId));
            edited = true;
            out = true;
            return true;
        }
        if (kind == "campaignIcons") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            cm.removeIcon(agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1));
            p.setCampaignMap(cm.json());
            edited = true;
            out = true;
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
            out = true;
            return true;
        }
        const auto engineKind = kind == "encounterPools" ? QString("pools") : kind;
        const auto uses = p.deletionUses(engineKind, id);
        if (!uses.isEmpty())
            throw Error("Cannot delete " + kind + " " + QString::number(id) +
                        " while referenced by: " + uses.mid(0, 6).join("; "));
        p.deleteCustomContent(engineKind, id);
        edited = true;
        out = true;
        return true;
    }

    if (op == "restore") {
        const QString kind = agentReqStr(o, "kind");
        const int id = agentBoundedInt(o["id"], "id", 0, 65535);
        const auto engineKind = kind == "encounterPools" ? QString("pools") : kind;
        if (kind == "categoryIcons" || (p.contentDeleted(engineKind, id) &&
            (engineKind == "pools" || kind == "shops" || kind == "attacks")))
            throw Error("Deleted " + kind + " content cannot be recovered. Recreate the entry instead.");
        if (p.contentDeleted(engineKind, id)) {
            p.markContentDeleted(engineKind, id, false);
            edited = true;
            out = QJsonObject{{"kind", kind}, {"id", id}, {"restoredDeleted", true}};
            return true;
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
            out = QJsonObject{{"kind", kind}, {"id", id}, {"restoredBaseline", true}};
            return true;
        }
        throw Error("Nothing to restore for " + kind + " " + QString::number(id));
    }

    if (op == "artwork.export") {
        const QString kind = agentReqStr(o, "kind");
        const QString saveFile = o["file"].toString();
        if (kind == "portrait") {
            agentRequireRev0(p, op);
            p.loadAvatarArtwork();
            const int cls =
                agentBoundedInt(o["classId"], "classId", 0, p.records(Table::Classes).size() - 1);
            const int variant = o.contains("variant") ? agentBoundedInt(o["variant"], "variant", 0, 1) : 0;
            out = files.png(p.avatarArtwork()->image(p.classData(), cls, variant), saveFile);
            return true;
        }
        if (kind == "icon") {
            p.loadIconArtwork();
            const QString tbl = o.contains("table") ? o["table"].toString() : "items";
            if (tbl != "items" && tbl != "consumables")
                throw Error("icon table must be items or consumables");
            const Table t = tbl == "items" ? Table::Items : Table::Consumables;
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(t).size() - 1);
            const quint16 key = quint16(id) | (t == Table::Consumables ? 0x200 : 0);
            out = files.png(p.iconArtwork()->image(key), saveFile);
            return true;
        }
        if (kind == "army") {
            agentRequireRev0(p, op);
            p.loadArmyArtwork();
            const auto &army = *p.armyArtwork();
            int atlas = 0, model = 0;
            const int pal = o.contains("palette") ? agentBoundedInt(o["palette"], "palette", 0, 15) : 0;
            if (o.contains("classId")) {
                const int cls = agentBoundedInt(o["classId"], "classId", 1,
                                                p.records(Table::Classes).size() - 1);
                const int facing =
                    o.contains("facing") ? agentBoundedInt(o["facing"], "facing", 0, 2) : 0;
                const auto cd = p.classData();
                const auto route = ArmyArtwork::characterRoute(cd, cls, cls);
                atlas = route.lane * 3 + facing;
                model = route.model;
            } else {
                atlas = agentBoundedInt(o["atlas"], "atlas", 0, 5);
                model = agentBoundedInt(o["model"], "model", 0, army.sourceCount(atlas) - 1);
            }
            out = files.png(army.image(atlas, model, pal), saveFile);
            return true;
        }
        if (kind == "categoryIcon") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            const int id = agentBoundedInt(o["id"], "id", 0, 255);
            out = files.png(p.categoryIcons()->image(id), saveFile);
            return true;
        }
        if (kind == "campaignBackground") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            out = files.png(
                CampaignMap::artworkImage(p.campaignMap()->backgroundBytes(),
                                          {CampaignMap::mapWidth, CampaignMap::mapHeight}, 256),
                saveFile);
            return true;
        }
        if (kind == "campaignMapPreview") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            out = files.png(p.campaignMap()->renderPreview(), saveFile);
            return true;
        }
        if (kind == "battlefieldPreview") {
            agentRequireRev0(p, op);
            const QJsonValue keyVal = o.contains("key") ? o["key"] : o["id"];
            const int key = agentBoundedInt(keyVal, "key", 1, 255);
            const int pixels =
                o.contains("pixels") ? agentBoundedInt(o["pixels"], "pixels", 256, 2048) : 1024;
            p.loadWorld();
            QByteArray model;
            try {
                p.loadMapEdits();
                model = p.mapEdits()->model(key);
            } catch (const Error &) {
            }
            QVector<quint16> siteFlags;
            if (p.world()) {
                try {
                    const auto &world = *p.world();
                    const auto &scene = world.scenario(key);
                    for (int i = 0; i < world.siteCount(key); ++i) {
                        const int tid = u16(scene.sites, 1 + i * 4);
                        siteFlags << quint16(u16(world.town(tid), 25) + u16(scene.sites, 3 + i * 4));
                    }
                } catch (const Error &) {
                }
            }
            const auto map = ScenarioMap::load(p.rom(), key);
            const auto field = Battlefield::load(p.rom(), key, siteFlags, model);
            out = files.png(field.render(map.bounds, pixels), saveFile);
            return true;
        }
        if (kind == "campaignIcon") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            const int id = agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1);
            const int st = o.contains("state") ? agentBoundedInt(o["state"], "state", 1, 2) : 1;
            const int fr = o.contains("frame") ? agentBoundedInt(o["frame"], "frame", 0, 2) : 0;
            out = files.png(p.campaignMap()->iconFrame(id, st, fr), saveFile);
            return true;
        }
        throw Error("Unsupported artwork.export kind: " + kind);
    }

    if (op == "artwork.import") {
        const QString kind = agentReqStr(o, "kind");
        const bool restore = o["restore"].toBool(false);
        const bool dither = o["dither"].toBool(false);

        if (kind == "portrait") {
            agentRequireRev0(p, op);
            p.loadAvatarArtwork();
            auto avatars = *p.avatarArtwork();
            const int cls =
                agentBoundedInt(o["classId"], "classId", 0, p.records(Table::Classes).size() - 1);
            const int variant =
                o.contains("variant") ? agentBoundedInt(o["variant"], "variant", 0, 1) : 0;
            if (restore) {
                avatars.restore(cls, variant);
            } else {
                const QImage img = files.loadPng(o);
                const auto words = AvatarArtwork::mapImage(
                    img, o["reduceColors"].toBool(true), Qt::black, dither);
                avatars.setWords(p.classData(), cls, variant, words);
            }
            p.setAvatarArtwork(avatars.json());
            edited = true;
            out = QJsonObject{{"kind", kind}, {"classId", cls}, {"variant", variant}};
            return true;
        }
        if (kind == "icon") {
            p.loadIconArtwork();
            auto icons = *p.iconArtwork();
            const QString tbl = o.contains("table") ? o["table"].toString() : "items";
            if (tbl != "items" && tbl != "consumables")
                throw Error("icon table must be items or consumables");
            const Table t = tbl == "items" ? Table::Items : Table::Consumables;
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(t).size() - 1);
            const quint16 key = quint16(id) | (t == Table::Consumables ? 0x200 : 0);
            if (restore) {
                icons.restore(key);
            } else {
                const QImage img = files.loadPng(o);
                const int alpha =
                    o.contains("alphaThreshold")
                        ? agentBoundedInt(o["alphaThreshold"], "alphaThreshold", 0, 255)
                        : 128;
                const auto words =
                    icons.mapImage(key, img, o["existingPalette"].toBool(true), alpha, dither);
                icons.setWords(key, words);
            }
            p.setIconArtwork(icons.json());
            edited = true;
            out = QJsonObject{{"kind", kind}, {"table", tbl}, {"id", id}};
            return true;
        }
        if (kind == "army") {
            agentRequireRev0(p, op);
            p.loadArmyArtwork();
            auto army = *p.armyArtwork();
            const auto cd = p.classData();
            int atlas = 0, model = 0;
            if (o.contains("classId")) {
                const int cls = agentBoundedInt(o["classId"], "classId", 1,
                                                p.records(Table::Classes).size() - 1);
                const int facing =
                    o.contains("facing") ? agentBoundedInt(o["facing"], "facing", 0, 2) : 0;
                if (restore) {
                    army.restoreClass(cd, cls, facing);
                    p.setArmyArtwork(army.json());
                    edited = true;
                    out = QJsonObject{{"kind", kind}, {"classId", cls}, {"restored", true}};
                    return true;
                }
                if (o["isolateClass"].toBool(true))
                    army.isolateClass(cd, cls);
                auto updatedCd = cd;
                army.applyRoutes(updatedCd);
                const auto route = ArmyArtwork::characterRoute(updatedCd, cls, cls);
                atlas = route.lane * 3 + facing;
                model = route.model;
            } else {
                atlas = agentBoundedInt(o["atlas"], "atlas", 0, 5);
                model = agentBoundedInt(o["model"], "model", 0, 63);
                if (restore) {
                    army.restore(atlas, model);
                    p.setArmyArtwork(army.json());
                    edited = true;
                    out = QJsonObject{
                        {"kind", kind}, {"atlas", atlas}, {"model", model}, {"restored", true}};
                    return true;
                }
            }
            const QImage img = files.loadPng(o);
            const int pal = o.contains("palette") ? agentBoundedInt(o["palette"], "palette", 0, 15) : 0;
            const int alpha =
                o.contains("alphaThreshold")
                    ? agentBoundedInt(o["alphaThreshold"], "alphaThreshold", 0, 255)
                    : 128;
            const auto mapped = army.mapImage(atlas, pal, img, alpha, army.indices(atlas, model), dither);
            army.setIndices(atlas, model, mapped);
            p.setArmyArtwork(army.json());
            edited = true;
            out = QJsonObject{{"kind", kind}, {"atlas", atlas}, {"model", model}};
            return true;
        }
        if (kind == "categoryIcon") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            auto cats = *p.categoryIcons();
            const int id = agentBoundedInt(o["id"], "id", 0, 255);
            if (restore)
                cats.restore(id);
            else
                cats.setIndices(id, cats.mapImage(files.loadPng(o)));
            if (o.contains("assignFamily"))
                cats.assignFamily(agentBoundedInt(o["assignFamily"], "assignFamily", 1, 65534), id);
            p.setCategoryIcons(cats.json());
            edited = true;
            out = QJsonObject{{"kind", kind}, {"id", id}};
            return true;
        }
        if (kind == "campaignBackground") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            if (restore)
                cm.restoreBackground();
            else
                cm.setBackground(CampaignMap::prepareArtwork(files.loadPng(o), 256, true, dither));
            p.setCampaignMap(cm.json());
            edited = true;
            out = QJsonObject{{"kind", kind}};
            return true;
        }
        if (kind == "campaignIcon") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            const int id = agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1);
            const int st = o.contains("state") ? agentBoundedInt(o["state"], "state", 1, 2) : 1;
            const int fr = o.contains("frame") ? agentBoundedInt(o["frame"], "frame", 0, 2) : 0;
            cm.setIconFrame(id, st, fr,
                            CampaignMap::prepareArtwork(files.loadPng(o), 16, false, dither));
            p.setCampaignMap(cm.json());
            edited = true;
            out = QJsonObject{{"kind", kind}, {"id", id}, {"state", st}, {"frame", fr}};
            return true;
        }
        throw Error("Unsupported artwork.import kind: " + kind);
    }

    if (op == "sprites") {
        const QString query = o["query"].toString().trimmed();
        QJsonArray rows;
        for (const auto &a : p.sprites().assets()) {
            if (!query.isEmpty() && !a.name.contains(query, Qt::CaseInsensitive) &&
                !a.id.contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(QJsonObject{{"id", a.id},
                                    {"name", a.name},
                                    {"kind", a.effectiveKind()},
                                    {"width", a.size.width()},
                                    {"height", a.size.height()},
                                    {"anchor", QJsonArray{a.anchor.x(), a.anchor.y()}},
                                    {"frameCount", a.frames.size()}});
        }
        out = rows;
        return true;
    }

    if (op == "sprite.import") {
        const QString name = agentReqStr(o, "name");
        auto asset = SpriteAsset::fromImage(name, files.loadPng(o));
        if (o.contains("id") && !o["id"].toString().isEmpty())
            asset.id = o["id"].toString();
        if (o.contains("anchor")) {
            const auto xy = o["anchor"].toArray();
            if (xy.size() != 2)
                throw Error("anchor must be [x, y]");
            asset.anchor = {agentBoundedInt(xy[0], "anchor x", -4096, 4096),
                            agentBoundedInt(xy[1], "anchor y", -4096, 4096)};
        }
        asset.validate();
        auto lib = p.sprites();
        lib.replace(asset);
        p.setSprites(lib);
        edited = true;
        out = QJsonObject{{"id", asset.id},
                          {"name", asset.name},
                          {"width", asset.size.width()},
                          {"height", asset.size.height()}};
        return true;
    }

    if (op == "sprite.export") {
        const auto &asset = p.sprites().asset(agentReqStr(o, "id"));
        const int frame =
            o.contains("frame") ? agentBoundedInt(o["frame"], "frame", 0, asset.frames.size() - 1) : 0;
        auto res = files.png(asset.composite(frame), o["file"].toString());
        res["id"] = asset.id;
        res["name"] = asset.name;
        res["frame"] = frame;
        out = res;
        return true;
    }

    return false;
}

} // namespace lordly
