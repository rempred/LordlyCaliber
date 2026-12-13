#include "app/agent_commands.h"
#include "app/agent_structured.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include "engine/event_simulator.h"
#include "engine/new_campaign.h"
#include "engine/scene_actions.h"
#include <QFile>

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

QString formatDialogueSource(const QByteArray &bytes) {
    QString result;
    result.reserve(bytes.size());
    for (const auto byte : bytes) {
        const auto value = quint8(byte);
        if (value == 92)
            result += QStringLiteral("\\\\");
        else if (value >= 32 && value <= 126)
            result += QChar(value);
        else
            result += QStringLiteral("\\x") + QString("%1").arg(value, 2, 16, QChar('0'));
    }
    return result;
}

QByteArray parseDialogueSource(const QString &text) {
    QByteArray result;
    result.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto value = text[i].unicode();
        if (value < 32 || value > 126)
            throw Error("Use @n for a game line break, or \\xNN for non-ASCII dialogue bytes.");
        if (value != 92) {
            result += char(value);
            continue;
        }
        if (++i < text.size() && text[i] == QChar(92)) {
            result += char(92);
            continue;
        }
        bool valid = false;
        const auto hex = text.mid(i + 1, 2);
        const auto byte = hex.toUInt(&valid, 16);
        if (i >= text.size() || text[i] != 'x' || hex.size() != 2 || !valid ||
            QString("%1").arg(byte, 2, 16, QChar('0')) != hex.toLower())
            throw Error("Complete the byte escape as \\x followed by two hexadecimal digits.");
        result += char(byte);
        i += 2;
    }
    return result;
}

bool hasDialoguePayload(const QJsonObject &obj) {
    return obj.contains("source") || obj.contains("rawHex") || obj.contains("option1") ||
           obj.contains("option2") || obj.contains("speaker") || obj.contains("text");
}

QByteArray encodeDialoguePayload(const QJsonObject &obj, const Dialogues &dlg, Dialogues::Table tbl,
                                 int arc, int existingEntry) {
    const int modes = int(obj.contains("source")) + int(obj.contains("rawHex")) +
                      int(obj.contains("option1") || obj.contains("option2")) +
                      int(obj.contains("speaker") || obj.contains("text"));
    if (modes > 1)
        throw Error("Choose one dialogue format: source, rawHex, choices or spoken text");
    if (obj.contains("source"))
        return parseDialogueSource(agentReqStr(obj, "source"));
    if (obj.contains("rawHex")) {
        const QString hexStr = agentReqStr(obj, "rawHex").trimmed();
        if ((hexStr.size() % 2) != 0)
            throw Error("rawHex must have an even number of hexadecimal digits");
        const QByteArray raw = QByteArray::fromHex(hexStr.toLatin1());
        if (raw.size() != hexStr.size() / 2)
            throw Error("rawHex contains non-hexadecimal characters");
        return raw;
    }
    if (obj.contains("option1") || obj.contains("option2"))
        return SceneActions::choiceText(agentReqStr(obj, "option1"), agentReqStr(obj, "option2"));

    QString speaker = obj["speaker"].toString();
    if (!obj.contains("speaker") && existingEntry >= 0) {
        if (const auto cur = Dialogues::spokenFields(dlg.entry(tbl, arc, existingEntry)))
            speaker = cur->first;
    }
    if (speaker.trimmed().isEmpty()) {
        throw Error(existingEntry >= 0
                        ? "dialogue.set requires a speaker (1 to 28 characters) when editing plain "
                          "text on an entry without an existing speaker header (or pass source for "
                          "Serifu control tags / option1+option2 for a 2-way choice)"
                        : "dialogue.set append requires speaker + text, option1 + option2, source, "
                          "or rawHex");
    }
    return Dialogues::spokenText(speaker, agentReqStr(obj, "text"));
}

QJsonObject serializeDialogueEntry(const Dialogues &dlg, Dialogues::Table tbl, int archive,
                                   int index) {
    const auto raw = dlg.entry(tbl, archive, index);
    const auto spoken = Dialogues::spokenFields(raw);
    const auto choice = SceneActions::choiceOptions(raw);
    QJsonObject row{{"index", index},
                    {"edited", dlg.entryEdited(tbl, archive, index)},
                    {"structured", spoken.has_value()},
                    {"isChoice", choice.has_value()},
                    {"source", formatDialogueSource(raw)},
                    {"rawHex", QString::fromLatin1(raw.toHex())}};
    if (spoken) {
        row["speaker"] = spoken->first;
        row["text"] = spoken->second;
    }
    if (choice) {
        row["option1"] = choice->first;
        row["option2"] = choice->second;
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

quint32 parseSceneActionKind(const QJsonValue &val) {
    if (val.isString()) {
        const QString s = val.toString().trimmed();
        const auto kinds = SceneActions::kinds();
        for (auto it = kinds.cbegin(); it != kinds.cend(); ++it)
            if (it.value().compare(s, Qt::CaseInsensitive) == 0)
                return it.key();
        static const QMap<QString, quint32> aliases{
            {"choice", SceneActions::Choice},
            {"dialogue", 0xbfU},
            {"dialoguewindow", 0xbfU},
            {"setflag", SceneActions::SetStoryFlag},
            {"setstoryflag", SceneActions::SetStoryFlag},
            {"waitflag", SceneActions::WaitStoryFlag},
            {"waitstoryflag", SceneActions::WaitStoryFlag},
            {"wait", 0xeU},
            {"pose", 3U},
            {"actorpose", 3U},
            {"createactor", 0x14U},
            {"move", 7U},
            {"moveactor", 7U},
            {"placesprite", SceneActions::PlaceSprite},
            {"movesprite", SceneActions::MoveSprite},
            {"waitsprite", SceneActions::WaitSprite}};
        QString norm = s.toLower();
        norm.remove(' ').remove('_').remove('-');
        if (aliases.contains(norm))
            return aliases.value(norm);
        QStringList valid = kinds.values();
        throw Error("Unknown scene action kind '" + s + "'. Valid kinds: " + valid.join(", "));
    }
    return quint32(agentInt(val, "kind"));
}

DirectorProgram applyActionFieldEdits(DirectorProgram prog, int actionCommand,
                                      const QJsonObject &fieldsObj) {
    for (auto it = fieldsObj.begin(); it != fieldsObj.end(); ++it) {
        const auto actions = SceneActions::inspect(prog);
        const auto found = std::find_if(actions.cbegin(), actions.cend(),
                                        [actionCommand](const SceneAction &a) {
                                            return a.command == actionCommand;
                                        });
        if (found == actions.cend())
            throw Error("No recognized scene action starts at command " +
                        QString::number(actionCommand));
        int fieldIdx = -1;
        bool numericIdx = false;
        const int maybeIdx = it.key().toInt(&numericIdx);
        if (numericIdx && maybeIdx >= 0 && maybeIdx < found->fields.size()) {
            fieldIdx = maybeIdx;
        } else {
            for (int f = 0; f < found->fields.size(); ++f)
                if (found->fields[f].name.compare(it.key(), Qt::CaseInsensitive) == 0) {
                    fieldIdx = f;
                    break;
                }
        }
        if (fieldIdx < 0) {
            QStringList names;
            for (const auto &f : found->fields)
                names << f.name;
            throw Error("Unknown field '" + it.key() + "' on action '" + found->name +
                        "'. Valid fields: " + names.join(", "));
        }
        const QString valStr = it.value().isString()
                                   ? it.value().toString()
                                   : it.value().isBool()
                                         ? (it.value().toBool() ? QStringLiteral("1")
                                                                : QStringLiteral("0"))
                                         : QString::number(it.value().toDouble(), 'g', 12);
        prog = SceneActions::edit(prog, actionCommand, fieldIdx, valStr);
    }
    return prog;
}

QJsonObject serializeSceneActionsInfo(const DirectorProgram &prog) {
    const auto choices = SceneActions::choices(prog);
    const auto actions = SceneActions::inspect(prog);
    QJsonArray actionsArr;
    for (int idx = 0; idx < actions.size(); ++idx) {
        const auto &a = actions[idx];
        int branchOpt = 0;
        for (const auto &ch : choices) {
            const int opt = ch.option(a.command);
            if (opt > 0) {
                branchOpt = opt;
                break;
            }
        }
        QJsonArray fieldsArr;
        for (int f = 0; f < a.fields.size(); ++f) {
            const auto &fd = a.fields[f];
            const quint32 word = prog.commands[a.command + fd.commandOffset].operands[fd.operand];
            fieldsArr.append(QJsonObject{{"index", f},
                                         {"name", fd.name},
                                         {"value", fd.text(word)},
                                         {"rawWord", qint64(word)},
                                         {"canonical", fd.canonical(word)},
                                         {"scale", fd.scale},
                                         {"minimum", fd.minimum},
                                         {"maximum", fd.maximum}});
        }
        actionsArr.append(QJsonObject{{"index", idx},
                                      {"command", a.command},
                                      {"commandCount", a.commandCount},
                                      {"word", prog.commands[a.command].word},
                                      {"name", a.name},
                                      {"waitsForCompletion", a.waitsForCompletion},
                                      {"choiceBranch", branchOpt},
                                      {"fields", fieldsArr}});
    }
    QJsonArray choicesArr;
    for (const auto &ch : choices) {
        choicesArr.append(QJsonObject{{"command", ch.command},
                                      {"firstBegin", ch.firstBegin},
                                      {"firstEnd", ch.firstEnd},
                                      {"secondBegin", ch.secondBegin},
                                      {"secondEnd", ch.secondEnd},
                                      {"end", ch.end}});
    }
    QJsonArray posArr;
    for (const auto &pos : SceneActions::positions(prog)) {
        posArr.append(QJsonObject{{"command", pos.command},
                                  {"label", pos.label},
                                  {"canWait", pos.canWait},
                                  {"waitReason", pos.waitReason}});
    }
    QJsonArray kindsArr;
    const auto kinds = SceneActions::kinds();
    for (auto it = kinds.cbegin(); it != kinds.cend(); ++it)
        kindsArr.append(QJsonObject{{"kind", qint64(it.key())}, {"name", it.value()}});
    return QJsonObject{{"actions", actionsArr},
                       {"choices", choicesArr},
                       {"positions", posArr},
                       {"actionKinds", kindsArr}};
}

} // namespace

bool tryStructuredStoryOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited,
                         AgentCommandFiles &files) {
    const QString op = o["op"].toString();

    if (op == "dialogues") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        const auto &dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const QString query = o["query"].toString().trimmed();
        const bool modifiedOnly = o["modifiedOnly"].toBool(false);
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        QJsonArray rows;
        for (int arc = 0; arc < keys.size(); ++arc) {
            if (!keys[arc])
                continue;
            const int count = dlg.entryCount(tbl, arc);
            int editedCount = 0;
            QJsonArray matches;
            for (int i = 0; i < count; ++i) {
                const bool isEd = dlg.entryEdited(tbl, arc, i);
                if (isEd)
                    ++editedCount;
                if (!query.isEmpty()) {
                    const auto raw = dlg.entry(tbl, arc, i);
                    const auto spoken = Dialogues::spokenFields(raw);
                    const auto choice = SceneActions::choiceOptions(raw);
                    const QString src = formatDialogueSource(raw);
                    const bool hit =
                        (spoken && (spoken->first.contains(query, Qt::CaseInsensitive) ||
                                    spoken->second.contains(query, Qt::CaseInsensitive))) ||
                        (choice && (choice->first.contains(query, Qt::CaseInsensitive) ||
                                    choice->second.contains(query, Qt::CaseInsensitive))) ||
                        src.contains(query, Qt::CaseInsensitive);
                    if (hit && matches.size() < 25) {
                        QJsonObject m{{"entry", i}, {"source", src}};
                        if (spoken) {
                            m["speaker"] = spoken->first;
                            m["text"] = spoken->second;
                        }
                        if (choice) {
                            m["option1"] = choice->first;
                            m["option2"] = choice->second;
                        }
                        matches.append(m);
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
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        const int arc = agentBoundedInt(o["archive"], "archive", 0, int(keys.size()) - 1);
        if (!keys[arc])
            throw Error(QString("Dialogue archive %1 has no resource in this table").arg(arc));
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
        if (int(o.contains("restoreEntry")) + int(o.contains("append")) +
                int(o.contains("entry") || hasDialoguePayload(o)) != 1)
            throw Error("dialogue.set requires exactly one mode: restoreEntry, append or replace an entry");
        agentRequireRev0(p, op);
        p.loadDialogues();
        auto dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        const int arc = agentBoundedInt(o["archive"], "archive", 0, int(keys.size()) - 1);
        if (!keys[arc])
            throw Error(QString("Dialogue archive %1 has no resource in this table").arg(arc));
        int resultEntry = -1;
        if (o.contains("restoreEntry")) {
            resultEntry =
                agentBoundedInt(o["restoreEntry"], "restoreEntry", 0, dlg.entryCount(tbl, arc) - 1);
            dlg.restoreEntry(tbl, arc, resultEntry);
        } else if (o.contains("append")) {
            if (!o["append"].isObject())
                throw Error("dialogue.set append must be an object");
            const QByteArray encoded =
                encodeDialoguePayload(o["append"].toObject(), dlg, tbl, arc, -1);
            resultEntry = dlg.appendEntry(tbl, arc, encoded);
        } else {
            resultEntry = agentBoundedInt(o["entry"], "entry", 0, dlg.entryCount(tbl, arc) - 1);
            const QByteArray encoded = encodeDialoguePayload(o, dlg, tbl, arc, resultEntry);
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

    if (op == "scene") {
        p.loadScenePrograms();
        const auto &sp = *p.scenePrograms();
        const SceneId sid = parseSceneTarget(p, o);
        const auto prog = sp.program(sid);
        int selector = -1;
        qint64 resourceKey = qint64(sid.nativeKey);
        if (!sid.authoredId.isEmpty()) {
            if (!sp.authoredScenes().contains(sid.authoredId))
                throw Error("Unknown authored scene ID: " + sid.authoredId);
            selector = sp.authoredScenes().value(sid.authoredId).selector;
            if (selector >= 0 && selector < sp.runtimeDirectors().selectors().size())
                resourceKey = qint64(sp.runtimeDirectors().selectors().at(selector));
        } else {
            selector = o.contains("selector")
                           ? agentBoundedInt(o["selector"], "selector", 0,
                                             int(sp.runtimeDirectors().selectors().size()) - 1)
                           : sp.resource(sid).selectors.value(0, -1);
        }
        QJsonArray cmds;
        for (const auto &command : prog.commands) {
            const auto def = Directors::grammar().value(command.opcode);
            QJsonArray operands, roles;
            for (int i = 0; i < command.operands.size(); ++i) {
                operands.append(qint64(command.operands[i]));
                roles.append(def.operands.value(i));
            }
            cmds.append(QJsonObject{{"word", command.word},
                                    {"opcode", qint64(command.opcode)},
                                    {"name", def.name},
                                    {"description", def.description},
                                    {"operands", operands},
                                    {"operandRoles", roles}});
        }
        QJsonObject res{{"name", sp.displayName(sid)},
                        {"selector", selector},
                        {"resourceKey", resourceKey},
                        {"commands", cmds}};
        if (!sid.authoredId.isEmpty())
            res["authoredId"] = sid.authoredId;
        if (o["includeActions"].toBool(false)) {
            const auto actInfo = serializeSceneActionsInfo(prog);
            for (auto it = actInfo.begin(); it != actInfo.end(); ++it)
                res[it.key()] = it.value();
        }
        out = res;
        return true;
    }

    if (op == "scene.set") {
        if (o["restore"].toBool())
            for (const auto key : {"setOperand", "insertCommand", "insertCommands", "removeCommand",
                                   "insertAction", "editAction", "moveAction", "removeAction"})
                if (o.contains(key))
                    throw Error("scene.set restore cannot be combined with other edits");
        const auto insertion = o["insertAction"].toObject();
        if (insertion.contains("entry") && hasDialoguePayload(insertion))
            throw Error("Choose a dialogue entry or inline dialogue text for insertAction");
        agentRequireRev0(p, op);
        p.loadScenePrograms();
        auto sp = *p.scenePrograms();
        const SceneId sid = parseSceneTarget(p, o);
        bool dialoguesChanged = false;
        std::optional<Dialogues> updatedDialogues;
        int appendedDialogueEntry = -1;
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
            if (o.contains("insertCommands")) {
                const auto ic = o["insertCommands"].toObject();
                auto prog = sp.program(sid);
                const int before =
                    agentBoundedInt(ic["before"], "before", 0, int(prog.commands.size()));
                if (!ic["commands"].isArray() || ic["commands"].toArray().isEmpty())
                    throw Error("insertCommands.commands must be a non-empty array");
                const auto arr = ic["commands"].toArray();
                for (int i = 0; i < arr.size(); ++i) {
                    const auto cmdObj = arr[i].toObject();
                    const quint32 opcode = quint32(agentInt(cmdObj["opcode"], "opcode"));
                    if (!Directors::grammar().contains(opcode))
                        throw Error("Unknown Director opcode: " + QString::number(opcode));
                    const auto &def = Directors::grammar()[opcode];
                    QVector<quint32> ops(def.operands.size(), 0);
                    const auto opArr = cmdObj["operands"].toArray();
                    if (!cmdObj["operands"].isUndefined() && opArr.size() != ops.size())
                        throw Error(QString("Opcode 0x%1 expects %2 operands, got %3")
                                        .arg(opcode, 0, 16)
                                        .arg(ops.size())
                                        .arg(opArr.size()));
                    for (int k = 0; k < opArr.size(); ++k)
                        ops[k] = quint32(agentInt(opArr[k], "operand"));
                    prog.commands.insert(before + i, DirectorCommand{0, opcode, ops});
                }
                prog = DirectorProgram::decode(DirectorProgram{prog.commands, {}}.encode());
                sp.replace(sid, prog.source);
            }
            if (o.contains("removeCommand")) {
                sp.removeCommand(sid, agentBoundedInt(o["removeCommand"], "removeCommand", 0, 100000));
            }
            if (o.contains("insertAction")) {
                const auto ia = o["insertAction"].toObject();
                auto prog = sp.program(sid);
                const int before =
                    agentBoundedInt(ia["before"], "before", 0, int(prog.commands.size()));
                const quint32 kindId = parseSceneActionKind(ia["kind"]);
                const int ticks =
                    ia.contains("ticks") ? agentBoundedInt(ia["ticks"], "ticks", 1, 65535) : 30;
                prog = SceneActions::insert(prog, before, kindId, ticks);
                if (kindId == SceneActions::Choice || kindId == 0xbfU) {
                    const auto tbl = parseDialogueTable(ia);
                    const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
                    const int arc =
                        ia.contains("archive")
                            ? agentBoundedInt(ia["archive"], "archive", 0, int(keys.size()) - 1)
                            : int(prog.commands[before].operands.value(1, 5));
                    if (!keys.value(arc))
                        throw Error(QString("Dialogue archive %1 has no resource in this table")
                                        .arg(arc));
                    int entryIdx = ia.contains("entry")
                                       ? agentBoundedInt(ia["entry"], "entry", 0, 16383)
                                       : -1;
                    if (entryIdx < 0 && hasDialoguePayload(ia)) {
                        if (!updatedDialogues) {
                            p.loadDialogues();
                            updatedDialogues = *p.dialogues();
                        }
                        const QByteArray encoded =
                            encodeDialoguePayload(ia, *updatedDialogues, tbl, arc, -1);
                        entryIdx = updatedDialogues->appendEntry(tbl, arc, encoded);
                        appendedDialogueEntry = entryIdx;
                        dialoguesChanged = true;
                    }
                    prog.commands[before].operands[1] = quint32(arc);
                    if (entryIdx >= 0)
                        prog.commands[before].operands[2] = quint32(
                            entryIdx | (tbl == Dialogues::Table::Alternate ? 0x8000 : 0));
                    if (kindId == 0xbfU) {
                        auto &args = prog.commands[before].operands;
                        if (ia.contains("actorSlot")) {
                            const int slot = agentBoundedInt(ia["actorSlot"], "actorSlot", -1, 27);
                            if (slot >= 0) {
                                args[3] = quint32(slot);
                                args[4] = 0;
                                args[5] = 1;
                                args[9] = 0;
                                args[12] = 0;
                            }
                        }
                        if (ia.contains("portrait")) {
                            args[10] = quint32(agentBoundedInt(ia["portrait"], "portrait", 0, 65535));
                            args[11] = quint32(
                                ia.contains("portraitVariant")
                                    ? agentBoundedInt(ia["portraitVariant"], "portraitVariant", 0, 15)
                                    : 0);
                        }
                    }
                    prog = DirectorProgram::decode(prog.encode());
                }
                if (ia.contains("fields"))
                    prog = applyActionFieldEdits(prog, before, ia["fields"].toObject());
                if (ia.contains("waitsForCompletion"))
                    prog = SceneActions::setCompletion(prog, before,
                                                       ia["waitsForCompletion"].toBool());
                sp.replace(sid, prog.source);
            }
            if (o.contains("editAction")) {
                const auto ea = o["editAction"].toObject();
                auto prog = sp.program(sid);
                const int cmd =
                    agentBoundedInt(ea["command"], "command", 0, int(prog.commands.size()) - 1);
                if (ea.contains("fields"))
                    prog = applyActionFieldEdits(prog, cmd, ea["fields"].toObject());
                if (ea.contains("waitsForCompletion"))
                    prog = SceneActions::setCompletion(prog, cmd, ea["waitsForCompletion"].toBool());
                sp.replace(sid, prog.source);
            }
            if (o.contains("moveAction")) {
                const auto ma = o["moveAction"].toObject();
                auto prog = sp.program(sid);
                const int cmd =
                    agentBoundedInt(ma["command"], "command", 0, int(prog.commands.size()) - 1);
                const int before =
                    agentBoundedInt(ma["before"], "before", 0, int(prog.commands.size()));
                prog = SceneActions::move(prog, cmd, before);
                sp.replace(sid, prog.source);
            }
            if (o.contains("removeAction")) {
                auto prog = sp.program(sid);
                const int cmd = agentBoundedInt(o["removeAction"], "removeAction", 0,
                                                int(prog.commands.size()) - 1);
                prog = SceneActions::remove(prog, cmd);
                sp.replace(sid, prog.source);
            }
        }
        if (dialoguesChanged && updatedDialogues)
            p.setDialogues(updatedDialogues->json());
        p.setScenePrograms(sp.json());
        edited = true;
        QJsonObject res{{"updated", true},
                        {"scene", p.scenePrograms()->displayName(sid)},
                        {"commandCount", p.scenePrograms()->program(sid).commands.size()}};
        if (appendedDialogueEntry >= 0)
            res["appendedDialogueEntry"] = appendedDialogueEntry;
        out = res;
        return true;
    }

    if (op == "events") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        const auto &ev = *p.sceneEvents();
        const QString query = o["query"].toString().trimmed();
        const int filterRow =
            o.contains("row") ? agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1)
                              : -1;
        const bool allSites = o["allSites"].toBool(false);
        QJsonArray sitesArr;
        for (auto it = SceneEvents::sites().cbegin(); it != SceneEvents::sites().cend(); ++it) {
            const auto &s = it.value();
            if (filterRow >= 0 && !allSites && s.row != filterRow)
                continue;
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
        if (filterRow >= 0) {
            const int row = filterRow;
            QJsonArray scenKeys;
            for (int k : ev.scenarioKeys(row))
                scenKeys.append(k);
            res["rowInfo"] = QJsonObject{{"row", row},
                                         {"missionName", ev.missionName(row)},
                                         {"scenarioKeys", scenKeys},
                                         {"authoringSupported", EventAuthoring::supported(row)},
                                         {"isWorldMapRow", EventAuthoring::isWorldMapRow(row)},
                                         {"isCampaignGlobalRow", EventAuthoring::isCampaignGlobalRow(row)},
                                         {"customMissionSlot", SceneEvents::customMissionRow(row)}};
            if (o.contains("liftEntry")) {
                const int lGroup = agentBoundedInt(o["liftGroup"], "liftGroup", 0, 5);
                const int lEntry = agentBoundedInt(o["liftEntry"], "liftEntry", 0, 65534);
                const auto lifted = EventLifter::lift(ev.program(row), row, lGroup, lEntry);
                QJsonObject lo{{"ok", lifted.ok}};
                if (lifted.ok) lo["tree"] = lifted.tree;
                else {
                    lo["reason"] = lifted.reason;
                    QJsonArray uArr;
                    for (int off : lifted.unsupportedOffsets) uArr.append(off);
                    lo["unsupportedOffsets"] = uArr;
                }
                res["lifted"] = lo;
            }
        }
        if (o["includeCatalog"].toBool(false)) {
            QJsonObject triggers, conditions, actions;
            const auto trMap = EventAuthoring::triggers();
            for (auto it = trMap.cbegin(); it != trMap.cend(); ++it)
                triggers[QString::number(it.key())] = it.value();
            for (const auto &ct : EventAuthoring::conditionTypes())
                conditions[ct.type] = QJsonObject{{"name", ct.name}, {"group", ct.group}};
            for (const auto &at : EventAuthoring::actionTypes())
                actions[at.type] = QJsonObject{{"name", at.name}, {"group", at.group}};
            res["catalog"] = QJsonObject{
                {"triggers", triggers}, {"conditions", conditions}, {"actions", actions}};
        }
        out = res;
        return true;
    }

    if (op == "event.check") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadScenePrograms();
        p.loadScenarios();
        const auto &ev = *p.sceneEvents();
        const auto &sp = *p.scenePrograms();
        QJsonObject res;
        const bool runDiag = o["diagnostics"].toBool(true);
        if (o.contains("row")) {
            const int row = agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1);
            const auto state = o.contains("state") && o["state"].isObject()
                                   ? EventSimulationState::fromJson(o["state"].toObject())
                                   : EventSimulationState{};
            EventSimulationResult sim;
            if (EventAuthoring::isWorldMapRow(row)) {
                const int loc = agentBoundedInt(o["location"], "location", 0, 53);
                sim = EventSimulator::simulateWorldLocation(p.rom(), ev, row, loc, state);
            } else {
                const int group = o.contains("group") ? agentBoundedInt(o["group"], "group", 0, 5) : 0;
                const int entry = o.contains("entry") ? agentBoundedInt(o["entry"], "entry", 0, 65534) : -1;
                sim = EventSimulator::simulateGroup(p.rom(), ev, row, group, state, entry);
            }
            res["simulation"] = sim.toJson();
        }
        if (runDiag) {
            const int onlyRow = o.contains("row") && !o["allRowsDiagnostics"].toBool(false)
                                    ? agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1)
                                    : -1;
            int templateCount = 556;
            if (p.scenarios() && p.hasClassData()) {
                templateCount = int(p.scenarios()->plan(p.classData()).enemies.size() / 35);
            }
            const auto diags = EventSimulator::diagnostics(p.rom(), ev, sp, templateCount, onlyRow);
            QJsonArray dArr;
            for (const auto &d : diags) dArr.append(d.toJson());
            res["diagnostics"] = dArr;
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
                agentBoundedInt(cm["location"], "location", 1, 40),
                agentBoundedInt(cm["scenarioKey"], "scenarioKey", 1, 255),
                agentReqStr(cm, "name"),
                agentBoundedInt(cm["openingScene"], "openingScene", -1, 65535),
                agentBoundedInt(cm["victoryScene"], "victoryScene", -1, 65535), sp,
                cm.contains("prerequisiteFlag")
                    ? agentBoundedInt(cm["prerequisiteFlag"], "prerequisiteFlag", -1, 1024)
                    : -1);
        }
        if (o.contains("trees")) {
            if (o["trees"].isArray()) {
                if (!o.contains("row"))
                    throw Error("Top-level trees array requires top-level row (or pass trees: {row, trees: [...]})");
                ev.setTrees(agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1),
                            o["trees"].toArray(), sp);
            } else if (o["trees"].isObject()) {
                const auto tr = o["trees"].toObject();
                if (!tr["trees"].isArray())
                    throw Error("trees.trees must be an array");
                const QJsonValue rowVal = tr.contains("row") ? tr["row"] : o["row"];
                ev.setTrees(agentBoundedInt(rowVal, "row", 0, SceneEvents::rowCapacity - 1),
                            tr["trees"].toArray(), sp);
            } else {
                throw Error("trees must be an array (with top-level row) or an object {row, trees: [...]}");
            }
        }
        if (o.contains("trigger")) {
            const auto tg = o["trigger"].toObject();
            if (!tg["trigger"].isObject())
                throw Error("trigger.trigger must be an object");
            ev.setTrigger(agentBoundedInt(tg["row"], "row", 0, SceneEvents::rowCapacity - 1),
                          agentBoundedInt(tg["entry"], "entry", 0, 65534), tg["trigger"].toObject(),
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

    if (op == "campaign.setup") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        const auto cur = NewCampaign::settings(*p.sceneEvents());
        auto view = cur.isEmpty() ? NewCampaign::defaults(p, 1) : cur;
        if (!o["includeSaveBytes"].toBool(false)) {
            QJsonArray slimArmies;
            for (const auto &av : view["armies"].toArray()) {
                auto a = av.toObject();
                a.remove("save");
                slimArmies.append(a);
            }
            view["armies"] = slimArmies;
        }
        if (cur.isEmpty())
            out = QJsonObject{{"initialized", false}, {"defaults", view}};
        else {
            view["initialized"] = true;
            out = view;
        }
        return true;
    }

    if (op == "campaign.setup.set") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadCampaignMap();
        const auto existing = NewCampaign::settings(*p.sceneEvents());
        const bool doInit = o["initialize"].toBool(false);
        if (existing.isEmpty() && !doInit)
            throw Error("campaign.setup.set requires initialize: true to replace active squads, "
                        "deployments, story handlers and event bindings");
        const bool hasLoc = o.contains("location") || o.contains("startingLocation");
        const QJsonValue locVal =
            o.contains("location") ? o["location"] : o["startingLocation"];
        const int defaultLoc =
            hasLoc ? agentBoundedInt(locVal, "location", 1, 40)
            : existing.contains("location") ? existing["location"].toInt(1)
                                            : 1;
        QJsonObject cfg = existing.isEmpty() ? NewCampaign::defaults(p, defaultLoc) : existing;
        if (hasLoc) {
            cfg["location"] = defaultLoc;
            if (!o.contains("locations") && existing.isEmpty())
                cfg["locations"] = QJsonArray{defaultLoc};
        }
        if (o.contains("locations")) {
            if (!o["locations"].isArray())
                throw Error("locations must be an array of 1-based world map node IDs (1..40)");
            QJsonArray locs;
            for (const auto &lv : o["locations"].toArray())
                locs.append(agentBoundedInt(lv, "locations[]", 1, 40));
            cfg["locations"] = locs;
        }
        if (o.contains("clearWorldMap"))
            cfg["keepWorldMap"] = !o["clearWorldMap"].toBool();
        for (const char *boolKey : {"keepWorldMap", "keepScenarioMaps"}) {
            if (o.contains(QLatin1String(boolKey)))
                cfg[QLatin1String(boolKey)] = o[QLatin1String(boolKey)].toBool();
        }
        if (o.contains("excludedBattlefields")) {
            if (!o["excludedBattlefields"].isArray())
                throw Error("excludedBattlefields must be an array");
            QJsonArray ex;
            for (const auto &evVal : o["excludedBattlefields"].toArray())
                ex.append(agentBoundedInt(evVal, "excludedBattlefields[]", 1,
                                          ScenarioResources::keyCount - 1));
            cfg["excludedBattlefields"] = ex;
        }
        if (o.contains("goth") || o.contains("startingGoth")) {
            const QJsonValue gVal = o.contains("goth") ? o["goth"] : o["startingGoth"];
            cfg["goth"] = agentBoundedInt(gVal, "goth", 0, 99999999);
        }
        if (o.contains("chaos"))
            cfg["chaos"] = agentBoundedInt(o["chaos"], "chaos", 0, 100);
        if (o.contains("army"))
            cfg["army"] = agentBoundedInt(o["army"], "army", 0, NewCampaign::armyCapacity - 1);
        if (o.contains("armies")) {
            if (!o["armies"].isArray())
                throw Error("armies must be an array");
            QJsonArray nextArmies;
            for (const auto &av : o["armies"].toArray()) {
                const auto a = av.toObject();
                const int aid =
                    agentBoundedInt(a["id"], "armies[].id", 0, NewCampaign::armyCapacity - 1);
                const QString aname = agentReqStr(a, "name");
                QByteArray sraBytes;
                if (a.contains("saveFile") && !a["saveFile"].toString().isEmpty()) {
                    sraBytes = files.read(a["saveFile"].toString());
                } else if (a.contains("save") && !a["save"].toString().isEmpty()) {
                    sraBytes = QByteArray::fromBase64(a["save"].toString().toLatin1());
                } else if (!existing.isEmpty()) {
                    try {
                        sraBytes = NewCampaign::armyBytes(existing, aid);
                    } catch (const Error &) {
                        sraBytes = SaveDocument::newArmy(p).serialize();
                    }
                } else {
                    sraBytes = SaveDocument::newArmy(p).serialize();
                }
                if (a.contains("slot") || a.contains("saveFile") || a.contains("save")) {
                    auto doc = SaveDocument::open(p.runtimeRom(), sraBytes,
                                                  int(p.records(Table::Classes).size()));
                    doc.selectSlot(a.contains("slot") ? agentBoundedInt(a["slot"], "slot", 0, 1) : 0);
                    sraBytes = doc.serializeStartingArmy();
                }
                nextArmies.append(NewCampaign::army(p, aid, aname, sraBytes));
            }
            cfg["armies"] = nextArmies;
        }
        if (doInit) {
            NewCampaign::initialize(p, cfg);
        } else {
            NewCampaign::configure(p, cfg);
            const bool world = o.contains("keepWorldMap") || o.contains("clearWorldMap");
            const bool scenarios = o.contains("keepScenarioMaps") && !o.contains("excludedBattlefields");
            if (world || scenarios)
                NewCampaign::applyLayoutOptions(p, world, scenarios);
        }
        edited = true;
        QJsonValue refreshed;
        bool dummy = false;
        tryStructuredStoryOp(p, QJsonObject{{"op", "campaign.setup"}}, refreshed, dummy, files);
        out = refreshed;
        return true;
    }

    return false;
}

} // namespace lordly
