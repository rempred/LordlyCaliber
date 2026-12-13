#pragma once
#include "engine/project.h"
#include <QList>
#include <QUndoStack>
#include <QWidget>
#include <functional>
class QLabel;
class QSpinBox;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QGroupBox;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
namespace lordly {
class PendingEdits;
class ConsumableEditor : public QWidget {
  public:
    ConsumableEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                     QWidget *parent = nullptr);
    void selectConsumable(int id);
    void setAdvancedVisible(bool visible);

  private:
    void refresh();
    void syncSelectionFromTree();
    void syncStepInspector();
    void editSelectedStep(bool changeKind = false);
    void addStepFromSelection(bool isIf);
    void addStepToBranch(const QList<int> &branchPath, int insertAt, bool isIf);
    void wrapSelectedInIf();
    void unwrapSelectedIf();
    void moveSelectedStep(int delta);
    void removeSelectedStep();
    bool moveEffect(QTreeWidgetItem *effect, QTreeWidgetItem *branch);
    void commitTree(const QJsonArray &tree, const QList<int> &mergeStepPath = {});
    void apply(bool restore);
    void rememberDraft();
    Project draftCandidate();
    bool applyDrafts();
    struct Draft {
        int id;
        QJsonObject source, values;
        bool description;
    };
    QMap<QString, Draft> drafts_;
    PendingEdits *pending_;
    bool refreshing_ = false, stepBusy_ = false;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    int selected_ = -1;
    int rangeStickyItem_ = -1;
    QList<int> selectedPath_, rangeStickyPath_;
    QJsonObject definition_;
    QLabel *heading_, *target_, *notice_, *minimumLabel_, *maximumLabel_;
    QSpinBox *minimum_, *maximum_;
    QCheckBox *description_;
    QPushButton *apply_, *restore_, *discard_;
    QGroupBox *treeGroup_ = nullptr, *stepInspector_ = nullptr;
    QLabel *treeHint_ = nullptr, *insertionHint_ = nullptr, *stepEmptyHint_ = nullptr;
    QTreeWidget *tree_;
    QWidget *treeToolbar_ = nullptr, *stepFormWidget_ = nullptr;
    QFormLayout *stepForm_ = nullptr;
    QPushButton *addEffectBtn_ = nullptr, *addIfBtn_ = nullptr;
    QPushButton *wrapIfBtn_ = nullptr, *unwrapIfBtn_ = nullptr;
    QPushButton *moveUpBtn_ = nullptr, *moveDownBtn_ = nullptr, *removeStepBtn_ = nullptr;
    QPushButton *restoreTree_;
    QLabel *stepKindLabel_ = nullptr, *stepChoiceLabel_ = nullptr, *stepLowLabel_ = nullptr;
    QLabel *stepHelp_ = nullptr;
    QComboBox *stepKind_ = nullptr, *stepChoice_ = nullptr;
    QSpinBox *stepLow_ = nullptr, *stepHigh_ = nullptr, *stepValue_ = nullptr;
    QCheckBox *stepRandomRange_ = nullptr, *stepPercent_ = nullptr, *stepInvert_ = nullptr;
    QPushButton *assignUse_;
    QPushButton *editVisual_, *restoreVisual_;
    QLabel *visualName_;
    QWidget *originalSettings_;
    QLabel *originalNote_;
    bool advanced_ = false;
};
} // namespace lordly
