#include "app/consumable_editor.h"
#include "app/bugfix_note.h"
#include "app/notice_banner.h"
#include "app/consumable_amount_editor.h"
#include "app/consumable_animation_panel.h"
#include "app/consumable_step_inspector.h"
#include "app/consumable_tree_dialog.h"
#include "app/consumable_tree_edit_service.h"
#include "app/content_refresh.h"
#include "engine/consumable_tree.h"
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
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
    bugfixNote_ = new QLabel;
    bugfixNote_->setObjectName("consumableBugfixNote");
    bugfixNote_->setWordWrap(true);
    bugfixNote_->hide();
    layout->addWidget(bugfixNote_);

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
    templatesBtn_ = makeBtn(barRow2, "Templates…", "itemTemplatesButton",
                            "Apply a curated consumable effect preset to this item.");
    copyItemBtn_ = makeBtn(barRow2, "Copy from item…", "itemCopyFromButton",
                           "Copy another consumable's effect tree onto this item.");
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

    previewBox_ = new QGroupBox("Live Outcome Preview");
    previewBox_->setObjectName("consumableLivePreview");
    auto *previewLay = new QVBoxLayout(previewBox_);
    previewLay->setSpacing(4);
    auto *previewHdr = new QHBoxLayout;
    previewHdr->addWidget(new QLabel("Simulate in:"));
    previewContext_ = new QComboBox;
    previewContext_->setObjectName("consumablePreviewContext");
    previewContext_->addItem("Army Management", false);
    previewContext_->addItem("Battlefield Map", true);
    previewHdr->addWidget(previewContext_);
    previewHdr->addStretch(1);
    previewLay->addLayout(previewHdr);
    previewRows_ = new QLabel;
    previewRows_->setObjectName("consumablePreviewRows");
    previewRows_->setWordWrap(true);
    previewRows_->setTextFormat(Qt::RichText);
    previewRows_->setStyleSheet("QLabel { font-size:11px; color:#2c1d10; }");
    previewLay->addWidget(previewRows_);
    layout->addWidget(previewBox_);
    connect(previewContext_, &QComboBox::currentIndexChanged, this, [this] { updateLivePreview(); });

    nonTreeCard_ = new QGroupBox("Built-In Item Behavior");
    nonTreeCard_->setObjectName("consumableNonTreeCard");
    auto *nonTreeLay = new QVBoxLayout(nonTreeCard_);
    nonTreeBody_ = new QLabel;
    nonTreeBody_->setObjectName("consumableNonTreeBody");
    nonTreeBody_->setWordWrap(true);
    nonTreeBody_->setTextFormat(Qt::RichText);
    nonTreeBody_->setStyleSheet("QLabel { font-size:11px; color:#2c1d10; }");
    nonTreeLay->addWidget(nonTreeBody_);
    nonTreeCard_->hide();
    layout->addWidget(nonTreeCard_);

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
    connect(templatesBtn_, &QPushButton::clicked, this, &ConsumableEditor::showTemplatesDialog);
    connect(copyItemBtn_, &QPushButton::clicked, this, &ConsumableEditor::showCopyFromItemDialog);
    connect(restoreTree_, &QPushButton::clicked, this, [this] {
        try {
            session_.restoreTree(selected_);
            selection_ = model_.initialSelection();
            refresh();
        } catch (const std::exception &error) {
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(error.what()));
        }
    });
    watchProjectChanges(undo, this, Domain::Consumables | Domain::Items | Domain::Names | Domain::GameRules,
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
        const QString ruleOrigin =
            selected_ >= 45 ? "Custom consumable" : custom ? "Custom effect tree" : "Default ROM logic";
        QString extraHint;
        if (selected_ >= 45 && u8(record, 8) == 0)
            extraHint = " · <span style='color:#92400e;'>Set Target mode (1 = Character, 2 = Squad) in Advanced columns to make usable</span>";
        target_->setText(targetInfo + " · " + consumeInfo + " · <i>" + ruleOrigin + "</i>" + extraHint);
    } else {
        target_->setText(selected_ > 0 ? "Original game behavior" : QString());
    }
    if (bugfixNote_) {
        QStringList notes;
        if (bugfixAvailable(project_)) {
            if (selected_ == 28) {
                const bool fix36 = bugfixOn(project_, "allow_sleipnir_on_any_legion_squad");
                notes << (fix36
                              ? QString("%1 active: Figurine of Sleipnir works on any squad in a Legion.")
                                    .arg(bugfixLink("allow_sleipnir_on_any_legion_squad", "Bugfix 3.6"))
                              : QString("Vanilla note: Figurine of Sleipnir only checks the Legion's lead squad unless %1 is enabled.")
                                    .arg(bugfixLink("allow_sleipnir_on_any_legion_squad", "Bugfix 3.6")));
            }
            if (selected_ == 22 || (selected_ >= 9 && selected_ <= 19)) {
                const bool fix225 = bugfixOn(project_, "consumable_caps_and_dowsing_rod_rng");
                notes << (fix225
                              ? QString("%1 active: consumable eligibility/cap checks and Dowsing Rod RNG work cleanly.")
                                    .arg(bugfixLink("consumable_caps_and_dowsing_rod_rng", "Bugfix 2.25"))
                              : QString("Vanilla note: %1 fixes consumable eligibility/cap gaps and Dowsing Rod item RNG.")
                                    .arg(bugfixLink("consumable_caps_and_dowsing_rod_rng", "Bugfix 2.25")));
            }
            if ((selected_ >= 39 && selected_ <= 44) || (selected_ >= 1 && selected_ <= 3)) {
                const bool fix53 = bugfixOn(project_, "pedra_and_single_heal_secondary_guards");
                notes << (fix53
                              ? QString("%1 active: Pedras and single-source heals clear failed secondary effect bytes safely.")
                                    .arg(bugfixLink("pedra_and_single_heal_secondary_guards", "Bugfix 5.3"))
                              : QString("Vanilla note: %1 clears stale secondary effect bytes on Pedras and single-source heals.")
                                    .arg(bugfixLink("pedra_and_single_heal_secondary_guards", "Bugfix 5.3")));
            }
        }
        if (!notes.isEmpty()) {
            const bool allOn = std::all_of(notes.cbegin(), notes.cend(), [](const QString &s) {
                return s.contains("active:");
            });
            setBugfixNote(bugfixNote_, allOn, notes.join("<br>"), notes.join("<br>"));
            bugfixNote_->show();
        } else {
            bugfixNote_->clear();
            bugfixNote_->hide();
        }
    }

    treeHint_->setVisible(treeEditable);
    treeToolbar_->setVisible(treeEditable);
    inspector_->setVisible(treeEditable);
    if (previewBox_)
        previewBox_->setVisible(treeEditable);
    if (nonTreeCard_)
        nonTreeCard_->setVisible(!treeEditable && selected_ > 0);
    if (treeEditable) {
        const auto record = project_->record(Table::Consumables, selected_).bytes;
        const bool armyAllowed = (u8(record, 9) & 1) != 0;
        if (!armyAllowed && previewContext_ && !previewContext_->currentData().toBool()) {
            const QSignalBlocker block(previewContext_);
            previewContext_->setCurrentIndex(1);
        }
        updateLivePreview();
    } else if (selected_ > 0 && nonTreeBody_) {
        struct NonTreeDetail {
            const char *category;
            const char *trigger;
            const char *behavior;
        };
        static const QMap<int, NonTreeDetail> details{
            {8, {"Map Tactical", "Used on the battlefield map (single squad)",
                 "Returns the target squad immediately back to the player's headquarters stronghold."}},
            {20, {"Squad Support", "Used in Army Management or on the battlefield map",
                  "Raises the selected squad's Unity (cohesion) by a random 1 to 5 points, capped at 100. Use animation can be customized above."}},
            {21, {"Map Tactical", "Used on the battlefield map",
                  "Freezes enemy movement and mission clock flow temporarily (Silver Hourglass effect)."}},
            {22, {"Map Tactical", "Used on the battlefield map",
                  "Searches the battlefield for a remaining buried treasure and awards it to the army (see Bugfix 2.25 for vanilla RNG quirk)."}},
            {23, {"Battle / Map Recruitment", "Available in the Battle Action Bar when carried by the squad",
                  "Persuades a non-leader enemy or neutral character during battle to join your army."}},
            {24, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Doubles Soldier graduation progress for the squad leader (Cup of Life)."}},
            {25, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Alters the class promotion path when Soldiers in the squad graduate (Urn of Chaos)."}},
            {26, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Slows down fatigue accumulation while the squad marches on the battlefield (Mirror of Souls / Stone of Quickness)."}},
            {27, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Accelerates HP and fatigue recovery while the squad is resting (Healing Censer)."}},
            {28, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Increases squad movement speed across the battlefield map (Figurine of Sleipnir; see Bugfix 3.6 for Legion squads)."}},
            {29, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Doubles battle and training XP earned by members of the carrying squad (Manual of Warfare)."}},
            {30, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Blocks fallen non-leader squad members from converting into Zombies at mission end (Mastaba's Barrier; see Bugfix 1.13)."}},
            {31, {"Carried Passive", "Active while carried in a squad's item pouch",
                  "Starts battles with extra tactical action charges for the carrying squad (Champion Statuette)."}},
        };
        QString cat, trig, beh;
        if (details.contains(selected_)) {
            cat = details[selected_].category;
            trig = details[selected_].trigger;
            beh = details[selected_].behavior;
        } else if (selected_ >= 39 && selected_ <= 44) {
            cat = "Pedra Summon";
            trig = "Invoked in battle via the Battle Action Bar (when carried by the squad)";
            beh = "Unleashes this Pedra's elemental summon attack across the opposing squad. Edit the Pedra attack power and visuals in Attacks and Effects.";
        } else {
            cat = "Key / Story Item";
            trig = "Checked or granted by Scenario Event Rows and Cutscenes";
            beh = "Reserved for story triggers, town rewards, and campaign progression checks. Cannot be consumed directly from the item pouch.";
        }
        nonTreeBody_->setText(
            QString("<b>Category:</b> %1<br><b>Trigger:</b> %2<br><b>Behavior:</b> %3")
                .arg(cat.toHtmlEscaped(), trig.toHtmlEscaped(), beh.toHtmlEscaped()));
    }
    syncSelection();
}

void ConsumableEditor::updateLivePreview() {
    if (!previewRows_ || !ConsumableTree::supported(selected_))
        return;
    const auto steps = project_->consumableEffects()->tree(selected_);
    const auto record = project_->record(Table::Consumables, selected_).bytes;
    const bool armyAllowed = (u8(record, 9) & 1) != 0;
    const bool mapCtx = previewContext_ ? previewContext_->currentData().toBool() : false;
    if (!mapCtx && !armyAllowed) {
        previewRows_->setText(
            "<span style='color:#7a6750; font-style:italic;'>Army Management use is disabled on this "
            "item's target flags (Battlefield Map only). Switch to Battlefield Map above to preview outcomes.</span>");
        return;
    }

    static const QVector<ConsumablePreviewTarget> archetypes{
        {"Healthy Character", false, 200, 200, 200, 0, false, 15, 1, 2, false, false, false, 55, 50, 50, false},
        {"Injured & Fatigued", false, 80, 200, 200, 65, false, 15, 1, 2, false, true, false, 55, 50, 50, false},
        {"Fallen (0 HP)", false, 0, 200, 200, 20, false, 15, 1, 2, true, false, false, 55, 50, 50, false},
        {"Petrified", false, 160, 200, 200, 10, true, 15, 1, 2, false, false, false, 55, 50, 50, false},
        {"Soldier Group (2/3)", true, 100, 150, 100, 0, false, 10, 1, 0, false, false, false, 50, 50, 50, false},
    };
    QStringList lines;
    for (const auto &target : archetypes) {
        const auto out = ConsumableTree::simulate(steps, mapCtx, target);
        const QString badge = out.usable
            ? QString("<span style='color:#166534; font-weight:700;'>Usable</span>")
            : QString("<span style='color:#7a6750;'>Blocked</span>");
        lines << QString("<b>%1:</b> %2 · %3")
                     .arg(target.name.toHtmlEscaped(), badge, out.summary.toHtmlEscaped());
    }
    previewRows_->setText(lines.join("<br>"));
}

void ConsumableEditor::showTemplatesDialog() {
    if (!ConsumableTree::supported(selected_))
        return;
    QDialog dlg(this);
    dlg.setObjectName("consumableTemplatesDialog");
    dlg.setWindowTitle("Consumable Effect Templates");
    dlg.resize(560, 380);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(
        "Choose a preset effect template to replace this item's current effect tree (undoable):"));
    auto *list = new QListWidget(&dlg);
    list->setObjectName("consumableTemplatesList");
    const auto templates = ConsumableTree::templates();
    for (int i = 0; i < templates.size(); ++i) {
        auto *item = new QListWidgetItem(
            QString("[%1]  %2").arg(templates[i].category, templates[i].name), list);
        item->setData(Qt::UserRole, i);
    }
    lay->addWidget(list, 1);
    auto *desc = new QLabel(&dlg);
    desc->setWordWrap(true);
    desc->setStyleSheet("QLabel { color:#4a3721; padding:4px 2px; }");
    lay->addWidget(desc);
    connect(list, &QListWidget::currentRowChanged, &dlg, [desc, templates](int row) {
        desc->setText(row >= 0 && row < templates.size() ? templates[row].description : QString{});
    });
    if (list->count() > 0)
        list->setCurrentRow(0);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText("Apply Template");
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    lay->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted || list->currentRow() < 0)
        return;
    const auto &chosen = templates[list->currentRow()];
    try {
        auto effects = *project_->consumableEffects();
        effects.setTree(selected_, chosen.steps);
        auto next = *project_;
        next.setConsumableEffects(effects.json());
        model_ = ConsumableTreeModel(chosen.steps);
        selection_ = model_.initialSelection();
        session_.commit(std::move(next), selected_, -1);
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::showCopyFromItemDialog() {
    if (!ConsumableTree::supported(selected_))
        return;
    QDialog dlg(this);
    dlg.setObjectName("consumableCopyDialog");
    dlg.setWindowTitle("Copy Effect Tree from Another Consumable");
    dlg.resize(520, 360);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel("Select a consumable to copy its effect tree onto this item (undoable):"));
    auto *list = new QListWidget(&dlg);
    list->setObjectName("consumableCopyList");
    const auto &effects = *project_->consumableEffects();
    for (const auto &rec : project_->records(Table::Consumables)) {
        if (!ConsumableTree::supported(rec.id) || rec.id == selected_ ||
            project_->contentDeleted("consumables", rec.id))
            continue;
        const bool isCustom = effects.trees().contains(QString::number(rec.id));
        const auto tree = effects.tree(rec.id);
        const QString firstStep =
            tree.isEmpty() ? QString("Empty") : consumableStepLabel(*project_, tree.first().toObject());
        auto *item = new QListWidgetItem(
            QString("%1 · %2  [%3]  (%4)")
                .arg(rec.id)
                .arg(rec.name.simplified())
                .arg(isCustom ? "Custom" : "Default", firstStep),
            list);
        item->setData(Qt::UserRole, rec.id);
    }
    lay->addWidget(list, 1);
    if (list->count() > 0)
        list->setCurrentRow(0);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText("Copy Effects");
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    lay->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted || !list->currentItem())
        return;
    const int srcId = list->currentItem()->data(Qt::UserRole).toInt();
    try {
        const auto copiedSteps = effects.tree(srcId);
        auto updated = effects;
        updated.setTree(selected_, copiedSteps);
        auto next = *project_;
        next.setConsumableEffects(updated.json());
        model_ = ConsumableTreeModel(copiedSteps);
        selection_ = model_.initialSelection();
        session_.commit(std::move(next), selected_, -1);
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}

void ConsumableEditor::renderTree(bool editable) {
    const QSignalBlocker block(tree_);
    tree_->clear();
    QString trigger = "WHEN item is used";
    if (selected_ >= 24 && selected_ <= 31)
        trigger = "WHILE carried by the squad";
    else if (selected_ >= 32 && selected_ <= 38)
        trigger = "WHEN referenced by a story event";
    else if (selected_ >= 39 && selected_ <= 44)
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
                when, {native.value(selected_, (selected_ >= 39 && selected_ <= 44)
                                                   ? "Invoke the assigned Pedra attack"
                                                   : "Used by story events")});
        tree_->expandAll();
        return;
    }
    if (model_.node(0).children.isEmpty())
        trigger += " (no effects, item cannot be used yet)";
    auto root = new QTreeWidgetItem(tree_, {trigger});
    {
        QFont rf = root->font(0);
        rf.setBold(true);
        root->setFont(0, rf);
        root->setForeground(0, QBrush(QColor("#3b2816")));
    }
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
        if (step.condition()) {
            QFont f = row->font(0);
            f.setBold(true);
            row->setFont(0, f);
            row->setForeground(0, QBrush(QColor("#1e3a8a")));
            row->setBackground(0, QBrush(QColor("#e8f0fa")));
        } else {
            row->setForeground(0, QBrush(QColor("#2c1d10")));
        }
        if (selection_ == id)
            tree_->setCurrentItem(row);
        if (step.condition()) {
            for (int arm : step.children) {
                const bool isThen = (arm == step.children.first());
                QString label = isThen ? "THEN" : "ELSE";
                if (model_.node(arm).children.isEmpty())
                    label += " (empty)";
                auto *armItem = new QTreeWidgetItem(row, {label});
                QFont af = armItem->font(0);
                af.setBold(true);
                armItem->setFont(0, af);
                armItem->setForeground(0, QBrush(QColor(isThen ? "#166534" : "#92400e")));
                armItem->setBackground(0, QBrush(QColor(isThen ? "#e4f3e8" : "#f7ead6")));
                renderBranch(armItem, arm);
            }
        }
    }
}
} // namespace lordly
