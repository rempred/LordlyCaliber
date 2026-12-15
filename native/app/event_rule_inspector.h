#pragma once
#include "app/event_selection_controller.h"
#include <QScrollArea>

class QFormLayout;
class QGroupBox;
class QPushButton;
class QVBoxLayout;
namespace lordly {
class Project;
class EventFlowEditor;
class EventRuleEditService;
class EventRuleInspector final : public QScrollArea {
    Q_OBJECT
  public:
    EventRuleInspector(EventFlowEditor &, Project *, EventRuleEditService &);
    void display(const EventSelection &, const QVector<StoryEvent> &, const EventRulePresentation *,
                 const QByteArray &program, bool hasDecisions);
    void editChartStep(int row, int offset, QWidget *owner);
    const EventSelection &selection() const { return selection_; }
    std::function<void(int, QVector<int>)> focusStep;
    std::function<void()> showDecisions;

  private:
    void showMissionEnd(QVBoxLayout *);
    bool showGatedRule(QVBoxLayout *, const StoryEvent &, bool liftable);
    QVector<QPushButton *> gateControls(const StoryAction &, int group);
    void showAuthored(QVBoxLayout *, const StoryEvent &, const EventRulePresentation &);
    void showRetail(QVBoxLayout *, const StoryEvent &, bool liftable);
    void addRetailRuleBar(QVBoxLayout *, const StoryEvent &, bool liftable);
    void addRetailStructuralActions(QFormLayout *, const StoryEvent &, bool liftable, const QString &actionVerb);
    void addField(QFormLayout *, StoryField);
    void addCondition(QFormLayout *, const StoryCondition &);
    void change(StoryField, int);
    QString destination(int) const;
    EventFlowEditor &host_;
    Project *project_;
    EventRuleEditService &edits_;
    EventSelection selection_;
    QVector<StoryEvent> events_;
    QByteArray program_;
    bool hasDecisions_ = false;
    SceneEvents *chartDraft_ = nullptr;
};
} // namespace lordly
