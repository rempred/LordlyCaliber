#include "engine/scene_insertion_planner.h"
#include "engine/scene_timed_authoring.h"

namespace lordly {
SceneInsertionPlan SceneInsertionPlanner::plan(const DirectorProgram &source, quint32 kind,
                                               SceneInsertionTarget target,
                                               const QMap<int, int> &times, int playhead,
                                               const QMap<int, QString> &branchLabels) {
    SceneInsertionPlan result;
    result.kind = kind;
    result.timed = target.where == SceneDestination::Playhead;
    int &at = result.resolvedDestination;
    try {
        if (result.timed) {
            result.updateTick = playhead;
            auto edit = insertSceneActionAtTime(source, times, playhead, kind);
            at = edit.command;
            result.program = std::move(edit.program);
        } else {
            if (target.where == SceneDestination::Boundary) {
                at = target.command;
            } else if (target.where == SceneDestination::FirstAnswer ||
                       target.where == SceneDestination::SecondAnswer) {
                for (const auto &choice : SceneActions::choices(source))
                    if (choice.command == target.command || choice.option(target.command))
                        at = target.where == SceneDestination::FirstAnswer ? choice.firstEnd
                                                                           : choice.secondEnd;
            } else {
                for (const auto &action : SceneActions::inspect(source))
                    if (action.command == target.command) {
                        at = action.command;
                        if (target.where == SceneDestination::After)
                            at += action.commandCount;
                        break;
                    }
            }
            if (at < 0 || at >= source.commands.size())
                throw Error("Select an editable step or branch destination first.");
            result.updateTick = times.value(source.commands[at].word, -1);
        }
        for (const auto &choice : SceneActions::choices(source)) {
            const int option = choice.option(at);
            if (option)
                result.branchLabel =
                    branchLabels.value(option == 1 ? choice.firstEnd : choice.secondEnd,
                                       QString("Option %1").arg(option));
        }
        // Prepare the actual edit. Slot allocation, control flow and image ordering are
        // checked by the same engine operations that produce the program we will apply.
        if (!result.timed)
            result.program = SceneActions::insert(source, at, kind);
        result.eligible = true;
    } catch (const std::exception &error) {
        result.explanation = QString::fromUtf8(error.what());
    }
    return result;
}
} // namespace lordly
