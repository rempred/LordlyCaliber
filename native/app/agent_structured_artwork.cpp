#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/battlefield.h"
#include "engine/project.h"
#include "engine/scenario_map.h"
#include <QColor>
#include <QImage>

namespace lordly {
namespace {
QJsonValue artwork(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    auto &files = ctx.files;
    const QString op = o["op"].toString();
    if (op == "artwork.export") {
        const QString kind = agentReqStr(o, "kind");
        const QString saveFile = o["file"].toString();
        if (kind == "portrait") {
            agentRequireRev0(p, op);
            p.loadAvatarArtwork();
            const int cls =
                agentBoundedInt(o["classId"], "classId", 0, p.records(Table::Classes).size() - 1);
            const int variant =
                o.contains("variant") ? agentBoundedInt(o["variant"], "variant", 0, 1) : 0;
            return files.png(p.avatarArtwork()->image(p.classData(), cls, variant), saveFile);
        }
        if (kind == "icon") {
            p.loadIconArtwork();
            const QString tbl = o.contains("table") ? o["table"].toString() : "items";
            if (tbl != "items" && tbl != "consumables")
                throw Error("icon table must be items or consumables");
            const Table t = tbl == "items" ? Table::Items : Table::Consumables;
            const int id = agentBoundedInt(o["id"], "id", 1, p.records(t).size() - 1);
            const quint16 key = quint16(id) | (t == Table::Consumables ? 0x200 : 0);
            return files.png(p.iconArtwork()->image(key), saveFile);
        }
        if (kind == "army") {
            agentRequireRev0(p, op);
            p.loadArmyArtwork();
            const auto &army = *p.armyArtwork();
            int atlas = 0, model = 0;
            const int pal =
                o.contains("palette") ? agentBoundedInt(o["palette"], "palette", 0, 15) : 0;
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
            return files.png(army.image(atlas, model, pal), saveFile);
        }
        if (kind == "categoryIcon") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            const int id = agentBoundedInt(o["id"], "id", 0, 255);
            return files.png(p.categoryIcons()->image(id), saveFile);
        }
        if (kind == "campaignBackground") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            return files.png(
                CampaignMap::artworkImage(p.campaignMap()->backgroundBytes(),
                                          {CampaignMap::mapWidth, CampaignMap::mapHeight}, 256),
                saveFile);
        }
        if (kind == "campaignMapPreview") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            return files.png(p.campaignMap()->renderPreview(), saveFile);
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
                        siteFlags << quint16(u16(world.town(tid), 25) +
                                             u16(scene.sites, 3 + i * 4));
                    }
                } catch (const Error &) {
                }
            }
            const auto map = ScenarioMap::load(p.rom(), key);
            const auto field = Battlefield::load(p.rom(), key, siteFlags, model);
            return files.png(field.render(map.bounds, pixels), saveFile);
        }
        if (kind == "campaignIcon") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            const int id = agentBoundedInt(o["id"], "id", 0, CampaignMap::iconCapacity - 1);
            const int st = o.contains("state") ? agentBoundedInt(o["state"], "state", 1, 2) : 1;
            const int fr = o.contains("frame") ? agentBoundedInt(o["frame"], "frame", 0, 2) : 0;
            return files.png(p.campaignMap()->iconFrame(id, st, fr), saveFile);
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
                const auto words =
                    AvatarArtwork::mapImage(img, o["reduceColors"].toBool(true), Qt::black, dither);
                avatars.setWords(p.classData(), cls, variant, words);
            }
            p.setAvatarArtwork(avatars.json());
            edited = true;
            return QJsonObject{{"kind", kind}, {"classId", cls}, {"variant", variant}};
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
            return QJsonObject{{"kind", kind}, {"table", tbl}, {"id", id}};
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
                    return QJsonObject{{"kind", kind}, {"classId", cls}, {"restored", true}};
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
                    return QJsonObject{
                        {"kind", kind}, {"atlas", atlas}, {"model", model}, {"restored", true}};
                }
            }
            const QImage img = files.loadPng(o);
            const int pal =
                o.contains("palette") ? agentBoundedInt(o["palette"], "palette", 0, 15) : 0;
            const int alpha = o.contains("alphaThreshold")
                                  ? agentBoundedInt(o["alphaThreshold"], "alphaThreshold", 0, 255)
                                  : 128;
            const auto mapped =
                army.mapImage(atlas, pal, img, alpha, army.indices(atlas, model), dither);
            army.setIndices(atlas, model, mapped);
            p.setArmyArtwork(army.json());
            edited = true;
            return QJsonObject{{"kind", kind}, {"atlas", atlas}, {"model", model}};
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
            return QJsonObject{{"kind", kind}, {"id", id}};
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
            return QJsonObject{{"kind", kind}};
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
            return QJsonObject{{"kind", kind}, {"id", id}, {"state", st}, {"frame", fr}};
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
        return rows;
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
        return QJsonObject{{"id", asset.id},
                           {"name", asset.name},
                           {"width", asset.size.width()},
                           {"height", asset.size.height()}};
    }

    if (op == "sprite.export") {
        const auto &asset = p.sprites().asset(agentReqStr(o, "id"));
        const int frame = o.contains("frame")
                              ? agentBoundedInt(o["frame"], "frame", 0, asset.frames.size() - 1)
                              : 0;
        auto res = files.png(asset.composite(frame), o["file"].toString());
        res["id"] = asset.id;
        res["name"] = asset.name;
        res["frame"] = frame;
        return res;
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerArtworkOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentEffects exportFile{AgentEffects::ReadOnly, "file"};

    registry.add(
        "artwork.export", artwork, exportFile, noPage,
        "export PNG for portrait, icon, army, categoryIcon, campaignBackground, campaignIcon, "
        "campaignMapPreview or battlefieldPreview",
        {{"kind", options({"portrait", "icon", "army", "categoryIcon", "campaignBackground",
                           "campaignIcon", "campaignMapPreview", "battlefieldPreview"})},
         {"file", text()},
         {"classId", intOrHex()},
         {"variant", intOrHex()},
         {"table", options({"items", "consumables"})},
         {"id", intOrHex()},
         {"key", intOrHex()},
         {"pixels", intOrHex()},
         {"facing", intOrHex()},
         {"atlas", intOrHex()},
         {"model", intOrHex()},
         {"palette", intOrHex()},
         {"state", intOrHex()},
         {"frame", intOrHex()}},
        {"kind"}, pngBinary(), {{"kind", "portrait"}, {"classId", 1}, {"variant", 0}},
        "Omit file in a read batch to return the PNG as base64.");
    registry.add("artwork.import", artwork, writesProject, noPage,
                 "import/quantize PNG (or restore) for portrait, icon, army, categoryIcon, "
                 "campaignBackground or campaignIcon",
                 {{"kind", options({"portrait", "icon", "army", "categoryIcon",
                                    "campaignBackground", "campaignIcon"})},
                  {"file", text()},
                  {"base64", text()},
                  {"restore", type("boolean")},
                  {"dither", type("boolean")},
                  {"classId", intOrHex()},
                  {"variant", intOrHex()},
                  {"reduceColors", type("boolean")},
                  {"table", options({"items", "consumables"})},
                  {"id", intOrHex()},
                  {"existingPalette", type("boolean")},
                  {"alphaThreshold", intOrHex()},
                  {"facing", intOrHex()},
                  {"isolateClass", type("boolean")},
                  {"atlas", intOrHex()},
                  {"model", intOrHex()},
                  {"palette", intOrHex()},
                  {"assignFamily", intOrHex()},
                  {"state", intOrHex()},
                  {"frame", intOrHex()}},
                 {"kind"}, object(),
                 {{"kind", "portrait"}, {"classId", 1}, {"variant", 0}, {"file", "portrait.png"}});
    registry.add("sprites", artwork, readOnly, arrayPage, "list project SpriteLibrary assets",
                 {{"query", text()}}, {}, list(object()), {});
    registry.add(
        "sprite.import", artwork, writesProject, noPage,
        "import a PNG into the project SpriteLibrary",
        {{"name", text()},
         {"file", text()},
         {"base64", text()},
         {"id", text()},
         {"anchor", list(intOrHex())}},
        {"name"},
        shape({{"id", text()}, {"name", text()}, {"width", number()}, {"height", number()}},
              {"id", "name", "width", "height"}),
        {{"id", "hero"}, {"name", "Hero Sprite"}, {"file", "hero.png"}});
    auto spritePng = pngBinary();
    auto fields = spritePng["properties"].toObject();
    fields["id"] = text();
    fields["name"] = text();
    fields["frame"] = number();
    spritePng["properties"] = fields;
    auto required = spritePng["required"].toArray();
    required << "id" << "name" << "frame";
    spritePng["required"] = required;
    registry.add("sprite.export", artwork, exportFile, noPage,
                 "export a SpriteLibrary asset frame as PNG",
                 {{"id", text()}, {"frame", intOrHex()}, {"file", text()}}, {"id"}, spritePng,
                 {{"id", "hero"}},
                 "Run the sprite.import example first. The retail project has "
                 "an empty sprite library. Omit file for base64 in a read batch.");
}
} // namespace lordly
