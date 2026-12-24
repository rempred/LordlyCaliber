#include "app/squad_route_steps.h"
#include "app/shared_impact.h"
#include "app/squad_trigger_editor.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
QComboBox *combo(const QString &name) {
    auto w = new QComboBox;
    w->setObjectName(name);
    w->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    w->setMinimumContentsLength(12);
    w->setMinimumHeight(w->sizeHint().height());
    return w;
}
void choose(QComboBox *w, int value) {
    if (w->findData(value) < 0)
        w->addItem(QString("Preserved value %1").arg(value), value);
    w->setCurrentIndex(w->findData(value));
}
QLabel *label(const QString &text = {}) {
    auto w = new QLabel(text);
    w->setWordWrap(true);
    w->setTextFormat(Qt::PlainText);
    w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    return w;
}
QString slotLetter(int slot) {
    static const char kLetters[4] = {'A', 'B', 'C', 'D'};
    return QString(QChar(kLetters[std::clamp(slot, 0, 3)]));
}
} // namespace

SquadRouteSteps::SquadRouteSteps(Project *project,
                                 std::function<void(const Scenarios &, const QString &)> commit,
                                 QWidget *parent)
    : QWidget(parent), project_(project), commit_(std::move(commit)) {
    setObjectName("squadRouteSteps");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto scopeBar = new QHBoxLayout;
    scopeBar->setSpacing(4);
    scopeMine_ = new QPushButton("This squad's route");
    scopeMine_->setObjectName("squadStepsScopeMine");
    scopeMine_->setCheckable(true);
    scopeMine_->setChecked(true);
    scopeAll_ = new QPushButton("All mission nodes (0/16)");
    scopeAll_->setObjectName("squadStepsScopeAll");
    scopeAll_->setCheckable(true);
    manageTriggers_ = new QPushButton("Triggers (0/16)...");
    manageTriggers_->setObjectName("squadManageTriggers");
    manageTriggers_->setToolTip("Inspect, add, or remove unused mission triggers (up to 16 per scenario).");
    scopeBar->addWidget(scopeMine_);
    scopeBar->addWidget(scopeAll_);
    scopeBar->addStretch();
    scopeBar->addWidget(manageTriggers_);
    layout->addLayout(scopeBar);

    connect(scopeMine_, &QPushButton::clicked, this, [this] { setShowAllNodes(false); });
    connect(scopeAll_, &QPushButton::clicked, this, [this] { setShowAllNodes(true); });
    connect(manageTriggers_, &QPushButton::clicked, this, &SquadRouteSteps::openTriggerManager);

    layout->addWidget(label(
        "Route steps · Select a step here or its number on the map. Next step determines the order, including branches and repeats. Changes apply automatically with Undo."));
    steps_ = new QListWidget;
    steps_->setObjectName("squadSteps");
    steps_->setWordWrap(true);
    steps_->setMinimumHeight(130);
    steps_->setMaximumHeight(240);
    steps_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    steps_->setSpacing(3);
    layout->addWidget(steps_);

    auto stepToolbar1 = new QHBoxLayout;
    stepToolbar1->setSpacing(4);
    insertBefore_ = new QPushButton("+ Insert step before");
    insertBefore_->setObjectName("squadStepInsertBefore");
    insertBefore_->setToolTip(
        "Insert a step before the selected step (defaults to Wait dormant before Step 1 for activation gates, or Guard otherwise).");
    add_ = new QPushButton("Add follow-up step");
    add_->setObjectName("squadStepAdd");
    addStandalone_ = new QPushButton("+ New node");
    addStandalone_->setObjectName("routeNodeAdd");
    addStandalone_->setToolTip("Add a new standalone movement node to this mission (up to 16 total).");
    addStandalone_->hide();
    stepToolbar1->addWidget(insertBefore_);
    stepToolbar1->addWidget(add_);
    stepToolbar1->addWidget(addStandalone_);
    layout->addLayout(stepToolbar1);

    auto stepToolbar2 = new QHBoxLayout;
    stepToolbar2->setSpacing(4);
    moveUp_ = new QPushButton("Move up");
    moveUp_->setObjectName("squadStepMoveUp");
    moveDown_ = new QPushButton("Move down");
    moveDown_->setObjectName("squadStepMoveDown");
    remove_ = new QPushButton("Remove step");
    remove_->setObjectName("squadStepRemove");
    stepToolbar2->addWidget(moveUp_);
    stepToolbar2->addWidget(moveDown_);
    stepToolbar2->addWidget(remove_);
    layout->addLayout(stepToolbar2);

    scope_ = label();
    scope_->setObjectName("squadStepScope");
    layout->addWidget(scope_);

    auto sharedRow = new QHBoxLayout;
    sharedRow->setSpacing(6);
    shared_ = new QCheckBox("Edit this shared route for all its squads");
    shared_->setObjectName("squadStepShared");
    forkRoute_ = new QPushButton("Make private copy");
    forkRoute_->setObjectName("squadStepForkRoute");
    forkRoute_->setToolTip(
        "Clone this squad's route nodes into fresh slots so edits only affect this squad.");
    sharedRow->addWidget(shared_, 1);
    sharedRow->addWidget(forkRoute_);
    layout->addLayout(sharedRow);

    leader_ = new QPushButton("Select Legion leader");
    leader_->setObjectName("squadStepLeader");
    layout->addWidget(leader_);
    connect(leader_, &QPushButton::clicked, this, [this] {
        if (selectLeader)
            selectLeader(route_.leader);
    });
    connect(forkRoute_, &QPushButton::clicked, this, &SquadRouteSteps::forkRoute);

    details_ = new QWidget;
    details_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto form = new QFormLayout(details_);
    form->setContentsMargins(0, 4, 0, 0);
    form->setVerticalSpacing(6);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    heading_ = label();
    auto hFont = heading_->font();
    hFont.setBold(true);
    heading_->setFont(hFont);
    heading_->setObjectName("squadStepHeading");
    form->addRow(heading_);

    action_ = combo("squadStepAction");
    action_->addItem("Preserve original action", -1);
    for (const int act : {int(SquadBehavior::Guard), int(SquadBehavior::Intercept),
                          int(SquadBehavior::GuardAndFace), int(SquadBehavior::Move),
                          int(SquadBehavior::MoveAndAttack), int(SquadBehavior::Retreat),
                          int(SquadBehavior::AdvanceAndGuard), int(SquadBehavior::HitAndRun),
                          int(SquadBehavior::AdvanceAndDefend), int(SquadBehavior::Evade),
                          int(SquadBehavior::EvadeAndIntercept), int(SquadBehavior::EvadeAndDefend),
                          int(SquadBehavior::WaitDormant)})
        action_->addItem(SquadRoute::actionLabel(act), act);
    form->addRow("Action", action_);
    actionHelp_ = label();
    actionHelp_->setObjectName("squadStepActionHelp");
    actionHelp_->setStyleSheet("color: #5c4932;");
    form->addRow(actionHelp_);

    // Waypoint stops 1..3 (bytes 4..5, 6..7, 8..9)
    place_ = new QWidget;
    place_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto places = new QVBoxLayout(place_);
    places->setContentsMargins(0, 0, 0, 2);
    places->setSpacing(6);
    for (int st = 0; st < 3; ++st) {
        stopRows_[st] = new QWidget;
        auto sLay = new QVBoxLayout(stopRows_[st]);
        sLay->setContentsMargins(0, 0, 0, 0);
        sLay->setSpacing(3);
        auto hdrRow = new QHBoxLayout;
        hdrRow->setContentsMargins(0, 0, 0, 0);
        hdrRow->setSpacing(4);
        if (st > 0) {
            auto stLbl = new QLabel(QString("Stop %1").arg(st + 1));
            QFont sf = stLbl->font();
            sf.setBold(true);
            stLbl->setFont(sf);
            hdrRow->addWidget(stLbl);
        }
        const QString destName =
            st == 0 ? QStringLiteral("squadStepDestination")
                    : QString("squadStepStop%1Dest").arg(st + 1);
        stopDest_[st] = combo(destName);
        hdrRow->addWidget(stopDest_[st], 1);
        if (st > 0) {
            stopClear_[st] = new QPushButton("Remove");
            stopClear_[st]->setObjectName(QString("squadStepStop%1Clear").arg(st + 1));
            hdrRow->addWidget(stopClear_[st]);
            connect(stopClear_[st], &QPushButton::clicked, this, [this, st] {
                edit("Remove waypoint stop", [&](QByteArray &n) {
                    if (st == 1) {
                        // Shift Stop 3 down into Stop 2 so stops stay packed.
                        put8(n, 6, u8(n, 8));
                        put8(n, 7, u8(n, 9));
                        put8(n, 8, 0);
                        put8(n, 9, 0);
                    } else {
                        put8(n, 8, 0);
                        put8(n, 9, 0);
                    }
                });
            });
        }
        sLay->addLayout(hdrRow);

        stopCoordRows_[st] = new QWidget;
        auto coords = new QHBoxLayout(stopCoordRows_[st]);
        coords->setContentsMargins(0, 0, 0, 0);
        stopX_[st] = new QSpinBox;
        stopZ_[st] = new QSpinBox;
        stopX_[st]->setObjectName(
            st == 0 ? QStringLiteral("squadStepX") : QString("squadStepStop%1X").arg(st + 1));
        stopZ_[st]->setObjectName(
            st == 0 ? QStringLiteral("squadStepZ") : QString("squadStepStop%1Z").arg(st + 1));
        for (auto w : {stopX_[st], stopZ_[st]}) {
            w->setRange(1, 255);
            w->setKeyboardTracking(false);
        }
        coords->addWidget(new QLabel("X"));
        coords->addWidget(stopX_[st]);
        coords->addWidget(new QLabel("Z"));
        coords->addWidget(stopZ_[st]);
        coords->addStretch();
        sLay->addWidget(stopCoordRows_[st]);

        stopPick_[st] = new QPushButton(
            st == 0 ? QStringLiteral("Choose destination on map")
                    : QString("Choose Stop %1 on map").arg(st + 1));
        stopPick_[st]->setCheckable(true);
        stopPick_[st]->setObjectName(
            st == 0 ? QStringLiteral("squadStepPick") : QString("squadStepStop%1Pick").arg(st + 1));
        sLay->addWidget(stopPick_[st]);
        places->addWidget(stopRows_[st]);

        connect(stopDest_[st], &QComboBox::activated, this, [this, st] {
            const int point = stopDest_[st]->currentData().toInt();
            if (!point) {
                stopCoordRows_[st]->show();
                place_->updateGeometry();
                details_->updateGeometry();
                updateGeometry();
                stopPick_[st]->setChecked(true);
                return;
            }
            const int off = 4 + st * 2;
            edit("Change route step destination", [&](QByteArray &n) {
                put8(n, off, quint8(point));
                put8(n, off + 1, 0);
            });
        });
        for (auto w : {stopX_[st], stopZ_[st]}) {
            connect(w, &QSpinBox::valueChanged, this, [this, st] {
                if (loading_)
                    return;
                const int x = stopX_[st]->value(), z = stopZ_[st]->value();
                const int off = 4 + st * 2;
                edit("Move route step", [&](QByteArray &n) {
                    put8(n, off, quint8(x));
                    put8(n, off + 1, quint8(z));
                });
            });
        }
        connect(stopPick_[st], &QPushButton::toggled, this, [this, st](bool on) {
            if (on) {
                areaSlot_ = -1;
                areaCorner_.reset();
                for (auto *t : triggers_)
                    t->setPicking(false);
                for (int o = 0; o < 3; ++o)
                    if (o != st && stopPick_[o]->isChecked()) {
                        const QSignalBlocker b(stopPick_[o]);
                        stopPick_[o]->setChecked(false);
                        stopPick_[o]->setText(
                            o == 0 ? QStringLiteral("Choose destination on map")
                                   : QString("Choose Stop %1 on map").arg(o + 1));
                    }
                pickStop_ = st;
            } else if (pickStop_ == st) {
                pickStop_ = -1;
            }
            stopPick_[st]->setText(
                on ? QString("Cancel Stop %1 selection").arg(st + 1)
                   : (st == 0 ? QStringLiteral("Choose destination on map")
                              : QString("Choose Stop %1 on map").arg(st + 1)));
            if (picking)
                picking(isPicking());
            if (stateChanged)
                stateChanged();
        });
    }
    addStopBtn_ = new QPushButton("+ Add waypoint stop");
    addStopBtn_->setObjectName("squadStepAddStop");
    addStopBtn_->setToolTip("Add a second or third sequential stop to this move step (up to 3 stops per step).");
    places->addWidget(addStopBtn_);
    connect(addStopBtn_, &QPushButton::clicked, this, [this] {
        edit("Add waypoint stop", [&](QByteArray &n) {
            const int off = !u8(n, 6) ? 6 : !u8(n, 8) ? 8 : -1;
            if (off < 0)
                return;
            // Seed the new stop from the preceding stop so coordinates stay valid immediately.
            const quint8 prevX = u8(n, off - 2);
            const quint8 prevZ = u8(n, off - 1);
            put8(n, off, prevX ? prevX : 128);
            put8(n, off + 1, prevX ? prevZ : 128);
        });
    });
    form->addRow("Waypoints", place_);

    // Kind 14 special 4-way branch editor (zero raw bytes)
    kind14Box_ = new QGroupBox("4-way site-occupation branch (Kind 14)");
    kind14Box_->setObjectName("squadStepKind14");
    auto k14Form = new QFormLayout(kind14Box_);
    k14Form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    k14Form->addRow(label(
        "Triggers when <7 enemies remain active and the player occupies one of the four scripted sites below:"));
    static const char *kK14Labels[4] = {
        "If player occupies site 2 ->",
        "If player occupies site 3 ->",
        "If player occupies site 4 ->",
        "If player occupies site 7 (or default) ->",
    };
    for (int i = 0; i < 4; ++i) {
        kind14Targets_[i] = combo(QString("squadStepKind14Target%1").arg(i));
        k14Form->addRow(kK14Labels[i], kind14Targets_[i]);
        const int byteOff = 14 + i;
        connect(kind14Targets_[i], &QComboBox::activated, this, [this, i, byteOff] {
            const int val = kind14Targets_[i]->currentData().toInt();
            edit("Change 4-way site branch target", [&](QByteArray &n) {
                put8(n, byteOff, quint8(val));
            });
        });
    }
    kind14Box_->hide();
    form->addRow(kind14Box_);

    // Kind 20 Mission 54 scripted note (zero raw bytes)
    kind20Note_ = label();
    kind20Note_->setObjectName("squadStepKind20");
    kind20Note_->setStyleSheet("color: #5c4932; background: #f3e6ca; border: 1px solid #d1ba90; "
                               "border-radius: 4px; padding: 6px;");
    kind20Note_->hide();
    form->addRow(kind20Note_);

    when_ = combo("squadStepWhen");
    when_->addItem("No extra trigger (run immediately)", 0);
    when_->addItem("Single condition (A)", 1);
    when_->addItem("Condition chain (A AND/OR B ... up to 4)", 2);
    when_->addItem("2-way branch (if A -> Fork, else if B -> Next)", 4);
    form->addRow("Continue when", when_);

    conditions_ = new QWidget;
    conditions_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto conditionForm = new QVBoxLayout(conditions_);
    conditionForm->setContentsMargins(0, 0, 0, 2);
    conditionForm->setSpacing(6);
    for (int slot = 0; slot < 4; ++slot) {
        if (slot > 0) {
            chainOpRows_[slot - 1] = new QWidget;
            auto opRow = new QHBoxLayout(chainOpRows_[slot - 1]);
            opRow->setContentsMargins(0, 0, 0, 0);
            opRow->setSpacing(6);
            opRow->addWidget(new QLabel("Combine with:"));
            chainOps_[slot - 1] = combo(QString("squadStepOp%1").arg(slot));
            chainOps_[slot - 1]->addItem("AND (both must be true)", 2);
            chainOps_[slot - 1]->addItem("OR (either may be true)", 3);
            opRow->addWidget(chainOps_[slot - 1]);
            opRow->addStretch();
            conditionForm->addWidget(chainOpRows_[slot - 1]);
            const int opOff = 11 + (slot - 1) * 2;
            connect(chainOps_[slot - 1], &QComboBox::activated, this, [this, slot, opOff] {
                const int op = chainOps_[slot - 1]->currentData().toInt();
                edit("Change condition chain operator", [&](QByteArray &n) {
                    put8(n, opOff, quint8(op));
                });
            });
        }
        const auto suffix = slotLetter(slot);
        auto group = new QGroupBox("Trigger " + suffix);
        group->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        auto content = new QVBoxLayout(group);
        content->setSpacing(6);
        triggerGroups_[slot] = group;
        triggers_[slot] = new SquadTriggerEditor(suffix);
        content->addWidget(triggers_[slot]);
        conditionForm->addWidget(group);
        triggers_[slot]->selected = [this, slot](int id) {
            const int row = selectedNode();
            change("Choose route trigger", [&](Scenarios &s) {
                auto n = s.scenario(key_).layout.nodes[row];
                const int offset = 10 + slot * 2;
                if (slot < 2 && u8(n, 11) == 2 && u8(n, slot ? 10 : 12) == id &&
                    u8(s.scenario(key_).layout.conditions[id - 1], 1) == 9)
                    s.setStepTrigger(key_, row, slot, s.scenario(key_).layout.conditions[id - 1],
                                     project_->classData(), true);
                else {
                    put8(n, offset, quint8(id));
                    s.setNode(key_, row, n, project_->classData());
                }
            });
        };
        triggers_[slot]->create = [this, slot](int kind, bool create) {
            writeTrigger(slot, defaultTrigger(kind), create);
        };
        triggers_[slot]->changed = [this, slot](const QByteArray &c) { writeTrigger(slot, c); };
        triggers_[slot]->picking = [this, slot](bool on) {
            cancelPick();
            if (on) {
                areaSlot_ = slot;
                triggers_[slot]->setPicking(true);
                if (picking)
                    picking(true);
            }
        };
    }
    if (auto *cA = triggers_[0]->findChild<QComboBox *>("squadTriggerAExisting"))
        cA->setObjectName("squadStepConditionA");
    if (auto *cB = triggers_[1]->findChild<QComboBox *>("squadTriggerBExisting"))
        cB->setObjectName("squadStepConditionB");

    chainControls_ = new QWidget;
    auto ccRow = new QHBoxLayout(chainControls_);
    ccRow->setContentsMargins(0, 0, 0, 0);
    ccRow->setSpacing(6);
    addTermBtn_ = new QPushButton("+ Add condition (up to 4)");
    addTermBtn_->setObjectName("squadStepAddTerm");
    removeTermBtn_ = new QPushButton("Remove last condition");
    removeTermBtn_->setObjectName("squadStepRemoveTerm");
    ccRow->addWidget(addTermBtn_);
    ccRow->addWidget(removeTermBtn_);
    ccRow->addStretch();
    conditionForm->addWidget(chainControls_);
    connect(addTermBtn_, &QPushButton::clicked, this, &SquadRouteSteps::addConditionTerm);
    connect(removeTermBtn_, &QPushButton::clicked, this, &SquadRouteSteps::removeConditionTerm);
    form->addRow(conditions_);

    next_ = combo("squadStepNext");
    form->addRow("Next step", next_);
    branch_ = new QWidget;
    auto branchForm = new QFormLayout(branch_);
    branchForm->setContentsMargins(0, 0, 0, 0);
    branchForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    fork_ = combo("squadStepFork");
    branchForm->addRow("If A is true", fork_);
    form->addRow(branch_);
    form->addRow(label(
        "With a 2-way branch, A uses its own next step; otherwise B uses Next step. If neither is true, the squad waits. Game readiness and nearby enemies still affect movement."));
    layout->addWidget(details_);

    notice_ = label();
    notice_->setObjectName("squadStepNotice");
    layout->addWidget(notice_);

    connect(steps_, &QListWidget::currentRowChanged, this, [this] {
        if (!loading_) {
            cancelPick();
            showStep();
        }
    });
    connect(shared_, &QCheckBox::toggled, this, [this] {
        if (!loading_) {
            cancelPick();
            showStep();
        }
    });
    connect(add_, &QPushButton::clicked, this, &SquadRouteSteps::addStep);
    connect(insertBefore_, &QPushButton::clicked, this, &SquadRouteSteps::insertStepBefore);
    connect(addStandalone_, &QPushButton::clicked, this, &SquadRouteSteps::addStandaloneNode);
    connect(moveUp_, &QPushButton::clicked, this, [this] { moveStep(-1); });
    connect(moveDown_, &QPushButton::clicked, this, [this] { moveStep(1); });
    connect(remove_, &QPushButton::clicked, this, &SquadRouteSteps::removeStep);
    connect(action_, &QComboBox::activated, this, [this] {
        const int action = action_->currentData().toInt();
        quint8 kind = 0, move = 0, wait = 0;
        if (action < 0 || !SquadRoute::encodeAction(action, kind, move, wait))
            return;
        const bool moving = isMovingBehavior(SquadBehavior(action));
        edit("Change route step action", [&](QByteArray &n) {
            put8(n, 1, kind);
            put8(n, 2, move);
            put8(n, 3, wait);
            if (moving && !u8(n, 4)) {
                const int refRow = route_.leader >= 0 ? route_.leader : 0;
                const auto &deps = project_->scenarios()->scenario(key_).layout.deployments;
                if (refRow < deps.size()) {
                    const auto &d = deps[refRow];
                    put8(n, 4, u8(d, 3) ? u8(d, 3) : 128);
                    put8(n, 5, u8(d, 3) ? u8(d, 4) : 128);
                } else {
                    put8(n, 4, 128);
                    put8(n, 5, 128);
                }
            }
        });
    });
    connect(when_, &QComboBox::activated, this, &SquadRouteSteps::transition);
    for (auto w : {next_, fork_})
        connect(w, &QComboBox::activated, this, [this, w] {
            const int value = w->currentData().toInt();
            edit("Change route follow-up", [&](QByteArray &n) {
                put8(n, w == next_ ? 17 : 16, quint8(value));
            });
        });
}

int SquadRouteSteps::selectedNode() const {
    return steps_->currentItem() ? steps_->currentItem()->data(Qt::UserRole).toInt() : -1;
}

bool SquadRouteSteps::isPicking() const { return pickStop_ >= 0 || isPickingArea(); }

QString SquadRouteSteps::pickPrompt() const {
    if (isPickingArea())
        return QString("Click the %1 corner of trigger %2's area. Escape cancels; the squad stays selected.")
            .arg(areaCorner_ ? "second" : "first", slotLetter(areaSlot_));
    return QString("Click Stop %1 destination on the map. Escape cancels. The squad stays selected.")
        .arg(std::max(0, pickStop_) + 1);
}

void SquadRouteSteps::cancelPick() {
    const bool wasPicking = isPicking();
    areaSlot_ = -1;
    areaCorner_.reset();
    pickStop_ = -1;
    for (int st = 0; st < 3; ++st) {
        const QSignalBlocker b(stopPick_[st]);
        stopPick_[st]->setChecked(false);
        stopPick_[st]->setText(st == 0 ? QStringLiteral("Choose destination on map")
                                       : QString("Choose Stop %1 on map").arg(st + 1));
    }
    for (auto *t : triggers_)
        t->setPicking(false);
    if (wasPicking && picking)
        picking(false);
    if (wasPicking && stateChanged)
        stateChanged();
}

void SquadRouteSteps::hideEvent(QHideEvent *e) {
    cancelPick();
    QWidget::hideEvent(e);
}

void SquadRouteSteps::setShowAllNodes(bool all) {
    if (showAll_ == all) {
        scopeMine_->setChecked(!showAll_);
        scopeAll_->setChecked(showAll_);
        return;
    }
    showAll_ = all;
    scopeMine_->setChecked(!showAll_);
    scopeAll_->setChecked(showAll_);
    if (key_ >= 0)
        refresh(key_, squad_);
}

QString SquadRouteSteps::destination(int x, int z) const {
    if (!x)
        return "No destination";
    if (z)
        return QString("Map position %1, %2").arg(x).arg(z);
    if (project_->world() && x <= project_->world()->siteCount(key_))
        return project_->world()->townName(
            u16(project_->world()->scenario(key_).sites, 1 + (x - 1) * 4));
    return QString("Scenario point %1").arg(x);
}

QString SquadRouteSteps::nextName(int id) const {
    if (id == 0 || id == 1 || id == 2 || id == 3 || id == 255)
        return SquadRoute::builtinNodeName(id);
    if (!showAll_) {
        const int number = route_.number(id);
        if (number)
            return QString("Step %1 (Node %2)").arg(number).arg(id);
    }
    const auto &e = project_->scenarios()->scenario(key_).layout;
    if (id >= 4 && id < e.nodes.size() + 4)
        return QString("Node %1 · %2").arg(id).arg(SquadRoute::actionName(e.nodes[id - 4]));
    return SquadRoute::builtinNodeName(id, &e);
}

QString SquadRouteSteps::continueName(const QByteArray &n) const {
    if (!u8(n, 17))
        return "No follow-up";
    const auto &e = project_->scenarios()->scenario(key_).layout;
    if (SquadRoute::isKind14Node(n, &e))
        return "4-way site-occupation branch (sites 2/3/4/7 with <7 enemies)";
    if (SquadRoute::isKind20Node(n, &e))
        return "Mission 54 stage-flag cycle script";
    if (SquadRoute::extended(n, &e))
        return "Preserved mission script";
    auto cleanCond = [&](int cid) {
        QString text = SquadRoute::conditionName(e, cid, &siteNames_, &squadNames_);
        const int sep = text.indexOf(" · ");
        return sep > 0 ? text.mid(sep + 3) : text;
    };
    const int op1 = u8(n, 11);
    if (op1 == 1)
        return "A: " + cleanCond(u8(n, 10)) + "; otherwise B: " + cleanCond(u8(n, 12));
    QString out = cleanCond(u8(n, 10));
    const int count = SquadRoute::conditionChainCount(n, &e);
    for (int i = 1; i < count; ++i) {
        const int op = u8(n, 11 + (i - 1) * 2);
        const int cid = u8(n, 10 + i * 2);
        out += (op == 3 ? " OR " : " AND ") + cleanCond(cid);
    }
    return out;
}

int SquadRouteSteps::firstUsableConditionId(const Eset &e) const {
    for (int i = 0; i < e.conditions.size(); ++i) {
        const int k = u8(e.conditions[i], 1);
        if (k != 0 && k != 14 && k != 20)
            return i + 1;
    }
    return 0;
}

void SquadRouteSteps::populateNodeTargetCombo(QComboBox *w, const Eset &e,
                                              bool isBranchDefault) const {
    w->clear();
    for (int id : {0, 1, 2, 3, 255})
        w->addItem(nextName(id), id);
    for (int i = 0; i < e.nodes.size(); ++i)
        w->addItem(nextName(i + 4), i + 4);
    if (isBranchDefault)
        w->setItemText(w->findData(0), "No follow-up (disables both branches)");
}

void SquadRouteSteps::refresh(int key, int squad) {
    const QScopedValueRollback<bool> guard(loading_, true);
    cancelPick();
    if (key != key_ || squad != squad_)
        shared_->setChecked(false);
    key_ = key;
    squad_ = squad;
    steps_->clear();
    route_ = {};
    notice_->clear();
    if (key < 0 || !project_->scenarios()->entries().contains(key)) {
        setVisible(false);
        return;
    }
    const auto &s = project_->scenarios()->scenario(key);
    const bool validSquad = squad >= 0 && squad < s.layout.deployments.size() && squad < s.squads.size();
    siteNames_.clear();
    squadNames_.clear();
    if (project_->world()) {
        const auto &w = *project_->world();
        const auto &sites = w.scenario(key).sites;
        for (int i = 0; i < w.siteCount(key); ++i)
            siteNames_[i + 1] = w.townName(u16(sites, 1 + i * 4));
    }
    for (int i = 0; i < s.squads.size(); ++i) {
        const int src = u8(s.layout.deployments[i], 0) & 127;
        const int cls = u8(s.squads[i], 0);
        const QString clsName = cls < project_->records(Table::Classes).size()
                                    ? project_->record(Table::Classes, cls).name.simplified()
                                    : QString("Class %1").arg(cls);
        squadNames_[src] = QString("Squad %1 · %2").arg(src).arg(clsName);
    }
    for (auto *t : triggers_)
        t->setLookupNames(siteNames_, squadNames_);

    if (validSquad)
        route_ = SquadRoute::read(s, squad);

    int activeTriggers = 0;
    for (const auto &c : s.layout.conditions)
        if (u8(c, 1) != 0)
            ++activeTriggers;
    scopeAll_->setText(QString("All mission nodes (%1/16)").arg(s.layout.nodes.size()));
    manageTriggers_->setText(QString("Triggers (%1/16)...").arg(activeTriggers));
    scopeMine_->setEnabled(validSquad);
    if (!validSquad)
        showAll_ = true;
    scopeMine_->setChecked(!showAll_);
    scopeAll_->setChecked(showAll_);

    // Build per-node usage map for badges in All-nodes view.
    QMap<int, QStringList> nodeUsers;
    if (showAll_) {
        for (int d = 0; d < s.layout.deployments.size(); ++d) {
            const int src = u8(s.layout.deployments[d], 0) & 127;
            const bool isFol = LegionLayout::isFollower(s.layout, d);
            const auto rOwn = SquadRoute::read(s, d, false);
            for (int nr : rOwn.rows)
                nodeUsers[nr] << (isFol ? QString("Sq %1 fallback").arg(src)
                                        : QString("Sq %1").arg(src));
        }
    }

    QVector<int> displayRows;
    if (showAll_) {
        for (int i = 0; i < s.layout.nodes.size(); ++i)
            displayRows << i;
    } else {
        displayRows = route_.rows;
    }
    setVisible(showAll_ || !route_.rows.isEmpty());
    for (int row : displayRows) {
        const auto &n = s.layout.nodes[row];
        QStringList places;
        if (u8(n, 1) == 1)
            for (int at : {4, 6, 8}) {
                if (!u8(n, at))
                    break;
                places << destination(u8(n, at), u8(n, at + 1));
            }
        QString line1;
        if (showAll_) {
            const QStringList users = nodeUsers.value(row);
            const QString badge = users.isEmpty() ? QStringLiteral("Unused") : users.join(", ");
            line1 = !places.isEmpty()
                        ? QString("Node %1 · %2 → %3  [%4]")
                              .arg(row + 4)
                              .arg(SquadRoute::actionName(n), places.join(" → "), badge)
                        : QString("Node %1 · %2  [%3]")
                              .arg(row + 4)
                              .arg(SquadRoute::actionName(n), badge);
        } else {
            const int number = route_.number(row + 4);
            line1 = !places.isEmpty()
                        ? QString("%1. %2 → %3  [Node %4]")
                              .arg(number)
                              .arg(SquadRoute::actionName(n), places.join(" → "))
                              .arg(row + 4)
                        : QString("%1. %2  [Node %3]")
                              .arg(number)
                              .arg(SquadRoute::actionName(n))
                              .arg(row + 4);
        }
        QString line2;
        if (!u8(n, 17)) {
            line2 = "Stays on this step (no follow-up trigger)";
        } else if (SquadRoute::isKind14Node(n, &s.layout)) {
            line2 = QString("4-way site branch → %1 / %2 / %3 / %4")
                        .arg(nextName(u8(n, 14)), nextName(u8(n, 15)),
                             nextName(u8(n, 16)), nextName(u8(n, 17)));
        } else if (SquadRoute::isKind20Node(n, &s.layout)) {
            line2 = QString("Mission 54 stage-flag cycle → %1").arg(nextName(u8(n, 17)));
        } else if (SquadRoute::extended(n, &s.layout)) {
            line2 = QString("Preserved mission script → %1").arg(nextName(u8(n, 17)));
        } else if (u8(n, 11) == 1) {
            line2 = QString("Branch: if %1 → %2; else if %3 → %4")
                        .arg(SquadRoute::conditionName(s.layout, u8(n, 10), &siteNames_, &squadNames_),
                             nextName(u8(n, 16)),
                             SquadRoute::conditionName(s.layout, u8(n, 12), &siteNames_, &squadNames_),
                             nextName(u8(n, 17)));
        } else if (!u8(n, 10) && !u8(n, 11)) {
            line2 = QString("Then immediately → %1").arg(nextName(u8(n, 17)));
        } else {
            line2 = QString("Changes when: %1 → %2").arg(continueName(n), nextName(u8(n, 17)));
        }
        auto item = new QListWidgetItem(line1 + "\n   " + line2, steps_);
        item->setData(Qt::UserRole, row);
        item->setToolTip(QString("Native Node %1").arg(row + 4));
    }
    const int selKey = validSquad ? (u8(s.layout.deployments[squad_], 0) & 127) : -1;
    const int saved = selections_.value({key_, selKey}, displayRows.value(0, -1));
    steps_->setCurrentRow(std::max(0, int(displayRows.indexOf(saved))));
    showStep();
}

void SquadRouteSteps::selectNode(int row) {
    if (key_ < 0 || row < 0)
        return;
    if (!showAll_ && !route_.rows.contains(row))
        setShowAllNodes(true);
    for (int i = 0; i < steps_->count(); ++i) {
        if (steps_->item(i)->data(Qt::UserRole).toInt() == row) {
            steps_->setCurrentRow(i);
            steps_->scrollToItem(steps_->currentItem());
            for (auto ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget())
                if (auto scroll = qobject_cast<QScrollArea *>(ancestor)) {
                    scroll->ensureWidgetVisible(heading_);
                    break;
                }
            return;
        }
    }
}

bool SquadRouteSteps::canSwapLinear(int firstRow, int secondRow) const {
    if (showAll_ || key_ < 0 || firstRow < 0 || secondRow < 0 || firstRow == secondRow)
        return false;
    const auto &s = project_->scenarios()->scenario(key_);
    if (firstRow >= s.layout.nodes.size() || secondRow >= s.layout.nodes.size())
        return false;
    const auto &na = s.layout.nodes[firstRow];
    const auto &nb = s.layout.nodes[secondRow];
    if (SquadRoute::extended(na, &s.layout) || SquadRoute::extended(nb, &s.layout))
        return false;
    if (u8(na, 11) == 1 || u8(nb, 11) == 1)
        return false;
    const bool sharedBlocked =
        (route_.sharedRows.contains(firstRow) || route_.sharedRows.contains(secondRow)) &&
        !shared_->isChecked();
    if (sharedBlocked)
        return false;
    return u8(na, 17) == secondRow + 4;
}

void SquadRouteSteps::showStep() {
    const QScopedValueRollback<bool> guard(loading_, true);
    const int row = selectedNode();
    if (key_ < 0 || row < 0) {
        details_->setEnabled(false);
        return;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    if (row >= s.layout.nodes.size()) {
        details_->setEnabled(false);
        return;
    }
    const auto &n = s.layout.nodes[row];
    const bool validSquad = squad_ >= 0 && squad_ < s.layout.deployments.size();
    const int selKey = validSquad ? (u8(s.layout.deployments[squad_], 0) & 127) : -1;
    selections_[{key_, selKey}] = row;

    const bool follower = !showAll_ && validSquad && route_.leader != squad_;
    const bool shared = !showAll_ && route_.sharedRows.contains(row);
    const bool k14 = SquadRoute::isKind14Node(n, &s.layout);
    const bool k20 = SquadRoute::isKind20Node(n, &s.layout);
    const bool ext = SquadRoute::extended(n, &s.layout);
    const bool writable = showAll_ || (!follower && (!shared || shared_->isChecked()));
    details_->setEnabled(writable);
    shared_->setVisible(!showAll_ && !follower && !route_.sharedRows.isEmpty());
    forkRoute_->setVisible(!showAll_ && !follower && !route_.sharedRows.isEmpty());
    forkRoute_->setEnabled(!showAll_ && !follower && !route_.rows.isEmpty() &&
                           s.layout.nodes.size() + route_.rows.size() <= 16);
    leader_->setVisible(follower);

    const QString explanation =
        showAll_ ? "Editing a mission movement node directly. Changes affect every squad referencing this node."
        : follower ? "This squad follows its Legion leader. The leader's steps are shown above."
        : shared ? "This step is shared with another squad. Check 'Edit this shared route' or click 'Make private copy' to isolate this squad."
                 : "Editing this squad's route. Legion followers use the same active orders.";
    showEditImpact(scope_, "Squads using this step",
                   findProjectUses(*project_, "routeStep", key_, QString::number(row)),
                   explanation);

    heading_->setText(showAll_
                          ? QString("Edit mission Node %1").arg(row + 4)
                          : QString("Edit step %1 (Node %2)").arg(route_.number(row + 4)).arg(row + 4));
    const int act = SquadRoute::action(n);
    choose(action_, act);
    if (actionHelp_)
        actionHelp_->setText(SquadRoute::actionDescription(act));

    // Populate 3 sequential waypoint stops (bytes 4..5, 6..7, 8..9)
    int pointCount = project_->world() ? project_->world()->siteCount(key_) : 0;
    if (project_->mapEdits()) {
        try {
            pointCount = std::max(pointCount, int(project_->mapEdits()->points(key_).size()));
        } catch (const Error &) {
        }
    }
    const bool isMoveNode = (u8(n, 1) == 1);
    place_->setVisible(isMoveNode);
    place_->setEnabled(isMoveNode);
    int activeStops = 1;
    if (u8(n, 6))
        activeStops = 2;
    if (u8(n, 8))
        activeStops = 3;
    for (int st = 0; st < 3; ++st) {
        const int off = 4 + st * 2;
        const bool visible = isMoveNode && (st == 0 || st < activeStops);
        stopRows_[st]->setVisible(visible);
        if (!visible)
            continue;
        stopDest_[st]->clear();
        stopDest_[st]->addItem("Map position (choose on map)", 0);
        for (int i = 0; i < pointCount; ++i)
            stopDest_[st]->addItem(destination(i + 1, 0), i + 1);
        const int bx = u8(n, off), bz = u8(n, off + 1);
        choose(stopDest_[st], bz ? 0 : bx);
        stopX_[st]->setValue(bz ? bx : 128);
        stopZ_[st]->setValue(bz ? bz : 128);
        stopCoordRows_[st]->setVisible(!stopDest_[st]->currentData().toInt());
        stopPick_[st]->setVisible(bool(picking));
    }
    addStopBtn_->setVisible(isMoveNode && activeStops < 3);

    // Kind 14 / Kind 20 / Standard condition chains
    kind14Box_->setVisible(k14);
    kind20Note_->setVisible(k20);
    if (k14) {
        for (int i = 0; i < 4; ++i) {
            populateNodeTargetCombo(kind14Targets_[i], s.layout);
            choose(kind14Targets_[i], u8(n, 14 + i));
        }
    }
    if (k20) {
        kind20Note_->setText(
            QString("Mission 54 stage-flag cycle script (Kind 20). Preserved natively; continues to %1 when active.")
                .arg(nextName(u8(n, 17))));
    }

    const bool standardGates = !ext;
    when_->setVisible(standardGates);
    when_->setEnabled(standardGates);
    conditions_->setVisible(standardGates);
    next_->setVisible(!k14);
    next_->setEnabled(!ext);
    branch_->setVisible(false);

    if (standardGates) {
        const int op1 = u8(n, 11);
        const int chainCount = SquadRoute::conditionChainCount(n, &s.layout);
        const int mode = (op1 == 1) ? 4 : (chainCount >= 2 ? 2 : (chainCount == 1 ? 1 : 0));
        choose(when_, mode);

        const int visibleSlots = (mode == 0) ? 0 : (mode == 1 ? 1 : (mode == 4 ? 2 : chainCount));
        conditions_->setVisible(visibleSlots > 0);
        for (int slot = 0; slot < 4; ++slot) {
            const bool showSlot = slot < visibleSlots;
            triggerGroups_[slot]->setVisible(showSlot);
            if (slot > 0)
                chainOpRows_[slot - 1]->setVisible(showSlot && mode == 2);
            if (!showSlot)
                continue;
            const int id = u8(n, 10 + slot * 2);
            int uses = 0;
            for (const auto &other : s.layout.nodes) {
                const bool otherK14 = SquadRoute::isKind14Node(other, &s.layout);
                for (int at : {10, 12})
                    if (id && u8(other, at) == id)
                        ++uses;
                if (!otherK14) {
                    if (id && u8(other, 13) && u8(other, 14) == id)
                        ++uses;
                    if (id && u8(other, 15) && u8(other, 16) == id)
                        ++uses;
                }
            }
            const bool nativeProtected = (key_ == 13 && id == 4);
            triggers_[slot]->refresh(s.layout, id, uses == 1 && !nativeProtected, uses,
                                     nativeProtected);
            if (slot > 0 && mode == 2) {
                const int op = u8(n, 11 + (slot - 1) * 2);
                choose(chainOps_[slot - 1], op == 3 ? 3 : 2);
            }
        }
        chainControls_->setVisible(mode == 2);
        addTermBtn_->setEnabled(mode == 2 && chainCount < 4);
        removeTermBtn_->setVisible(mode == 2 && chainCount > 2);

        populateNodeTargetCombo(next_, s.layout, mode == 4);
        populateNodeTargetCombo(fork_, s.layout);
        choose(next_, u8(n, 17));
        choose(fork_, u8(n, 16));
        branch_->setVisible(mode == 4);
    } else if (!k14) {
        populateNodeTargetCombo(next_, s.layout);
        choose(next_, u8(n, 17));
    }

    const int pos = showAll_ ? -1 : route_.rows.indexOf(row);
    insertBefore_->setVisible(!showAll_);
    add_->setVisible(!showAll_);
    moveUp_->setVisible(!showAll_);
    moveDown_->setVisible(!showAll_);
    addStandalone_->setVisible(showAll_);
    addStandalone_->setEnabled(s.layout.nodes.size() < 16);
    add_->setEnabled(writable && !ext && u8(n, 11) != 1 && s.layout.nodes.size() < 16);
    insertBefore_->setEnabled(writable && s.layout.nodes.size() < 16);
    moveUp_->setEnabled(writable && pos > 0 && canSwapLinear(route_.rows[pos - 1], row));
    moveDown_->setEnabled(writable && pos >= 0 && pos + 1 < route_.rows.size() &&
                          canSwapLinear(row, route_.rows[pos + 1]));
    remove_->setText(showAll_ ? "Delete node" : "Remove step");
    remove_->setEnabled(writable && s.layout.nodes.size() > 1 && !k14 && !k20);

    QStringList notes;
    if (!u8(n, 17) && !k14 && (u8(n, 10) || u8(n, 11)))
        notes << "The selected conditions are inactive while Next step is Stay on this step.";
    if (s.layout.nodes.size() >= 16)
        notes << "All 16 mission order slots are in use. Existing steps can still be edited.";
    notice_->setText(notes.join('\n'));
    place_->updateGeometry();
    conditions_->updateGeometry();
    details_->updateGeometry();
    updateGeometry();
    if (stateChanged)
        stateChanged();
}

void SquadRouteSteps::change(const QString &title, const std::function<void(Scenarios &)> &fn) {
    if (loading_ || key_ < 0)
        return;
    cancelPick();
    try {
        auto next = *project_->scenarios();
        fn(next);
        if (next.json() != project_->scenarios()->json())
            commit_(next, title);
        refresh(key_, squad_);
    } catch (const Error &e) {
        refresh(key_, squad_);
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void SquadRouteSteps::edit(const QString &title, const std::function<void(QByteArray &)> &fn) {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change(title, [&](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[row];
        fn(n);
        s.setNode(key_, row, n, project_->classData());
    });
}

void SquadRouteSteps::transition() {
    if (loading_)
        return;
    const int mode = when_->currentData().toInt();
    if (mode < 0)
        return;
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Change route continuation", [&](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[row];
        const int needSlots = (mode == 0) ? 0 : (mode == 1 ? 1 : 2);
        for (int slot = 0; slot < needSlots; ++slot) {
            const int offset = 10 + slot * 2;
            const auto &conds = s.scenario(key_).layout.conditions;
            const int cur = u8(n, offset);
            if (cur > 0 && cur <= conds.size() && u8(conds[cur - 1], 1) != 0)
                continue;
            int id = firstUsableConditionId(s.scenario(key_).layout);
            if (!id) {
                s.setStepTrigger(key_, row, slot, defaultTrigger(16), project_->classData(), true);
                id = u8(s.scenario(key_).layout.nodes[row], offset);
            }
            put8(n, offset, quint8(id));
        }
        if (mode == 0) {
            for (int at = 10; at <= 16; ++at)
                put8(n, at, 0);
        } else if (mode == 1) {
            for (int at = 11; at <= 16; ++at)
                put8(n, at, 0);
        } else if (mode == 4) {
            put8(n, 11, 1);
            put8(n, 13, 0);
            put8(n, 14, 0);
            put8(n, 15, 0);
            if (!u8(n, 16) || u8(n, 16) >= 4 + s.scenario(key_).layout.nodes.size())
                put8(n, 16, u8(n, 17) ? u8(n, 17) : 1);
        } else if (mode == 2) {
            if (u8(n, 11) != 2 && u8(n, 11) != 3)
                put8(n, 11, 2);
            // If coming from branch mode (op1 == 1), clear byte 16 so it doesn't look like term D.
            if (!u8(n, 13)) {
                put8(n, 14, 0);
                put8(n, 15, 0);
                put8(n, 16, 0);
            }
        }
        s.setNode(key_, row, n, project_->classData());
    });
}

void SquadRouteSteps::addConditionTerm() {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Add route condition", [&](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[row];
        const int count = SquadRoute::conditionChainCount(n, &s.scenario(key_).layout);
        if (count < 2 || count >= 4)
            return;
        const int opOff = 11 + (count - 1) * 2;
        const int cidOff = 10 + count * 2;
        int id = firstUsableConditionId(s.scenario(key_).layout);
        if (!id) {
            s.setStepTrigger(key_, row, count, defaultTrigger(16), project_->classData(), true);
            id = u8(s.scenario(key_).layout.nodes[row], cidOff);
        }
        put8(n, opOff, 2); // AND
        put8(n, cidOff, quint8(id));
        s.setNode(key_, row, n, project_->classData());
    });
}

void SquadRouteSteps::removeConditionTerm() {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    edit("Remove last route condition", [&](QByteArray &n) {
        if (u8(n, 15)) {
            put8(n, 15, 0);
            put8(n, 16, 0);
        } else if (u8(n, 13)) {
            put8(n, 13, 0);
            put8(n, 14, 0);
        }
    });
}

void SquadRouteSteps::setDestination(QPoint p) {
    if (isPickingArea()) {
        if (p.x() < 0 || p.x() > 255 || p.y() < 0 || p.y() > 255)
            return;
        if (!areaCorner_) {
            areaCorner_ = p;
            triggers_[areaSlot_]->setPicking(true, true);
            if (picking)
                picking(true);
            if (stateChanged)
                stateChanged();
            return;
        }
        const int slot = areaSlot_;
        const QRect area = QRect(*areaCorner_, p).normalized();
        const int cid =
            u8(project_->scenarios()->scenario(key_).layout.nodes[selectedNode()], 10 + slot * 2);
        auto c = project_->scenarios()->scenario(key_).layout.conditions[cid - 1];
        put8(c, 2, quint8(area.left()));
        put8(c, 3, quint8(area.top()));
        put8(c, 4, quint8(area.right()));
        put8(c, 5, quint8(area.bottom()));
        writeTrigger(slot, c);
        return;
    }
    if (pickStop_ < 0 || p.x() < 1 || p.x() > 255 || p.y() < 1 || p.y() > 255)
        return;
    const int off = 4 + pickStop_ * 2;
    edit("Move route step", [&](QByteArray &n) {
        put8(n, off, quint8(p.x()));
        put8(n, off + 1, quint8(p.y()));
    });
}

QByteArray SquadRouteSteps::defaultTrigger(int kind) const {
    QByteArray c(10, 0);
    put8(c, 1, quint8(kind));
    if (kind == 9) {
        put8(c, 6, 5);
        return c;
    }
    if (kind == 22) {
        put8(c, 6, 12);
        return c;
    }
    if (kind == 6 || kind == 13 || SquadRoute::isSiteConditionKind(kind)) {
        put8(c, 6, 1);
        return c;
    }
    if (kind == 15) {
        put8(c, 2, 1);
        return c;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    if (SquadRoute::isAreaConditionKind(kind)) {
        const int row = selectedNode();
        const int x = (row >= 0 && row < s.layout.nodes.size() && u8(s.layout.nodes[row], 5))
                          ? u8(s.layout.nodes[row], 4)
                          : 128;
        const int z = (row >= 0 && row < s.layout.nodes.size() && u8(s.layout.nodes[row], 5))
                          ? u8(s.layout.nodes[row], 5)
                          : 128;
        put8(c, 2, quint8(std::max(0, x - 8)));
        put8(c, 3, quint8(std::max(0, z - 8)));
        put8(c, 4, quint8(std::min(255, x + 8)));
        put8(c, 5, quint8(std::min(255, z + 8)));
    }
    if (SquadRoute::isSquadConditionKind(kind)) {
        const int src = route_.leader >= 0 && route_.leader < s.layout.deployments.size()
                            ? (u8(s.layout.deployments[route_.leader], 0) & 127)
                            : (!s.layout.deployments.isEmpty()
                                   ? (u8(s.layout.deployments.first(), 0) & 127)
                                   : 30);
        put8(c, 6, quint8(src));
    }
    return c;
}

void SquadRouteSteps::writeTrigger(int slot, const QByteArray &c, bool create) {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Edit route trigger", [&](Scenarios &s) {
        s.setStepTrigger(key_, row, slot, c, project_->classData(), create);
    });
}

QVector<QPair<QString, QRectF>> SquadRouteSteps::triggerAreas() const {
    QVector<QPair<QString, QRectF>> areas;
    if (key_ < 0 || selectedNode() < 0 || !isVisible())
        return areas;
    const auto &e = project_->scenarios()->scenario(key_).layout;
    if (selectedNode() >= e.nodes.size())
        return areas;
    const auto &n = e.nodes[selectedNode()];
    if (SquadRoute::extended(n, &e))
        return areas;
    const int count = SquadRoute::conditionChainCount(n, &e);
    for (int slot = 0; slot < count; ++slot) {
        const int id = u8(n, 10 + slot * 2);
        if (id < 1 || id > e.conditions.size())
            continue;
        const auto &c = e.conditions[id - 1];
        if (!SquadRoute::isAreaConditionKind(u8(c, 1)))
            continue;
        areas.append({QString("Trigger %1").arg(slotLetter(slot)),
                      QRectF(u8(c, 2), u8(c, 3), u8(c, 4) - u8(c, 2) + 1,
                             u8(c, 5) - u8(c, 3) + 1)});
    }
    if (areaCorner_)
        areas.append({"First corner", QRectF(*areaCorner_, QSizeF(1, 1))});
    return areas;
}

void SquadRouteSteps::addStep() {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Add route follow-up", [&](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[row];
        if (SquadRoute::extended(n, &s.scenario(key_).layout) || u8(n, 11) == 1)
            throw Error("Choose the branch's destination step to add its follow-up.");
        const int added = s.addNode(key_, 0, project_->classData());
        auto fresh = s.scenario(key_).layout.nodes[added];
        put8(fresh, 17, u8(n, 17));
        s.setNode(key_, added, fresh, project_->classData());
        put8(n, 17, quint8(added + 4));
        s.setNode(key_, row, n, project_->classData());
        const int selKey = (squad_ >= 0 && squad_ < s.scenario(key_).layout.deployments.size())
                               ? (u8(s.scenario(key_).layout.deployments[squad_], 0) & 127)
                               : -1;
        selections_[{key_, selKey}] = added;
    });
}

void SquadRouteSteps::addStandaloneNode() {
    if (key_ < 0)
        return;
    change("Add movement node", [&](Scenarios &s) {
        const int added = s.addNode(key_, 1, project_->classData());
        const int selKey = (squad_ >= 0 && squad_ < s.scenario(key_).layout.deployments.size())
                               ? (u8(s.scenario(key_).layout.deployments[squad_], 0) & 127)
                               : -1;
        selections_[{key_, selKey}] = added;
    });
}

void SquadRouteSteps::forkRoute() {
    if (key_ < 0 || route_.leader < 0)
        return;
    change("Make private copy of squad route", [&](Scenarios &s) {
        s.forkSquadRoute(key_, route_.leader, project_->classData());
    });
}

void SquadRouteSteps::openTriggerManager() {
    if (key_ < 0 || !project_->scenarios()->entries().contains(key_))
        return;
    QDialog dlg(this);
    dlg.setObjectName("missionTriggerManager");
    dlg.setWindowTitle("Manage mission triggers (16 max)");
    dlg.resize(620, 440);
    auto *lay = new QVBoxLayout(&dlg);
    auto *intro = new QLabel(
        "Mission triggers are shared across all squads in this scenario (up to 16 active triggers). "
        "Unused triggers can be removed to free slots.");
    intro->setWordWrap(true);
    lay->addWidget(intro);
    auto *list = new QListWidget;
    list->setObjectName("missionTriggerList");
    lay->addWidget(list, 1);
    auto *btnRow = new QHBoxLayout;
    auto *addBtn = new QPushButton("+ Add trigger (squad count)");
    addBtn->setObjectName("missionTriggerAdd");
    auto *delBtn = new QPushButton("Remove unused trigger");
    delBtn->setObjectName("missionTriggerRemove");
    btnRow->addWidget(addBtn);
    btnRow->addWidget(delBtn);
    btnRow->addStretch();
    lay->addLayout(btnRow);
    auto *status = new QLabel;
    status->setObjectName("missionTriggerStatus");
    status->setWordWrap(true);
    lay->addWidget(status);
    auto *closeBox = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(closeBox, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    lay->addWidget(closeBox);

    auto populate = [&] {
        const int prev = list->currentRow();
        list->clear();
        const auto &e = project_->scenarios()->scenario(key_).layout;
        int active = 0;
        for (int i = 0; i < e.conditions.size(); ++i) {
            const int id = i + 1;
            const int k = u8(e.conditions[i], 1);
            if (k != 0)
                ++active;
            QStringList users;
            for (const auto &n : e.nodes) {
                const bool k14 = SquadRoute::isKind14Node(n, &e);
                bool used = (u8(n, 10) == id) || (u8(n, 11) && u8(n, 12) == id) ||
                            (!k14 && u8(n, 13) && u8(n, 14) == id) ||
                            (!k14 && u8(n, 15) && u8(n, 16) == id);
                if (used)
                    users << QString("Node %1").arg(u8(n, 0));
            }
            if (key_ == 13 && id == 4)
                users << "Native camera script";
            const QString tag = users.isEmpty() ? QStringLiteral("Unused") : users.join(", ");
            auto *it = new QListWidgetItem(
                QString("%1  [%2]")
                    .arg(SquadRoute::conditionName(e, id, &siteNames_, &squadNames_), tag),
                list);
            it->setData(Qt::UserRole, i);
            it->setData(Qt::UserRole + 1, users.isEmpty() && k != 0);
        }
        addBtn->setEnabled(active < 16);
        if (list->count() > 0)
            list->setCurrentRow(std::clamp(prev, 0, list->count() - 1));
    };
    connect(list, &QListWidget::currentRowChanged, &dlg, [&](int r) {
        delBtn->setEnabled(r >= 0 && list->item(r) && list->item(r)->data(Qt::UserRole + 1).toBool());
    });
    connect(addBtn, &QPushButton::clicked, &dlg, [&] {
        try {
            auto next = *project_->scenarios();
            next.addCondition(key_, 9, project_->classData());
            commit_(next, "Add mission trigger");
            status->setText("Trigger added.");
            populate();
            refresh(key_, squad_);
        } catch (const Error &e) {
            status->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(delBtn, &QPushButton::clicked, &dlg, [&] {
        auto *item = list->currentItem();
        if (!item)
            return;
        const int cRow = item->data(Qt::UserRole).toInt();
        if (key_ == 13 && cRow == 3) {
            const auto reply = QMessageBox::question(
                &dlg, "Remove trigger",
                "Trigger 4 is used by the Highland of Soathon native camera script. Delete anyway?",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (reply != QMessageBox::Yes)
                return;
        }
        try {
            auto next = *project_->scenarios();
            next.removeCondition(key_, cRow, project_->classData());
            commit_(next, "Remove mission trigger");
            status->setText("Trigger removed.");
            populate();
            refresh(key_, squad_);
        } catch (const Error &e) {
            status->setText(QString::fromUtf8(e.what()));
        }
    });
    populate();
    dlg.exec();
}

void SquadRouteSteps::insertStepBefore() {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Insert route step before", [&](Scenarios &s) {
        const int id = row + 4;
        const bool isStart = u8(s.scenario(key_).layout.deployments[route_.leader], 6) == id;
        const int added = s.addNode(key_, isStart ? 2 : 0, project_->classData());
        auto fresh = s.scenario(key_).layout.nodes[added];
        put8(fresh, 17, quint8(id));
        s.setNode(key_, added, fresh, project_->classData());
        auto redirectDeploy = [&](int dRow) {
            auto d = s.scenario(key_).layout.deployments[dRow];
            if (u8(d, 6) == id) {
                put8(d, 6, quint8(added + 4));
                s.setDeployment(key_, dRow, d, project_->classData());
            }
        };
        if (shared_->isChecked()) {
            for (int dRow = 0; dRow < s.scenario(key_).layout.deployments.size(); ++dRow)
                redirectDeploy(dRow);
        } else {
            redirectDeploy(route_.leader);
        }
        const int nodeCount = int(s.scenario(key_).layout.nodes.size());
        for (int r = 0; r < nodeCount; ++r) {
            if (r == added)
                continue;
            if (!shared_->isChecked() && !route_.rows.contains(r))
                continue;
            auto other = s.scenario(key_).layout.nodes[r];
            if (SquadRoute::extended(other, &s.scenario(key_).layout))
                continue;
            bool touched = false;
            if (u8(other, 17) == id) {
                put8(other, 17, quint8(added + 4));
                touched = true;
            }
            if (u8(other, 11) == 1 && u8(other, 16) == id) {
                put8(other, 16, quint8(added + 4));
                touched = true;
            }
            if (touched)
                s.setNode(key_, r, other, project_->classData());
        }
        selections_[{key_, u8(s.scenario(key_).layout.deployments[squad_], 0) & 127}] = added;
    });
}

void SquadRouteSteps::moveStep(int delta) {
    const int row = selectedNode();
    const int pos = route_.rows.indexOf(row);
    const int otherPos = pos + delta;
    if (pos < 0 || otherPos < 0 || otherPos >= route_.rows.size())
        return;
    const int a = delta < 0 ? route_.rows[otherPos] : row;
    const int b = delta < 0 ? row : route_.rows[otherPos];
    if (!canSwapLinear(a, b))
        return;
    change("Reorder route step", [&](Scenarios &s) {
        const int idA = a + 4, idB = b + 4;
        auto na = s.scenario(key_).layout.nodes[a];
        auto nb = s.scenario(key_).layout.nodes[b];
        const quint8 afterB = u8(nb, 17);
        auto redirectDeploy = [&](int dRow) {
            auto d = s.scenario(key_).layout.deployments[dRow];
            if (u8(d, 6) == idA) {
                put8(d, 6, quint8(idB));
                s.setDeployment(key_, dRow, d, project_->classData());
            }
        };
        if (shared_->isChecked()) {
            for (int dRow = 0; dRow < s.scenario(key_).layout.deployments.size(); ++dRow)
                redirectDeploy(dRow);
        } else {
            redirectDeploy(route_.leader);
        }
        for (int r = 0; r < s.scenario(key_).layout.nodes.size(); ++r) {
            if (r == a || r == b)
                continue;
            if (!shared_->isChecked() && !route_.rows.contains(r))
                continue;
            auto other = s.scenario(key_).layout.nodes[r];
            if (SquadRoute::extended(other, &s.scenario(key_).layout))
                continue;
            bool touched = false;
            if (u8(other, 17) == idA) {
                put8(other, 17, quint8(idB));
                touched = true;
            }
            if (u8(other, 11) == 1 && u8(other, 16) == idA) {
                put8(other, 16, quint8(idB));
                touched = true;
            }
            if (touched)
                s.setNode(key_, r, other, project_->classData());
        }
        put8(nb, 17, quint8(idA));
        put8(na, 17, afterB);
        s.setNode(key_, b, nb, project_->classData());
        s.setNode(key_, a, na, project_->classData());
        selections_[{key_, u8(s.scenario(key_).layout.deployments[squad_], 0) & 127}] = row;
    });
}

void SquadRouteSteps::removeStep() {
    const int row = selectedNode();
    if (row < 0 || !details_->isEnabled())
        return;
    change("Remove route step", [&](Scenarios &s) {
        if (showAll_) {
            s.removeNode(key_, row, project_->classData());
            return;
        }
        const int id = row + 4;
        const auto removed = s.scenario(key_).layout.nodes[row];
        const int rawNext = u8(removed, 17) == id ? 0 : int(u8(removed, 17));
        const quint8 deployNext = quint8(rawNext ? rawNext : 1);
        for (int dRow = 0; dRow < s.scenario(key_).layout.deployments.size(); ++dRow) {
            auto d = s.scenario(key_).layout.deployments[dRow];
            if (u8(d, 6) == id) {
                if (dRow != route_.leader && !shared_->isChecked())
                    throw Error(
                        "Another squad starts on this step. Check 'Edit this shared route' first.");
                put8(d, 6, deployNext);
                s.setDeployment(key_, dRow, d, project_->classData());
            }
        }
        for (int r = 0; r < s.scenario(key_).layout.nodes.size(); ++r) {
            if (r == row)
                continue;
            auto other = s.scenario(key_).layout.nodes[r];
            if (SquadRoute::extended(other, &s.scenario(key_).layout))
                continue;
            bool touched = false;
            if (u8(other, 17) == id) {
                put8(other, 17, quint8(rawNext));
                touched = true;
            }
            if (u8(other, 11) == 1 && u8(other, 16) == id) {
                put8(other, 16, deployNext);
                touched = true;
            }
            if (touched)
                s.setNode(key_, r, other, project_->classData());
        }
        int nextSelection = -1;
        const int pos = route_.rows.indexOf(row);
        if (pos + 1 < route_.rows.size())
            nextSelection = route_.rows[pos + 1];
        else if (pos > 0)
            nextSelection = route_.rows[pos - 1];
        if (nextSelection > row)
            --nextSelection;
        s.removeNode(key_, row, project_->classData());
        selections_[{key_, u8(s.scenario(key_).layout.deployments[squad_], 0) & 127}] =
            nextSelection;
    });
}
} // namespace lordly
