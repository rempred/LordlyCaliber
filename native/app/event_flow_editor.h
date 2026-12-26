#pragma once
#include "app/event_rule_edit_service.h"
#include "app/event_selection_controller.h"
#include "engine/project.h"
#include <QWidget>
#include <functional>
class QListWidget;
class QComboBox;
class QLineEdit;
class QScrollArea;
class QLabel;
class QPushButton;
class QStackedWidget;
class QUndoStack;
class QFormLayout;
class QFrame;
class QSplitter;
class QVBoxLayout;
namespace lordly {
class EventTriggerBoard;
class EventRuleInspector;
class WorldArrivalBoard;
class EventFlowEditor : public QWidget {
  public:
    EventFlowEditor(Project *, QUndoStack *, std::function<void()>, QWidget *parent = nullptr);
    void setRow(int, int entry = -1, int worldLocation = -1);
    void selectOffset(int);
    void selectAuthoredRule(QString id, QVector<int> path = {});
    const EventSelection &selection() const { return selection_.current(); }
    int selectedEventIndex() const { return selection_.index(); }
    QString selectedTitle() const {
        return selection_.index() < 0 ? QString{} : model_.at(selection_.index()).summary.title;
    }
    void setBrowser(QWidget *);
    void setSecondaryView(QWidget *);
    void setSingleScenarioMode(bool single);
    std::function<void(const EventSelection &)> selectionChanged;
    int selectedOffset() const;
    void editTree(QString id = {}, QVector<int> path = {}, int offset = -1, QJsonObject draft = {});
    std::function<void(int)> rawInstructions;
    std::function<void(int selector, int row, int requestOffset)> editCutscene;
    std::function<void(int selector, int row, int requestOffset, const QString &authoredId)> editCutsceneWithRule;
    std::function<void(int)> openEventProgram;
    std::function<void(int, int)> openEventInstruction;
    std::function<void(int)> openWorldEntryRules;

  private:
    void renderSelection();
    void filter(bool selectFirst = true);
    void rebuildBoard(int row);
    void updateSharedRuleBar();
    void showDecisions();
    void showTemplatesDialog();
    void showCopyFromScenarioDialog();
    void showCopyRuleMenu(int eventIndex);
    int resolveScenarioBattlefield(int row) const;
    int resolveScenarioLocation(int row) const;
    QVector<QPair<int, QString>> supportedScenarioChoices() const;
    Project *project_;
    EventRuleEditService edits_;
    int returnMissionRow_ = -1;
    int entryFilter_ = -1;
    QVector<StoryEvent> events_;
    EventRowPresentationModel model_;
    EventSelectionController selection_{events_, model_};
    bool inspecting_ = false;
    QVBoxLayout *browser_ = nullptr;
    QFrame *navPanel_ = nullptr;
    QSplitter *split_ = nullptr;
    QWidget *rulesActionBar_ = nullptr;
    QWidget *rulesDivider_ = nullptr;
    QWidget *secondary_ = nullptr;
    EventRuleInspector *inspector_ = nullptr;
    QVector<PlayerDecision> decisions_;
    QByteArray program_;
    QWidget *sharedRuleBar_ = nullptr;
    QLabel *sharedRuleLabel_ = nullptr;
    QPushButton *sharedRuleButton_ = nullptr;
    QStackedWidget *leftStack_ = nullptr;
    EventTriggerBoard *triggerBoard_ = nullptr;
    WorldArrivalBoard *worldBoard_ = nullptr;
    QPushButton *addRuleBtn_ = nullptr;
    QPushButton *addCutsceneBtn_ = nullptr;
    QPushButton *boardModeBtn_ = nullptr;
    QPushButton *templatesBtn_ = nullptr;
    QPushButton *copyScenarioBtn_ = nullptr;
    bool listMode_ = false;
    bool singleScenarioMode_ = false;
    QListWidget *list_;
    QComboBox *triggerFilter_;
    QLineEdit *search_;
    QLabel *notice_;
};
} // namespace lordly
