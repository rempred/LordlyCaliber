#include "app/scene_action_edit_service.h"
#include "app/scene_command_editor.h"
#include "app/scene_dialogue_dialog.h"
#include "app/story_edit_command.h"
#include "engine/actor_art.h"
#include "engine/project.h"
#include "engine/scene_ribbons.h"
#include <cmath>

namespace lordly {
void SceneActionEditService::commit(SceneId key, const DirectorProgram &program,
                                    const QString &label, const QString &merge) {
    auto next = *project_->scenePrograms();
    next.replace(key, program.source);
    pushSceneProgramChange(project_, undo_, label, next, merge);
}

void SceneActionEditService::editFields(SceneId key_, const SceneAction &action,
                                        const QVector<SceneFieldEdit> &edits, int *badField) {
    const auto original = project_->scenePrograms()->program(key_);
    const auto program = SceneActions::edit(original, action.command, edits, badField);
    if (action.kind == SceneActionKind::CreateClassActor) {
        const auto &body = program.commands[action.command + 1].operands;
        for (int operand : {1, 5})
            if (body[operand] != original.commands[action.command + 1].operands[operand] &&
                body[operand] >= quint32(project_->records(Table::Classes).size()))
                throw Error("Choose a class that exists in the current project.");
    }
    const auto opcode = program.commands[action.command].opcode;
    const bool extendedCreate =
        opcode == 0x63 && program.commands[action.command].operands[9] == quint32(-1);
    if (opcode == 0x46 || extendedCreate || opcode == 0x64) {
        const auto &args = program.commands[action.command].operands;
        const auto &prior = original.commands[action.command].operands;
        const bool ordinary = opcode == 0x46;
        const bool create = ordinary || extendedCreate;
        const bool changedPose =
            args[1] != prior[1] || args[2] != prior[2] || (ordinary && args[3] != prior[3]);
        if (changedPose && qint32(args[1]) >= 0) {
            const auto art = ActorArt::load(project_->rom(), int(args[1]));
            if (qint32(args[2]) >= 0 &&
                art.resolve(qint16(args[2]), ordinary ? int(args[3]) : 0) < 0)
                throw Error("Choose an animation and facing present in this art bank.");
        }
        if (create && (args[4] != prior[4] || args[5] != prior[5]) && args[4] == 0xffffffffU &&
            args[5] == 0xffffffffU)
            throw Error("A new sprite cannot inherit both starting coordinates; set X or Y.");
    }
    if (opcode == 0x63) {
        const auto &args = program.commands[action.command].operands;
        const auto &prior = original.commands[action.command].operands;
        if ((args[7] != prior[7] || args[8] != prior[8]) && args[8] != quint32(-1) &&
            (args[7] & 0xffffff00U) != 0x08880000U && (args[8] & 0xffffff00U) != 0x08880000U)
            SceneRibbons(project_->rom()).validateRotationSource(qint32(args[7]), qint32(args[8]));
    }
    if (opcode == 0x49 || opcode == 0x4a) {
        const auto &args = program.commands[action.command].operands;
        const auto &prior = original.commands[action.command].operands;
        const auto symbolic = [](quint32 value) { return (value & 0xffffff00U) == 0x08880000U; };
        if (opcode == 0x49 && (args[1] != prior[1] || args[2] != prior[2] || args[4] != prior[4]) &&
            !symbolic(args[1]) && !symbolic(args[2])) {
            const auto count =
                SceneRibbons(project_->rom()).sourcePointCount(qint32(args[1]), qint32(args[2]));
            if (!symbolic(args[4]) && qint32(args[4]) >= count)
                throw Error(
                    QString("This path has %1 points; choose -1 or a point from 0 through %2.")
                        .arg(count)
                        .arg(count - 1));
            for (int i = action.command + 1; i < program.commands.size(); ++i) {
                const auto &endpoint = program.commands[i];
                if (endpoint.opcode == 0x4a && !symbolic(endpoint.operands[2]) &&
                    qint32(endpoint.operands[2]) >= count &&
                    SceneActions::ribbonConstructor(program, i, endpoint.operands[0]) ==
                        action.command)
                    throw Error(QString("The endpoint at word %1 uses point %2, beyond this path's "
                                        "last point %3. Change that endpoint first.")
                                    .arg(endpoint.word)
                                    .arg(endpoint.operands[2])
                                    .arg(count - 1));
            }
        } else if (opcode == 0x4a && (args[0] != prior[0] || args[2] != prior[2]) &&
                   !symbolic(args[2]) && qint32(args[2]) >= 0) {
            const auto source = SceneActions::ribbonSource(program, action.command, args[0]);
            const int count =
                source
                    ? SceneRibbons(project_->rom()).sourcePointCount(source->first, source->second)
                    : 2;
            if (qint32(args[2]) >= count)
                throw Error(
                    source ? QString("This path has %1 points; the last point is %2.")
                                 .arg(count)
                                 .arg(count - 1)
                           : "The path is chosen outside this action section. Only points 0 and 1 "
                             "are guaranteed here; its full source remains available in "
                             "Raw commands.");
        }
    }

    commit(key_, program, "Edit " + action.name.toLower(),
           QString("action/%1/%2").arg(key_.label()).arg(action.command));
}

void SceneActionEditService::createFlag(SceneId key, int command, int field, const QString &name) {
    auto events = *project_->sceneEvents();
    const int flag = events.createFlag(name);
    auto scenes = *project_->scenePrograms();
    scenes.replace(
        key, SceneActions::edit(scenes.program(key), command, field, QString::number(flag)).source);
    auto candidate = *project_;
    candidate.setSceneEvents(events.json());
    candidate.setScenePrograms(scenes.json());
    StoryEditCommand::commit(project_, undo_, events, "Create cutscene story flag", &candidate);
}

void SceneActionEditService::saveDialogue(SceneId key_, DirectorProgram program, int at,
                                          bool create, bool choice,
                                          const SceneDialogueResult &result, const QString &label) {
    const auto &draft = *result.draft;
    const auto table = !create && (result.entry & 0x8000) ? Dialogues::Table::Alternate
                                                          : Dialogues::Table::Primary;
    const int archive = result.archive;
    int entry = result.entry & 0x3fff;
    auto dialogues = *project_->dialogues();
    if (create || result.independent) {
        entry = dialogues.appendEntry(table, archive, result.text);
        if (entry > 0x3fff)
            throw Error("This dialogue archive has no remaining entry IDs.");
        auto &args = program.commands[at].operands;
        args[2] = (args[2] & ~0x3fffU) | quint32(entry);
    } else if (dialogues.entry(table, archive, entry) != result.text) {
        dialogues.setEntry(table, archive, entry, result.text);
        if (draft.mode == SceneDialogueDraft::Mode::Spoken)
            program = SceneActions::upgradeDialogueExit(program, at);
    }
    if (draft.actor != -2) {
        const int slot = draft.actor;
        auto &args = program.commands[at].operands;
        if (slot >= 0) {
            args[3] = quint32(slot);
            args[4] = 0;
            args[5] = 1;
            if (draft.side >= 0)
                args[7] = quint32(draft.side);
            args[8] = draft.mirror ? 1U : 0U;
            args[9] = quint32(draft.pointer >= 0 ? draft.pointer : 0);
            args[12] = 0;
        } else if (!create) {
            args[4] = 7;
            args[5] = 160;
            args[9] = 1;
            args[12] = 1;
        }
    }
    if (draft.portrait != -2) {
        program.commands[at].operands[10] = quint32(draft.portrait);
        program.commands[at].operands[11] = quint32(draft.variant);
        program.commands[at].operands[8] = draft.mirror ? 1U : 0U;

    } else if (result.appearanceChanged && (!choice || !create)) {
        program.commands[at].operands[11] = quint32(draft.variant);
        program.commands[at].operands[8] = draft.mirror ? 1U : 0U;
    }
    program = DirectorProgram::decode(program.encode());
    auto scenes = *project_->scenePrograms();
    scenes.replace(key_, program.source);
    auto validation = *project_;
    validation.setDialogues(dialogues.json());
    validation.setScenePrograms(scenes.json());

    StoryEditCommand::commit(project_, undo_, *project_->sceneEvents(), label, &validation);
}

TimedSceneEdit SceneActionEditService::restructure(const DirectorProgram &source,
                                                   const SceneAction &action, int destination,
                                                   bool remove) {
    if (remove)
        return {SceneActions::remove(source, action.command), action.command};
    auto program = SceneActions::move(source, action.command, destination);
    return {std::move(program),
            destination > action.command ? destination - action.commandCount : destination};
}

DirectorProgram SceneActionEditService::applyPosition(const DirectorProgram &program,
                                                      const SceneAction &action,
                                                      SceneVector position) {
    const int command = action.command;
    const auto opcode = program.commands[command].opcode;
    if (opcode != 7 && opcode != 3 && opcode != 0x14)
        throw Error("Select a placement or movement action.");
    const int x = opcode == 7 ? 3 : 4, z = opcode == 7 ? 4 : 6;
    QVector<SceneFieldEdit> edits;
    for (int i = 0; i < action.fields.size(); ++i) {
        const auto &field = action.fields[i];
        if (!field.commandOffset && (field.operand == x || field.operand == z))
            edits << SceneFieldEdit{
                i, QString::number(field.operand == x ? position.x : position.z, 'f', 3)};
    }
    return SceneActions::edit(program, command, edits);
}

TimedSceneEdit ScenePlacement::actor(int slot, SceneVector position) const {
    auto edit = placeSceneActorAtTime(program, times, tick, slot, position, move ? duration : 0);
    if (move && wait)
        edit.program = SceneActions::setCompletion(edit.program, edit.command, true);

    return edit;
}
TimedSceneEdit ScenePlacement::asset(bool sprite, int bank, int animation, int facing,
                                     SceneVector position, int variant, int &slot) const {
    auto edit = insertSceneActionAtTime(program, times, tick, sprite ? 0x46 : 0x14);
    auto &args = edit.program.commands[edit.command].operands;
    if (slot < 0)
        slot = int(args[0]);
    args[0] = quint32(slot);
    args[1] = bank;
    args[2] = animation;
    args[3] = facing;
    args[8] = variant;
    args[4] = quint32(qint32(std::round(position.x * (sprite ? 1 : 1000))));
    args[5] = quint32(qint32(std::round(position.y * (sprite ? 1 : 1000))));
    if (!sprite)
        args[6] = quint32(qint32(std::round(position.z * 1000)));
    const bool sentinel = sprite && args[4] == quint32(-1) && args[5] == quint32(-1);
    if (sentinel)
        args[4] = args[5] = 0;
    if (!sprite && edit.program.resourceClass() == 5) {
        bool hasLaterChannel = false;
        int priorChannel = -1, priorScale = -1, priorOpacity = -1;
        for (int ci = 0; ci < edit.program.commands.size(); ++ci) {
            const auto &cmd = edit.program.commands[ci];
            if (cmd.operands.size() != 2)
                continue;
            const bool matchesSlot =
                cmd.operands[0] == 0xffffffffU || qint32(cmd.operands[0]) == slot;
            if (!matchesSlot)
                continue;
            if (ci > edit.command && cmd.opcode == 0x1c)
                hasLaterChannel = true;
            if (ci < edit.command) {
                if (cmd.opcode == 0x1c)
                    priorChannel = int(cmd.operands[1]);
                else if (cmd.opcode == 0x1d)
                    priorScale = int(cmd.operands[1]);
                else if (cmd.opcode == 0x48)
                    priorOpacity = int(cmd.operands[1]);
            }
        }
        int extraAt = edit.command + 1;
        if (!hasLaterChannel && priorChannel >= 0)
            edit.program.commands.insert(extraAt++,
                                         {0, 0x1c, {quint32(slot), quint32(priorChannel)}});
        if (!hasLaterChannel && priorScale > 0)
            edit.program.commands.insert(extraAt++,
                                         {0, 0x1d, {quint32(slot), quint32(priorScale)}});
        if (!hasLaterChannel && priorOpacity > 0)
            edit.program.commands.insert(extraAt++,
                                         {0, 0x48, {quint32(slot), quint32(priorOpacity)}});
    }
    edit.program = DirectorProgram::decode(edit.program.encode());
    if (sentinel) {
        edit.program =
            SceneActions::insert(edit.program, edit.command + 1, SceneActions::PlaceSprite);

        edit.program = SceneActions::edit(edit.program, edit.command + 1,
                                          {{0, QString::number(slot)}, {1, "-1"}, {2, "-1"}});
    }
    return edit;
}
TimedSceneEdit ScenePlacement::sprite(int slot, SceneVector position) const {
    auto edit = insertSceneActionAtTime(program, times, tick,
                                        move ? SceneActions::MoveSprite : SceneActions::PlaceSprite,
                                        duration);

    edit.program = SceneActions::edit(edit.program, edit.command,
                                      {{0, QString::number(slot)},
                                       {1, QString::number(qRound(position.x))},
                                       {2, QString::number(qRound(position.y))}});
    if (move && wait) {
        edit.program =
            SceneActions::insert(edit.program, edit.command + 3, SceneActions::WaitSprite);
        edit.program = SceneActions::edit(edit.program, edit.command + 3, 0, QString::number(slot));
    }

    return edit;
}
TimedSceneEdit ScenePlacement::objectKey(bool sprite, int slot, int bank, int animation, int facing,
                                         const QByteArray &record, int variant) const {
    if (slot < 0 || record.isEmpty())
        throw Error("Select an Actor or sprite in the scene first.");
    auto edit = insertSceneActionAtTime(program, times, tick, sprite ? 0x46 : 3);
    if (sprite)
        edit.program.commands[edit.command].operands = {
            quint32(slot),    quint32(bank),     quint32(animation),
            quint32(facing),  u32(record, 0x24), 0U - u32(record, 0x28),
            u8(record, 0x4a), u16(record, 0x48), variant < 0 ? u8(record, 0x4c) : quint32(variant)};
    else
        edit.program.commands[edit.command].operands = {quint32(slot),
                                                        quint32(bank),
                                                        quint32(animation),
                                                        quint32(facing),
                                                        quint32(-1000),
                                                        quint32(-1000),
                                                        0,
                                                        quint32(variant)};
    edit.program = DirectorProgram::decode(edit.program.encode());

    return edit;
}
TimedSceneEdit ScenePlacement::bodyPose(int slot, int primaryClass, int bodyFlags, int pose,
                                        const QByteArray &record) const {
    if (slot < 0 || record.isEmpty())
        throw Error("Select a class Actor in the scene first.");
    auto edit = insertSceneActionAtTime(program, times, tick, 3);
    const int curPrimary = qint32(u32(record, 0xe8));
    const int curSecondary = qint32(u32(record, 0xec));
    edit.program.commands[edit.command].opcode = 0x2a;
    edit.program.commands[edit.command].operands = {
        quint32(slot),
        primaryClass == curPrimary ? quint32(-1) : quint32(primaryClass),
        quint32(pose),
        quint32(bodyFlags & 1),
        quint32((bodyFlags >> 1) & 1),
        primaryClass == curSecondary ? quint32(-1) : quint32(primaryClass)};
    edit.program = DirectorProgram::decode(edit.program.encode());

    return edit;
}
} // namespace lordly
