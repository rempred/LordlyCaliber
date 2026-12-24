#include "app/squad_route_steps.h"
#include "app/shared_impact.h"
#include "app/squad_trigger_editor.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
namespace {
QComboBox *combo(const char *name) {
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
} // namespace

SquadRouteSteps::SquadRouteSteps(Project *project,
                                 std::function<void(const Scenarios &, const QString &)> commit,
                                 QWidget *parent)
    : QWidget(parent), project_(project), commit_(std::move(commit)) {
    setObjectName("squadRouteSteps");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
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
    stepToolbar1->addWidget(insertBefore_);
    stepToolbar1->addWidget(add_);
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
    shared_ = new QCheckBox("Edit this shared route for all its squads");
    shared_->setObjectName("squadStepShared");
    layout->addWidget(shared_);
    leader_ = new QPushButton("Select movement-group leader");
    leader_->setObjectName("squadStepLeader");
    layout->addWidget(leader_);
    connect(leader_, &QPushButton::clicked, this, [this] {
        if (selectLeader)
            selectLeader(route_.leader);
    });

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

    place_ = new QWidget;
    place_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto places = new QVBoxLayout(place_);
    places->setContentsMargins(0, 0, 0, 2);
    places->setSpacing(4);
    destination_ = combo("squadStepDestination");
    places->addWidget(destination_);
    coordinates_ = new QWidget;
    auto coords = new QHBoxLayout(coordinates_);
    coords->setContentsMargins(0, 0, 0, 0);
    x_ = new QSpinBox;
    z_ = new QSpinBox;
    x_->setObjectName("squadStepX");
    z_->setObjectName("squadStepZ");
    for (auto w : {x_, z_}) {
        w->setRange(1, 255);
        w->setKeyboardTracking(false);
    }
    coords->addWidget(new QLabel("X"));
    coords->addWidget(x_);
    coords->addWidget(new QLabel("Z"));
    coords->addWidget(z_);
    coords->addStretch();
    places->addWidget(coordinates_);
    pick_ = new QPushButton("Choose destination on map");
    pick_->setCheckable(true);
    pick_->setObjectName("squadStepPick");
    places->addWidget(pick_);
    form->addRow("Destination", place_);

    when_ = combo("squadStepWhen");
    when_->addItem("No extra trigger", 0);
    when_->addItem("A trigger is true", 1);
    when_->addItem("All triggers are true", 2);
    when_->addItem("Any trigger is true", 3);
    when_->addItem("Branch using triggers", 4);
    when_->addItem("Preserved script (Advanced)", -1);
    form->addRow("Continue when", when_);

    conditions_ = new QWidget;
    conditions_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto conditionForm = new QVBoxLayout(conditions_);
    conditionForm->setContentsMargins(0, 0, 0, 2);
    conditionForm->setSpacing(6);
    for (int slot = 0; slot < 2; ++slot) {
        const auto suffix = QString(slot ? "B" : "A");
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
                if (u8(n, 11) == 2 && u8(n, slot ? 10 : 12) == id &&
                    u8(s.scenario(key_).layout.conditions[id - 1], 1) == 9)
                    s.setStepTrigger(key_, row, slot, s.scenario(key_).layout.conditions[id - 1],
                                     project_->classData(), true);
                else {
                    put8(n, slot ? 12 : 10, quint8(id));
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
    conditionA_ = triggers_[0]->findChild<QComboBox *>("squadTriggerAExisting");
    conditionA_->setObjectName("squadStepConditionA");
    conditionB_ = triggers_[1]->findChild<QComboBox *>("squadTriggerBExisting");
    conditionB_->setObjectName("squadStepConditionB");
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
        "With a branch, A uses its own next step; otherwise B uses Next step. If neither is true, the squad waits. Game readiness and nearby enemies still affect movement."));
    layout->addWidget(details_);

    advanced_ = new QPushButton("Advanced step and trigger details…");
    advanced_->setObjectName("squadStepAdvanced");
    layout->addWidget(advanced_);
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
    connect(pick_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            areaSlot_ = -1;
            areaCorner_.reset();
            for (auto t : triggers_)
                t->setPicking(false);
        }
        pick_->setText(on ? "Cancel destination selection" : "Choose destination on map");
        if (picking)
            picking(on);
        if (stateChanged)
            stateChanged();
    });
    connect(advanced_, &QPushButton::clicked, this, [this] {
        if (advanced)
            advanced(selectedNode());
    });
    connect(add_, &QPushButton::clicked, this, &SquadRouteSteps::addStep);
    connect(insertBefore_, &QPushButton::clicked, this, &SquadRouteSteps::insertStepBefore);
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
                const auto &d = project_->scenarios()->scenario(key_).layout.deployments[route_.leader];
                put8(n, 4, u8(d, 3) ? u8(d, 3) : 128);
                put8(n, 5, u8(d, 3) ? u8(d, 4) : 128);
            }
        });
    });
    connect(destination_, &QComboBox::activated, this, [this] {
        const int point = destination_->currentData().toInt();
        if (!point) {
            coordinates_->show();
            place_->updateGeometry();
            details_->updateGeometry();
            updateGeometry();
            pick_->setChecked(true);
            return;
        }
        edit("Change route step destination", [&](QByteArray &n) {
            put8(n, 4, quint8(point));
            put8(n, 5, 0);
        });
    });
    for (auto w : {x_, z_})
        connect(w, &QSpinBox::valueChanged, this, [this] {
            if (loading_)
                return;
            const int x = x_->value(), z = z_->value();
            edit("Move route step", [&](QByteArray &n) {
                put8(n, 4, quint8(x));
                put8(n, 5, quint8(z));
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
bool SquadRouteSteps::isPicking() const { return pick_->isChecked() || isPickingArea(); }
QString SquadRouteSteps::pickPrompt() const {
    if (isPickingArea())
        return QString("Click the %1 corner of trigger %2's area. Escape cancels; the squad stays selected.")
            .arg(areaCorner_ ? "second" : "first", areaSlot_ ? "B" : "A");
    return "Click a destination for this squad. Escape cancels. The squad stays selected.";
}
void SquadRouteSteps::cancelPick() {
    const bool area = isPickingArea();
    areaSlot_ = -1;
    areaCorner_.reset();
    pick_->setChecked(false);
    for (auto t : triggers_)
        t->setPicking(false);
    if (area && picking)
        picking(false);
    if (area && stateChanged)
        stateChanged();
}
void SquadRouteSteps::hideEvent(QHideEvent *e) {
    cancelPick();
    QWidget::hideEvent(e);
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
    const int number = route_.number(id);
    if (number)
        return QString("Step %1").arg(number);
    const auto &e = project_->scenarios()->scenario(key_).layout;
    if (id >= 4 && id < e.nodes.size() + 4)
        return QString("Other route · %1 (Node %2)")
            .arg(SquadRoute::actionName(e.nodes[id - 4]))
            .arg(id);
    return SquadRoute::builtinNodeName(id, &e);
}
QString SquadRouteSteps::continueName(const QByteArray &n) const {
    if (!u8(n, 17))
        return "No follow-up";
    if (SquadRoute::extended(n, &project_->scenarios()->scenario(key_).layout))
        return "Preserved script · Advanced";
    const auto &e = project_->scenarios()->scenario(key_).layout;
    auto cleanCond = [&](int cid) {
        QString text = SquadRoute::conditionName(e, cid, &siteNames_, &squadNames_);
        const int sep = text.indexOf(" · ");
        return sep > 0 ? text.mid(sep + 3) : text;
    };
    const auto a = cleanCond(u8(n, 10)), b = cleanCond(u8(n, 12));
    switch (u8(n, 11)) {
    case 1:
        return "A: " + a + "; otherwise B: " + b;
    case 2:
        return a + " AND " + b;
    case 3:
        return a + " OR " + b;
    default:
        return a;
    }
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
    if (key < 0 || squad < 0) {
        setVisible(false);
        return;
    }
    const auto &s = project_->scenarios()->scenario(key);
    if (squad >= s.layout.deployments.size() || squad >= s.squads.size()) {
        setVisible(false);
        return;
    }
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

    route_ = SquadRoute::read(s, squad);
    setVisible(!route_.rows.isEmpty());
    for (int row : route_.rows) {
        const auto &n = s.layout.nodes[row];
        QStringList places;
        if (u8(n, 1) == 1)
            for (int at : {4, 6, 8}) {
                if (!u8(n, at))
                    break;
                places << destination(u8(n, at), u8(n, at + 1));
            }
        const int number = route_.number(row + 4);
        const QString line1 =
            !places.isEmpty()
                ? QString("%1. %2 → %3  [Node %4]")
                      .arg(number)
                      .arg(SquadRoute::actionName(n), places.join(" → "))
                      .arg(row + 4)
                : QString("%1. %2  [Node %3]").arg(number).arg(SquadRoute::actionName(n)).arg(row + 4);
        QString line2;
        if (!u8(n, 17)) {
            line2 = "Stays on this step (no follow-up trigger)";
        } else if (SquadRoute::extended(n, &s.layout)) {
            line2 = "Scripted transition (inspect in Advanced)";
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
        item->setToolTip(
            QString("Step %1 · Native Node %2. Branches and repeats use the displayed step numbers.")
                .arg(number)
                .arg(row + 4));
    }
    const int saved =
        selections_.value({key_, u8(s.layout.deployments[squad_], 0) & 127}, route_.rows.value(0, -1));
    steps_->setCurrentRow(std::max(0, int(route_.rows.indexOf(saved))));
    showStep();
}

void SquadRouteSteps::selectNode(int row) {
    const int index = route_.rows.indexOf(row);
    if (index >= 0) {
        steps_->setCurrentRow(index);
        steps_->scrollToItem(steps_->currentItem());
        for (auto ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget())
            if (auto scroll = qobject_cast<QScrollArea *>(ancestor)) {
                scroll->ensureWidgetVisible(heading_);
                break;
            }
    }
}

bool SquadRouteSteps::canSwapLinear(int firstRow, int secondRow) const {
    if (key_ < 0 || firstRow < 0 || secondRow < 0 || firstRow == secondRow)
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
    if (key_ < 0 || squad_ < 0 || row < 0)
        return;
    const auto &s = project_->scenarios()->scenario(key_);
    if (row >= s.layout.nodes.size() || squad_ >= s.layout.deployments.size())
        return;
    const auto &n = s.layout.nodes[row];
    selections_[{key_, u8(s.layout.deployments[squad_], 0) & 127}] = row;
    const bool follower = route_.leader != squad_,
               shared = route_.sharedRows.contains(row),
               extended = SquadRoute::extended(n, &s.layout);
    const bool writable = !follower && (!shared || shared_->isChecked());
    details_->setEnabled(writable);
    shared_->setVisible(!follower && !route_.sharedRows.isEmpty());
    leader_->setVisible(follower);
    const QString explanation =
        follower ? "This squad follows its movement-group leader. The leader's steps are shown."
        : shared ? "This step may be shared with another squad or script. Enable shared editing to change it for every user."
                 : "Editing this squad's route. Movement-group followers use the same orders.";
    showEditImpact(scope_, "Squads using this step",
                   findProjectUses(*project_, "routeStep", key_, QString::number(row)),
                   explanation);
    heading_->setText(QString("Edit step %1 (Node %2)").arg(route_.number(row + 4)).arg(row + 4));
    const int act = SquadRoute::action(n);
    choose(action_, act);
    if (actionHelp_)
        actionHelp_->setText(SquadRoute::actionDescription(act));
    destination_->clear();
    destination_->addItem("Map position (choose on map)", 0);
    int pointCount = project_->world() ? project_->world()->siteCount(key_) : 0;
    if (project_->mapEdits()) {
        try {
            pointCount = std::max(pointCount, int(project_->mapEdits()->points(key_).size()));
        } catch (const Error &) {
        }
    }
    for (int i = 0; i < pointCount; ++i)
        destination_->addItem(destination(i + 1, 0), i + 1);
    choose(destination_, u8(n, 5) ? 0 : u8(n, 4));
    x_->setValue(u8(n, 5) ? u8(n, 4) : 128);
    z_->setValue(u8(n, 5) ? u8(n, 5) : 128);
    place_->setEnabled(u8(n, 1) == 1);
    coordinates_->setVisible(!destination_->currentData().toInt());
    pick_->setVisible(bool(picking));
    for (int slot = 0; slot < 2; ++slot) {
        const int id = u8(n, slot ? 12 : 10);
        int uses = 0;
        for (const auto &other : s.layout.nodes) {
            const int c0 = u8(other, 10);
            const bool k14 = c0 >= 1 && c0 <= s.layout.conditions.size() &&
                             u8(s.layout.conditions[c0 - 1], 1) == 14;
            for (int at : {10, 12})
                if (id && u8(other, at) == id)
                    ++uses;
            if (!k14) {
                if (id && u8(other, 13) && u8(other, 14) == id)
                    ++uses;
                if (id && u8(other, 15) && u8(other, 16) == id)
                    ++uses;
            }
        }
        const bool nativeProtected = (key_ == 13 && id == 4);
        triggers_[slot]->refresh(s.layout, id, uses == 1 && !nativeProtected, uses,
                                 nativeProtected);
    }
    choose(when_, extended ? -1 : u8(n, 11) == 1 ? 4 : u8(n, 11) ? u8(n, 11) : u8(n, 10) ? 1 : 0);
    const int mode = when_->currentData().toInt();
    conditions_->setVisible(mode > 0);
    triggerGroups_[1]->setVisible(mode >= 2);
    when_->setEnabled(!extended);
    conditions_->setEnabled(!extended);
    for (auto w : {next_, fork_}) {
        w->clear();
        for (int id : {0, 1, 2, 3, 255})
            w->addItem(nextName(id), id);
        for (int i = 0; i < s.layout.nodes.size(); ++i)
            w->addItem(nextName(i + 4), i + 4);
    }
    choose(next_, u8(n, 17));
    choose(fork_, u8(n, 16));
    next_->setEnabled(!extended);
    branch_->setVisible(mode == 4);
    if (mode == 4)
        next_->setItemText(next_->findData(0), "No follow-up (disables both branches)");

    const int pos = route_.rows.indexOf(row);
    add_->setEnabled(writable && !extended && u8(n, 11) != 1 && s.layout.nodes.size() < 16);
    add_->setToolTip(
        "Inserts a Guard step after the selected step. Its previous follow-up is retained. A mission supports 16 native orders.");
    insertBefore_->setEnabled(writable && s.layout.nodes.size() < 16);
    moveUp_->setEnabled(writable && pos > 0 && canSwapLinear(route_.rows[pos - 1], row));
    moveDown_->setEnabled(writable && pos >= 0 && pos + 1 < route_.rows.size() &&
                          canSwapLinear(row, route_.rows[pos + 1]));
    remove_->setEnabled(writable && s.layout.nodes.size() > 1 && !extended);

    QStringList notes;
    if (extended)
        notes << "This step uses an extended script. Its continuation is preserved; open Advanced to inspect it.";
    if (u8(n, 6) || u8(n, 8))
        notes << "This order has several destinations. The destination controls edit the first; the remaining stops are preserved and numbered on the map.";
    if (!u8(n, 17) && (u8(n, 10) || u8(n, 11)))
        notes << "The selected conditions are inactive while Next step is Stay on this step.";
    if (s.layout.nodes.size() >= 16)
        notes << "All 16 order slots are in use. Existing steps can still be edited.";
    int activeTriggers = 0;
    for (const auto &c : s.layout.conditions)
        if (u8(c, 1) != 0)
            ++activeTriggers;
    notes << QString("Mission triggers: %1 / 16. Reuse a trigger from the list, or choose New to create one.")
                 .arg(activeTriggers);
    notice_->setText(notes.join('\n'));
    place_->updateGeometry();
    conditions_->updateGeometry();
    details_->updateGeometry();
    updateGeometry();
    if (stateChanged)
        stateChanged();
}

void SquadRouteSteps::change(const QString &title, const std::function<void(Scenarios &)> &fn) {
    if (loading_ || selectedNode() < 0 || !details_->isEnabled())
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
    change("Change route continuation", [&](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[row];
        for (int slot = 0; slot < (mode >= 2 ? 2 : mode ? 1 : 0); ++slot) {
            const int offset = slot ? 12 : 10;
            if (u8(n, offset) > 0 && u8(n, offset) <= s.scenario(key_).layout.conditions.size())
                continue;
            int id = 0;
            const auto &conditions = s.scenario(key_).layout.conditions;
            for (int i = 0; i < conditions.size(); ++i)
                if (u8(conditions[i], 1) != 0 && u8(conditions[i], 1) != 14 &&
                    u8(conditions[i], 1) != 20) {
                    id = i + 1;
                    break;
                }
            if (!id) {
                const auto c = defaultTrigger(16);
                s.setStepTrigger(key_, row, slot, c, project_->classData(), true);
                id = u8(s.scenario(key_).layout.nodes[row], offset);
            }
            put8(n, offset, quint8(id));
        }
        if (!mode)
            put8(n, 10, 0);
        put8(n, 11, quint8(mode == 4 ? 1 : mode >= 2 ? mode : 0));
        if (mode == 4 && !u8(n, 16))
            put8(n, 16, u8(n, 17) ? u8(n, 17) : 1);
        s.setNode(key_, row, n, project_->classData());
        if (mode == 2 && u8(n, 10) == u8(n, 12) &&
            u8(s.scenario(key_).layout.conditions[u8(n, 10) - 1], 1) == 9)
            s.setStepTrigger(key_, row, 1, s.scenario(key_).layout.conditions[u8(n, 10) - 1],
                             project_->classData(), true);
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
        auto c = project_->scenarios()->scenario(key_).layout.conditions
                     [u8(project_->scenarios()->scenario(key_).layout.nodes[selectedNode()],
                         slot ? 12 : 10) -
                      1];
        put8(c, 2, quint8(area.left()));
        put8(c, 3, quint8(area.top()));
        put8(c, 4, quint8(area.right()));
        put8(c, 5, quint8(area.bottom()));
        writeTrigger(slot, c);
        return;
    }
    if (p.x() < 1 || p.x() > 255 || p.y() < 1 || p.y() > 255)
        return;
    edit("Move route step", [&](QByteArray &n) {
        put8(n, 4, quint8(p.x()));
        put8(n, 5, quint8(p.y()));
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
    if (kind == 6 || kind == 13 || kind == 15 || SquadRoute::isSiteConditionKind(kind)) {
        put8(c, 6, 1);
        return c;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    if (SquadRoute::isAreaConditionKind(kind)) {
        const auto &n = s.layout.nodes[selectedNode()];
        const int x = u8(n, 5) ? u8(n, 4) : 128, z = u8(n, 5) ? u8(n, 5) : 128;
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
    change("Edit route trigger",
           [&](Scenarios &s) { s.setStepTrigger(key_, row, slot, c, project_->classData(), create); });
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
    for (int slot = 0; slot < (u8(n, 11) ? 2 : u8(n, 10) ? 1 : 0); ++slot) {
        const int id = u8(n, slot ? 12 : 10);
        if (id < 1 || id > e.conditions.size())
            continue;
        const auto &c = e.conditions[id - 1];
        const int cKind = u8(c, 1);
        if (!SquadRoute::isAreaConditionKind(cKind))
            continue;
        areas.append({QString("Trigger %1").arg(slot ? "B" : "A"),
                      QRectF(u8(c, 2), u8(c, 3), u8(c, 4) - u8(c, 2) + 1, u8(c, 5) - u8(c, 3) + 1)});
    }
    if (areaCorner_)
        areas.append({"First corner", QRectF(*areaCorner_, QSizeF(1, 1))});
    return areas;
}

void SquadRouteSteps::addStep() {
    const int row = selectedNode();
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
        selections_[{key_, u8(s.scenario(key_).layout.deployments[squad_], 0) & 127}] = added;
    });
}

void SquadRouteSteps::insertStepBefore() {
    const int row = selectedNode();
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
    change("Remove route step", [&](Scenarios &s) {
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
