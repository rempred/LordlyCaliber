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
    struct RetailGateInfo {
        int pc = -1;
        bool reversed = false;
    };
    void showMissionEnd(QVBoxLayout *);
    bool showGatedRule(QVBoxLayout *, const StoryEvent &, bool liftable);
    RetailGateInfo retailGateForAction(const StoryAction &) const;
    void addRetailModeControl(QFormLayout *, int gatePc, bool reversed, const QJsonObject &existingGate);
    bool addRetailSkipControl(QFormLayout *, const StoryAction &);
    void addWorldChainsUi(QFormLayout *, const StoryAction &);
    QVector<QPushButton *> worldEntryButtons(const StoryAction &);
    QVector<QPushButton *> gateControls(const StoryAction &, int group);
    void showAuthored(QVBoxLayout *, const StoryEvent &, const EventRulePresentation &);
    void showRetail(QVBoxLayout *, const StoryEvent &, bool liftable);
    void addRetailRuleBar(QVBoxLayout *, const StoryEvent &, bool liftable);
    void addRetailStructuralActions(QFormLayout *, const StoryEvent &, bool liftable, const QString &actionVerb);
    void addField(QFormLayout *, StoryField, const RetailGateInfo &gate = {}, int flagStateValue = -1,
                  bool disabled = false);
    void addCondition(QFormLayout *, const StoryCondition &, const RetailGateInfo &gate = {});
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
