#include "app/squad_order_editor.h"
#include "app/pending_edits.h"
#include "engine/squad_route.h"
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
SquadOrderEditor::SquadOrderEditor(Project *project,
                                   std::function<void(const Scenarios &, const QString &)> commit)
    : shared_(std::make_shared<SharedDraftState>()), project_(project), commit_(std::move(commit)) {
    shared_->peers.append(this);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    current_ = new QLabel;
    current_->setWordWrap(true);
    layout->addWidget(current_);
    auto cmdLayout = new QVBoxLayout;
    cmdLayout->setContentsMargins(0, 0, 0, 0);
    cmdLayout->setSpacing(3);
    cmdLayout->addWidget(new QLabel("Command"));
    command_ = new QComboBox;
    command_->setObjectName("squadCommand");
    command_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    command_->setMinimumContentsLength(14);
    command_->addItem("Keep current scripted orders", -1);
    for (const int act : {int(SquadBehavior::Guard), int(SquadBehavior::Intercept),
                          int(SquadBehavior::GuardAndFace), int(SquadBehavior::Move),
                          int(SquadBehavior::MoveAndAttack), int(SquadBehavior::Retreat),
                          int(SquadBehavior::AdvanceAndGuard), int(SquadBehavior::HitAndRun),
                          int(SquadBehavior::AdvanceAndDefend), int(SquadBehavior::Evade),
                          int(SquadBehavior::EvadeAndIntercept), int(SquadBehavior::EvadeAndDefend)})
        command_->addItem(SquadRoute::actionLabel(act), act);
    cmdLayout->addWidget(command_);
    layout->addLayout(cmdLayout);

    destinations_ = new QWidget;
    destinations_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto destinations = new QVBoxLayout(destinations_);
    destinations->setContentsMargins(0, 0, 0, 0);
    destinations->setSpacing(4);
    destinations->addWidget(new QLabel("Destination"));
    destination_ = new QComboBox;
    destination_->setObjectName("squadCommandDestination");
    destination_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    destination_->setMinimumContentsLength(14);
    destinations->addWidget(destination_);
    coordinates_ = new QWidget;
    auto coordinates = new QHBoxLayout(coordinates_);
    coordinates->setContentsMargins(0, 0, 0, 0);
    coordinates->setSpacing(6);
    x_ = new QSpinBox;
    z_ = new QSpinBox;
    x_->setObjectName("squadCommandX");
    z_->setObjectName("squadCommandZ");
    x_->setRange(1, 255);
    z_->setRange(1, 255);
    coordinates->addWidget(new QLabel("Map position  X"));
    coordinates->addWidget(x_);
    coordinates->addWidget(new QLabel("Z"));
    coordinates->addWidget(z_);
    coordinates->addStretch();
    destinations->addWidget(coordinates_);
    pick_ = new QPushButton("Choose destination on map");
    pick_->setObjectName("squadCommandPick");
    pick_->setCheckable(true);
    pick_->hide();
    destinations->addWidget(pick_);
    layout->addWidget(destinations_);

    auto actionBar = new QHBoxLayout;
    actionBar->setContentsMargins(0, 0, 0, 0);
    actionBar->setSpacing(6);
    apply_ = new QPushButton("Apply command to squad");
    apply_->setObjectName("squadCommandApply");
    discard_ = new QPushButton("Discard pending order");
    discard_->setObjectName("squadCommandDiscard");
    actionBar->addWidget(apply_, 1);
    actionBar->addWidget(discard_);
    layout->addLayout(actionBar);

    help_ = new QLabel;
    help_->setObjectName("squadCommandHelp");
    help_->setWordWrap(true);
    layout->addWidget(help_);

    notice_ = new QLabel;
    notice_->setWordWrap(true);
    notice_->setObjectName("squadCommandNotice");
    layout->addWidget(notice_);

    leaderButton_ = new QPushButton("Select movement-group leader");
    leaderButton_->setObjectName("squadCommandLeader");
    layout->addWidget(leaderButton_);
    connect(leaderButton_, &QPushButton::clicked, this, [this] {
        if (selectLeader)
            selectLeader(leader_);
    });
    connect(discard_, &QPushButton::clicked, this, [this] {
        shared_->drafts.remove(identity_);
        refresh(key_, squad_);
        notifyDraftPeers();
    });
    for (auto box : {x_, z_}) {
        box->setKeyboardTracking(false);
        connect(box, &QSpinBox::valueChanged, this, [this] { edited(true); });
    }
    connect(command_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_)
            return;
        cancelPick();
        const int act = command_->currentData().toInt();
        if (act < 0 || !isMovingBehavior(SquadBehavior(act)))
            ready_ = true;
        else if (hasDraft() &&
                 (shared_->drafts[identity_].command < 0 ||
                  !isMovingBehavior(SquadBehavior(shared_->drafts[identity_].command))))
            ready_ = false;
        else if (!hasDraft()) {
            const auto old = project_->scenarios()->squadCommand(key_, squad_);
            ready_ = old && isMovingBehavior(old->behavior);
        }
        edited();
    });
    connect(destination_, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_) {
            cancelPick();
            ready_ = destination_->currentData().toInt() != 0;
            edited();
        }
    });
    connect(pick_, &QPushButton::toggled, this, [this](bool on) {
        pick_->setText(on ? "Cancel destination selection" : "Choose destination on map");
        if (picking_)
            picking_(on);
    });
    connect(apply_, &QPushButton::clicked, this, [this] {
        const int act = command_->currentData().toInt();
        if (hasDraft() && !ready_ && act >= 0 && isMovingBehavior(SquadBehavior(act))) {
            ready_ = true;
            shared_->drafts[identity_].ready = true;
        }
        applyCommand();
    });
    pending_ = new PendingEdits(this);
    pending_->entries = [this] {
        QVector<PendingEdit> entries;
        if (secondaryShare_)
            return entries;
        for (auto it = shared_->drafts.cbegin(); it != shared_->drafts.cend(); ++it)
            entries.append(
                {QString("Scenario %1 · Squad %2 · pending order%3")
                     .arg(it.key().first)
                     .arg(it.key().second)
                     .arg(it->ready ? " (may replace scripted orders)" : " (destination needed)"),
                 {"squad-order-draft", it.key().first, it.key().second, objectName()},
                 EditStatusKind::Pending, "Squad order",
                 it->ready ? "Applying this order can replace scripted orders."
                           : "Choose a destination before applying this order."});
        return entries;
    };
    pending_->validate = [this] {
        draftCandidate();
        return QString{};
    };
    pending_->apply = [this] { return secondaryShare_ ? true : applyDrafts(); };
    pending_->discard = [this] {
        shared_->drafts.clear();
        refresh(key_, squad_);
        notifyDraftPeers();
        pending_->notify();
    };
}

SquadOrderEditor::~SquadOrderEditor() {
    if (shared_)
        shared_->peers.removeAll(this);
}

void SquadOrderEditor::shareDraftsWith(SquadOrderEditor *primary) {
    if (!primary || primary == this || shared_ == primary->shared_)
        return;
    shared_->peers.removeAll(this);
    shared_ = primary->shared_;
    secondaryShare_ = true;
    if (!shared_->peers.contains(this))
        shared_->peers.append(this);
}

void SquadOrderEditor::notifyDraftPeers() {
    if (!shared_)
        return;
    for (auto *peer : shared_->peers) {
        if (peer == this)
            continue;
        if (peer->key_ >= 0 && peer->squad_ >= 0)
            peer->refresh(peer->key_, peer->squad_);
        if (peer->pending_)
            peer->pending_->notify();
    }
}

void SquadOrderEditor::enableMapPicking(std::function<void(bool)> callback) {
    picking_ = std::move(callback);
    pick_->setVisible(bool(picking_));
}
void SquadOrderEditor::cancelPick() { pick_->setChecked(false); }
void SquadOrderEditor::hideEvent(QHideEvent *event) {
    cancelPick();
    QWidget::hideEvent(event);
}
void SquadOrderEditor::setDestination(QPoint point) {
    loading_ = true;
    destination_->setCurrentIndex(destination_->findData(0));
    x_->setValue(point.x());
    z_->setValue(point.y());
    loading_ = false;
    cancelPick();
    edited(true);
}
bool SquadOrderEditor::hasDraft() const { return shared_->drafts.contains(identity_); }
std::optional<SquadCommand> SquadOrderEditor::previewCommand() const {
    if (!hasDraft() || !ready_ || follower_ || command_->currentData().toInt() < 0)
        return {};
    const int point = destination_->currentData().toInt();
    return SquadCommand{SquadBehavior(command_->currentData().toInt()), point ? point : x_->value(),
                        point ? 0 : z_->value()};
}
void SquadOrderEditor::edited(bool destinationReady) {
    if (loading_ || key_ < 0 || squad_ < 0)
        return;
    if (destinationReady)
        ready_ = true;
    const int action = command_->currentData().toInt();
    if (action < 0) {
        shared_->drafts.remove(identity_);
        controls();
        notifyDraftPeers();
        return;
    }
    shared_->drafts[identity_] = {action, destination_->currentData().toInt(), x_->value(),
                                  z_->value(), ready_, basis_};
    if (!complex_ && ready_ && !follower_) {
        applyCommand();
    } else {
        controls();
        notifyDraftPeers();
    }
}
void SquadOrderEditor::applyCommand() {
    const auto command = previewCommand();
    if (!command)
        return;
    const auto priorDrafts = shared_->drafts;
    try {
        if (shared_->drafts[identity_].basis != basis_)
            throw Error(
                "This pending order conflicts with another route edit. Discard it or undo that edit first.");
        auto next = *project_->scenarios();
        next.setSquadCommand(key_, squad_, *command, project_->classData());
        shared_->drafts.remove(identity_);
        commit_(next, "Change squad command");
        refresh(key_, squad_);
        notifyDraftPeers();
        notice_->setText("Order applied. Undo restores the previous order.");
    } catch (const Error &e) {
        shared_->drafts = priorDrafts;
        notice_->setText(QString::fromUtf8(e.what()));
        controls();
    }
}
Scenarios SquadOrderEditor::draftCandidate() {
    auto next = *project_->scenarios();
    for (auto it = shared_->drafts.cbegin(); it != shared_->drafts.cend(); ++it) {
        if (!it->ready)
            throw Error("Choose a destination before applying this pending squad order.");
        const int key = it.key().first;
        const auto &s = project_->scenarios()->scenario(key);
        int row = -1;
        for (int i = 0; i < s.layout.deployments.size(); ++i)
            if ((u8(s.layout.deployments[i], 0) & 127) == it.key().second) {
                row = i;
                break;
            }
        if (row < 0)
            throw Error("The pending order's squad no longer exists. Discard its draft.");
        auto basis = s.layout.deployments[row].mid(6, 1);
        for (const auto &n : s.layout.nodes)
            basis += n;
        for (const auto &d : s.layout.deployments)
            basis += d.mid(16, 2);
        if (it->basis != basis)
            throw Error(
                "A pending order conflicts with another route edit. Review it before applying.");
        next.setSquadCommand(key, row,
                             {SquadBehavior(it->command),
                              it->destination ? it->destination : it->x,
                              it->destination ? 0 : it->z},
                             project_->classData());
    }
    return next;
}

bool SquadOrderEditor::applyDrafts() {
    try {
        auto next = draftCandidate();
        const auto pending = shared_->drafts;
        shared_->drafts.clear();
        try {
            commit_(next, "Apply pending squad orders");
        } catch (...) {
            shared_->drafts = pending;
            throw;
        }
        refresh(key_, squad_);
        notifyDraftPeers();
        pending_->notify();
        return true;
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
void SquadOrderEditor::refresh(int key, int squad) {
    cancelPick();
    loading_ = true;
    key_ = key;
    squad_ = squad;
    setEnabled(key >= 0 && squad >= 0);
    if (key < 0 || squad < 0) {
        loading_ = false;
        return;
    }
    const auto &scenario = project_->scenarios()->scenario(key);
    const auto &rows = scenario.layout.deployments;
    if (squad >= rows.size()) {
        loading_ = false;
        return;
    }
    const auto &deployment = rows[squad];
    identity_ = {key, u8(deployment, 0) & 127};
    basis_ = deployment.mid(6, 1);
    for (const auto &node : scenario.layout.nodes)
        basis_ += node;
    for (const auto &row : rows)
        basis_ += row.mid(16, 2);
    leader_ = squad;
    if (squad > 1 && u8(rows[squad - 1], 16))
        while (leader_ > 1 && rows[leader_ - 1][16] == rows[leader_ - 2][16])
            --leader_;
    follower_ = leader_ != squad;
    destination_->clear();
    destination_->addItem("Map position", 0);
    if (project_->world()) {
        const auto &world = *project_->world();
        const auto &sites = world.scenario(key).sites;
        for (int i = 0; i < world.siteCount(key); ++i)
            destination_->addItem(world.townName(u16(sites, 1 + i * 4)), i + 1);
    }
    auto command = project_->scenarios()->squadCommand(key, squad);
    const int startCode = u8(deployment, 6);
    if (!command && startCode == 1)
        command = SquadCommand{SquadBehavior::Guard};
    else if (!command && startCode == 2)
        command = SquadCommand{SquadBehavior::GuardAndFace};
    else if (!command && startCode == 3)
        command = SquadCommand{SquadBehavior::Intercept};
    complex_ = !command.has_value();
    int action = command ? int(command->behavior) : -1,
        x = command ? command->x : u8(deployment, 3),
        z = command ? command->z : u8(deployment, 4);
    ready_ = command && isMovingBehavior(command->behavior);
    const bool staleDraft =
        shared_->drafts.contains(identity_) && shared_->drafts[identity_].basis != basis_;
    current_->setText(
        command ? "Current order: " + SquadRoute::actionLabel(action)
        : startCode >= 20
            ? "Current order: " + SquadRoute::builtinNodeName(startCode, &scenario.layout)
            : "Current order: multi-step scripted route (preserved until replaced).");
    int point = z ? 0 : x;
    if (shared_->drafts.contains(identity_)) {
        const auto d = shared_->drafts[identity_];
        action = d.command;
        point = d.destination;
        x = d.x;
        z = d.z;
        ready_ = d.ready;
    }
    if (point && destination_->findData(point) < 0)
        destination_->addItem(QString("Scenario point %1").arg(point), point);
    command_->setCurrentIndex(command_->findData(action));
    destination_->setCurrentIndex(destination_->findData(point));
    x_->setValue(point ? 128 : std::clamp(x, 1, 255));
    z_->setValue(point ? 128 : std::clamp(std::max(1, z), 1, 255));
    loading_ = false;
    notice_->clear();
    controls();
    if (staleDraft)
        notice_->setText(
            "The saved route changed while this order was pending. The draft is retained; discard it or undo the conflicting edit before applying.");
}
void SquadOrderEditor::controls() {
    const int action = command_->currentData().toInt();
    const bool moving = action >= 0 && isMovingBehavior(SquadBehavior(action));
    destinations_->setVisible(moving);
    coordinates_->setVisible(destination_->currentData().toInt() == 0);
    QString text = action < 0
                       ? "Choose a single order below to replace the route, or edit the steps above."
                       : SquadRoute::actionDescription(action);
    const bool pendingCoordConfirm = hasDraft() && !ready_ && moving && !follower_;
    if (follower_)
        text = "This squad follows its movement-group leader. Select the leader to change the group's orders.";
    else if (pendingCoordConfirm)
        text += " Choose a destination on the map or dropdown, or click Apply above to use these coordinates. This pending choice is retained when you select another object.";
    else if (hasDraft() && complex_)
        text += " Destination/order selected (not applied). Replace scripted orders commits this change; Undo restores the original script.";
    else if (action >= 0)
        text += " Changes apply automatically. Undo restores the previous order.";
    help_->setText(text);
    command_->setEnabled(!follower_);
    destinations_->setEnabled(!follower_);
    if (complex_ && action >= 0 && !follower_) {
        apply_->setText("Replace scripted orders");
        apply_->setVisible(true);
        apply_->setEnabled(ready_ || (moving && destination_->currentData().toInt() == 0));
    } else if (pendingCoordConfirm) {
        apply_->setText(destination_->currentData().toInt() == 0
                            ? QString("Apply (%1, %2)").arg(x_->value()).arg(z_->value())
                            : QString("Apply order"));
        apply_->setVisible(true);
        apply_->setEnabled(true);
    } else {
        apply_->setVisible(false);
    }
    pick_->setEnabled(moving && !follower_);
    discard_->setVisible(hasDraft());
    leaderButton_->setVisible(follower_ && bool(selectLeader));
    updateGeometry();
    if (stateChanged)
        stateChanged();
    if (pending_)
        pending_->notify();
}
} // namespace lordly
