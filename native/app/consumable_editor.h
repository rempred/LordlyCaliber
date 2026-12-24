#pragma once
#include "app/consumable_edit_session.h"
#include "app/consumable_tree_model.h"
#include <QWidget>
#include <functional>
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
class QComboBox;
class QGroupBox;
namespace lordly {
class ConsumableAmountEditor;
class ConsumableAnimationPanel;
class ConsumableStepInspector;
class ConsumableTreeEditService;
class ConsumableEditor : public QWidget {
  public:
    ConsumableEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                     QWidget *parent = nullptr);
    void selectConsumable(int id);
    void setAdvancedVisible(bool visible);

  private:
    void refresh();
    void renderTree(bool editable);
    void renderBranch(QTreeWidgetItem *parent, int branch);
    void syncSelection();
    void updateDestinations();
    void updateLivePreview();
    void showTemplatesDialog();
    void showCopyFromItemDialog();
    void unwrapSelectedIf();
    void moveSelectedStep(int delta);
    bool moveEffect(int effect, int branch);
    bool editTree(const std::function<int(ConsumableTreeEditService &)> &edit, bool merge = false);

    Project *project_;
    ConsumableEditSession session_;
    ConsumableTreeModel model_;
    int selected_ = -1, selection_ = 0;
    bool advanced_ = false;
    QLabel *heading_, *target_, *notice_, *treeHint_, *insertionHint_, *bugfixNote_ = nullptr;
    QGroupBox *previewBox_ = nullptr;
    QComboBox *previewContext_ = nullptr;
    QLabel *previewRows_ = nullptr;
    QGroupBox *nonTreeCard_ = nullptr;
    QLabel *nonTreeBody_ = nullptr;
    ConsumableAmountEditor *amounts_;
    ConsumableAnimationPanel *animations_;
    ConsumableStepInspector *inspector_;
    QTreeWidget *tree_;
    QWidget *treeToolbar_;
    QComboBox *destinations_;
    QPushButton *addEffectBtn_, *addIfBtn_, *wrapIfBtn_, *unwrapIfBtn_;
    QPushButton *moveUpBtn_, *moveDownBtn_, *moveTo_, *removeStepBtn_, *restoreTree_;
    QPushButton *templatesBtn_ = nullptr, *copyItemBtn_ = nullptr;
};
} // namespace lordly
