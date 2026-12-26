#pragma once
#include "engine/project.h"
#include "engine/event_context.h"
#include <QMap>
#include <QPair>
#include <QString>
#include <QWidget>
#include <functional>
#include <memory>
class QUndoStack;
class QComboBox;
class QCheckBox;
class QLineEdit;
class QTreeWidget;
class QLabel;
class QPushButton;
class QFormLayout;
class QTreeWidgetItem;

class QTabBar;
class QGroupBox;
class QFrame;
class QHBoxLayout;
namespace lordly {
class PendingEdits;
class EventFlowEditor;
struct EventSelection;
class ScenarioEventEditor : public QWidget {
  public:
    ScenarioEventEditor(Project *, QUndoStack *, std::function<void()>, QWidget *parent = nullptr);
    void selectScenario(int key);
    void selectLocation(int location);
    void showAllRows();
    void setSingleScenarioMode(bool single);
    QComboBox *programPicker() const { return rows_; }
    const EventSelection &eventSelection() const;
    int selectedEventIndex() const;
    void selectEventRow(int row, int offset = -1);
    void selectEventRule(int row, int offset = -1, QString authoredId = {});
    void openTownCutsceneDraft(int siteTarget, const QString &siteName);
    void setRawInstructions(bool);
    void setCreateScenario(std::function<void(int)>);
    std::function<void(int selector,int row,int requestOffset)> editCutscene;
    std::function<void(int selector,int row,int requestOffset,const QString &authoredId)> editCutsceneWithRule;
    std::function<void(int)> openWorldEntryRules;
  protected:
    void showEvent(QShowEvent *) override;
  private:
    void refresh();
    void refreshContext();
    void populatePrograms(int preferredRow = -1);
    int selectedEntry() const;
    void showRow();
    void syncSelection(const EventSelection &);
    void updateView();
    void selectStep();
    void showParameters(QTreeWidgetItem *);
    void clearParameters();
    void apply();
    void rememberDraft();
    SceneEvents draftCandidate();
    bool applyDrafts();
    void applyDraftTo(SceneEvents &, QPair<int, int>);
    struct Draft { int flag, baseFlag; bool value, baseValue; QString text; };
    QMap<QPair<int, int>, Draft> drafts_;
    QPair<int, int> selection_{-1, -1};
    PendingEdits *pending_ = nullptr;
    void commit(const SceneEvents &, const QString &, const Project *candidate = nullptr);
    void restoreInstructions(bool selectedOnly);
    void resetProgram();
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    int scenario_ = -1;
    int location_ = 6;
    bool loading_ = false;
    bool allRows_ = false;
    bool singleScenarioMode_ = false;
    QComboBox *rows_, *flags_, *action_;
    QComboBox *locations_;
    QLabel *locationLabel_;
    QLineEdit *programSearch_ = nullptr;
    QPushButton *createScenario_;
    QPushButton *graduationOath_ = nullptr;
    std::function<void(int)> createScenarioCallback_;
    QTabBar *scopeTabs_ = nullptr;
    QTabBar *phases_;
    QCheckBox *otherPrograms_;
    std::unique_ptr<EventContexts> contexts_;
    QByteArray contextSignature_;
    const char *contextRom_ = nullptr;
    QComboBox *branchTarget_;
    QPushButton *applyBranch_;
    QPushButton *openCutscene_;
    QTreeWidget *steps_;
    QCheckBox *all_;
    QLabel *notice_, *detail_;
    QPushButton *apply_, *restore_, *restoreRow_, *resetProgram_, *jump_, *discard_;
    QWidget *flagPanel_, *branchPanel_;
    QWidget *parameterWidget_ = nullptr;
    QTreeWidgetItem *parameterItem_ = nullptr;
    QCheckBox *raw_;
    QWidget *rawPage_;
    QFrame *headerFrame_ = nullptr;
    QWidget *scopeRowWidget_ = nullptr;
    QHBoxLayout *scopeRowLayout_ = nullptr;
    QHBoxLayout *breadcrumbRowLayout_ = nullptr;
    QGroupBox *browserGroup_ = nullptr;
    QLabel *breadcrumb_;
    EventFlowEditor *eventsView_;
};
} // namespace lordly
