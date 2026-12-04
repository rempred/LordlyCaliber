#include "app/agent_structured.h"
#include "engine/event_authoring.h"

namespace lordly {
namespace {

Dialogues::Table parseDialogueTable(const QJsonObject &o) {
    const QString t = o.contains("table") ? o["table"].toString() : "primary";
    if (t == "primary")
        return Dialogues::Table::Primary;
    if (t == "alternate")
        return Dialogues::Table::Alternate;
    throw Error("dialogue table must be primary or alternate");
}

QJsonObject serializeDialogueEntry(const Dialogues &dlg, Dialogues::Table tbl, int archive,
                                   int index) {
    const auto raw = dlg.entry(tbl, archive, index);
    const auto spoken = Dialogues::spokenFields(raw);
    QJsonObject row{{"index", index},
                    {"edited", dlg.entryEdited(tbl, archive, index)},
                    {"structured", spoken.has_value()}};
    if (spoken) {
        row["speaker"] = spoken->first;
        row["text"] = spoken->second;
    } else {
        row["rawHex"] = QString::fromLatin1(raw.toHex());
    }
    return row;
}

SceneId parseSceneTarget(const Project &p, const QJsonObject &o) {
    if (o.contains("authoredId") && !o["authoredId"].toString().isEmpty())
        return SceneId::authored(o["authoredId"].toString());
    if (!o.contains("selector"))
        throw Error("Expected selector (integer) or authoredId (string)");
    const auto &directors = p.scenePrograms()->original();
    const int sel = agentBoundedInt(o["selector"], "selector", 0,
                                    int(p.scenePrograms()->runtimeDirectors().selectors().size()) - 1);
    for (auto it = p.scenePrograms()->authoredScenes().cbegin();
         it != p.scenePrograms()->authoredScenes().cend(); ++it) {
        if (it.value().selector == sel)
            return SceneId::authored(it.key());
    }
    if (sel >= directors.selectors().size() || !directors.selectors()[sel])
        throw Error("No scene exists at selector " + QString::number(sel));
    return SceneId(directors.selectors()[sel]);
}

} // namespace

bool tryStructuredStoryOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited) {
    const QString op = o["op"].toString();

    if (op == "dialogues") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        const auto &dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const QString query = o["query"].toString().trimmed();
        const bool modifiedOnly = o["modifiedOnly"].toBool(false);
        const int archiveCount = DialogueArchive::directory(p.runtimeRom(), tbl).size();
        QJsonArray rows;
        for (int arc = 0; arc < archiveCount; ++arc) {
            const int count = dlg.entryCount(tbl, arc);
            int editedCount = 0;
            QJsonArray matches;
            for (int i = 0; i < count; ++i) {
                const bool isEd = dlg.entryEdited(tbl, arc, i);
                if (isEd)
                    ++editedCount;
                if (!query.isEmpty()) {
                    const auto spoken = Dialogues::spokenFields(dlg.entry(tbl, arc, i));
                    if (spoken && (spoken->first.contains(query, Qt::CaseInsensitive) ||
                                   spoken->second.contains(query, Qt::CaseInsensitive))) {
                        if (matches.size() < 25)
                            matches.append(QJsonObject{{"entry", i},
                                                       {"speaker", spoken->first},
                                                       {"text", spoken->second}});
                    }
                }
            }
            if (modifiedOnly && editedCount == 0)
                continue;
            if (!query.isEmpty() && matches.isEmpty())
                continue;
            QJsonObject item{{"archive", arc},
                             {"name", dlg.original(tbl, arc).name()},
                             {"entryCount", count},
                             {"editedCount", editedCount}};
            if (!query.isEmpty())
                item["matches"] = matches;
            rows.append(item);
        }
        out = rows;
        return true;
    }

    if (op == "dialogue") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        const auto &dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const int archiveCount = DialogueArchive::directory(p.runtimeRom(), tbl).size();
        const int arc = agentBoundedInt(o["archive"], "archive", 0, archiveCount - 1);
        const int count = dlg.entryCount(tbl, arc);
        if (o.contains("entry")) {
            const int idx = agentBoundedInt(o["entry"], "entry", 0, count - 1);
            out = serializeDialogueEntry(dlg, tbl, arc, idx);
            return true;
        }
        QJsonArray entries;
        for (int i = 0; i < count; ++i)
            entries.append(serializeDialogueEntry(dlg, tbl, arc, i));
        out = QJsonObject{{"archive", arc},
                          {"table", tbl == Dialogues::Table::Primary ? "primary" : "alternate"},
                          {"name", dlg.original(tbl, arc).name()},
                          {"entryCount", count},
                          {"entries", entries}};
        return true;
    }

    if (op == "dialogue.set") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        auto dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const int archiveCount = DialogueArchive::directory(p.runtimeRom(), tbl).size();
        const int arc = agentBoundedInt(o["archive"], "archive", 0, archiveCount - 1);
        int resultEntry = -1;
        if (o.contains("restoreEntry")) {
            resultEntry =
                agentBoundedInt(o["restoreEntry"], "restoreEntry", 0, dlg.entryCount(tbl, arc) - 1);
            dlg.restoreEntry(tbl, arc, resultEntry);
        } else if (o.contains("append")) {
            const auto ap = o["append"].toObject();
            const QString speaker = ap["speaker"].toString().trimmed();
            if (speaker.isEmpty())
                throw Error("dialogue.set append requires a speaker of 1 to 28 characters");
            const QByteArray encoded =
                Dialogues::spokenText(speaker, agentReqStr(ap, "text"));
            resultEntry = dlg.appendEntry(tbl, arc, encoded);
        } else {
            resultEntry = agentBoundedInt(o["entry"], "entry", 0, dlg.entryCount(tbl, arc) - 1);
            QString speaker = o["speaker"].toString();
            if (!o.contains("speaker")) {
                if (const auto cur = Dialogues::spokenFields(dlg.entry(tbl, arc, resultEntry)))
                    speaker = cur->first;
            }
            if (speaker.trimmed().isEmpty())
                throw Error("dialogue.set requires a speaker (1 to 28 characters) when the target "
                            "entry has no existing speaker header");
            const QByteArray encoded = Dialogues::spokenText(speaker, agentReqStr(o, "text"));
            dlg.setEntry(tbl, arc, resultEntry, encoded);
        }
        p.setDialogues(dlg.json());
        edited = true;
        out = serializeDialogueEntry(*p.dialogues(), tbl, arc, resultEntry);
        return true;
    }

    if (op == "scenes") {
        agentRequireRev0(p, op);
        p.loadScenePrograms();
        const auto &sp = *p.scenePrograms();
        const QString query = o["query"].toString().trimmed();
        const bool modifiedOnly = o["modifiedOnly"].toBool(false);
        QJsonArray rows;
        for (const auto &sid : sp.scenes()) {
            const QString name = sp.displayName(sid);
            const bool isAuthored = !sid.authoredId.isEmpty();
            const bool isMod =
                isAuthored || sp.plan().contains(sid.nativeKey) ||
                sp.replacementNames().contains(sid.nativeKey);
            if (modifiedOnly && !isMod)
                continue;
            if (!query.isEmpty() && !name.contains(query, Qt::CaseInsensitive) &&
                !sid.label().contains(query, Qt::CaseInsensitive))
                continue;
            QJsonArray selectors;
            if (isAuthored) {
                const int sel = sp.authoredScenes().value(sid.authoredId).selector;
                if (sel >= 0)
                    selectors.append(sel);
            } else {
                for (int s : sp.resource(sid).selectors)
                    selectors.append(s);
            }
            const auto prog = sp.program(sid);
            rows.append(QJsonObject{{"authoredId", sid.authoredId},
                                    {"resourceKey", qint64(sid.nativeKey)},
                                    {"selectors", selectors},
                                    {"selector", selectors.isEmpty() ? -1 : selectors[0].toInt()},
                                    {"name", name},
                                    {"resourceClass", prog.resourceClass()},
                                    {"commandCount", prog.commands.size()},
                                    {"modified", isMod}});
        }
        if (o["includeGrammar"].toBool(false)) {
            QJsonArray grammar;
            for (auto it = Directors::grammar().cbegin(); it != Directors::grammar().cend(); ++it) {
                grammar.append(QJsonObject{
                    {"opcode", qint64(it->opcode)},
                    {"name", it->name},
                    {"words", it->words},
                    {"operands", QJsonArray::fromStringList(it->operands)},
                    {"description", it->description}});
            }
            QJsonArray avail;
            for (int sel : sp.availableSelectors())
                avail.append(sel);
            out = QJsonObject{
                {"scenes", rows}, {"availableSelectors", avail}, {"grammar", grammar}};
        } else {
            out = rows;
        }
        return true;
    }

    if (op == "scene.set") {
        agentRequireRev0(p, op);
        p.loadScenePrograms();
        auto sp = *p.scenePrograms();
        const SceneId sid = parseSceneTarget(p, o);
        if (o["restore"].toBool(false)) {
            sp.restore(sid);
        } else {
            if (o.contains("setOperand")) {
                const auto so = o["setOperand"].toObject();
                const int cmd = agentBoundedInt(so["command"], "command", 0, 100000);
                const int opn = agentBoundedInt(so["operand"], "operand", 0, 64);
                const quint32 val = quint32(agentInt(so["value"], "value"));
                sp.setOperand(sid, cmd, opn, val);
            }
            if (o.contains("insertCommand")) {
                const auto ic = o["insertCommand"].toObject();
                const int before = agentBoundedInt(ic["before"], "before", 0, 100000);
                const quint32 opcode = quint32(agentInt(ic["opcode"], "opcode"));
                sp.insertCommand(sid, before, opcode);
            }
            if (o.contains("removeCommand")) {
                sp.removeCommand(sid, agentBoundedInt(o["removeCommand"], "removeCommand", 0, 100000));
            }
        }
        p.setScenePrograms(sp.json());
        edited = true;
        out = QJsonObject{{"updated", true},
                          {"scene", p.scenePrograms()->displayName(sid)},
                          {"commandCount", p.scenePrograms()->program(sid).commands.size()}};
        return true;
    }

    if (op == "events") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        const auto &ev = *p.sceneEvents();
        const QString query = o["query"].toString().trimmed();
        QJsonArray sitesArr;
        for (auto it = SceneEvents::sites().cbegin(); it != SceneEvents::sites().cend(); ++it) {
            const auto &s = it.value();
            if (!query.isEmpty() && !s.id.contains(query, Qt::CaseInsensitive) &&
                !s.name.contains(query, Qt::CaseInsensitive) &&
                !s.mission.contains(query, Qt::CaseInsensitive))
                continue;
            sitesArr.append(QJsonObject{{"id", s.id},
                                        {"name", s.name},
                                        {"role", s.role},
                                        {"mission", s.mission},
                                        {"row", s.row},
                                        {"defaultSelector", s.selector},
                                        {"boundSelector", ev.target(s.id)}});
        }
        QJsonObject res{{"sites", sitesArr},
                        {"customFlags", ev.customFlags()},
                        {"flagEdits", ev.flagEdits()}};
        if (o.contains("row")) {
            const int row = agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1);
            QJsonArray scenKeys;
            for (int k : ev.scenarioKeys(row))
                scenKeys.append(k);
            res["rowInfo"] = QJsonObject{{"row", row},
                                         {"missionName", ev.missionName(row)},
                                         {"scenarioKeys", scenKeys},
                                         {"authoringSupported", EventAuthoring::supported(row)},
                                         {"customMissionSlot", SceneEvents::customMissionRow(row)}};
        }
        if (o["includeCatalog"].toBool(false)) {
            QJsonObject triggers, conditions, actions;
            const auto trMap = EventAuthoring::triggers();
            for (auto it = trMap.cbegin(); it != trMap.cend(); ++it)
                triggers[QString::number(it.key())] = it.value();
            const auto condMap = EventAuthoring::conditions();
            for (auto it = condMap.cbegin(); it != condMap.cend(); ++it)
                conditions[it.key()] = it.value();
            for (const auto &at : EventAuthoring::actionTypes())
                actions[at.type] = QJsonObject{{"name", at.name}, {"group", at.group}};
            res["catalog"] = QJsonObject{
                {"triggers", triggers}, {"conditions", conditions}, {"actions", actions}};
        }
        out = res;
        return true;
    }

    if (op == "event.set") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadScenePrograms();
        auto ev = *p.sceneEvents();
        const auto &sp = *p.scenePrograms();
        int createdRow = -1;
        if (o.contains("bind")) {
            const auto b = o["bind"].toObject();
            ev.bind(agentReqStr(b, "site"), agentBoundedInt(b["selector"], "selector", 0, 65535),
                    sp);
        }
        if (o.contains("restoreSite"))
            ev.restore(agentReqStr(o, "restoreSite"));
        if (o.contains("unlockNodeAfter")) {
            const auto u = o["unlockNodeAfter"].toObject();
            ev.unlockNodeAfter(agentBoundedInt(u["row"], "row", 0, SceneEvents::rowCapacity - 1),
                               agentBoundedInt(u["node"], "node", 0, 48),
                               u["enabled"].toBool(true));
        }
        if (o.contains("worldRules")) {
            const auto wr = o["worldRules"].toObject();
            if (!wr["rules"].isArray())
                throw Error("worldRules.rules must be an array");
            ev.setWorldRules(agentBoundedInt(wr["node"], "node", 0, 48), wr["rules"].toArray());
        }
        if (o.contains("createMission")) {
            const auto cm = o["createMission"].toObject();
            createdRow = ev.createMission(
                agentBoundedInt(cm["location"], "location", 0, 48),
                agentBoundedInt(cm["scenarioKey"], "scenarioKey", 1, 255),
                agentReqStr(cm, "name"),
                agentBoundedInt(cm["openingScene"], "openingScene", -1, 65535),
                agentBoundedInt(cm["victoryScene"], "victoryScene", -1, 65535), sp,
                cm.contains("prerequisiteFlag")
                    ? agentBoundedInt(cm["prerequisiteFlag"], "prerequisiteFlag", -1, 1024)
                    : -1);
        }
        if (o.contains("trees")) {
            const auto tr = o["trees"].toObject();
            if (!tr["trees"].isArray())
                throw Error("trees.trees must be an array");
            ev.setTrees(agentBoundedInt(tr["row"], "row", 0, SceneEvents::rowCapacity - 1),
                        tr["trees"].toArray(), sp);
        }
        if (o.contains("trigger")) {
            const auto tg = o["trigger"].toObject();
            if (!tg["trigger"].isObject())
                throw Error("trigger.trigger must be an object");
            ev.setTrigger(agentBoundedInt(tg["row"], "row", 0, SceneEvents::rowCapacity - 1),
                          agentBoundedInt(tg["entry"], "entry", 0, 255), tg["trigger"].toObject(),
                          sp);
        }
        if (o.contains("restoreFlags"))
            ev.restoreFlags(
                agentBoundedInt(o["restoreFlags"], "restoreFlags", 0, SceneEvents::rowCapacity - 1));
        p.setSceneEvents(ev.json());
        edited = true;
        QJsonObject res{{"updated", true}};
        if (createdRow >= 0)
            res["createdMissionRow"] = createdRow;
        out = res;
        return true;
    }

    return false;
}

} // namespace lordly
