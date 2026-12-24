#pragma once
#include "app/event_tree_dialog.h"
#include "engine/event_flow.h"
#include <QSet>
#include <functional>

class QUndoStack;
class QWidget;
namespace lordly {
class Project;
class EventRuleEditService {
  public:
    EventRuleEditService(Project *project, QUndoStack *undo, QWidget *owner, std::function<void()> changed)
        : project_(project), undo_(undo), owner_(owner), changed_(std::move(changed)) {}
    static bool canChangeTrigger(int row, const StoryEvent &event);
    static bool canEditTrigger(int row, const StoryEvent &event);
    void commit(const SceneEvents &, const QString &label = "Edit story event",
                const Project *candidate = nullptr);
    void convertRetailRule(int row, StoryEvent event);
    void replaceRetailRule(int row, StoryEvent event);
    void toggleRetailRule(int row, StoryEvent event);
    void moveCustomRule(int row, const QVector<StoryEvent> &, StoryEvent event, int delta);
    void editWhen(int row, StoryEvent event);
    void editFlags(int row = -1, const QSet<int> &scenarioFlags = {});
    void removeRule(int row, QString id);
    void editTree(int row, StoryEvent selected, QString id, QVector<int> path, int offset, QJsonObject draft);
    void editTreeStep(int row, StoryEvent selected, QString id, QVector<int> path, ChartTreeEdit edit);
    std::function<void(QString)> selectAuthoredRule;
    std::function<void(QString, QVector<int>)> selectAuthoredRuleAt;
    std::function<void(int)> selectOffset;
    std::function<void(QString)> error;
    std::function<void(int, int, QString)> openScene;

  private:
    Project *project_;
    QUndoStack *undo_;
    QWidget *owner_;
    std::function<void()> changed_;
};
} // namespace lordly
