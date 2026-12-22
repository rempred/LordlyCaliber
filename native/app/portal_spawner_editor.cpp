#include "app/portal_spawner_editor.h"
#include "app/squad_members_editor.h"
#include "engine/portal_spawner.h"
#include "engine/squad_members.h"
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>

namespace lordly {
namespace {
class PortalSpawnerCommand final : public QUndoCommand {
  public:
    PortalSpawnerCommand(Project *project, const QString &label, QJsonObject before,
                         QJsonObject after, std::function<void()> onDone)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)), onDone_(std::move(onDone)) {}
    void undo() override {
        project_->setPortalSpawner(before_);
        if (onDone_) onDone_();
    }
    void redo() override {
        project_->setPortalSpawner(after_);
        if (onDone_) onDone_();
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
    std::function<void()> onDone_;
};
} // namespace

PortalSpawnerEditor::PortalSpawnerEditor(Project *project, QUndoStack *undo,
                                         std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("portalSpawnerEditor");
    auto *outer = new QVBoxLayout(this);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);

    auto *intro = new QLabel(
        "Mount Keryoleth Phase 2 (Danika Portals, Key 54) bypasses normal ESET squad deployment. "
        "Instead, ovl_07 spawns four cycling portal squads at the trigger hours below. "
        "Edits are composed safely inside shiftable ovl_07 alongside bugfixes and music changes.");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *hoursGroup = new QGroupBox("Portal spawn trigger hours (in-game clock, 0 to 23)");
    auto *hoursRow = new QHBoxLayout(hoursGroup);
    for (int i = 0; i < 4; ++i) {
        hoursRow->addWidget(new QLabel(QString("Trigger %1:").arg(i + 1)));
        hours_[i] = new QSpinBox;
        hours_[i]->setObjectName(QString("portalHour_%1").arg(i));
        hours_[i]->setRange(0, 23);
        hours_[i]->setSuffix(":00");
        hours_[i]->setKeyboardTracking(false);
        hoursRow->addWidget(hours_[i]);
    }
    hoursRow->addStretch();
    layout->addWidget(hoursGroup);

    auto *waveRow = new QHBoxLayout;
    waveRow->addWidget(new QLabel("Portal wave:"));
    waveSelector_ = new QComboBox;
    waveSelector_->setObjectName("portalWaveSelector");
    for (int i = 0; i < 4; ++i)
        waveSelector_->addItem(QString("Portal Wave %1").arg(i + 1), i);
    waveRow->addWidget(waveSelector_, 1);
    layout->addLayout(waveRow);

    auto *placeGroup = new QGroupBox("Portal placement and orders (D_801E8580)");
    auto *placeForm = new QFormLayout(placeGroup);
    auto makeByte = [](const QString &name, int lo = 0, int hi = 255) {
        auto *s = new QSpinBox;
        s->setObjectName(name);
        s->setRange(lo, hi);
        s->setKeyboardTracking(false);
        return s;
    };
    auto *coords = new QHBoxLayout;
    mapX_ = makeByte("portalMapX");
    mapZ_ = makeByte("portalMapZ");
    coords->addWidget(new QLabel("X:"));
    coords->addWidget(mapX_);
    coords->addWidget(new QLabel("Z:"));
    coords->addWidget(mapZ_);
    coords->addStretch();
    placeForm->addRow("Spawn coordinates", coords);

    esetNode_ = makeByte("portalEsetNode");
    strategy_ = makeByte("portalStrategy");
    facing_ = makeByte("portalFacing", 1, 8);
    dropId_ = makeByte("portalDropId");
    roster0_ = makeByte("portalRoster0");
    roster1_ = makeByte("portalRoster1");
    placeForm->addRow("Initial ESET route node ID", esetNode_);
    placeForm->addRow("Order / tactic byte (+3)", strategy_);
    placeForm->addRow("Initial facing (1 to 8)", facing_);
    placeForm->addRow("Drop / spawn tag byte (+7)", dropId_);
    auto *rawRow = new QHBoxLayout;
    rawRow->addWidget(new QLabel("Byte +0:"));
    rawRow->addWidget(roster0_);
    rawRow->addWidget(new QLabel("Byte +1:"));
    rawRow->addWidget(roster1_);
    rawRow->addStretch();
    placeForm->addRow("Squad roster header bytes", rawRow);
    layout->addWidget(placeGroup);

    auto *membersGroup = new QGroupBox("Portal squad members (D_801E85A0)");
    auto *membersLayout = new QVBoxLayout(membersGroup);
    members_ = new SquadMembersEditor(project_, "portal", 1, 1, membersGroup);
    membersLayout->addWidget(members_);
    layout->addWidget(membersGroup);

    auto *actions = new QHBoxLayout;
    auto *applyBtn = new QPushButton("Apply portal wave changes");
    applyBtn->setObjectName("portalApply");
    auto *restoreBtn = new QPushButton("Restore retail Key 54 portals");
    restoreBtn->setObjectName("portalRestore");
    actions->addWidget(applyBtn);
    actions->addWidget(restoreBtn);
    actions->addStretch();
    layout->addLayout(actions);

    notice_ = new QLabel;
    notice_->setObjectName("portalNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    layout->addStretch();

    scroll->setWidget(body);
    outer->addWidget(scroll, 1);

    connect(waveSelector_, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_) showWave();
    });
    connect(applyBtn, &QPushButton::clicked, this, &PortalSpawnerEditor::applyChanges);
    connect(restoreBtn, &QPushButton::clicked, this, &PortalSpawnerEditor::restoreDefaults);
}

void PortalSpawnerEditor::refresh() {
    if (project_->rom().revision() != 0) {
        setEnabled(false);
        return;
    }
    project_->loadPortalSpawner();
    if (!project_->portalSpawner()) {
        setEnabled(false);
        return;
    }
    setEnabled(true);
    loading_ = true;
    const auto &sp = *project_->portalSpawner();
    for (int i = 0; i < 4; ++i) {
        const QSignalBlocker b(hours_[i]);
        hours_[i]->setValue(sp.hours()[i]);
    }
    loading_ = false;
    showWave();
}

void PortalSpawnerEditor::showWave() {
    if (!project_->portalSpawner())
        return;
    const int idx = std::clamp(waveSelector_->currentIndex(), 0, 3);
    const auto &row = project_->portalSpawner()->rows()[idx];
    loading_ = true;
    roster0_->setValue(row.placement[0]);
    roster1_->setValue(row.placement[1]);
    esetNode_->setValue(row.placement[2]);
    strategy_->setValue(row.placement[3]);
    mapX_->setValue(row.placement[4]);
    mapZ_->setValue(row.placement[5]);
    facing_->setValue(std::clamp(int(row.placement[6]), 1, 8));
    dropId_->setValue(row.placement[7]);
    members_->setMembers(squadMembers(row.squad));
    loading_ = false;
    notice_->clear();
}

void PortalSpawnerEditor::applyChanges() {
    if (!project_->portalSpawner())
        return;
    try {
        const int idx = std::clamp(waveSelector_->currentIndex(), 0, 3);
        const auto before = project_->portalSpawner()->json();
        auto next = *project_->portalSpawner();
        std::array<int, 4> nextHours{};
        for (int i = 0; i < 4; ++i)
            nextHours[i] = hours_[i]->value();
        next.setHours(nextHours);
        PortalSpawnRow row = next.rows()[idx];
        row.placement = {quint8(roster0_->value()), quint8(roster1_->value()),
                         quint8(esetNode_->value()), quint8(strategy_->value()),
                         quint8(mapX_->value()), quint8(mapZ_->value()),
                         quint8(facing_->value()), quint8(dropId_->value())};
        row.squad = editSquadMembers(row.squad, members_->members());
        next.setRow(idx, row, project_->classData());
        const auto after = next.json();
        if (after == before) {
            notice_->setText("No changes to apply.");
            return;
        }
        undo_->push(new PortalSpawnerCommand(
            project_, QString("Edit Key 54 Portal Wave %1").arg(idx + 1), before, after, [this] {
                refresh();
                if (changed_) changed_();
            }));
        notice_->setText(QString("Portal Wave %1 and trigger hours saved.").arg(idx + 1));
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void PortalSpawnerEditor::restoreDefaults() {
    if (!project_->portalSpawner())
        return;
    const auto before = project_->portalSpawner()->json();
    auto next = *project_->portalSpawner();
    next.restore();
    const auto after = next.json();
    if (after == before) {
        notice_->setText("Key 54 portals are already at retail defaults.");
        return;
    }
    undo_->push(new PortalSpawnerCommand(
        project_, "Restore retail Key 54 portals", before, after, [this] {
            refresh();
            if (changed_) changed_();
        }));
    notice_->setText("Restored retail Key 54 portal squads, placements, and trigger hours.");
}

} // namespace lordly
