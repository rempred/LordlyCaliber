#pragma once
#include "engine/project.h"
#include "engine/entry_conditions.h"
#include <QWidget>
#include <functional>
class QUndoStack;
class QTabWidget;
class QListWidget;
class QComboBox;
class QSpinBox;
class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QTreeWidget;
class QLineEdit;
class QScrollArea;
class QStackedWidget;
namespace lordly {
class ScenarioEditor;
class ScenarioEventEditor;
class CampaignCanvas;
class CutsceneEditor;
class DescriptionPanel;
class CampaignEditor : public QWidget {
  public:
    CampaignEditor(Project *, QUndoStack *, std::function<void()>, QWidget *parent = nullptr);
    void selectNode(int node);
    void selectEvent(int row, int offset = -1, const QString &authoredId = {});
    ScenarioEditor *scenarioEditor() const { return scenarios_; }
    QWidget *mapPage() const;
    QWidget *flowPage() const;
    QWidget *branchPage() const;
    void selectBranch(int id);
    ScenarioEventEditor *eventEditor() const { return events_; }
    CutsceneEditor *cutsceneEditor() const { return cutscenes_; }
    QTabWidget *campaignTabs() const { return tabs_; }
    QTabWidget *storylineTabs() const { return story_; }
    std::function<bool(const EditLocation &)> openWorkspace;
    QTabWidget *takeStorylineTabs();
    void addWorkspaceTab(QWidget *page, const QString &title);

  private:
    void refresh();
    void showNode();
    void showBranches();
    void showBranchConditions();
    void showSimpleEntryView();
    void syncEntryMode(int node);
    void changeBranch(std::function<void(SceneEvents &)>, const QString &);
    void refreshFlow();
    void openCutscene(int selector, int eventRow = -1, int requestOffset = -1,
                      bool fromScenarioTab = false, const QString &authoredId = {});
    void editRule(int row);
    void copyBuiltInRules();
    QVector<int> suggestedFlagsForNode(int node) const;
    void createNode();
    void createMission(int location = -1);
    void editUnlocks();
    void commit(Project after, const QString &label);
    void commitMap(const CampaignMap &, const QString &label);
    QString eventName(int row) const;
    QComboBox *eventPicker() const;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QTabWidget *tabs_, *story_;
    QTabWidget *nodeInspector_ = nullptr;
    ScenarioEditor *scenarios_;
    ScenarioEventEditor *events_;
    CampaignCanvas *canvas_;
    CutsceneEditor *cutscenes_;
    QListWidget *nodes_, *roads_;
    QLineEdit *label_;
    DescriptionPanel *description_;
    QComboBox *branchNode_, *icon_;
    QSpinBox *x_, *y_;
    QCheckBox *advancedRules_ = nullptr;
    QStackedWidget *entryModeStack_ = nullptr;
    QScrollArea *simpleScroll_ = nullptr;
    QPushButton *simpleUnlockBtn_ = nullptr;
    QTableWidget *rules_;
    QScrollArea *branchDetails_;
    QLabel *unlockSummary_ = nullptr;
    QLabel *lockoutSummary_ = nullptr;
    QCheckBox *replaceBuiltIn_ = nullptr;
    QPushButton *copyBuiltIn_ = nullptr;
    QMap<int,EntryConditions> branchEntries_;
    QMap<int,QString> branchEntryErrors_;
    int branchDetailsNode_=-1;
    QTreeWidget *flow_;
    QSpinBox *flowChaos_;
    QLineEdit *flowSearch_ = nullptr;
    QLabel *notice_, *routeInfo_;
    StoryRoutes routes_;
    int preferredNode_ = 6;
    int pendingEventNode_ = -1;
    bool branchesDirty_ = true;
    bool userAdvancedOverride_ = false;
    bool userAdvancedValue_ = false;
    bool loading_ = false;
};
} // namespace lordly
