#include "app/consumable_editor.h"
#include "app/consumable_assignment.h"
#include "app/consumable_tree_dialog.h"
#include "app/consumable_visual_dialog.h"
#include "app/content_refresh.h"
#include "app/pending_edits.h"
#include "engine/consumable_tree.h"
#include "engine/consumable_visual.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
class EffectCommand final : public DomainUndoCommand {
  public:
    EffectCommand(Project *project, Project before, Project after, int itemId = -1,
                  QList<int> mergeStepPath = {})
        : DomainUndoCommand("Edit consumable effect", Domain::Consumables), project_(project), before_(std::move(before)),
          after_(std::move(after)), itemId_(itemId), mergeStepPath_(std::move(mergeStepPath)) {}
    void undo() override {
        *project_ = before_;
    }
    void redo() override {
        *project_ = after_;
    }
    int id() const override {
        return mergeStepPath_.isEmpty() ? -1 : 0x4C435452;
    }
    bool mergeWith(const QUndoCommand *other) override {
        const auto *next = dynamic_cast<const EffectCommand *>(other);
        if (!next || next->project_ != project_ || next->itemId_ != itemId_ ||
            mergeStepPath_.isEmpty() || next->mergeStepPath_ != mergeStepPath_)
            return false;
        after_ = next->after_;
        return true;
    }

  private:
    Project *project_;
    Project before_, after_;
    int itemId_;
    QList<int> mergeStepPath_;
};

QJsonArray branchArray(const QJsonArray &nodes, const QList<int> &branchPath, int depth = 0) {
    if (depth >= branchPath.size())
        return nodes;
    const int stepIdx = branchPath.at(depth);
    const int side = depth + 1 < branchPath.size() ? branchPath.at(depth + 1) : -1;
    if (stepIdx < 0 || stepIdx >= nodes.size() || (side != 0 && side != 1))
        return {};
    const auto obj = nodes.at(stepIdx).toObject();
    if (obj["type"] != "if")
        return {};
    return branchArray(obj[side == 0 ? "then" : "else"].toArray(), branchPath, depth + 2);
}

QJsonObject stepAtPath(const QJsonArray &root, const QList<int> &stepPath) {
    if (stepPath.isEmpty() || (stepPath.size() % 2) == 0)
        return {};
    const auto branch = branchArray(root, stepPath.mid(0, stepPath.size() - 1));
    const int idx = stepPath.last();
    return (idx >= 0 && idx < branch.size()) ? branch.at(idx).toObject() : QJsonObject{};
}

QJsonArray mutateBranch(const QJsonArray &nodes, const QList<int> &branchPath, int depth,
                        const std::function<QJsonArray(QJsonArray)> &fn) {
    if (depth >= branchPath.size())
        return fn(nodes);
    const int stepIdx = branchPath.at(depth);
    const int side = branchPath.at(depth + 1);
    if (stepIdx < 0 || stepIdx >= nodes.size() || (side != 0 && side != 1))
        return nodes;
    auto updated = nodes;
    auto obj = updated.at(stepIdx).toObject();
    const QString key = side == 0 ? "then" : "else";
    obj[key] = mutateBranch(obj[key].toArray(), branchPath, depth + 2, fn);
    updated[stepIdx] = obj;
    return updated;
}

QList<int> defaultStepPath(const QJsonArray &steps) {
    if (steps.isEmpty())
        return {};
    const auto first = steps.first().toObject();
    if (first["type"] == "if" && !first["then"].toArray().isEmpty())
        return {0, 0, 0};
    return {0};
}

QString branchNameForPath(const QList<int> &branchPath) {
    if (branchPath.isEmpty())
        return "top level (WHEN item is used)";
    return branchPath.last() == 0 ? "THEN branch" : "ELSE branch";
}
} // namespace

ConsumableEditor::ConsumableEditor(Project *project, QUndoStack *undo,
                                   std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("consumableEffectEditor");
    auto layout = new QVBoxLayout(this);
    heading_ = new QLabel;
    target_ = new QLabel;
    heading_->setWordWrap(true);
    target_->setWordWrap(true);
    layout->addWidget(heading_);
    layout->addWidget(target_);

    auto quickActions = new QHBoxLayout;
    assignUse_ = new QPushButton("Quick preset && animation…");
    assignUse_->setObjectName("assignConsumableUse");
    assignUse_->setToolTip("Replace with a single common effect preset or choose a use animation.");
    editVisual_ = new QPushButton("Edit use animation…");
    editVisual_->setObjectName("editConsumableVisual");
    restoreVisual_ = new QPushButton("Reset animation");
    restoreVisual_->setObjectName("restoreConsumableVisual");
    quickActions->addWidget(assignUse_);
    quickActions->addWidget(editVisual_);
    quickActions->addWidget(restoreVisual_);
    quickActions->addStretch();
    layout->addLayout(quickActions);
    visualName_ = new QLabel;
    visualName_->setWordWrap(true);
    layout->addWidget(visualName_);

    connect(assignUse_, &QPushButton::clicked, this, [this] {
        try {
            if (!applyDrafts())
                return;
            auto next = *project_;
            if (!assignConsumableUse(this, next, selected_) || next.manifest() == project_->manifest())
                return;
            selectedPath_.clear();
            undo_->push(new EffectCommand(project_, *project_, std::move(next)));
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(editVisual_, &QPushButton::clicked, this, [this] {
        try {
            if (!applyDrafts())
                return;
            auto effects = *project_->consumableEffects();
            const auto key = QString::number(selected_);
            const auto before =
                effects.visuals().contains(key)
                    ? effects.visuals()[key].toObject()
                    : ConsumableVisual::retail(project_->runtimeRom(), selected_).json();
            if (const auto visual = editConsumableVisual(this, *project_, selected_);
                visual && *visual != before) {
                effects.setVisual(selected_, *visual);
                auto next = *project_;
                next.setConsumableEffects(effects.json());
                undo_->push(new EffectCommand(project_, *project_, std::move(next)));
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(restoreVisual_, &QPushButton::clicked, this, [this] {
        try {
            auto effects = *project_->consumableEffects();
            const auto key = QString::number(selected_);
            const auto loaded = ConsumableEffects::load(project_->rom());
            if (loaded.visuals().contains(key))
                effects.setVisual(selected_, loaded.visuals()[key].toObject());
            else
                effects.restoreVisual(selected_);
            auto next = *project_;
            next.setConsumableEffects(effects.json());
            if (next.manifest() != project_->manifest())
                undo_->push(new EffectCommand(project_, *project_, std::move(next)));
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });

    treeGroup_ = new QGroupBox("Effects && conditions");
    treeGroup_->setObjectName("consumableTreeGroup");
    auto treeGroupLayout = new QVBoxLayout(treeGroup_);
    treeHint_ = new QLabel(
        "Click any step to edit it below, use + Effect / + IF on THEN or ELSE, or drag an effect between THEN and ELSE.");
    treeHint_->setWordWrap(true);
    treeGroupLayout->addWidget(treeHint_);

    tree_ = createConsumableTreeView([this](QTreeWidgetItem *effect, QTreeWidgetItem *branch) {
        return moveEffect(effect, branch);
    });
    tree_->setObjectName("consumableTreeOverview");
    tree_->setColumnCount(2);
    tree_->setHeaderHidden(true);
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->setMinimumHeight(175);
    treeGroupLayout->addWidget(tree_, 1);

    treeToolbar_ = new QWidget;
    treeToolbar_->setObjectName("consumableTreeToolbar");
    auto toolbarStack = new QVBoxLayout(treeToolbar_);
    toolbarStack->setContentsMargins(0, 0, 0, 0);
    toolbarStack->setSpacing(4);
    auto barRow1 = new QHBoxLayout;
    auto barRow2 = new QHBoxLayout;
    auto makeBtn = [](QHBoxLayout *row, const QString &label, const QString &name,
                      const QString &tip = {}) {
        auto b = new QPushButton(label);
        b->setObjectName(name);
        if (!tip.isEmpty())
            b->setToolTip(tip);
        row->addWidget(b);
        return b;
    };
    addEffectBtn_ = makeBtn(barRow1, "+ Add Effect", "itemAddEffect",
                            "Insert a new gameplay effect at the selected position.");
    addIfBtn_ = makeBtn(barRow1, "+ Add IF / ELSE", "itemAddIf",
                        "Insert a new IF / ELSE condition block at the selected position.");
    wrapIfBtn_ = makeBtn(barRow1, "Wrap in IF", "itemWrapIf",
                         "Put a new IF / ELSE condition around the selected step.");
    unwrapIfBtn_ = makeBtn(barRow1, "Unwrap IF", "itemUnwrapIf",
                           "Remove the selected IF wrapper and keep its THEN steps.");
    barRow1->addStretch();

    moveUpBtn_ = makeBtn(barRow2, "Move Up", "itemMoveUp");
    moveDownBtn_ = makeBtn(barRow2, "Move Down", "itemMoveDown");
    removeStepBtn_ = makeBtn(barRow2, "Remove Step", "itemRemove");
    barRow2->addStretch();
    restoreTree_ = makeBtn(barRow2, "Restore Default", "restoreConsumableTree",
                           "Reset this item's effects and conditions to the loaded ROM rules.");

    insertionHint_ = new QLabel;
    insertionHint_->setObjectName("consumableInsertionHint");
    insertionHint_->setWordWrap(true);

    toolbarStack->addLayout(barRow1);
    toolbarStack->addLayout(barRow2);
    toolbarStack->addWidget(insertionHint_);
    treeGroupLayout->addWidget(treeToolbar_);
    layout->addWidget(treeGroup_, 1);

    stepInspector_ = new QGroupBox("Step settings");
    stepInspector_->setObjectName("consumableStepInspector");
    auto inspectorLayout = new QVBoxLayout(stepInspector_);
    stepEmptyHint_ = new QLabel(
        "Select an effect or IF condition in the tree above to edit its parameters, or click + Effect / + IF on THEN or ELSE to add a step.");
    stepEmptyHint_->setObjectName("itemStepEmptyHint");
    stepEmptyHint_->setWordWrap(true);
    inspectorLayout->addWidget(stepEmptyHint_);

    stepFormWidget_ = new QWidget;
    stepForm_ = new QFormLayout(stepFormWidget_);
    stepForm_->setContentsMargins(0, 0, 0, 0);
    stepForm_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    stepKind_ = new QComboBox;
    stepKind_->setObjectName("itemEffectKind");
    stepKindLabel_ = new QLabel("Effect");
    stepForm_->addRow(stepKindLabel_, stepKind_);

    stepChoice_ = new QComboBox;
    stepChoice_->setObjectName("itemEffectChoice");
    stepChoiceLabel_ = new QLabel("Choose");
    stepForm_->addRow(stepChoiceLabel_, stepChoice_);

    stepValue_ = new QSpinBox;
    stepValue_->setObjectName("itemEffectValue");
    stepValue_->setRange(0, 100);
    stepValue_->setKeyboardTracking(false);
    stepForm_->addRow("Threshold", stepValue_);

    stepInvert_ = new QCheckBox("Invert condition (NOT — run THEN when check is false)");
    stepInvert_->setObjectName("itemEffectInvert");
    stepForm_->addRow(stepInvert_);

    stepRandomRange_ = new QCheckBox("Random range (roll between minimum and maximum)");
    stepRandomRange_->setObjectName("itemEffectRandomRange");
    stepForm_->addRow(stepRandomRange_);

    stepLow_ = new QSpinBox;
    stepHigh_ = new QSpinBox;
    for (auto *s : {stepLow_, stepHigh_}) {
        s->setRange(-999, 999);
        s->setKeyboardTracking(false);
    }
    stepLow_->setObjectName("itemEffectMinimum");
    stepHigh_->setObjectName("itemEffectMaximum");
    stepLowLabel_ = new QLabel("Amount");
    stepForm_->addRow(stepLowLabel_, stepLow_);
    stepForm_->addRow("Maximum", stepHigh_);

    stepPercent_ = new QCheckBox("Percentage of maximum HP");
    stepPercent_->setObjectName("itemEffectPercent");
    stepForm_->addRow(stepPercent_);

    stepHelp_ = new QLabel;
    stepHelp_->setWordWrap(true);
    stepForm_->addRow(stepHelp_);

    inspectorLayout->addWidget(stepFormWidget_);
    layout->addWidget(stepInspector_);

    connect(tree_, &QTreeWidget::currentItemChanged, this, [this] {
        if (!refreshing_)
            syncSelectionFromTree();
    });
    connect(tree_, &QTreeWidget::itemClicked, this, [this] {
        if (!refreshing_)
            syncSelectionFromTree();
    });
    connect(addEffectBtn_, &QPushButton::clicked, this, [this] { addStepFromSelection(false); });
    connect(addIfBtn_, &QPushButton::clicked, this, [this] { addStepFromSelection(true); });
    connect(wrapIfBtn_, &QPushButton::clicked, this, &ConsumableEditor::wrapSelectedInIf);
    connect(unwrapIfBtn_, &QPushButton::clicked, this, &ConsumableEditor::unwrapSelectedIf);
    connect(moveUpBtn_, &QPushButton::clicked, this, [this] { moveSelectedStep(-1); });
    connect(moveDownBtn_, &QPushButton::clicked, this, [this] { moveSelectedStep(1); });
    connect(removeStepBtn_, &QPushButton::clicked, this, &ConsumableEditor::removeSelectedStep);

    connect(stepKind_, &QComboBox::activated, this, [this] { editSelectedStep(true); });
    connect(stepChoice_, &QComboBox::activated, this, [this] { editSelectedStep(false); });
    connect(stepValue_, &QSpinBox::valueChanged, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepInvert_, &QCheckBox::toggled, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepRandomRange_, &QCheckBox::toggled, this, [this](bool range) {
        if (stepBusy_)
            return;
        if (range) {
            rangeStickyItem_ = selected_;
            rangeStickyPath_ = selectedPath_;
            const QScopedValueRollback<bool> guard(stepBusy_, true);
            stepHigh_->setValue(stepLow_->value());
            stepLowLabel_->setText("Minimum");
            stepForm_->setRowVisible(stepHigh_, true);
            return;
        }
        rangeStickyItem_ = -1;
        rangeStickyPath_.clear();
        {
            const QScopedValueRollback<bool> guard(stepBusy_, true);
            stepLowLabel_->setText("Amount");
            stepForm_->setRowVisible(stepHigh_, false);
        }
        editSelectedStep(false);
    });
    connect(stepLow_, &QSpinBox::valueChanged, this, [this] {
        if (stepBusy_)
            return;
        if (stepRandomRange_->isChecked() && stepHigh_->value() < stepLow_->value()) {
            const QSignalBlocker block(stepHigh_);
            stepHigh_->setValue(stepLow_->value());
        }
        editSelectedStep(false);
    });
    connect(stepHigh_, &QSpinBox::valueChanged, this, [this] {
        if (stepBusy_)
            return;
        if (stepRandomRange_->isChecked() && stepLow_->value() > stepHigh_->value()) {
            const QSignalBlocker block(stepLow_);
            stepLow_->setValue(stepHigh_->value());
        }
        editSelectedStep(false);
    });
    connect(stepPercent_, &QCheckBox::toggled, this, [this](bool checked) {
        if (stepBusy_)
            return;
        {
            QScopedValueRollback<bool> guard(stepBusy_, true);
            const auto bounds =
                ConsumableTree::amountRange(stepKind_->currentData().toString(), checked);
            stepLow_->setRange(bounds.first, bounds.second);
            stepHigh_->setRange(bounds.first, bounds.second);
        }
        editSelectedStep(false);
    });

    connect(restoreTree_, &QPushButton::clicked, this, [this] {
        try {
            if (!applyDrafts())
                return;
            auto effects = *project_->consumableEffects();
            const auto loaded = ConsumableEffects::load(project_->rom());
            const auto previousWording = fixedConsumableDescription(effects.tree(selected_));
            if (loaded.trees().contains(QString::number(selected_)))
                effects.setTree(selected_, loaded.tree(selected_));
            else
                effects.restoreTree(selected_);
            auto next = *project_;
            next.setConsumableEffects(effects.json());
            if (!previousWording.isEmpty()) {
                next.loadTexts();
                const auto &bank = next.textBanks().constFind("consumables").value();
                if (bank.text(selected_) == previousWording) {
                    if (effects.tree(selected_) == loaded.tree(selected_)) {
                        const auto original = bank.entries[selected_].original;
                        next.replaceTextBytes("consumables", selected_, original);
                    } else if (!loaded.trees().contains(QString::number(selected_))) {
                        // A shared original-ROM amount may already have been edited in this project.
                        const auto retailRule = effects.tree(selected_).first().toObject();
                        const auto wording =
                            fixedConsumableDescription(retailRule["then"].toArray());
                        if (!wording.isEmpty())
                            next.setText("consumables", selected_, wording);
                    }
                }
            }
            selectedPath_ = defaultStepPath(effects.tree(selected_));
            if (next.manifest() != project_->manifest())
                undo_->push(new EffectCommand(project_, *project_, std::move(next)));
            else
                refresh();
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });

    originalSettings_ = new QGroupBox("Original ROM values");
    auto originalLayout = new QVBoxLayout(originalSettings_);
    layout->addWidget(originalSettings_);
    auto form = new QFormLayout;
    minimumLabel_ = new QLabel;
    maximumLabel_ = new QLabel("Maximum");
    minimum_ = new QSpinBox;
    maximum_ = new QSpinBox;
    minimum_->setObjectName("effectMinimum");
    maximum_->setObjectName("effectMaximum");
    form->addRow(minimumLabel_, minimum_);
    form->addRow(maximumLabel_, maximum_);
    originalLayout->addLayout(form);
    description_ = new QCheckBox("Update the HP amount in the description");
    description_->setObjectName("effectUpdateDescription");
    description_->setChecked(true);
    originalLayout->addWidget(description_);
    apply_ = new QPushButton("Apply effect");
    restore_ = new QPushButton("Restore loaded effect");
    apply_->setObjectName("effectApply");
    restore_->setObjectName("effectRestore");
    discard_ = new QPushButton("Discard pending effect");
    discard_->setObjectName("effectDiscard");
    originalLayout->addWidget(apply_);
    originalLayout->addWidget(discard_);
    originalLayout->addWidget(restore_);
    originalNote_ = new QLabel;
    originalNote_->setWordWrap(true);
    originalLayout->addWidget(originalNote_);
    notice_ = new QLabel;
    notice_->setObjectName("effectNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);

    pending_ = new PendingEdits(this);
    pending_->entries = [this] {
        QVector<PendingEdit> entries;
        for (const auto &draft : drafts_)
            entries.append(
                {"Consumable effect · " + project_->record(Table::Consumables, draft.id).name.simplified(),
                 {"consumables", draft.id, -1, "section:Effects"}, EditStatusKind::Pending,
                 "Amount", "Apply or discard the edited effect values.", minimum_});
        return entries;
    };
    pending_->validate = [this] {
        draftCandidate();
        return QString{};
    };
    pending_->apply = [this] { return applyDrafts(); };
    pending_->discard = [this] {
        drafts_.clear();
        refresh();
        pending_->notify();
    };
    for (auto spin : {minimum_, maximum_}) {
        spin->setKeyboardTracking(false);
        connect(spin, &QSpinBox::valueChanged, this, [this] { rememberDraft(); });
    }
    connect(description_, &QCheckBox::toggled, this, [this] { rememberDraft(); });
    connect(discard_, &QPushButton::clicked, this, [this] {
        drafts_.remove(definition_["key"].toString());
        refresh();
        pending_->notify();
    });
    connect(apply_, &QPushButton::clicked, this, [this] { apply(false); });
    connect(restore_, &QPushButton::clicked, this, [this] { apply(true); });
    watchProjectChanges(undo_, this, Domain::Consumables | Domain::Items | Domain::Names,
                        [this](const ProjectChangeSet &) {
        refresh();
        changed_();
    });
    refresh();
}

void ConsumableEditor::selectConsumable(int id) {
    if (selected_ != id) {
        selected_ = id;
        selectedPath_ =
            (ConsumableTree::supported(selected_) && project_->consumableEffects())
                ? defaultStepPath(project_->consumableEffects()->tree(selected_))
                : QList<int>{};
    }
    refresh();
}

void ConsumableEditor::setAdvancedVisible(bool visible) {
    advanced_ = visible;
    refresh();
}

void ConsumableEditor::commitTree(const QJsonArray &tree, const QList<int> &mergeStepPath) {
    ConsumableTree::validate(tree);
    auto effects = *project_->consumableEffects();
    effects.setTree(selected_, tree);
    if (effects.json() != project_->consumableEffects()->json()) {
        auto next = *project_;
        next.setConsumableEffects(effects.json());
        undo_->push(
            new EffectCommand(project_, *project_, std::move(next), selected_, mergeStepPath));
    } else {
        refresh();
    }
}

void ConsumableEditor::syncSelectionFromTree() {
    auto *item = tree_->currentItem();
    if (!item) {
        selectedPath_.clear();
    } else if (const auto stepVar = item->data(0, Qt::UserRole); stepVar.isValid()) {
        selectedPath_ = stepVar.value<QList<int>>();
    } else if (const auto branchVar = item->data(0, ConsumableBranchRole); branchVar.isValid()) {
        selectedPath_ = branchVar.value<QList<int>>();
    } else {
        selectedPath_.clear();
    }
    syncStepInspector();
}

void ConsumableEditor::syncStepInspector() {
    const QScopedValueRollback<bool> guard(stepBusy_, true);
    const bool editable = ConsumableTree::supported(selected_) && project_->consumableEffects();
    treeHint_->setVisible(editable);
    treeToolbar_->setVisible(editable);
    stepInspector_->setVisible(editable);
    if (!editable)
        return;

    const auto steps = project_->consumableEffects()->tree(selected_);
    const bool isStep = (selectedPath_.size() % 2) == 1;
    const QJsonObject node = isStep ? stepAtPath(steps, selectedPath_) : QJsonObject{};
    const bool active = !node.isEmpty();
    const bool condition = active && node["type"] == "if";

    int rootIfIndex = -1;
    for (int i = 0; i < steps.size(); ++i) {
        if (steps.at(i).toObject()["type"] == "if") {
            rootIfIndex = i;
            break;
        }
    }

    QList<int> targetBranch;
    QString whereHint;
    if (!active) {
        targetBranch = (selectedPath_.size() % 2) == 0 ? selectedPath_ : QList<int>{};
        if (targetBranch.isEmpty() && rootIfIndex >= 0) {
            whereHint = "Adds effect into: THEN branch of IF condition";
        } else {
            whereHint = "Adds into: " + branchNameForPath(targetBranch);
        }
    } else if (condition) {
        targetBranch = selectedPath_ + QList<int>{0};
        whereHint = "Adds into: THEN branch of selected IF condition";
    } else {
        targetBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        whereHint = "Adds below selected effect in " + branchNameForPath(targetBranch);
    }
    insertionHint_->setText(whereHint);

    const QList<int> parentBranch =
        active ? selectedPath_.mid(0, selectedPath_.size() - 1) : QList<int>{};
    const int indexInBranch = active ? selectedPath_.last() : -1;
    const int siblingCount = active ? int(branchArray(steps, parentBranch).size()) : 0;

    wrapIfBtn_->setEnabled(active);
    unwrapIfBtn_->setEnabled(active && condition);
    moveUpBtn_->setEnabled(active && indexInBranch > 0);
    moveDownBtn_->setEnabled(active && indexInBranch >= 0 && indexInBranch + 1 < siblingCount);
    removeStepBtn_->setEnabled(active);
    restoreTree_->setEnabled(true);

    stepEmptyHint_->setVisible(!active);
    stepFormWidget_->setVisible(active);
    stepInspector_->setTitle(!active     ? "Step settings"
                             : condition ? "Selected IF condition"
                                         : "Selected effect");
    if (!active)
        return;

    const auto fields = condition ? node["condition"].toObject() : node;
    stepKind_->clear();
    if (condition) {
        for (const auto &key :
             {"alive", "dead", "injured", "petrified", "ordinary", "soldier", "hpPercent", "class",
              "fatigue", "alignment", "luck", "army", "map", "retail"})
            stepKind_->addItem(ConsumableTree::conditions().value(key), QString(key));
    } else {
        for (const auto &key :
             {"heal", "fatigue", "cure", "revive", "level", "maxHp", "strength", "vitality",
              "intelligence", "mentality", "agility", "dexterity", "alignment", "luck"})
            stepKind_->addItem(ConsumableTree::actions().value(key), QString(key));
    }
    const auto type = fields["type"].toString();
    stepKind_->setCurrentIndex(std::max(0, stepKind_->findData(type)));
    stepKindLabel_->setText(condition ? "Condition check" : "Effect");

    const bool pick = condition && (type == "class" || type == "retail");
    stepChoice_->clear();
    stepChoiceLabel_->setText(type == "class" ? "Class" : "Original item");
    stepForm_->setRowVisible(stepChoice_, pick);
    if (pick) {
        const auto table = type == "class" ? Table::Classes : Table::Consumables;
        for (const auto &r : project_->records(table))
            if (type == "class" || ConsumableTree::supported(r.id))
                stepChoice_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
        stepChoice_->setCurrentIndex(std::max(0, stepChoice_->findData(fields["value"].toInt(1))));
    }

    const bool hasThreshold =
        condition && !pick &&
        QStringList{"hpPercent", "fatigue", "alignment", "luck"}.contains(type);
    stepForm_->setRowVisible(stepValue_, hasThreshold);
    stepValue_->setSuffix(type == "hpPercent" ? " %" : "");
    stepValue_->setValue(fields["value"].toInt(type == "hpPercent" ? 50 : 1));

    stepForm_->setRowVisible(stepInvert_, condition);
    stepInvert_->setChecked(fields["not"].toBool());

    const bool numeric = !condition && type != "cure";
    const auto bounds = ConsumableTree::amountRange(type, fields["percent"].toBool());
    stepLow_->setRange(bounds.first, bounds.second);
    stepHigh_->setRange(bounds.first, bounds.second);
    stepLow_->setValue(fields["minimum"].toInt(1));
    stepHigh_->setValue(fields["maximum"].toInt(stepLow_->value()));
    const bool stickyRange =
        (rangeStickyItem_ == selected_ && rangeStickyPath_ == selectedPath_);
    const bool isRange = (stepLow_->value() != stepHigh_->value()) || stickyRange;
    stepRandomRange_->setChecked(isRange);
    stepLowLabel_->setText(isRange ? "Minimum" : "Amount");
    stepForm_->setRowVisible(stepRandomRange_, numeric);
    stepForm_->setRowVisible(stepLow_, numeric);
    stepForm_->setRowVisible(stepHigh_, numeric && isRange);

    const bool canPercent = !condition && (type == "heal" || type == "revive");
    stepForm_->setRowVisible(stepPercent_, canPercent);
    stepPercent_->setChecked(fields["percent"].toBool());

    if (condition) {
        const QString preview = consumableStepLabel(*project_, node);
        stepHelp_->setText(
            (type == "retail"
                 ? "Checks: " + ConsumableTree::retailUse(fields["value"].toInt(selected_)) + "\n"
                 : QString()) +
            "Evaluates as: " + preview +
            "\nSteps under THEN run when true; steps under ELSE run when false.");
    } else if (type == "cure") {
        stepHelp_->setText("Removes petrification. Click “Wrap in IF” above to add a condition.");
    } else if (type == "level") {
        stepHelp_->setText(
            "Uses the character's current class growth, up to level 99. Click “Wrap in IF” above to add a condition.");
    } else {
        stepHelp_->setText(
            "Tip: Click “Wrap in IF” above to make this effect run only under a condition.");
    }
}

void ConsumableEditor::editSelectedStep(bool changeKind) {
    if (refreshing_ || stepBusy_ || !ConsumableTree::supported(selected_) ||
        (selectedPath_.size() % 2) == 0)
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        auto node = stepAtPath(current, selectedPath_);
        if (node.isEmpty())
            return;
        const bool cond = node["type"] == "if";
        const auto type = stepKind_->currentData().toString();
        auto f = changeKind ? (cond ? ConsumableTree::condition(type) : ConsumableTree::action(type))
                            : (cond ? node["condition"].toObject() : node);
        if (!changeKind) {
            if (cond) {
                f["not"] = stepInvert_->isChecked();
                if (type == "class" || type == "retail")
                    f["value"] = stepChoice_->currentData().toInt();
                else
                    f["value"] = stepValue_->value();
            } else {
                const int lo = stepLow_->value();
                const int hi = stepRandomRange_->isChecked() ? std::max(lo, stepHigh_->value()) : lo;
                f["minimum"] = lo;
                f["maximum"] = hi;
                if (type == "heal" || type == "revive")
                    f["percent"] = stepPercent_->isChecked();
            }
        }
        if (cond)
            node["condition"] = f;
        else
            node = f;
        const auto parentBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        const int idx = selectedPath_.last();
        const auto updated = mutateBranch(current, parentBranch, 0, [&](QJsonArray arr) {
            if (idx >= 0 && idx < arr.size())
                arr[idx] = node;
            return arr;
        });
        notice_->clear();
        commitTree(updated, selectedPath_);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::addStepToBranch(const QList<int> &branchPath, int insertAt, bool isIf) {
    if (!ConsumableTree::supported(selected_))
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        const QJsonObject added =
            isIf ? QJsonObject{{"type", "if"},
                               {"condition", ConsumableTree::condition("alive")},
                               {"then", QJsonArray{}},
                               {"else", QJsonArray{}}}
                 : ConsumableTree::action("heal");
        int placedIndex = 0;
        const auto updated = mutateBranch(current, branchPath, 0, [&](QJsonArray arr) {
            placedIndex = std::clamp(insertAt, 0, int(arr.size()));
            arr.insert(placedIndex, added);
            return arr;
        });
        selectedPath_ = branchPath + QList<int>{placedIndex};
        notice_->clear();
        commitTree(updated);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::addStepFromSelection(bool isIf) {
    if (!ConsumableTree::supported(selected_))
        return;
    const auto current = project_->consumableEffects()->tree(selected_);
    const bool isStep = (selectedPath_.size() % 2) == 1;
    const QJsonObject node = isStep ? stepAtPath(current, selectedPath_) : QJsonObject{};
    if (node.isEmpty()) {
        QList<int> branch = (selectedPath_.size() % 2) == 0 ? selectedPath_ : QList<int>{};
        if (!isIf && branch.isEmpty()) {
            for (int i = 0; i < current.size(); ++i) {
                if (current.at(i).toObject()["type"] == "if") {
                    branch = {i, 0};
                    break;
                }
            }
        }
        addStepToBranch(branch, int(branchArray(current, branch).size()), isIf);
    } else if (node["type"] == "if") {
        const QList<int> thenBranch = selectedPath_ + QList<int>{0};
        addStepToBranch(thenBranch, int(node["then"].toArray().size()), isIf);
    } else {
        const QList<int> branch = selectedPath_.mid(0, selectedPath_.size() - 1);
        addStepToBranch(branch, selectedPath_.last() + 1, isIf);
    }
}

void ConsumableEditor::wrapSelectedInIf() {
    if (!ConsumableTree::supported(selected_) || (selectedPath_.size() % 2) == 0)
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        const auto node = stepAtPath(current, selectedPath_);
        if (node.isEmpty())
            return;
        const QJsonObject wrapped{{"type", "if"},
                                  {"condition", ConsumableTree::condition("alive")},
                                  {"then", QJsonArray{node}},
                                  {"else", QJsonArray{}}};
        const auto parentBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        const int idx = selectedPath_.last();
        const auto updated = mutateBranch(current, parentBranch, 0, [&](QJsonArray arr) {
            if (idx >= 0 && idx < arr.size())
                arr[idx] = wrapped;
            return arr;
        });
        notice_->clear();
        commitTree(updated);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::unwrapSelectedIf() {
    if (!ConsumableTree::supported(selected_) || (selectedPath_.size() % 2) == 0)
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        const auto node = stepAtPath(current, selectedPath_);
        if (node.isEmpty() || node["type"] != "if")
            return;
        const auto kept = node["then"].toArray();
        const auto parentBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        const int idx = selectedPath_.last();
        const auto updated = mutateBranch(current, parentBranch, 0, [&](QJsonArray arr) {
            if (idx < 0 || idx >= arr.size())
                return arr;
            arr.removeAt(idx);
            for (int i = 0; i < kept.size(); ++i)
                arr.insert(idx + i, kept.at(i));
            return arr;
        });
        selectedPath_ = kept.isEmpty() ? parentBranch : (parentBranch + QList<int>{idx});
        notice_->clear();
        commitTree(updated);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::moveSelectedStep(int delta) {
    if (!ConsumableTree::supported(selected_) || (selectedPath_.size() % 2) == 0)
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        const auto parentBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        const int at = selectedPath_.last();
        const int to = at + delta;
        const auto siblings = branchArray(current, parentBranch);
        if (at < 0 || at >= siblings.size() || to < 0 || to >= siblings.size())
            return;
        const auto updated = mutateBranch(current, parentBranch, 0, [&](QJsonArray arr) {
            const auto moved = arr.takeAt(at);
            arr.insert(to, moved);
            return arr;
        });
        selectedPath_ = parentBranch + QList<int>{to};
        notice_->clear();
        commitTree(updated);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::removeSelectedStep() {
    if (!ConsumableTree::supported(selected_) || (selectedPath_.size() % 2) == 0)
        return;
    if (!drafts_.isEmpty() && !applyDrafts())
        return;
    try {
        const auto current = project_->consumableEffects()->tree(selected_);
        const auto parentBranch = selectedPath_.mid(0, selectedPath_.size() - 1);
        const int at = selectedPath_.last();
        int remaining = 0;
        const auto updated = mutateBranch(current, parentBranch, 0, [&](QJsonArray arr) {
            if (at >= 0 && at < arr.size())
                arr.removeAt(at);
            remaining = int(arr.size());
            return arr;
        });
        selectedPath_ = remaining > 0 ? (parentBranch + QList<int>{std::min(at, remaining - 1)})
                                      : parentBranch;
        notice_->clear();
        commitTree(updated);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

bool ConsumableEditor::moveEffect(QTreeWidgetItem *effect, QTreeWidgetItem *branch) {
    if (!drafts_.isEmpty()) {
        // Applying a pending ROM amount rebuilds this view. Reacquire both rows
        // so the move carries the newly applied amount and never uses stale items.
        const auto from = effect->data(0, Qt::UserRole);
        const auto to = branch->data(0, ConsumableBranchRole);
        if (!applyDrafts())
            return false;
        effect = nullptr;
        branch = nullptr;
        for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
            if ((*it)->data(0, Qt::UserRole) == from)
                effect = *it;
            if ((*it)->data(0, ConsumableBranchRole) == to)
                branch = *it;
        }
        if (!effect || !branch)
            return false;
    }
    try {
        const auto destBranchPath = branch->data(0, ConsumableBranchRole).value<QList<int>>();
        {
            const QScopedValueRollback<bool> guard(refreshing_, true);
            moveConsumableRow(effect, branch);
        }
        const auto nextTree = consumableSteps(tree_->topLevelItem(0));
        const int newIdx = std::max(0, int(branchArray(nextTree, destBranchPath).size()) - 1);
        selectedPath_ = destBranchPath + QList<int>{newIdx};
        if (nextTree == project_->consumableEffects()->tree(selected_))
            refresh();
        else
            commitTree(nextTree);
        return true;
    } catch (const std::exception &e) {
        refresh();
        notice_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}

void ConsumableEditor::refresh() {
    const QScopedValueRollback<bool> guard(refreshing_, true);
    definition_ = {};
    for (const auto &entry : ConsumableEffects::definitions()) {
        const auto def = entry.toObject();
        if (def["itemIds"].toArray().contains(selected_)) {
            definition_ = def;
            break;
        }
    }
    const bool custom = project_->consumableEffects()->trees().contains(QString::number(selected_));
    const bool treeEditable = ConsumableTree::supported(selected_);
    const bool visualSupported = treeEditable || selected_ == 20;
    assignUse_->setVisible(visualSupported);
    assignUse_->setText(selected_ == 20 ? "Assign use animation…" : "Quick preset && animation…");
    editVisual_->setVisible(visualSupported);
    restoreVisual_->setVisible(visualSupported);
    const auto visuals = project_->consumableEffects()->visuals();
    restoreVisual_->setEnabled(visuals.contains(QString::number(selected_)));
    visualName_->setText(
        visualSupported
            ? "Use animation: " +
                  (visuals.contains(QString::number(selected_))
                       ? visuals[QString::number(selected_)].toObject()["name"].toString()
                       : (selected_ == 6 || selected_ == 7 ? "Pink sparkle" : "Gold sparkle"))
            : selected_ >= 39 ? "Combat visuals use the assigned Pedra attack effect."
                              : QString());
    visualName_->setVisible(!visualName_->text().isEmpty());

    const bool supported = !definition_.isEmpty() && !custom;
    originalSettings_->setVisible(advanced_ && supported);

    {
        const QSignalBlocker blockTree(tree_);
        tree_->clear();
        QString trigger = "WHEN item is used";
        if (selected_ >= 24 && selected_ <= 31)
            trigger = "WHILE carried by the squad";
        else if (selected_ >= 32 && selected_ <= 38)
            trigger = "WHEN referenced by a story event";
        else if (selected_ >= 39)
            trigger = "WHEN Pedra is invoked in battle";
        else if (selected_ == 8 || (selected_ >= 21 && selected_ <= 23))
            trigger = "WHEN used on the battlefield map";
        else if (selected_ <= 0)
            trigger = "No consumable selected";

        auto attachBranchButtons = [this](QTreeWidgetItem *branchItem,
                                          const QList<int> &branchPath) {
            auto bar = new QWidget;
            auto h = new QHBoxLayout(bar);
            h->setContentsMargins(4, 1, 2, 1);
            h->setSpacing(4);
            h->addStretch();
            auto addEff = new QPushButton("+ Effect");
            auto addCond = new QPushButton("+ IF");
            addEff->setToolTip("Append an effect to this branch.");
            addCond->setToolTip("Append an IF / ELSE condition to this branch.");
            for (auto *btn : {addEff, addCond}) {
                btn->setFocusPolicy(Qt::NoFocus);
                btn->setStyleSheet("padding: 1px 6px; font-size: 11px;");
            }
            h->addWidget(addEff);
            h->addWidget(addCond);
            connect(addEff, &QPushButton::clicked, this, [this, branchPath] {
                if (!ConsumableTree::supported(selected_))
                    return;
                const auto current = project_->consumableEffects()->tree(selected_);
                addStepToBranch(branchPath, int(branchArray(current, branchPath).size()), false);
            });
            connect(addCond, &QPushButton::clicked, this, [this, branchPath] {
                if (!ConsumableTree::supported(selected_))
                    return;
                const auto current = project_->consumableEffects()->tree(selected_);
                addStepToBranch(branchPath, int(branchArray(current, branchPath).size()), true);
            });
            tree_->setItemWidget(branchItem, 1, bar);
        };

        QTreeWidgetItem *matchedSelection = nullptr;
        if (treeEditable) {
            const auto steps = project_->consumableEffects()->tree(selected_);
            const QString whenLabel =
                steps.isEmpty() ? trigger + "  (no effects — item cannot be used yet)" : trigger;
            auto when = new QTreeWidgetItem(tree_, {whenLabel});
            when->setData(0, ConsumableBranchRole, QVariant::fromValue(QList<int>{}));
            if (selectedPath_.isEmpty())
                matchedSelection = when;

            std::function<void(QTreeWidgetItem *, const QJsonArray &, QList<int>)> add =
                [&](QTreeWidgetItem *parent, const QJsonArray &nodes, QList<int> parentPath) {
                    for (int i = 0; i < nodes.size(); ++i) {
                        const auto n = nodes.at(i).toObject();
                        const auto path = parentPath + QList<int>{i};
                        const auto text = consumableStepLabel(*project_, n);
                        auto row = new QTreeWidgetItem(parent, {text});
                        row->setData(0, Qt::UserRole, QVariant::fromValue(path));
                        row->setData(0, ConsumableNodeRole, n);
                        row->setToolTip(0, text);
                        if (path == selectedPath_)
                            matchedSelection = row;
                        if (n["type"] == "if") {
                            const auto thenArr = n["then"].toArray();
                            const auto elseArr = n["else"].toArray();
                            const auto thenPath = path + QList<int>{0};
                            const auto elsePath = path + QList<int>{1};
                            auto then = new QTreeWidgetItem(
                                row, {thenArr.isEmpty() ? "THEN  (empty — does nothing)" : "THEN"});
                            auto otherwise = new QTreeWidgetItem(
                                row, {elseArr.isEmpty() ? "ELSE  (empty — does nothing)" : "ELSE"});
                            then->setData(0, ConsumableBranchRole, QVariant::fromValue(thenPath));
                            otherwise->setData(0, ConsumableBranchRole,
                                               QVariant::fromValue(elsePath));
                            attachBranchButtons(then, thenPath);
                            attachBranchButtons(otherwise, elsePath);
                            if (thenPath == selectedPath_)
                                matchedSelection = then;
                            if (elsePath == selectedPath_)
                                matchedSelection = otherwise;
                            add(then, thenArr, thenPath);
                            add(otherwise, elseArr, elsePath);
                        }
                    }
                };
            add(when, steps, {});
            tree_->expandAll();
            if (!matchedSelection) {
                selectedPath_ = defaultStepPath(steps);
                for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
                    if ((*it)->data(0, Qt::UserRole) == QVariant::fromValue(selectedPath_) ||
                        (*it)->data(0, ConsumableBranchRole) ==
                            QVariant::fromValue(selectedPath_)) {
                        matchedSelection = *it;
                        break;
                    }
                }
            }
            if (matchedSelection)
                tree_->setCurrentItem(matchedSelection);
        } else {
            auto when = new QTreeWidgetItem(tree_, {trigger});
            static const QMap<int, QString> native = {
                {8, "Return the squad to base"},
                {20, "Raise squad Unity by a random 1–5, up to 100"},
                {21, "Use the Silver Hourglass map effect"},
                {22, "Discover a remaining map treasure"},
                {23, "Use Love and Peace recruitment"},
                {24, "Double the leader's Soldier graduation progress"},
                {25, "Change the Soldier graduation choice"},
                {26, "Reduce marching fatigue accumulation"},
                {27, "Recover faster while resting"},
                {28, "Move the squad faster on the battlefield map"},
                {29, "Double the experience earned in battle"},
                {30, "Protect against Zombie conversion"},
                {31, "Start each battle with three action points"}};
            if (selected_ > 0)
                new QTreeWidgetItem(
                    when, {native.value(selected_, selected_ >= 39
                                                       ? "Invoke the assigned Pedra attack"
                                                       : "Used by story events")});
            tree_->expandAll();
        }
    }

    heading_->setText(
        selected_ >= 0
            ? QString("<h3>%1</h3>")
                  .arg(project_->record(Table::Consumables, selected_).name.simplified().toHtmlEscaped())
            : QString("<b>Select a consumable</b>"));
    if (treeEditable) {
        const auto record = project_->record(Table::Consumables, selected_).bytes;
        const auto steps = project_->consumableEffects()->tree(selected_);
        const QString targetInfo =
            "<b>Target:</b> " + ConsumableTree::targetSummary(u8(record, 8), u8(record, 9)).toHtmlEscaped();
        const QString consumeInfo =
            steps.isEmpty() ? "No effects assigned (unusable)" : "Consumes 1 item after confirmation";
        const QString ruleOrigin = custom ? "Custom effect tree" : "Default ROM logic";
        target_->setText(targetInfo + " · " + consumeInfo + " · <i>" + ruleOrigin + "</i>");
    } else {
        target_->setText(selected_ > 0 ? "Original game behavior" : QString());
    }

    syncStepInspector();

    minimum_->setVisible(supported);
    minimumLabel_->setVisible(supported);
    const bool range = supported && definition_["kind"] == "range";
    maximum_->setVisible(range);
    maximumLabel_->setVisible(range);
    description_->setVisible(supported && selected_ >= 1 && selected_ <= 3);
    apply_->setVisible(supported);
    restore_->setVisible(supported);
    apply_->setEnabled(supported);
    restore_->setEnabled(supported);
    notice_->clear();
    discard_->hide();
    if (!supported)
        return;
    const auto values =
        project_->consumableEffects()->models()[definition_["key"].toString()].toObject();
    minimumLabel_->setText(range ? "Minimum" : "Amount");
    for (auto spin : {minimum_, maximum_})
        spin->setRange(definition_["domainMin"].toInt(), definition_["domainMax"].toInt());
    minimum_->setValue(values[range ? "minimum" : "magnitude"].toInt());
    maximum_->setValue(values["maximum"].toInt());
    originalNote_->clear();
    if (selected_ >= 11 && selected_ <= 16)
        originalNote_->setText("This range is shared by all six stat boosters (items 11–16).");
    else if (selected_ >= 1 && selected_ <= 3)
        originalNote_->setText(
            "Zero consumes the item without healing. The description update changes "
            "only one recognizable HP amount; custom wording is preserved.");
    const auto key = definition_["key"].toString();
    if (drafts_.contains(key)) {
        const auto &draft = drafts_[key];
        minimum_->setValue(draft.values[range ? "minimum" : "magnitude"].toInt());
        maximum_->setValue(draft.values["maximum"].toInt());
        description_->setChecked(draft.description);
        discard_->show();
        notice_->setText(
            draft.source == values
                ? "Pending effect changes — Apply or Discard. Switching items retains this draft."
                : "The saved effect changed while this draft was pending. Discard this draft and edit the current values, or undo that other change first.");
    }
}

void ConsumableEditor::rememberDraft() {
    if (refreshing_ || definition_.isEmpty())
        return;
    const auto key = definition_["key"].toString();
    const auto source = project_->consumableEffects()->models()[key].toObject();
    const QJsonObject values =
        definition_["kind"] == "range"
            ? QJsonObject{{"minimum", minimum_->value()}, {"maximum", maximum_->value()}}
            : QJsonObject{{"magnitude", minimum_->value()}};
    if (values == source)
        drafts_.remove(key);
    else
        drafts_[key] = {selected_, drafts_.contains(key) ? drafts_[key].source : source, values,
                        description_->isChecked()};
    discard_->setVisible(drafts_.contains(key));
    if (drafts_.contains(key))
        notice_->setText(
            "Pending effect changes — Apply or Discard. Switching items retains this draft.");
    else
        notice_->clear();
    pending_->notify();
}

Project ConsumableEditor::draftCandidate() {
    auto next = *project_;
    for (auto it = drafts_.cbegin(); it != drafts_.cend(); ++it) {
        if (it->source != project_->consumableEffects()->models()[it.key()].toObject())
            throw Error(
                "A pending effect conflicts with another edit. Review it before applying.");
        next.editConsumableEffect(it.key(), it->values, it->description);
    }
    return next;
}

bool ConsumableEditor::applyDrafts() {
    if (drafts_.isEmpty())
        return true;
    try {
        auto next = draftCandidate();
        if (next.manifest() != project_->manifest())
            undo_->push(new EffectCommand(project_, *project_, std::move(next)));
        drafts_.clear();
        refresh();
        pending_->notify();
        return true;
    } catch (const std::exception &error) {
        notice_->setText(QString::fromUtf8(error.what()));
        return false;
    }
}

void ConsumableEditor::apply(bool restore) {
    if (definition_.isEmpty())
        return;
    try {
        const auto key = definition_["key"].toString();
        if (!restore && drafts_.contains(key) &&
            drafts_[key].source != project_->consumableEffects()->models()[key].toObject())
            throw Error("The saved effect changed. Resolve the pending draft before applying.");
        QJsonObject values =
            definition_["kind"] == "range"
                ? QJsonObject{{"minimum", minimum_->value()}, {"maximum", maximum_->value()}}
                : QJsonObject{{"magnitude", minimum_->value()}};
        if (restore)
            values = ConsumableEffects::load(project_->rom()).models()[key].toObject();
        auto next = *project_;
        next.editConsumableEffect(key, values, description_->isChecked());
        drafts_.remove(key);
        if (next.manifest() != project_->manifest())
            undo_->push(new EffectCommand(project_, *project_, std::move(next)));
        else
            refresh();
        pending_->notify();
    } catch (const std::exception &error) {
        notice_->setText(QString::fromUtf8(error.what()));
    }
}
} // namespace lordly
