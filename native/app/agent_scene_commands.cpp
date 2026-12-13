#include "app/agent_dialogue.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include "engine/scene_actions.h"

namespace lordly {
namespace {
SceneId parseSceneTarget(const Project &p, const QJsonObject &o) {
    if (o.contains("authoredId") && !o["authoredId"].toString().isEmpty())
        return SceneId::authored(o["authoredId"].toString());
    if (!o.contains("selector"))
        throw Error("Expected selector (integer) or authoredId (string)");
    const auto &directors = p.scenePrograms()->original();
    const int sel =
        agentBoundedInt(o["selector"], "selector", 0,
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
        static const QMap<QString, quint32> aliases{{"choice", SceneActions::Choice},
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
        const auto found =
            std::find_if(actions.cbegin(), actions.cend(), [actionCommand](const SceneAction &a) {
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
        const QString valStr =
            it.value().isString() ? it.value().toString()
            : it.value().isBool()
                ? (it.value().toBool() ? QStringLiteral("1") : QStringLiteral("0"))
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

QJsonValue sceneCommands(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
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
            const bool isMod = isAuthored || sp.plan().contains(sid.nativeKey) ||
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
                grammar.append(QJsonObject{{"opcode", qint64(it->opcode)},
                                           {"name", it->name},
                                           {"words", it->words},
                                           {"operands", QJsonArray::fromStringList(it->operands)},
                                           {"description", it->description}});
            }
            QJsonArray avail;
            for (int sel : sp.availableSelectors())
                avail.append(sel);
            return QJsonObject{
                {"scenes", rows}, {"availableSelectors", avail}, {"grammar", grammar}};
        }
        return rows;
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
        return res;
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
                sp.removeCommand(sid,
                                 agentBoundedInt(o["removeCommand"], "removeCommand", 0, 100000));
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
                        throw Error(
                            QString("Dialogue archive %1 has no resource in this table").arg(arc));
                    int entryIdx =
                        ia.contains("entry") ? agentBoundedInt(ia["entry"], "entry", 0, 16383) : -1;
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
                        prog.commands[before].operands[2] =
                            quint32(entryIdx | (tbl == Dialogues::Table::Alternate ? 0x8000 : 0));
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
                            args[10] =
                                quint32(agentBoundedInt(ia["portrait"], "portrait", 0, 65535));
                            args[11] = quint32(ia.contains("portraitVariant")
                                                   ? agentBoundedInt(ia["portraitVariant"],
                                                                     "portraitVariant", 0, 15)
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
                    prog =
                        SceneActions::setCompletion(prog, cmd, ea["waitsForCompletion"].toBool());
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
        return res;
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerSceneOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentPagination scenePage{AgentPagination::Slice, "scenes"};

    registry.add(
        "scenes", sceneCommands, readOnly, scenePage,
        "list retail and authored cutscene scripts, selectors and optional Director grammar",
        {{"query", text()}, {"modifiedOnly", type("boolean")}, {"includeGrammar", type("boolean")}},
        {}, either({list(object()), object()}), {},
        "Lists retail and authored scenes. Supports page even when includeGrammar:true.");
    registry.add(
        "scene", sceneCommands, readOnly, noPage,
        "selector or authoredId; inspect project cutscene commands with operand roles and "
        "descriptions",
        {{"selector", intOrHex()}, {"authoredId", text()}, {"includeActions", type("boolean")}}, {},
        shape({{"name", text()},
               {"selector", number()},
               {"resourceKey", number()},
               {"commands", list(object())},
               {"actions", list(object())},
               {"choices", list(object())},
               {"positions", list(object())},
               {"actionKinds", list(object())}},
              {"name", "selector", "resourceKey", "commands"}),
        {{"selector", 0}, {"includeActions", true}},
        "Pass selector (integer) or authoredId (string). Set includeActions:true to inspect "
        "high-level Cutscene Editor steps, choice branch ranges, and valid insertion positions.");
    const auto rawCmdItem =
        strictShape({{"opcode", intOrHex()}, {"operands", list(intOrHex())}}, {"opcode"});
    const auto insertActionSchema = strictShape({{"before", intOrHex()},
                                                 {"kind", either({intOrHex(), text()})},
                                                 {"ticks", intOrHex()},
                                                 {"archive", intOrHex()},
                                                 {"table", options({"primary", "alternate"})},
                                                 {"entry", intOrHex()},
                                                 {"speaker", text()},
                                                 {"text", text()},
                                                 {"option1", text()},
                                                 {"option2", text()},
                                                 {"source", text()},
                                                 {"rawHex", text()},
                                                 {"actorSlot", intOrHex()},
                                                 {"portrait", intOrHex()},
                                                 {"portraitVariant", intOrHex()},
                                                 {"fields", object()},
                                                 {"waitsForCompletion", type("boolean")}},
                                                {"before", "kind"});
    const auto editActionSchema = strictShape(
        {{"command", intOrHex()}, {"fields", object()}, {"waitsForCompletion", type("boolean")}},
        {"command"});
    registry.add(
        "scene.set", sceneCommands, writesProject, noPage,
        "update cutscene command operands, insert/remove commands or restore a scene",
        {{"selector", intOrHex()},
         {"authoredId", text()},
         {"setOperand",
          strictShape({{"command", intOrHex()}, {"operand", intOrHex()}, {"value", intOrHex()}},
                      {"command", "operand", "value"})},
         {"insertCommand",
          strictShape({{"before", intOrHex()}, {"opcode", intOrHex()}}, {"before", "opcode"})},
         {"insertCommands", strictShape({{"before", intOrHex()}, {"commands", list(rawCmdItem)}},
                                        {"before", "commands"})},
         {"removeCommand", intOrHex()},
         {"insertAction", insertActionSchema},
         {"editAction", editActionSchema},
         {"moveAction",
          strictShape({{"command", intOrHex()}, {"before", intOrHex()}}, {"command", "before"})},
         {"removeAction", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(),
        {{"selector", 0},
         {"setOperand", QJsonObject{{"command", 0}, {"operand", 0}, {"value", 1}}}},
        "Supports both low-level Director command edits (setOperand, insertCommand, insertCommands, "
        "removeCommand) and high-level Cutscene Editor step authoring (insertAction, editAction, "
        "moveAction, removeAction). On cloned retail scenes, actions inside retail branches with "
        "uncertain timer/counter state or separate dialogue control layouts must be cleared via "
        "removeCommand (in reverse index order) while keeping a Wait/yield barrier, then authored "
        "via insertAction after that barrier.");
}
} // namespace lordly
