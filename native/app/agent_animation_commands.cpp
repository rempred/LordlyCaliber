#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/animation_file_import.h"
#include "engine/combat_animation_edit.h"
#include "engine/combat_weapon_layers.h"
#include "engine/project.h"
#include <utility>

namespace lordly {
namespace {
int parseSideFlags(const QJsonObject &o, const QString &sideKey = "side",
                   const QString &altKey = "alternate") {
    const QString side = agentReqStr(o, sideKey);
    if (side != "player" && side != "enemy")
        throw Error(sideKey + " must be player or enemy");
    int flags = side == "player" ? 0 : 3;
    if (o[altKey].toBool(false))
        flags ^= 2;
    return flags;
}

int parseMotionOrAttack(const QJsonObject &o, const QString &motionKey = "motion",
                        const QString &attackKey = "attack") {
    if (o.contains(motionKey) == o.contains(attackKey))
        throw Error("Choose exactly one of " + motionKey + " or " + attackKey);
    if (o.contains(motionKey)) {
        const int pose = agentBoundedInt(o[motionKey], motionKey, 0, 255);
        if (!combatMotions().values().contains(pose))
            throw Error("Unknown combat motion selector: " + QString::number(pose));
        return combatMotions().key(pose);
    }
    return agentBoundedInt(o[attackKey], attackKey, 0, 254);
}

QJsonValue animation(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "combat.motions") {
        QJsonArray rows;
        for (const auto &m : combatMotionTypes()) {
            rows.append(QJsonObject{{"motion", m.pose},
                                    {"action", m.action},
                                    {"name", m.name},
                                    {"blocked", m.blocked}});
        }
        return rows;
    }

    if (op == "combat.replace") {
        agentRequireRev0(p, op);
        const int classId =
            agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
        const int flags = parseSideFlags(o);
        const int action = parseMotionOrAttack(o);
        if (!o["files"].isArray() || o["files"].toArray().isEmpty())
            throw Error("combat.replace requires a nonempty files array of PNG or ZIP paths");
        QStringList files;
        for (const auto &v : o["files"].toArray()) {
            if (!v.isString() || v.toString().isEmpty())
                throw Error("Expected file path strings in files");
            files << v.toString();
        }
        const int fps = o.contains("fps") ? agentBoundedInt(o["fps"], "fps", 1, 60) : 15;
        auto asset = importCombatLayerFiles(files, fps);
        if (o.contains("anchor")) {
            const auto xy = o["anchor"].toArray();
            if (xy.size() != 2)
                throw Error("anchor must be a two-integer [x, y] array");
            asset.anchor = {agentBoundedInt(xy[0], "anchor X", -2048, 2048),
                            agentBoundedInt(xy[1], "anchor Y", -2048, 2048)};
        }
        const CombatAnimationTarget target{classId, flags, action, o["blocked"].toBool(false)};
        p = replaceCombatAnimation(p, target, asset, o["loop"].toBool(false),
                                   o["dither"].toBool(false));
        edited = true;
        return QJsonObject{{"classId", classId},
                           {"pose", combatAnimationPose(p, target)},
                           {"name", combatAnimationName(p, target)}};
    }

    if (op == "combat.copy") {
        agentRequireRev0(p, op);
        const int classId =
            agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
        const int sourceClassId = agentBoundedInt(o["sourceClassId"], "sourceClassId", 1,
                                                  p.records(Table::Classes).size() - 1);
        const int flags = parseSideFlags(o);
        QJsonObject srcSideObj = o;
        if (o.contains("sourceSide"))
            srcSideObj["side"] = o["sourceSide"];
        srcSideObj["alternate"] = o["sourceAlternate"].toBool(o["alternate"].toBool(false));
        const int sourceFlags = parseSideFlags(srcSideObj);

        const int action = parseMotionOrAttack(o);
        int sourceAction = action;
        if (o.contains("sourceMotion") || o.contains("sourceAttack"))
            sourceAction = parseMotionOrAttack(o, "sourceMotion", "sourceAttack");

        const CombatAnimationTarget target{classId, flags, action, o["blocked"].toBool(false)};
        const CombatAnimationTarget source{sourceClassId, sourceFlags, sourceAction,
                                           o["sourceBlocked"].toBool(o["blocked"].toBool(false))};
        p = copyCombatAnimation(p, target, source);
        edited = true;
        return QJsonObject{{"classId", classId},
                           {"pose", combatAnimationPose(p, target)},
                           {"name", combatAnimationName(p, target)}};
    }
    throw Error("No domain handler for " + op);
}

QJsonValue assignments(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto side = agentReqStr(o, "side");
    if (side != "player" && side != "enemy")
        throw Error("Side must be player or enemy");
    const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
    return combatAssignments(
        p, agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1),
        flags);
}

QJsonValue loop(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto side = agentReqStr(o, "side");
    if (side != "player" && side != "enemy")
        throw Error("Side must be player or enemy");
    const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
    const int id =
        agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1);
    const int pose = agentBoundedInt(o["sequence"], "sequence", 0, 65535);
    // Retail descriptors are shared. Inspect a private copy without installing it on a
    // read, a rejected edit or an unchanged ending.
    auto candidate = p;
    candidate.loadAnimationRoutes();
    if (!candidate.animationSequences()->find(id, flags) && candidate.rom().revision() == 0 &&
        (candidate.animationRoutes()->row(id)[flags] & 4095)) {
        candidate.loadCombatArtwork();
        auto sequences = *candidate.animationSequences();
        sequences.create(id, flags, *candidate.animationRoutes(),
                         candidate.combatArtwork()->previewEdits());
        candidate.setAnimationSequences(sequences.json());
    }
    auto current = combatFrameLoop(candidate, id, flags, pose);
    if (op == "combat.loop.set") {
        const bool next = o["loop"].toBool();
        if (current != next) {
            p = setCombatFrameLoop(std::move(candidate), id, flags, pose, next);
            edited = true;
        }
        current = next;
    }
    QJsonObject ending{{"editable", current.has_value()}};
    if (current)
        ending["loop"] = *current;
    return ending;
}

QJsonValue weaponLayers(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    if (o.contains("motion") == o.contains("attack"))
        throw Error("Choose one motion or attack ID");
    if (!o.contains("body") && (!o.contains("weapons") || o["weapons"].toArray().isEmpty()))
        throw Error("combat.weaponLayers requires body and/or nonempty weapons tracks");
    const int id =
        agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1);
    int action = -1;
    if (o.contains("motion")) {
        const int pose = agentBoundedInt(o["motion"], "motion", 0, 255);
        if (!combatMotions().values().contains(pose))
            throw Error("Unknown combat motion selector");
        action = combatMotions().key(pose);
    } else {
        action = agentBoundedInt(o["attack"], "attack", 0, 254);
    }
    const auto side = agentReqStr(o, "side");
    if (side != "player" && side != "enemy")
        throw Error("Side must be player or enemy");
    int flags = side == "player" ? 0 : 3;
    if (o["alternate"].toBool())
        flags ^= 2;
    auto loadTrack = [&](const QJsonObject &track) {
        QStringList files;
        for (const auto &v : track["files"].toArray()) {
            if (!v.isString())
                throw Error("Expected artwork file paths");
            files << v.toString();
        }
        const int fps = track.contains("fps") ? agentBoundedInt(track["fps"], "fps", 1, 60) : 15;
        auto art = importCombatLayerFiles(files, fps);
        if (track.contains("anchor")) {
            const auto xy = track["anchor"].toArray();
            if (xy.size() != 2)
                throw Error("Expected a two-coordinate anchor");
            art.anchor = {agentBoundedInt(xy[0], "anchor X", -2048, 2048),
                          agentBoundedInt(xy[1], "anchor Y", -2048, 2048)};
        }
        return art;
    };
    CombatWeaponLayers layers;
    if (o.contains("body"))
        layers.body = loadTrack(o["body"].toObject());
    layers.loop = o["loop"].toBool();
    layers.behind = o["behind"].toBool();
    for (const auto &v : o["weapons"].toArray()) {
        const auto w = v.toObject();
        QVector<int> items;
        for (const auto &item : w["items"].toArray())
            items << agentBoundedInt(item, "item", 1, int(p.records(Table::Items).size()) - 1);
        layers.weapons << CombatWeaponTrack{items, loadTrack(w)};
    }
    p = importCombatWeaponLayers(p, {id, flags, action, o["blocked"].toBool()}, layers);
    edited = true;
    return id;
}
} // namespace

void registerAnimationOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto trackFields = QJsonObject{
        {"files", list(text())}, {"fps", boundedIntOrHex(1, 60)}, {"anchor", list(intOrHex())}};
    auto weaponFields = trackFields;
    weaponFields["items"] = list(intOrHex());
    registry.add(
        "combat.motions", animation, readOnly, arrayPage,
        "list universal combat motion selectors (0..39) and action IDs", {}, {},
        list(shape({{"motion", number()},
                    {"action", number()},
                    {"name", text()},
                    {"blocked", type("boolean")}},
                   {"motion", "action", "name", "blocked"})),
        {},
        "Lists all universal combat motions (0 Idle, 17 Hit / recoil, 18 Recover from hit, "
        "21/22 Guard, 23/24 Dodge, 25/26 Special hit, 29 Death, etc.).");
    registry.add(
        "combat.assignments", assignments, readOnly, arrayPage,
        "read formation attacks, motions, sequences and artwork sources for a class and side",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"alternate", type("boolean")}},
        {"classId", "side"}, list(object()), {{"classId", 8}, {"side", "player"}},
        "Read-only. Each row identifies an attack/mode or motion, sequence, sprite source and "
        "recorded import name.");
    QJsonObject endingFields{{"classId", intOrHex()},
                             {"side", options({"player", "enemy"})},
                             {"sequence", intOrHex()},
                             {"alternate", type("boolean")}};
    const auto editable =
        shape({{"editable", QJsonObject{{"const", true}}}, {"loop", type("boolean")}},
              {"editable", "loop"});
    registry.add(
        "combat.loop", loop, readOnly, noPage, "inspect the playback ending of a frame sequence",
        endingFields, {"classId", "side", "sequence"},
        either({editable, shape({{"editable", QJsonObject{{"const", false}}}}, {"editable"})}),
        {{"classId", 8}, {"side", "player"}, {"sequence", 22}},
        "Inspect the ending of a sequence from combat.assignments.");
    endingFields["loop"] = type("boolean");
    registry.add("combat.loop.set", loop, writesProject, noPage,
                 "change the playback ending of a frame sequence without importing artwork",
                 endingFields, {"classId", "side", "sequence", "loop"}, editable,
                 {{"classId", 8}, {"side", "player"}, {"sequence", 22}, {"loop", true}},
                 "Changing a simple retail track creates a private copy for this class and side. "
                 "Scripted tracks retain their native controls.");
    const auto changedPose = shape({{"classId", number()}, {"pose", number()}, {"name", text()}},
                                   {"classId", "pose", "name"});
    registry.add(
        "combat.replace", animation, writesProject, noPage,
        "import body-only PNG or timed ZIP animation frames for one class motion or attack",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"alternate", type("boolean")},
         {"motion", intOrHex()},
         {"attack", intOrHex()},
         {"blocked", type("boolean")},
         {"files", list(text())},
         {"fps", intOrHex()},
         {"anchor", list(intOrHex())},
         {"loop", type("boolean")},
         {"dither", type("boolean")}},
        {"classId", "side", "files"}, changedPose,
        {{"classId", 8},
         {"side", "player"},
         {"motion", 17},
         {"files", QJsonArray{"hit_0.png", "hit_1.png"}}},
        "Body-only PNG/ZIP animation replacement for one motion (e.g. 17 Hit / recoil) or attack.");
    registry.add("combat.copy", animation, writesProject, noPage,
                 "copy a motion or attack animation from one class/side to another",
                 {{"classId", intOrHex()},
                  {"side", options({"player", "enemy"})},
                  {"alternate", type("boolean")},
                  {"motion", intOrHex()},
                  {"attack", intOrHex()},
                  {"blocked", type("boolean")},
                  {"sourceClassId", intOrHex()},
                  {"sourceSide", options({"player", "enemy"})},
                  {"sourceAlternate", type("boolean")},
                  {"sourceMotion", intOrHex()},
                  {"sourceAttack", intOrHex()},
                  {"sourceBlocked", type("boolean")}},
                 {"classId", "side", "sourceClassId"}, changedPose,
                 {{"classId", 8}, {"side", "player"}, {"motion", 17}, {"sourceClassId", 6}},
                 "Copy a motion or attack animation from sourceClassId to classId.");
    registry.add("combat.weaponLayers", weaponLayers, writesProject, noPage,
                 "import separate body and equipped-weapon tracks for one class animation",
                 {{"classId", intOrHex()},
                  {"side", options({"player", "enemy"})},
                  {"motion", intOrHex()},
                  {"attack", intOrHex()},
                  {"blocked", type("boolean")},
                  {"alternate", type("boolean")},
                  {"body", strictShape(trackFields, {"files"})},
                  {"weapons", list(strictShape(weaponFields, {"files", "items"}))},
                  {"loop", type("boolean")},
                  {"behind", type("boolean")}},
                 {"classId", "side"}, number(),
                 {{"classId", 8},
                  {"side", "player"},
                  {"motion", 0},
                  {"weapons", QJsonArray{QJsonObject{{"items", QJsonArray{75}},
                                                     {"files", QJsonArray{"partisan.png"}}}}}},
                 "Select one motion selector or attack ID. Supply body and/or weapons tracks.");
}
} // namespace lordly
