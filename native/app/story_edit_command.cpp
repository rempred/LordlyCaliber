#include "app/story_edit_command.h"
#include "engine/campaign_map.h"
#include "engine/dialogues.h"
#include "engine/project.h"
#include "engine/scene_events.h"
#include "engine/scene_programs.h"
#include "engine/scenarios.h"
#include <QUndoStack>
#include <memory>
#include <utility>

namespace lordly {
StoryEditCommand::StoryEditCommand(Project *project, const SceneEvents &events, const QString &label,
                                   const Project *candidate)
    : DomainUndoCommand(label, {}), project_(project) {
    before_.events = project->sceneEvents()->json();
    after_.events = events.json();
    if (before_.events != after_.events)
        changes_.domains |= Domain::Events;
    const Project &source = candidate ? *candidate : *project;
    events.validate(*source.scenePrograms());
    if (!candidate)
        return;

    auto original = *project;
    auto capture = [this](auto member, const QJsonObject &before, const QJsonObject &after) {
        if (before != after) {
            before_.*member = before;
            after_.*member = after;
        }
    };
    capture(&State::scenes, original.scenePrograms()->json(), candidate->scenePrograms()->json());
    if (candidate->dialogues()) {
        original.loadDialogues();
        capture(&State::dialogues, original.dialogues()->json(), candidate->dialogues()->json());
    }
    if (candidate->scenarios()) {
        original.loadScenarios();
        capture(&State::scenarios, original.scenarios()->json(), candidate->scenarios()->json());
    }
    if (candidate->campaignMap()) {
        original.loadCampaignMap();
        capture(&State::map, original.campaignMap()->json(), candidate->campaignMap()->json());
    }
    if (after_.scenes) changes_.domains |= Domain::Scenes;
    if (after_.dialogues) changes_.domains |= Domain::Dialogue;
    if (after_.scenarios) changes_.domains |= Domain::Scenarios;
    if (after_.map) changes_.domains |= Domain::WorldMap;
    candidate->scenePrograms()->validateReferences(
        candidate->rom(), candidate->dialogues() ? &*candidate->dialogues() : nullptr);
}

void StoryEditCommand::commit(Project *project, QUndoStack *undo, const SceneEvents &events,
                              const QString &label, const Project *candidate) {
    std::unique_ptr<StoryEditCommand> command(new StoryEditCommand(project, events, label, candidate));
    if (command->before_ == command->after_)
        return;
    if (undo)
        undo->push(command.release());
    else
        command->redo();
}

void StoryEditCommand::apply(const State &state, bool undoing) {
    if (!state.scenes && !state.dialogues && !state.scenarios && !state.map) {
        project_->setSceneEvents(state.events);
        return;
    }
    auto next = *project_;
    // Drop references before removing their targets. Install targets first on redo.
    if (undoing)
        next.setSceneEvents(state.events);
    if (!undoing && state.dialogues)
        next.setDialogues(*state.dialogues);
    if (state.scenes)
        next.setScenePrograms(*state.scenes);
    if (undoing && state.dialogues)
        next.setDialogues(*state.dialogues);
    if (!undoing)
        next.setSceneEvents(state.events);
    if (state.scenarios)
        next.setScenarios(*state.scenarios);
    if (state.map)
        next.setCampaignMap(*state.map);
    *project_ = std::move(next);
}

void StoryEditCommand::undo() { apply(before_, true); }
void StoryEditCommand::redo() { apply(after_, false); }
} // namespace lordly
