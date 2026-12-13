#include "app/scene_action_editor.h"
#include "app/content_refresh.h"
#include "app/pending_edits.h"
#include "app/scene_action_inspector.h"
#include "app/scene_action_model.h"
#include "app/scene_dialogue_dialog.h"
#include "app/scene_pose_dialog.h"
#include "app/scene_selection_controller.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSplitter>
#include <QUndoStack>
#include <QVBoxLayout>

namespace lordly {
SceneActionEditor::SceneActionEditor(Project *project, QUndoStack *undo,
                                     std::function<void()> changed, QWidget *parent,
                                     SceneSelectionController *selection)
    : QWidget(parent), selection_(selection ? selection : new SceneSelectionController(this)),
      key_(selection_->current().sceneId), service_(project, undo), project_(project), undo_(undo),
      changed_(std::move(changed)) {
    if (!selection)
        selection_->setDraftGuard([this] { return property("invalidEdits").toBool(); });
    setObjectName("sceneActionEditor");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    destination_ = new QLabel;
    destination_->setObjectName("sceneInsertionDestination");
    destination_->setTextFormat(Qt::PlainText);
    destination_->setWordWrap(true);
    layout->addWidget(destination_);

    auto quickGrid = new QGridLayout;
    quickGrid->setContentsMargins(0, 0, 0, 0);
    quickGrid->setHorizontalSpacing(4);
    quickGrid->setVerticalSpacing(3);
    auto makeQuick = [&](const QString &label, const QString &objName, const QString &tip,
                         quint32 kind, int r, int c) {
        auto *btn = new QPushButton(label);
        btn->setObjectName(objName);
        btn->setToolTip(tip);
        quickGrid->addWidget(btn, r, c);
        connect(btn, &QPushButton::clicked, this,
                [this, kind] { insert(kind, insertionDestination()); });
        return btn;
    };
    quickActor_ = new QPushButton("+ Actor");
    quickActor_->setObjectName("sceneQuickAddActor");
    quickActor_->setToolTip(
        "Place a named character or cutscene actor on stage with non-overlapping positioning.");
    quickGrid->addWidget(quickActor_, 0, 0);
    connect(quickActor_, &QPushButton::clicked, this, [this] { composePoseStep(true); });
    quickDialogue_ =
        makeQuick("+ Dialogue", "sceneQuickAddDialogue",
                  "Add a spoken line right after the selected step or branch.", 0xbf, 0, 1);
    quickChoice_ = makeQuick("+ Choice", "sceneQuickAddChoice",
                             "Add a two-option player choice right after the selected step.",
                             SceneActions::Choice, 0, 2);
    quickWait_ = makeQuick("+ Wait", "sceneQuickAddWait",
                           "Add a timed pause after the selected step.", 0xe, 0, 3);
    quickPose_ = new QPushButton("+ Animation");
    quickPose_->setObjectName("sceneQuickAddPose");
    quickPose_->setToolTip(
        "Pick an animation key or class pose visually and insert it after the selected step.");
    quickGrid->addWidget(quickPose_, 1, 0);
    connect(quickPose_, &QPushButton::clicked, this, [this] { composePoseStep(false); });
    quickMove_ = makeQuick("+ Move", "sceneQuickAddMove",
                           "Add an Actor movement step after the selected step.", 7, 1, 1);
    quickFlag_ = makeQuick("+ Flag", "sceneQuickAddFlag",
                           "Set, clear, or toggle a persistent story flag after the selected step.",
                           SceneActions::SetStoryFlag, 1, 2);
    layout->addLayout(quickGrid);

    auto split = new QSplitter(Qt::Vertical);
    split->setChildrenCollapsible(false);
    list_ = new QListWidget;
    list_->setObjectName("sceneActionList");
    list_->setMinimumHeight(65);
    list_->setWordWrap(true);
    split->addWidget(list_);
    auto area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setMinimumHeight(90);
    selection_->guard(list_);
    inspector_ = new SceneActionInspector(project_, undo_, service_, changed_);
    area->setWidget(inspector_);
    split->addWidget(area);
    split->setSizes({190, 300});
    layout->addWidget(split, 1);

    auto primaryStepBar = new QHBoxLayout;
    primaryStepBar->setContentsMargins(0, 0, 0, 0);
    remove_ = new QPushButton("Remove");
    remove_->setObjectName("sceneActionRemove");
    remove_->setToolTip("Remove the selected action.");
    primaryStepBar->addWidget(remove_);
    advancedInsertToggle_ = new QPushButton("Show advanced insertion");
    advancedInsertToggle_->setObjectName("sceneToggleAdvancedInsert");
    advancedInsertToggle_->setCheckable(true);
    advancedInsertToggle_->setVisible(false);
    primaryStepBar->addStretch();
    primaryStepBar->addWidget(advancedInsertToggle_);
    layout->addLayout(primaryStepBar);

    advancedInsertBox_ = new QWidget;
    advancedInsertBox_->setObjectName("sceneAdvancedInsertBox");
    auto advInsertLayout = new QVBoxLayout(advancedInsertBox_);
    advInsertLayout->setContentsMargins(0, 0, 0, 0);
    advInsertLayout->setSpacing(3);
    auto addTargetRow = new QHBoxLayout;
    kind_ = new QComboBox;
    kind_->setObjectName("sceneActionKind");
    kind_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    kind_->setMinimumContentsLength(10);
    const auto kinds = SceneActions::kinds();
    for (auto [kind, label] : kinds.asKeyValueRange())
        kind_->addItem(label, kind);
    {
        const QSignalBlocker b(kind_);
        kind_->setCurrentIndex(kind_->findData(7));
    }
    addTargetRow->addWidget(kind_, 1);
    position_ = new QComboBox;
    position_->setObjectName("sceneActionPosition");
    position_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    position_->setMinimumContentsLength(12);
    addTargetRow->addWidget(position_, 1);
    advInsertLayout->addLayout(addTargetRow);
    placementReason_ = new QLabel;
    placementReason_->setObjectName("scenePlacementReason");
    placementReason_->setWordWrap(true);
    placementReason_->hide();
    advInsertLayout->addWidget(placementReason_);
    auto addButtonsRow = new QHBoxLayout;
    insert_ = new QPushButton("Add");
    insert_->setObjectName("sceneActionInsert");
    insert_->setToolTip("Add action before the chosen position.");
    addButtonsRow->addWidget(insert_);
    insertTimed_ = new QPushButton("At playhead");
    insertTimed_->setObjectName("sceneActionInsertAtPlayhead");
    insertTimed_->setToolTip("Insert at the preview's current update. Timed waits are split while "
                             "preserving their remaining duration.");
    addButtonsRow->addWidget(insertTimed_);
    move_ = new QPushButton("Move");
    move_->setObjectName("sceneActionMove");
    move_->setToolTip("Move the selected action to the chosen position.");
    addButtonsRow->addWidget(move_);
    advInsertLayout->addLayout(addButtonsRow);
    layout->addWidget(advancedInsertBox_);
    connect(advancedInsertToggle_, &QPushButton::toggled, this, [this](bool open) {
        advancedInsertToggle_->setText(open ? "Hide advanced insertion"
                                            : "Show advanced insertion");
        advancedInsertBox_->setVisible(open || !storyMode_ || technicalControlsVisible_);
        if (open)
            updateTimedControl();
    });
    hold_ = new QPushButton("Hold until finished");
    hold_->setObjectName("sceneHoldUntilFinished");
    hold_->hide();
    layout->addWidget(hold_);
    exitWarning_ = new QLabel;
    exitWarning_->setObjectName("sceneExitWarning");
    exitWarning_->setWordWrap(true);
    layout->addWidget(exitWarning_);
    connect(insertTimed_, &QPushButton::clicked, this,
            [this] { addAtPlayhead(kind_->currentData().toUInt()); });
    connect(hold_, &QPushButton::clicked, this, &SceneActionEditor::holdBeforeExit);
    notice_ = new QLabel("Select an action to edit.");
    notice_->setObjectName("sceneActionStatus");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    text_ = new QPushButton("Edit dialogue text");
    text_->setObjectName("sceneActionEditText");
    text_->setVisible(false);
    layout->addWidget(text_);
    connect(text_, &QPushButton::clicked, this, [this] {
        const int idx = model_->selectedActionIndex();
        if (!key_ || idx < 0 || idx >= model_->actions_.size() || !selection_->canChange())
            return;
        const auto program = project_->scenePrograms()->program(key_);
        const auto &c = program.commands[model_->actions_[idx].command];
        if (c.opcode == 0xbf)
            changeDialogue(model_->actions_[idx].kind == SceneActionKind::Choice);
    });
    positionPick_ = new QPushButton("Choose position in preview");
    positionPick_->setObjectName("sceneActionChoosePosition");
    positionPick_->hide();
    layout->addWidget(positionPick_);
    connect(positionPick_, &QPushButton::clicked, this, [this] {
        const int idx = model_->selectedActionIndex();
        if (!key_ || idx < 0 || idx >= model_->actions_.size() || !selection_->canChange())
            return;
        const int at = model_->actions_[idx].command;
        const auto c = project_->scenePrograms()->program(key_).commands[at];
        if ((c.opcode == 3 || c.opcode == 0x14 || c.opcode == 7) && c.operands[0] < 28)
            emit choosePosition(at, int(c.operands[0]));
    });
    discard_ = new QPushButton("Discard incomplete input");
    discard_->setObjectName("sceneActionDiscard");
    discard_->setEnabled(false);
    layout->addWidget(discard_);
    model_ = new SceneActionModel(project_, list_, position_, this);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int) {
        if (editing_ || !selection_->canChange())
            return;
        model_->keepMoveBoundary(-1);
        publishSelection();
        showAction();
        const auto command = selection_->current().command;
        if (command >= 0) {
            emit commandSelected(command);
            emit actionActivated(command);
        }
    });
    connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item || editing_ || !selection_->canChange())
            return;
        if (item->data(SceneActionModel::kSetupHeaderRole).toBool())
            model_->toggleSetupCollapsed();
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
        if (!selected() || !selection_->canChange())
            return;
        switch (selected()->kind) {
        case SceneActionKind::Dialogue:
        case SceneActionKind::DialogueWindow:
        case SceneActionKind::Choice:
            changeDialogue(selected()->kind == SceneActionKind::Choice);
            break;
        case SceneActionKind::SetActorPose:
        case SceneActionKind::CreateActor:
        case SceneActionKind::CreateClassActor:
        case SceneActionKind::SetActorClassPose:
        case SceneActionKind::CreateSceneSprite:
        case SceneActionKind::SetSceneSpritePose:
            changeStepPose();
            break;
        default:
            break;
        }
    });
    connect(kind_, &QComboBox::currentIndexChanged, this, [this] {
        if (storyMode_ && !technicalControlsVisible_ && advancedInsertToggle_ &&
            !advancedInsertToggle_->isChecked()) {
            advancedInsertToggle_->setChecked(true);
        }
        updateStructureControls();
    });
    connect(position_, &QComboBox::currentIndexChanged, this,
            [this] { updateStructureControls(); });
    connect(insert_, &QPushButton::clicked, this,
            [this] { insert(kind_->currentData().toUInt(), insertionDestination()); });
    connect(remove_, &QPushButton::clicked, this, [this] { changeStructure(true); });
    connect(move_, &QPushButton::clicked, this, [this] { changeStructure(false); });

    connect(inspector_, &SceneActionInspector::poseRequested, this,
            &SceneActionEditor::changeStepPose);
    connect(inspector_, &SceneActionInspector::dialogueRequested, this,
            [this](bool choice) { changeDialogue(choice); });
    connect(inspector_, &SceneActionInspector::refreshRequested, this, &SceneActionEditor::refresh);
    connect(inspector_, &SceneActionInspector::redisplayRequested, this,
            &SceneActionEditor::showAction);
    connect(inspector_, &SceneActionInspector::notice, notice_, &QLabel::setText);
    connect(inspector_, &SceneActionInspector::validity, this, &SceneActionEditor::validity);
    connect(inspector_, &SceneActionInspector::invalidInput, this,
            [this](const EditStatusEntry &issue) {
                status_->entries = [issue] { return QVector<EditStatusEntry>{issue}; };
            });
    status_ = new PendingEdits(this);
    status_->discard = [this] { discard_->click(); };
    connect(discard_, &QPushButton::clicked, this, [this] {
        editing_ = true;
        validity(true);
        showAction();
        editing_ = false;
        if (changed_)
            changed_();
    });
    updateStructureControls();
    watchProjectChanges(undo_, this, Domain::Classes | Domain::Names,
                        [this](const ProjectChangeSet &) { inspector_->refreshClassChoices(); });
}

void SceneActionEditor::setStoryMode(bool storyMode, bool showTechnicalControls) {
    const bool modeChanged = (storyMode_ != storyMode);
    storyMode_ = storyMode;
    technicalControlsVisible_ = showTechnicalControls;
    if (advancedInsertToggle_)
        advancedInsertToggle_->setVisible(storyMode_ && !technicalControlsVisible_);
    if (advancedInsertBox_) {
        const bool showAdv = !storyMode_ || technicalControlsVisible_ ||
                             (advancedInsertToggle_ && advancedInsertToggle_->isChecked());
        advancedInsertBox_->setVisible(showAdv);
    }
    if (!selection_->canChange())
        return;
    if (modeChanged && key_)
        refresh(selection_->current().command);
    else if (key_)
        showAction();
}

const SceneAction *SceneActionEditor::selected() const {
    const int i = model_->selectedActionIndex();
    return i >= 0 && i < model_->actions_.size() ? &model_->actions_[i] : nullptr;
}

void SceneActionEditor::publishSelection(int command) {
    if (!key_)
        return;
    const int branch = model_->selectedBranch();
    if (command < 0)
        command = selected() ? selected()->command : branch;
    selection_->selectCommand(key_, project_->scenePrograms()->program(key_), command,
                              model_->selectedActionIndex(), branch);
}

void SceneActionEditor::refresh(int command) {
    if (!selection_->canChange())
        return;
    model_->refresh(key_, command, storyMode_, technicalControlsVisible_);
    if (selected() && (command < selected()->command ||
                       command >= selected()->command + selected()->commandCount))
        command = selected()->command;
    publishSelection(command);
    emit castNamesChanged(key_, model_->castNames);
    emit dialogueLabelsChanged(key_, model_->dialogueLabels, model_->branchAnswers);
    showAction();
}

QMap<int, QString> SceneActionEditor::currentCastNames() const {
    return model_->castNames;
}

void SceneActionEditor::validity(bool valid) {
    const bool wasInvalid = property("invalidEdits").toBool();
    if (valid)
        status_->entries = {};
    setProperty("invalidEdits", !valid);
    list_->setEnabled(valid);
    discard_->setEnabled(!valid);
    updateStructureControls();
    status_->notify();
    if (wasInvalid != !valid)
        emit validityChanged();
}

void SceneActionEditor::selectScene(SceneId key, int command) {
    if (editing_ || !selection_->canChange())
        return;
    if (inspector_->editing() || !selection_->selectScene(key))
        return;
    exitWarning_->clear();
    hold_->hide();
    exitWord_ = -1;
    refresh(command);
}

void SceneActionEditor::selectWord(int word) {
    if (!key_ || word < 0 || editing_ || !selection_->canChange())
        return;
    const auto program = project_->scenePrograms()->program(key_);
    for (int i = 0; i < program.commands.size(); ++i)
        if (int(program.commands[i].word) >= word) {
            selectCommand(i);
            emit commandSelected(i);
            emit actionActivated(i);
            return;
        }
}

bool SceneActionEditor::selectSprite(int slot) {
    return selectObject(true, slot);
}
bool SceneActionEditor::selectActor(int slot) {
    return selectObject(false, slot);
}

bool SceneActionEditor::selectObject(bool sprite, int slot) {
    if (editing_ || !selection_->canChange() || !key_ || slot < 0 || slot >= (sprite ? 30 : 28))
        return false;
    const int idx = sprite ? model_->findSprite(slot) : model_->findActor(slot);
    if (idx < 0)
        return false;
    selection_->selectCast({sprite ? SceneObjectKind::Sprite : SceneObjectKind::Actor, slot});
    const int command = model_->actions_[idx].command;
    selectCommand(command);
    emit commandSelected(command);
    return true;
}

void SceneActionEditor::selectCommand(int command) {
    if (!key_ || editing_ || inspector_->editing() || !selection_->canChange() ||
        (command >= 0 && model_->branchDestination() == command))
        return;
    const bool changed = model_->selectCommand(command);
    publishSelection(command);
    if (changed)
        showAction();
}

void SceneActionEditor::updateTimeline(SceneId id, const QMap<int, int> &times, int word,
                                       int tick) {
    if (!selection_->setPlayhead(id, tick) || !key_)
        return;
    const bool changed = model_->commandTimes_ != times;
    model_->updateTimeline(id, times, word, tick);
    if (changed && insertionDestination() >= 0)
        refreshDestination();
    if (advancedInsertBox_->isVisible())
        updateTimedControl();
}

void SceneActionEditor::reportExit(SceneId id, int word, const QSet<int> &actors, bool fade,
                                   int pan, bool paused) {
    if (id != key_)
        return;
    exitWord_ = word;
    unfinishedActors_ = actors;
    unfinishedFade_ = fade;
    unfinishedPan_ = pan;
    const bool cutOff = word >= 0 && (!actors.isEmpty() || fade || pan > 0);
    hold_->setVisible(cutOff);
    hold_->setEnabled(cutOff && !paused && selection_->canChange());
    QStringList pending;
    auto orderedSlots = actors.values();
    std::sort(orderedSlots.begin(), orderedSlots.end());
    for (int slot : orderedSlots)
        pending << QString("Actor %1 movement").arg(slot);
    if (fade)
        pending << "screen fade";
    if (pan > 0)
        pending << QString("camera pan (%1 updates remaining)").arg(pan);
    exitWarning_->setText(
        !cutOff ? QString{}
                : "This exit cuts short: " + pending.join(", ") +
                      (paused ? ". Resume paused movement before adding a completion wait."
                              : ". Hold until finished adds waits before the exit."));
}

void SceneActionEditor::showAction() {
    if (!selection_->canChange())
        return;
    positionPick_->hide();
    inspector_->clear();
    const int idx = model_->selectedActionIndex();
    model_->followSelection(storyMode_, kind_->currentData().toUInt());
    updateStructureControls();
    const bool isDialogueStep =
        key_ && idx >= 0 && idx < model_->actions_.size() &&
        project_->scenePrograms()->program(key_).commands[model_->actions_[idx].command].opcode ==
            0xbf;
    text_->setVisible(isDialogueStep && (!storyMode_ || technicalControlsVisible_));
    if (!key_ || idx < 0 || idx >= model_->actions_.size()) {
        if (const auto *item = list_->currentItem();
            item && item->data(SceneActionModel::kSetupHeaderRole).toBool()) {
            notice_->setText(
                "Initial camera and actor setup is folded above. Click the header to inspect setup "
                "steps, or click + Actor / + Dialogue above to continue authoring.");
            return;
        }
        if (const auto *item = list_->currentItem();
            item && item->data(SceneActionModel::kBranchInsertRole).isValid()) {
            notice_->setText(
                "Branch selected. Click + Dialogue, + Animation, + Flag, + Move, or + Wait above "
                "to append steps directly inside this choice branch.");
            return;
        }
        notice_->setText(
            model_->actions_.isEmpty()
                ? "This scene has no supported action fields. Its source commands remain available."
                : "Select a step or choice branch above to edit its fields or add steps after it.");
        return;
    }
    const auto &action = model_->actions_[idx];
    text_->setText(action.kind == SceneActionKind::Choice ? "Edit choice options"
                                                          : "Edit dialogue text");
    const auto program = project_->scenePrograms()->program(key_);
    const auto &positionCommand = program.commands[action.command];
    positionPick_->setVisible((positionCommand.opcode == 3 || positionCommand.opcode == 0x14 ||
                               positionCommand.opcode == 7) &&
                              positionCommand.operands[0] < 28);
    positionPick_->setText(positionCommand.opcode == 7 ? "Choose destination in preview"
                                                       : "Choose position in preview");

    const auto row = property("eventRow");
    inspector_->inspect(
        key_, action, storyMode_ && !technicalControlsVisible_, row.isValid() ? row.toInt() : -1,
        isDialogueStep ? model_->effectiveCast(program) : QVector<SceneCastMember>{});
}

int SceneActionEditor::insertionDestination() const {
    return position_->currentIndex() < 0 ? -1 : position_->currentData().toInt();
}

QVector<QPair<QString, int>> SceneActionEditor::storyDestinations() const {
    return model_->storyDestinations();
}

QString SceneActionEditor::destinationSummary(const SceneInsertionPlan &plan) const {
    return model_->destinationSummary(plan);
}

SceneInsertionPlan SceneActionEditor::insertionPlan(quint32 kind, int where,
                                                    int explicitCommand) const {
    if (!key_ || !selection_->canChange()) {
        SceneInsertionPlan disabled;
        disabled.explanation =
            key_ ? tr("Finish or discard incomplete fields first.") : tr("Select a scene first.");
        return disabled;
    }
    const auto &state = selection_->current();
    SceneInsertionTarget target{SceneDestination::Boundary, explicitCommand};
    if (where == 0)
        target.where = SceneDestination::Playhead;
    else if (where > 0 && explicitCommand < 0) {
        if (!selected() && state.branch >= 0 && where <= 2)
            target.command = state.branch;
        else if (selected()) {
            target.command = selected()->command;
            target.where = where == 1   ? SceneDestination::Before
                           : where == 2 ? SceneDestination::After
                           : where == 3 ? SceneDestination::FirstAnswer
                                        : SceneDestination::SecondAnswer;
        }
    }
    return SceneInsertionPlanner::plan(project_->scenePrograms()->program(key_), kind, target,
                                       model_->commandTimes_, state.playhead, model_->branchLabels);
}

void SceneActionEditor::refreshDestination() {
    const auto summary = destinationSummary(currentPlan_);
    destination_->setText(summary);
    for (auto button : {insert_, quickActor_, quickPose_, quickDialogue_, quickChoice_, quickMove_,
                        quickFlag_, quickWait_})
        if (button->isEnabled())
            button->setToolTip(summary);
}

void SceneActionEditor::updateTimedControl() {
    const auto timed = insertionPlan(kind_->currentData().toUInt(), 0);
    insertTimed_->setEnabled(timed.eligible);
    insertTimed_->setToolTip(timed.eligible ? destinationSummary(timed) : timed.explanation);
}

void SceneActionEditor::updateStructureControls() {
    const bool valid = key_ && selection_->canChange();
    for (QWidget *control : QList<QWidget *>{kind_, position_, text_, positionPick_})
        control->setEnabled(valid);
    if (auto wait = findChild<QCheckBox *>("sceneActionWait"))
        wait->setEnabled(valid && wait->property("allowed").toBool());

    const int at = insertionDestination();
    auto configure = [this, at](QPushButton *button, quint32 kind) {
        const auto plan = insertionPlan(kind, -1, at);
        button->setEnabled(plan.eligible);
        button->setToolTip(plan.eligible ? destinationSummary(plan) : plan.explanation);
        return plan;
    };
    configure(quickActor_, 0x14);
    configure(quickPose_, 3);
    configure(quickDialogue_, 0xbf);
    configure(quickChoice_, SceneActions::Choice);
    configure(quickMove_, 7);
    configure(quickFlag_, SceneActions::SetStoryFlag);
    configure(quickWait_, 0xe);
    currentPlan_ = configure(insert_, kind_->currentData().toUInt());
    destination_->setText(destinationSummary(currentPlan_));
    placementReason_->setText(currentPlan_.explanation);
    placementReason_->setVisible(!currentPlan_.eligible && valid);
    updateTimedControl();
    bool canRemove = false;
    QString reason;
    const int idx = model_->selectedActionIndex();
    if (valid && idx >= 0 && idx < model_->actions_.size()) {
        try {
            SceneActions::remove(project_->scenePrograms()->program(key_),
                                 model_->actions_[idx].command);
            canRemove = true;
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
    }
    const bool choice = selected() && selected()->kind == SceneActionKind::Choice;
    remove_->setText(choice ? tr("Remove choice") : tr("Remove"));
    remove_->setEnabled(canRemove);
    remove_->setToolTip(!reason.isEmpty() ? reason
                        : choice          ? tr("Remove the choice and both branches.")
                                          : tr("Remove the selected action."));
    bool canMove = false;
    reason.clear();
    if (valid && idx >= 0 && idx < model_->actions_.size() && position_->currentIndex() >= 0) {
        try {
            const auto source = project_->scenePrograms()->program(key_);
            canMove = SceneActions::move(source, model_->actions_[idx].command,
                                         position_->currentData().toInt())
                          .source != source.source;
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
    }
    move_->setEnabled(canMove);
    move_->setToolTip(reason.isEmpty() ? "Move the selected action before the chosen destination."
                                       : reason);
}

void SceneActionEditor::insert(quint32 kind, int at) {
    execute(insertionPlan(kind, -1, at));
}

void SceneActionEditor::addAtPlayhead(quint32 kind) {
    execute(insertionPlan(kind, 0));
}

void SceneActionEditor::addFromWorkspace(quint32 kind, int where, int at) {
    execute(insertionPlan(kind, where, at));
}

void SceneActionEditor::execute(const SceneInsertionPlan &plan) {
    if (!plan.eligible) {
        notice_->setText(plan.explanation);
        emit stageFeedback(plan.explanation);
        return;
    }
    model_->keepMoveBoundary(-1);
    if (plan.kind == 0xbf || plan.kind == SceneActions::Choice) {
        changeDialogue(plan.kind == SceneActions::Choice, &plan);
        return;
    }
    perform([&] {
        commit({plan.program, plan.resolvedDestination},
               plan.timed ? tr("Add action at playhead") : tr("Add scene action"),
               plan.timed ? plan.updateTick : -1);
    });
}

void SceneActionEditor::changeStructure(bool remove) {
    if (!selected())
        return;
    perform([&] {
        auto edit = service_.restructure(project_->scenePrograms()->program(key_), *selected(),
                                         insertionDestination(), remove);
        model_->keepMoveBoundary(remove ? -1 : edit.command);
        commit(edit, remove ? tr("Remove scene action") : tr("Move scene action"));
    });
}

void SceneActionEditor::perform(const std::function<void()> &operation) {
    if (!key_ || !selection_->canChange() || editing_) {
        emit stageFeedback(tr("Finish or discard incomplete fields first."));
        return;
    }
    try {
        operation();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        emit stageFeedback(notice_->text());
    }
}

void SceneActionEditor::edited(int command) {
    refresh(command);
    emit commandSelected(command);
    if (changed_)
        changed_();
}

void SceneActionEditor::commit(const TimedSceneEdit &edit, const QString &label, int tick) {
    {
        QScopedValueRollback editing(editing_, true);
        service_.commit(key_, edit.program, label);
    }
    edited(edit.command);
    if (tick >= 0)
        emit previewUpdateRequested(tick);
}

void SceneActionEditor::changeDialogue(bool choice, const SceneInsertionPlan *create) {
    if (!create && !selected())
        return;
    perform([&] {
        const int at = create ? create->resolvedDestination : selected()->command;
        const auto source = project_->scenePrograms()->program(key_);
        SceneDialogueDialog dialog(this);
        const auto result = dialog.run(project_, source, at, create != nullptr, choice,
                                       model_->effectiveCast(source));
        if (result.draft) {
            {
                QScopedValueRollback editing(editing_, true);
                service_.saveDialogue(key_, create ? create->program : source, at,
                                      create != nullptr, choice, result, dialog.windowTitle());
            }
            edited(at);
            emit actionActivated(at);
        }
        if (result.open) {
            inspector_->expandDialogue();
            showAction();
            emit editDialogue(result.archive, result.entry);
        }
    });
}

void SceneActionEditor::composePoseStep(bool actor) {
    perform([&] {
        model_->keepMoveBoundary(-1);
        const int at = insertionDestination();
        const auto source = project_->scenePrograms()->program(key_);
        ScenePoseDialog dialog(this);
        if (auto result = dialog.compose(project_, source, at, actor, model_->effectiveCast(source),
                                         selected())) {
            if (result->preset)
                model_->slotCharacterPresets_.insert({key_.label(), result->actorSlot},
                                                     *result->preset);
            commit({result->program, at}, tr("Add animation step"));
            emit actionActivated(at);
        }
    });
}

void SceneActionEditor::changeStepPose() {
    if (!selected())
        return;
    perform([&] {
        const auto action = *selected();
        ScenePoseDialog dialog(this);
        if (auto result = dialog.change(project_, project_->scenePrograms()->program(key_), action))
            commit({*result, action.command}, tr("Change animation key"));
    });
}

ScenePlacement SceneActionEditor::placement() const {
    return {project_->scenePrograms()->program(key_),
            model_->commandTimes_,
            selection_->current().playhead,
            moveTool_,
            moveDuration_,
            waitForMove_};
}

void SceneActionEditor::setPlacementMode(bool move, int duration, bool wait) {
    moveTool_ = move;
    moveDuration_ = duration;
    waitForMove_ = wait;
}

void SceneActionEditor::placeActorAtPlayhead(int slot, SceneVector position) {
    perform([&] {
        const auto place = placement();
        commit(place.actor(slot, position), moveTool_ ? tr("Move actor") : tr("Reposition actor"),
               qMax(1, place.tick));
        emit stageFeedback(moveTool_ ? tr("Actor %1 moves over %2 updates. Press Play to watch.")
                                           .arg(slot)
                                           .arg(moveDuration_)
                                     : tr("Repositioned Actor %1.").arg(slot));
    });
}

void SceneActionEditor::addAsset(bool sprite, int bank, int animation, int facing,
                                 SceneVector position, int variant, int slot) {
    perform([&] {
        const auto place = placement();
        commit(place.asset(sprite, bank, animation, facing, position, variant, slot),
               sprite ? tr("Place sprite") : tr("Place Actor"), place.tick + 1);
        emit assetAdded(sprite, slot);
        emit stageFeedback(tr("Placed %1 %2 on stage.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    });
}

void SceneActionEditor::placeSpriteAtPlayhead(int slot, SceneVector position) {
    perform([&] {
        const auto place = placement();
        commit(place.sprite(slot, position),
               moveTool_ ? tr("Move sprite at playhead") : tr("Place sprite at playhead"),
               place.tick + 1);
        emit stageFeedback(moveTool_ ? tr("Sprite %1 moves over %2 updates. Press Play to watch.")
                                           .arg(slot)
                                           .arg(moveDuration_)
                                     : tr("Repositioned Sprite %1.").arg(slot));
    });
}

void SceneActionEditor::playObjectKey(bool sprite, int slot, int bank, int animation, int facing,
                                      const QByteArray &record, int variant) {
    perform([&] {
        const auto place = placement();
        commit(place.objectKey(sprite, slot, bank, animation, facing, record, variant),
               tr("Play animation key"), place.tick + 1);
        emit stageFeedback(
            tr("Applied animation to %1 %2.").arg(sprite ? "Sprite" : "Actor").arg(slot));
    });
}

void SceneActionEditor::playBodyPose(int slot, int primaryClass, int bodyFlags, int pose,
                                     const QByteArray &record) {
    perform([&] {
        const auto place = placement();
        commit(place.bodyPose(slot, primaryClass, bodyFlags, pose, record),
               tr("Play class body pose"), place.tick + 1);
        emit stageFeedback(tr("Applied body pose %1 to Actor %2.").arg(pose).arg(slot));
    });
}

void SceneActionEditor::applyPosition(int command, SceneVector position) {
    perform([&] {
        const auto program = project_->scenePrograms()->program(key_);
        for (const auto &action : model_->actions_)
            if (action.command == command) {
                commit({service_.applyPosition(program, action, position), command},
                       program.commands[command].opcode == 7 ? tr("Choose movement destination")
                                                             : tr("Place Actor"));
                return;
            }
        throw Error("The selected action is no longer available.");
    });
}

void SceneActionEditor::holdBeforeExit() {
    if (exitWord_ < 0)
        return;
    perform([&] {
        const auto program = project_->scenePrograms()->program(key_);
        for (int i = 0; i < program.commands.size(); ++i)
            if (program.commands[i].word == exitWord_) {
                commit({holdSceneBeforeExit(program, i, unfinishedActors_, unfinishedFade_,
                                            unfinishedPan_),
                        i},
                       tr("Hold scene until actions finish"));
                return;
            }
    });
}
} // namespace lordly
