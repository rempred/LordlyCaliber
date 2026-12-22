#include "app/consumable_editor.h"
#include "app/notice_banner.h"
#include "app/consumable_amount_editor.h"
#include "app/consumable_animation_panel.h"
#include "app/consumable_step_inspector.h"
#include "app/consumable_tree_dialog.h"
#include "app/consumable_tree_edit_service.h"
#include "app/content_refresh.h"
#include "engine/consumable_tree.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace lordly {
namespace {
int identity(const QTreeWidgetItem *item) {
    return item ? item->data(0, ConsumableIdentityRole).toInt() : 0;
}

QString branchLabel(const QList<int> &path) {
    if (path.isEmpty())
        return "WHEN item is used";
    QStringList labels;
    for (int i = 0; i < path.size(); i += 2)
        labels << QString("IF %1 %2").arg(path[i] + 1).arg(path[i + 1] ? "ELSE" : "THEN");
    return labels.join(" / ");
}

void bindShortcut(QWidget *owner, QPushButton *button, QKeySequence key) {
    auto shortcut = new QShortcut(key, owner);
    shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(shortcut, &QShortcut::activated, button, &QPushButton::click);
    button->setToolTip(button->toolTip() + " (" + key.toString(QKeySequence::NativeText) + ")");
}
} // namespace

ConsumableEditor::ConsumableEditor(Project *project, QUndoStack *undo,
                                   std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), session_(project, undo) {
    setObjectName("consumableEffectEditor");
    auto layout = new QVBoxLayout(this);
    heading_ = new QLabel;
    target_ = new QLabel;
    heading_->setWordWrap(true);
    target_->setWordWrap(true);
    layout->addWidget(heading_);
    layout->addWidget(target_);

    notice_ = new QLabel;
    notice_->setObjectName("effectNotice");
    notice_->setWordWrap(true);
    animations_ = new ConsumableAnimationPanel(session_, notice_);
    layout->addWidget(animations_);

    auto treeGroup = new QGroupBox("Effects && conditions");
    treeGroup->setObjectName("consumableTreeGroup");
    auto treeGroupLayout = new QVBoxLayout(treeGroup);
    treeHint_ = new QLabel(
        "Select a branch to add steps. Drag an effect or use Move to branch.");
    treeHint_->setWordWrap(true);
    treeGroupLayout->addWidget(treeHint_);

    tree_ = createConsumableTreeView(model_, [this](int effect, int branch) {
        return moveEffect(effect, branch);
    });
    tree_->setObjectName("consumableTreeOverview");
    tree_->setColumnCount(1);
    tree_->setHeaderHidden(true);
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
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
                           "Choose which branch to keep and preview the number of removed steps.");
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
    auto destinationRow = new QHBoxLayout;
    destinations_ = new QComboBox;
    destinations_->setObjectName("itemMoveDestination");
    destinations_->setAccessibleName("Destination branch");
    destinations_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    destinationRow->addWidget(destinations_, 1);
    moveTo_ = makeBtn(destinationRow, "Move to branch", "itemMoveToBranch");
    toolbarStack->addLayout(destinationRow);
    toolbarStack->addWidget(insertionHint_);
    treeGroupLayout->addWidget(treeToolbar_);
    layout->addWidget(treeGroup, 1);

    inspector_ = new ConsumableStepInspector(project_, [this](const QJsonObject &requested) {
        editTree([&](auto &edit) { return edit.replace(selection_, requested); }, true);
    });
    layout->addWidget(inspector_);
    amounts_ = new ConsumableAmountEditor(session_, notice_);
    layout->addWidget(amounts_);
    layout->addWidget(notice_);

    connect(tree_, &QTreeWidget::currentItemChanged, this, &ConsumableEditor::syncSelection);
    connect(addEffectBtn_, &QPushButton::clicked, this, [this] {
        editTree([this](auto &edit) { return edit.add(selection_, false); });
    });
    connect(addIfBtn_, &QPushButton::clicked, this, [this] {
        editTree([this](auto &edit) { return edit.add(selection_, true); });
    });
    bindShortcut(treeGroup, addEffectBtn_, QKeySequence(Qt::Key_Insert));
    bindShortcut(treeGroup, addIfBtn_, QKeySequence(Qt::SHIFT | Qt::Key_Insert));
    bindShortcut(treeGroup, moveUpBtn_, QKeySequence(Qt::ALT | Qt::Key_Up));
    bindShortcut(treeGroup, moveDownBtn_, QKeySequence(Qt::ALT | Qt::Key_Down));
    connect(wrapIfBtn_, &QPushButton::clicked, this, [this] {
        editTree([this](auto &edit) { return edit.wrap(selection_); });
    });
    connect(unwrapIfBtn_, &QPushButton::clicked, this, &ConsumableEditor::unwrapSelectedIf);
    connect(moveUpBtn_, &QPushButton::clicked, this, [this] { moveSelectedStep(-1); });
    connect(moveDownBtn_, &QPushButton::clicked, this, [this] { moveSelectedStep(1); });
    connect(moveTo_, &QPushButton::clicked, this, [this] {
        moveEffect(selection_, destinations_->currentData().toInt());
    });
    connect(removeStepBtn_, &QPushButton::clicked, this, [this] {
        editTree([this](auto &edit) { return edit.remove(selection_); });
    });
    connect(restoreTree_, &QPushButton::clicked, this, [this] {
        try {
            session_.restoreTree(selected_);
            selection_ = model_.initialSelection();
            refresh();
        } catch (const std::exception &error) {
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(error.what()));
        }
    });
    watchProjectChanges(undo, this, Domain::Consumables | Domain::Items | Domain::Names,
                        [this, changed = std::move(changed)](const ProjectChangeSet &) {
        refresh();
        changed();
    });
    refresh();
}

void ConsumableEditor::selectConsumable(int id) {
    if (selected_ != id) {
        selected_ = id;
        model_ = ConsumableTreeModel{};
        selection_ = 0;
    }
    refresh();
}

void ConsumableEditor::setAdvancedVisible(bool visible) {
    advanced_ = visible;
    amounts_->select(selected_, advanced_);
}

bool ConsumableEditor::editTree(const std::function<int(ConsumableTreeEditService &)> &edit,
                                bool merge) {
    if (!ConsumableTree::supported(selected_))
        return false;
    try {
        auto candidate = model_;
        ConsumableTreeEditService service(candidate);
        const int destination = edit(service);
        auto effects = *project_->consumableEffects();
        effects.setTree(selected_, candidate.steps());
        auto next = *project_;
        next.setConsumableEffects(effects.json());

        // Publish the selection before the synchronous undo notification renders the view.
        model_ = std::move(candidate);
        selection_ = destination;
        clearNotice(notice_);
        if (effects.json() == project_->consumableEffects()->json())
            refresh();
        else
            session_.commit(std::move(next), selected_, merge ? destination : -1);
        return true;
    } catch (const std::exception &error) {
        refresh();
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(error.what()));
        return false;
    }
}

void ConsumableEditor::syncSelection() {
    if (!ConsumableTree::supported(selected_))
        return;
    selection_ = identity(tree_->currentItem());
    const auto &selected = model_.node(selection_);
    const bool active = !selected.branch();
    const int index = model_.index(selection_);
    wrapIfBtn_->setEnabled(active);
    unwrapIfBtn_->setEnabled(selected.condition());
    removeStepBtn_->setEnabled(active);
    moveUpBtn_->setEnabled(index > 0);
    moveDownBtn_->setEnabled(active && index + 1 < model_.node(selected.parent).children.size());

    const int effectBranch = model_.insertionBranch(selection_, false);
    const int ifBranch = model_.insertionBranch(selection_, true);
    const auto label = branchLabel(model_.path(effectBranch));
    if (effectBranch != ifBranch)
        insertionHint_->setText("Add Effect to " + label + ". Add IF at the top level.");
    else if (active && !selected.condition())
        insertionHint_->setText("Insert after the selected effect in " + label);
    else
        insertionHint_->setText("Append to " + label);
    updateDestinations();
    inspector_->select(selected_, selection_, selected.fields);
}

void ConsumableEditor::updateDestinations() {
    destinations_->clear();
    for (int branch : model_.destinations(selection_))
        destinations_->addItem(branchLabel(model_.path(branch)), branch);
    destinations_->setEnabled(destinations_->count() > 0);
    moveTo_->setEnabled(destinations_->isEnabled());
}

void ConsumableEditor::moveSelectedStep(int delta) {
    const int parent = model_.node(selection_).parent;
    const int position = model_.index(selection_) + delta;
    editTree([&](auto &edit) { return edit.move(selection_, parent, position); });
}

bool ConsumableEditor::moveEffect(int effect, int branch) {
    return editTree([&](auto &edit) {
        // Moving a default effect carries this item's displayed amount, without
        // applying its ROM draft or changing another item's shared range.
        if (session_.drafts().contains(selected_) &&
            !project_->consumableEffects()->trees().contains(QString::number(selected_))) {
            auto preview = *project_->consumableEffects();
            const auto draft = session_.drafts().value(selected_);
            preview.setModel(draft.key, draft.values);
            const ConsumableTreeModel defaults(preview.tree(selected_));
            const int source = defaults.at(model_.path(effect));
            if (source >= 0)
                edit.replace(effect, defaults.node(source).fields);
        }
        return edit.move(effect, branch);
    });
}

void ConsumableEditor::unwrapSelectedIf() {
    const auto &condition = model_.node(selection_);
    if (!condition.condition())
        return;
    using Keep = ConsumableTreeEditService::Keep;
    const int yes = model_.stepCount(condition.children[0]);
    const int no = model_.stepCount(condition.children[1]);
    QDialog dialog(this);
    dialog.setObjectName("consumableUnwrapDialog");
    dialog.setWindowTitle("Unwrap IF");
    auto layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel("Choose which steps to keep. Counts include the IF itself."));
    auto count = [](int steps) {
        return steps == 1 ? QString("1 step") : QString("%1 steps").arg(steps);
    };
    auto preview = new QLabel(QString("Keep THEN removes %1.\nKeep ELSE removes %2.\n"
                                      "Remove both removes %3.")
                                   .arg(count(1 + no), count(1 + yes), count(1 + yes + no)));
    preview->setObjectName("consumableUnwrapPreview");
    layout->addWidget(preview);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    Keep choice = Keep::Neither;
    auto option = [&](const QString &label, Keep arm) {
        auto button = buttons->addButton(label, QDialogButtonBox::ActionRole);
        connect(button, &QPushButton::clicked, &dialog, [&, arm] {
            choice = arm;
            dialog.accept();
        });
    };
    option("Keep THEN", Keep::Then);
    option("Keep ELSE", Keep::Else);
    option("Remove both", Keep::Neither);
    buttons->button(QDialogButtonBox::Cancel)->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted)
        editTree([&](auto &edit) { return edit.unwrap(selection_, choice); });
}

void ConsumableEditor::refresh() {
    const bool treeEditable = ConsumableTree::supported(selected_);
    const bool custom = project_->consumableEffects()->trees().contains(QString::number(selected_));
    if (treeEditable) {
        const auto steps = project_->consumableEffects()->tree(selected_);
        if (steps != model_.steps()) {
            const auto previous = model_.path(selection_);
            model_ = ConsumableTreeModel(steps);
            selection_ = previous.isEmpty() ? -1 : model_.at(previous);
            if (selection_ < 0)
                selection_ = model_.initialSelection();
        }
    }

    animations_->select(selected_);
    amounts_->select(selected_, advanced_);
    renderTree(treeEditable);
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

    treeHint_->setVisible(treeEditable);
    treeToolbar_->setVisible(treeEditable);
    inspector_->setVisible(treeEditable);
    syncSelection();
}

void ConsumableEditor::renderTree(bool editable) {
    const QSignalBlocker block(tree_);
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
    if (!editable) {
        auto when = new QTreeWidgetItem(tree_, {trigger});
        static const QMap<int, QString> native = {
            {8, "Return the squad to base"},
            {20, "Raise squad Unity by a random 1 to 5, up to 100"},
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
        return;
    }
    if (model_.node(0).children.isEmpty())
        trigger += " (no effects, item cannot be used yet)";
    auto root = new QTreeWidgetItem(tree_, {trigger});
    renderBranch(root, 0);
    tree_->expandAll();
    if (tree_->currentItem())
        tree_->scrollToItem(tree_->currentItem());
}

void ConsumableEditor::renderBranch(QTreeWidgetItem *parent, int branch) {
    parent->setData(0, ConsumableBranchRole, QVariant::fromValue(model_.path(branch)));
    parent->setData(0, ConsumableIdentityRole, branch);
    if (selection_ == branch)
        tree_->setCurrentItem(parent);
    for (int id : model_.node(branch).children) {
        const auto &step = model_.node(id);
        const auto text = consumableStepLabel(*project_, step.fields);
        auto row = new QTreeWidgetItem(parent, {text});
        row->setData(0, Qt::UserRole, QVariant::fromValue(model_.path(id)));
        row->setData(0, ConsumableNodeRole, step.fields);
        row->setData(0, ConsumableIdentityRole, id);
        row->setToolTip(0, text);
        if (selection_ == id)
            tree_->setCurrentItem(row);
        if (step.condition()) {
            for (int arm : step.children) {
                QString label = arm == step.children.first() ? "THEN" : "ELSE";
                if (model_.node(arm).children.isEmpty())
                    label += " (empty)";
                renderBranch(new QTreeWidgetItem(row, {label}), arm);
            }
        }
    }
}
} // namespace lordly
