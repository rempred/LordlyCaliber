#pragma once

#include <QJsonObject>
#include <QString>
#include "app/content_refresh.h"
#include <optional>

class QUndoStack;

namespace lordly {
class Project;
class SceneEvents;

class StoryEditCommand final : public DomainUndoCommand {
  public:
    static void commit(Project *, QUndoStack *, const SceneEvents &,
                       const QString &label = QStringLiteral("Edit story event"),
                       const Project *candidate = nullptr);
    void undo() override;
    void redo() override;

  private:
    struct State {
        QJsonObject events;
        std::optional<QJsonObject> scenes, dialogues, scenarios, map;
        bool operator==(const State &) const = default;
    };
    StoryEditCommand(Project *, const SceneEvents &, const QString &, const Project *);
    void apply(const State &, bool undoing);
    Project *project_;
    State before_, after_;
};
} // namespace lordly
