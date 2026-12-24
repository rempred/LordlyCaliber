#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/agent_activity.h"
#include "engine/project.h"
#include "engine/project_references.h"
#include <functional>
#include <limits>
#include <optional>

namespace lordly {
namespace {
const QMap<QString, QString> &agentReferenceKinds() {
    static const QMap<QString, QString> kinds{{"class", "classes"},
                                              {"classes", "classes"},
                                              {"item", "items"},
                                              {"items", "items"},
                                              {"consumable", "consumables"},
                                              {"consumables", "consumables"},
                                              {"shop", "shops"},
                                              {"shops", "shops"},
                                              {"sprite", "sprites"},
                                              {"sprites", "sprites"},
                                              {"combatSprite", "combatSprite"},
                                              {"armySprite", "armySprite"},
                                              {"town", "town"},
                                              {"attack", "attacks"},
                                              {"attacks", "attacks"},
                                              {"story-event", "story-event"},
                                              {"story-flag", "story-flag"},
                                              {"scene", "scene"},
                                              {"map", "map"},
                                              {"routeStep", "routeStep"},
                                              {"encounterPool", "encounterPool"}};
    return kinds;
}

struct Domain {
    std::function<QJsonObject(Project &)> read;
    void (Project::*write)(const QJsonObject &);
};
template <class T>
Domain domain(void (Project::*load)(), const std::optional<T> &(Project::*get)() const,
              void (Project::*set)(const QJsonObject &)) {
    return {[=](Project &p) {
                (p.*load)();
                const auto &value = (p.*get)();
                if (!value)
                    throw Error("This domain is unavailable on this ROM");
                return value->json();
            },
            set};
}
const QMap<QString, Domain> domains = {
    {"attacks", domain(&Project::loadAttacks, &Project::attacks, &Project::setAttacks)},
    {"campaignMap",
     domain(&Project::loadCampaignMap, &Project::campaignMap, &Project::setCampaignMap)},
    {"animationSequences", domain(&Project::loadAnimationSequences, &Project::animationSequences,
                                  &Project::setAnimationSequences)},
    {"animationRoutes", domain(&Project::loadAnimationRoutes, &Project::animationRoutes,
                               &Project::setAnimationRoutes)},
    {"animationOverrides", domain(&Project::loadAnimationOverrides, &Project::animationOverrides,
                                  &Project::setAnimationOverrides)},
    {"combatArtwork",
     domain(&Project::loadCombatArtwork, &Project::combatArtwork, &Project::setCombatArtwork)},
    {"armyArtwork",
     domain(&Project::loadArmyArtwork, &Project::armyArtwork, &Project::setArmyArtwork)},
    {"avatarArtwork",
     domain(&Project::loadAvatarArtwork, &Project::avatarArtwork, &Project::setAvatarArtwork)},
    {"categoryIcons",
     domain(&Project::loadCategoryIcons, &Project::categoryIcons, &Project::setCategoryIcons)},
    {"iconArtwork",
     domain(&Project::loadIconArtwork, &Project::iconArtwork, &Project::setIconArtwork)},
    {"promotion", domain(&Project::loadPromotion, &Project::promotion, &Project::setPromotion)},
    {"shops", domain(&Project::loadShops, &Project::shops, &Project::setShops)},
    {"encounters", domain(&Project::loadEncounters, &Project::encounters, &Project::setEncounters)},
    {"training", domain(&Project::loadTraining, &Project::training, &Project::setTraining)},
    {"scenarios", domain(&Project::loadScenarios, &Project::scenarios, &Project::setScenarios)},
    {"portalSpawner",
     domain(&Project::loadPortalSpawner, &Project::portalSpawner, &Project::setPortalSpawner)},
    {"customMusic",
     domain(&Project::loadCustomMusic, &Project::customMusic, &Project::setCustomMusic)},
    {"world", domain(&Project::loadWorld, &Project::world, &Project::setWorld)},
    {"mapEdits", domain(&Project::loadMapEdits, &Project::mapEdits, &Project::setMapEdits)},
    {"scenePrograms",
     domain(&Project::loadScenePrograms, &Project::scenePrograms, &Project::setScenePrograms)},
    {"sceneEvents",
     domain(&Project::loadSceneEvents, &Project::sceneEvents, &Project::setSceneEvents)},
    {"dialogues", domain(&Project::loadDialogues, &Project::dialogues, &Project::setDialogues)},
    {"consumableEffects", domain(&Project::loadConsumableEffects, &Project::consumableEffects,
                                 &Project::setConsumableEffects)},
    {"tools", domain(&Project::loadTools, &Project::tools, &Project::setTools)},
    {"nameTables", domain(&Project::loadNameTables, &Project::nameTables, &Project::setNameTables)},
    {"movementTypes",
     {[](Project &p) { return p.movementTypes().json(); }, &Project::setMovementTypes}},
    {"weaponTypes", {[](Project &p) { return p.weaponTypes().names(); }, &Project::setWeaponTypes}},
    {"personalNames",
     {[](Project &p) { return p.personalNames().json(); }, &Project::setPersonalNames}},
    {"dayNightTransforms",
     {[](Project &p) { return p.dayNightTransforms().json(); },
      static_cast<void (Project::*)(const QJsonObject &)>(&Project::setDayNightTransforms)}}};

QJsonValue edits(AgentExecutionContext &ctx, const QJsonObject &) {
    return agentEditRows(ctx.project);
}

QJsonValue domainsList(AgentExecutionContext &, const QJsonObject &) {
    return QJsonArray::fromStringList(domains.keys());
}

QJsonValue references(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto op = o["op"].toString();
    QJsonArray result;
    auto location = [](const EditLocation &target) {
        return QJsonObject{{"editor", target.editor},
                           {"id", target.id},
                           {"child", target.child},
                           {"key", target.key}};
    };
    if (op == "issues") {
        for (const auto &issue : exportIssues(p))
            result.append(QJsonObject{{"message", issue.message},
                                      {"blocking", issue.blocking},
                                      {"location", location(issue.location)}});
    } else {
        const auto normalizedKind = agentReferenceKinds().value(agentReqStr(o, "kind"));
        const int id = agentBoundedInt(o["id"], "id", 0, std::numeric_limits<int>::max());
        for (const auto &ref : findProjectUses(p, normalizedKind, id, o["key"].toString()))
            result.append(QJsonObject{{"area", ref.area},
                                      {"subject", ref.subject},
                                      {"details", QJsonArray::fromStringList(ref.details)},
                                      {"location", location(ref.location)}});
    }
    return result;
}

QJsonValue projectDomain(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto name = agentReqStr(o, "name");
    const auto it = domains.constFind(name);
    if (it == domains.cend())
        throw Error("Unknown domain: " + name +
                    ". Use domains. Valid names: " + domains.keys().join(", "));
    if (op == "domain")
        return it->read(p);
    if (!o["value"].isObject())
        throw Error("Expected a domain value object");
    auto val = o["value"].toObject();
    if (!o["replace"].toBool(false) && (name == "campaignMap" || name == "categoryIcons")) {
        const auto cur = it->read(p);
        const QStringList topKeys =
            name == "campaignMap"
                ? QStringList{"version", "nodes", "roads", "shapes", "names", "icons", "artwork"}
                : QStringList{"version", "icons", "custom", "families"};
        for (const auto &k : topKeys) {
            if (!val.contains(k) && cur.contains(k)) {
                if (name == "campaignMap" && k == "shapes" && val.contains("roads") &&
                    cur["shapes"].isObject()) {
                    const auto nextRoads = val["roads"].toObject();
                    auto filteredShapes = cur["shapes"].toObject();
                    for (const auto &sk : filteredShapes.keys()) {
                        const int rid = sk.toInt();
                        if (rid >= 40 && !nextRoads.contains(sk))
                            filteredShapes.remove(sk);
                    }
                    if (!filteredShapes.isEmpty())
                        val[k] = filteredShapes;
                } else {
                    val[k] = cur[k];
                }
            }
        }
        for (const auto &k : topKeys) {
            if (val.contains(k) && val[k].isNull())
                val.remove(k);
        }
    }
    (p.*(it->write))(val);
    edited = true;
    return name;
}

QJsonValue manifest(AgentExecutionContext &ctx, const QJsonObject &) {
    return ctx.project.manifest();
}

QJsonValue applyManifest(AgentExecutionContext &ctx, const QJsonObject &o) {
    ctx.project.applyManifest(o["manifest"].toObject());
    ctx.edited = true;
    return true;
}

QJsonValue changes(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto query = o["query"].toString();
    QJsonArray result;
    const auto rep = p.changeReport();
    const bool structured = o["structured"].toBool(false) || o.contains("page") ||
                            o.contains("area") || !query.isEmpty();
    if (!structured)
        return rep.text();
    const QString areaFilter = o["area"].toString().trimmed();
    for (const auto &entry : rep.entries) {
        if (!areaFilter.isEmpty() && !entry.area.contains(areaFilter, Qt::CaseInsensitive))
            continue;
        const QString detailsJoined = entry.details.join('\n');
        if (!query.isEmpty() && !entry.area.contains(query, Qt::CaseInsensitive) &&
            !entry.subject.contains(query, Qt::CaseInsensitive) &&
            !detailsJoined.contains(query, Qt::CaseInsensitive))
            continue;
        QJsonArray details;
        for (const auto &d : entry.details)
            details.append(d);
        QJsonObject loc{{"editor", entry.location.editor},
                        {"id", entry.location.id},
                        {"child", entry.location.child}};
        if (!entry.location.key.isEmpty())
            loc["key"] = entry.location.key;
        result.append(QJsonObject{{"area", entry.area},
                                  {"subject", entry.subject},
                                  {"details", details},
                                  {"location", loc}});
    }
    return result;
}
} // namespace

void registerProjectOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentEffects readsHistory{.kind = AgentEffects::ReadOnly,
                                    .batchAction = AgentEffects::FlushEdits};

    registry.add("agent.edits", edits, readsHistory, arrayPage,
                 "project CLI activity, newest first, with status against current project values",
                 {}, {}, list(object()), {});
    registry.add("domains", domainsList, readOnly, arrayPage, "list editable project domains", {},
                 {}, list(text()), {});
    registry.add("domain", projectDomain, readOnly, noPage, "name; read the desktop domain model",
                 {{"name", text()}}, {"name"}, object(), {{"name", "shops"}},
                 "Prefer structured operations (attacks, promotions, shops, world.towns, scenario, "
                 "dialogue, rules, etc.) before reading/writing raw desktop domain models.");
    registry.add("domain.set", projectDomain, writesProject, noPage,
                 "name and value object; apply the desktop domain validator",
                 {{"name", text()}, {"value", object()}, {"replace", type("boolean")}},
                 {"name", "value"}, text(),
                 {{"name", "campaignMap"},
                  {"value", QJsonObject{{"names", QJsonObject{{"1", "North Canyon"}}}}}},
                 "For campaignMap and categoryIcons, omitted top-level sections "
                 "are preserved unless replace:true.");

    // References & issues
    registry.add(
        "uses", references, readOnly, arrayPage,
        "kind, id and optional key; find references through the editor and return navigable "
        "locations",
        {{"kind", options(agentReferenceKinds().keys())}, {"id", intOrHex()}, {"key", text()}},
        {"kind", "id"}, list(object()), {{"kind", "classes"}, {"id", 1}},
        "For routeStep, pass the scenario ID and node key. For armySprite, pass the sheet ID "
        "and model key. For scene, pass a native resource ID or the authored key.");
    registry.add(
        "issues", references, readOnly, arrayPage,
        "review current export issues and their editor locations", {}, {},
        list(shape({{"message", text()}, {"blocking", type("boolean")}, {"location", object()}},
                   {"message", "blocking", "location"})),
        {});

    registry.add("manifest", manifest, readsHistory, noPage,
                 "current native project document, including authored assets", {}, {}, object(),
                 {});
    registry.add(
        "apply", applyManifest, writesProject, noPage,
        "manifest object containing a complete native project; uses the desktop project loader",
        {{"manifest", object()}}, {"manifest"}, type("boolean"),
        {{"manifest",
          QJsonObject{
              {"format", "LordlyCaliberProject"},
              {"version", 1},
              {"sourceSha256", "571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a"},
              {"records", QJsonObject{}}}}},
        "This minimal US Rev 0 project resets edits. To keep existing data, edit the complete "
        "document returned by manifest for your ROM.");
    registry.add("changes", changes, readsHistory, arrayPage,
                 "human-readable or structured/pageable project changes",
                 {{"structured", type("boolean")}, {"area", text()}, {"query", text()}}, {},
                 either({text(), list(object())}), {},
                 "Returns summary text by default, or structured/pageable change entries when "
                 "structured:true, area, query, or page is supplied.");
}
} // namespace lordly
