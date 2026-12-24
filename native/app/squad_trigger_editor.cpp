#include "app/squad_trigger_editor.h"
#include "app/bugfix_note.h"
#include "engine/squad_route.h"
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
SquadTriggerEditor::SquadTriggerEditor(const QString &suffix, QWidget *parent) : QWidget(parent) {
    setObjectName("squadTrigger" + suffix);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto box = [&](const QString &name) {
        auto w = new QComboBox;
        w->setObjectName("squadTrigger" + suffix + name);
        w->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        w->setMinimumContentsLength(12);
        w->setMinimumHeight(w->sizeHint().height());
        return w;
    };
    auto text = [&](const QString &name) {
        auto w = new QLabel;
        w->setObjectName("squadTrigger" + suffix + name);
        w->setWordWrap(true);
        w->setTextFormat(Qt::PlainText);
        w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        layout->addWidget(w);
        return w;
    };
    existing_ = box("Existing");
    auto choices = new QHBoxLayout;
    choices->addWidget(existing_, 1);
    auto add = new QPushButton("New");
    add->setObjectName("squadTrigger" + suffix + "New");
    add->setToolTip("Create a new trigger for this step, then choose its type and settings below.");
    choices->addWidget(add);
    layout->addLayout(choices);
    existing_->setToolTip(
        "Choose a mission trigger or create a new one. Editing a reused trigger makes a separate copy when needed.");
    type_ = box("Type");
    layout->addWidget(type_);
    type_->addItem("This squad is inside an area", 16);
    type_->addItem("Scenario squad count is at most…", 9);
    type_->addItem("Preserve mission trigger", -1);

    area_ = new QWidget;
    area_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto grid = new QGridLayout(area_);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(4);
    const QStringList labels{"Left (X)", "Top (Z)", "Right (X)", "Bottom (Z)"};
    for (int i = 0; i < 4; ++i) {
        bounds_[i] = new QSpinBox;
        bounds_[i]->setRange(0, 255);
        bounds_[i]->setKeyboardTracking(false);
        bounds_[i]->setObjectName("squadTrigger" + suffix + "Bound" + QString::number(i));
        grid->addWidget(new QLabel(labels[i]), i / 2 * 2, i % 2);
        grid->addWidget(bounds_[i], i / 2 * 2 + 1, i % 2);
        connect(bounds_[i], &QSpinBox::valueChanged, this, [this, i] { editArea(i); });
    }
    pick_ = new QPushButton("Choose area on map");
    pick_->setCheckable(true);
    pick_->setObjectName("squadTrigger" + suffix + "Pick");
    grid->addWidget(pick_, 4, 0, 1, 2);
    layout->addWidget(area_);

    threshold_ = new QWidget;
    threshold_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto form = new QFormLayout(threshold_);
    form->setContentsMargins(0, 0, 0, 0);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    count_ = new QSpinBox;
    count_->setRange(1, 30);
    count_->setKeyboardTracking(false);
    count_->setObjectName("squadTrigger" + suffix + "Count");
    count_->setSuffix(" squads");
    form->addRow("At most", count_);
    layout->addWidget(threshold_);

    targetRow_ = new QWidget;
    targetRow_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto targetForm = new QFormLayout(targetRow_);
    targetForm->setContentsMargins(0, 0, 0, 0);
    targetForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    targetLabel_ = new QLabel("Target");
    targetCombo_ = box("Target");
    targetForm->addRow(targetLabel_, targetCombo_);
    layout->addWidget(targetRow_);

    help_ = text("Help");
    scope_ = text("Scope");
    bugfixNote_ = new QLabel(this);
    bugfixNote_->setObjectName("squadTrigger" + suffix + "BugfixNote");
    bugfixNote_->setWordWrap(true);
    bugfixNote_->hide();
    layout->addWidget(bugfixNote_);

    connect(existing_, &QComboBox::activated, this, [this] {
        const int id = existing_->currentData().toInt();
        if (id < 0) {
            if (create)
                create(-id, true);
        } else if (id && selected)
            selected(id);
    });
    connect(add, &QPushButton::clicked, this, [this] {
        if (create)
            create(record_.size() == 10 && u8(record_, 1) == 9 ? 9 : 16, true);
    });
    connect(type_, &QComboBox::activated, this, [this] {
        const int kind = type_->currentData().toInt();
        if (kind > 0 && (record_.size() != 10 || kind != u8(record_, 1)) && create)
            create(kind, record_.size() != 10);
    });
    connect(count_, &QSpinBox::valueChanged, this, [this] {
        if (loading_ || record_.size() != 10)
            return;
        auto c = record_;
        put8(c, 6, quint8(count_->value()));
        if (changed)
            changed(c);
    });
    connect(targetCombo_, &QComboBox::activated, this, [this] {
        if (loading_ || record_.size() != 10)
            return;
        auto c = record_;
        put8(c, 6, quint8(targetCombo_->currentData().toInt()));
        if (changed)
            changed(c);
    });
    connect(pick_, &QPushButton::clicked, this, [this](bool on) {
        if (picking)
            picking(on);
    });
}

void SquadTriggerEditor::setLookupNames(QMap<int, QString> sites, QMap<int, QString> squads) {
    sites_ = std::move(sites);
    squads_ = std::move(squads);
}

QString SquadTriggerEditor::formatConditionLabel(const Eset &e, int id) const {
    if (id >= 1 && id <= e.conditions.size()) {
        const auto &c = e.conditions[id - 1];
        const int kind = u8(c, 1);
        const int arg = u8(c, 6);
        if (kind == 12 && sites_.contains(arg))
            return QString("%1 · %2 (site %3) enemy-controlled").arg(id).arg(sites_.value(arg)).arg(arg);
        if (kind == 8 && squads_.contains(arg))
            return QString("%1 · %2 enters area (%3, %4) to (%5, %6)")
                .arg(id).arg(squads_.value(arg))
                .arg(u8(c, 2)).arg(u8(c, 3)).arg(u8(c, 4)).arg(u8(c, 5));
        if ((kind == 5 || kind == 10) && squads_.contains(arg))
            return QString("%1 · %2 state / position").arg(id).arg(squads_.value(arg));
        if (kind == 4) {
            const QString site = sites_.contains(arg)
                                     ? QString("%1 (site %2)").arg(sites_.value(arg)).arg(arg)
                                     : QString("Site %1").arg(arg);
            return QString("%1 · Player occupies %2").arg(id).arg(site);
        }
    }
    return SquadRoute::conditionName(e, id);
}

void SquadTriggerEditor::refresh(const Eset &e, int id, bool privateTrigger, int referenceCount,
                                 bool nativeScriptProtected) {
    const QScopedValueRollback<bool> guard(loading_, true);
    record_ = id > 0 && id <= e.conditions.size() ? e.conditions[id - 1] : QByteArray();
    existing_->clear();
    for (int i = 0; i < e.conditions.size(); ++i) {
        const int kind = u8(e.conditions[i], 1);
        if (kind != 0 && kind != 14 && kind != 20)
            existing_->addItem(formatConditionLabel(e, i + 1), i + 1);
    }
    if (existing_->findData(id) < 0)
        existing_->addItem(formatConditionLabel(e, id), id);
    existing_->insertSeparator(existing_->count());
    existing_->addItem("New squad-inside-area trigger…", -16);
    existing_->addItem("New player-enters-area trigger…", -1);
    existing_->addItem("New watched-squad-enters-area trigger…", -8);
    existing_->addItem("New squad-count trigger…", -9);
    existing_->addItem("New player-occupies-site trigger…", -4);
    existing_->addItem("New enemy-held-site trigger…", -12);
    existing_->setCurrentIndex(existing_->findData(id));

    const int kind = record_.size() == 10 ? u8(record_, 1) : -1;
    const bool editableKind =
        kind == 1 || kind == 4 || kind == 8 || kind == 9 || kind == 12 || kind == 16;
    type_->clear();
    type_->addItem("This squad is inside an area", 16);
    type_->addItem("Player squad enters area (latches)", 1);
    type_->addItem("Watched squad enters area (latches)", 8);
    type_->addItem("Scenario squad count is at most…", 9);
    type_->addItem("Player squad occupies town / stronghold", 4);
    type_->addItem("Town / stronghold is enemy-controlled", 12);
    if (!editableKind)
        type_->addItem("Preserve mission trigger", -1);
    type_->setCurrentIndex(type_->findData(editableKind ? kind : -1));

    const bool areaKind = kind == 1 || kind == 8 || kind == 16;
    area_->setVisible(areaKind);
    threshold_->setVisible(kind == 9);
    targetRow_->setVisible(kind == 4 || kind == 8 || kind == 12);
    pick_->setVisible(bool(picking) && areaKind);
    if (areaKind)
        for (int i = 0; i < 4; ++i)
            bounds_[i]->setValue(u8(record_, i + 2));
    if (kind == 9)
        count_->setValue(std::clamp(int(u8(record_, 6)), 1, 30));
    if (kind == 4 || kind == 8 || kind == 12) {
        targetCombo_->clear();
        const int cur = u8(record_, 6);
        if (kind == 8) {
            targetLabel_->setText("Watched squad");
            for (auto it = squads_.cbegin(); it != squads_.cend(); ++it)
                targetCombo_->addItem(it.value(), it.key());
            if (targetCombo_->findData(cur) < 0)
                targetCombo_->addItem(QString("Squad %1").arg(cur), cur);
        } else {
            targetLabel_->setText("Town / stronghold");
            for (auto it = sites_.cbegin(); it != sites_.cend(); ++it)
                targetCombo_->addItem(QString("%1 · %2").arg(it.key()).arg(it.value()), it.key());
            if (targetCombo_->findData(cur) < 0)
                targetCombo_->addItem(QString("Scenario site %1").arg(cur), cur);
        }
        targetCombo_->setCurrentIndex(targetCombo_->findData(cur));
    }
    help_->setText(
        kind == 16
            ? "Continues while this squad is inside the highlighted area, including its edges. Choose two corners on the map, or adjust the bounds here. This checks position, not a remembered arrival event."
        : kind == 1
            ? "Triggers once any active player or allied squad enters the highlighted area (0..255 coordinates). Once triggered, it latches ON permanently for the rest of the mission."
        : kind == 8
            ? "Triggers once the selected watched scenario squad enters the highlighted area. Once triggered, it latches ON permanently for the rest of the mission."
        : kind == 9
            ? "Counts active squads from the scenario's normal squad list, including allies; excludes your army. True from 1 up to the limit, never at zero. Checked periodically; each success is consumed, so shared count triggers may fire for only one step per check."
        : kind == 12
            ? "True while this town or stronghold is currently enemy-controlled (site flag bit 0x04). Re-evaluated periodically and turns OFF once liberated."
        : kind == 4
            ? "Triggers once any active player or allied squad occupies this liberated town or stronghold (or enters it on castle/assault stages). Once triggered, it latches ON permanently for the rest of the mission."
            : "This existing mission event is preserved. Choose a trigger type above to replace it for this step.");
    scope_->setText(
        nativeScriptProtected
            ? "Used by Highland of Soathon's native camera script (D_801F0EBA bit 3). Editing creates a separate copy to protect that script."
        : privateTrigger
            ? "Used only by this step. Edits apply directly to this trigger; Undo restores the previous setting."
            : QString("Shared by %1 route steps. Editing creates a separate trigger for this step to protect the other steps. Squads sharing this step still share its trigger.")
                  .arg(std::max(2, referenceCount)));
    if (bugfixNote_) {
        const bool affects54 = (kind == 11 || kind == 15 || (id > 0 && id < 4));
        if (affects54) {
            setBugfixNote(
                bugfixNote_, false, {},
                QString("Vanilla note: ESET conditions 11/15 and follower node IDs below 4 have "
                        "width/underflow bugs unless %1 is enabled.")
                    .arg(bugfixLink("eset_conditions_11_15_and_node_underflow",
                                    "Bugfix 5.4 in Rules and Balance -> Bug Fixes")));
            bugfixNote_->show();
        } else {
            bugfixNote_->clear();
            bugfixNote_->hide();
        }
    }
    updateGeometry();
}

void SquadTriggerEditor::setPicking(bool on, bool second) {
    pick_->setChecked(on);
    pick_->setText(on ? (second ? "Cancel · choose second corner" : "Cancel · choose first corner")
                      : "Choose area on map");
}

void SquadTriggerEditor::editArea(int index) {
    if (loading_ || record_.size() != 10)
        return;
    auto c = record_;
    const int value = bounds_[index]->value();
    put8(c, index + 2, quint8(value));
    if (index < 2 && value > u8(c, index + 4))
        put8(c, index + 4, quint8(value));
    if (index >= 2 && value < u8(c, index))
        put8(c, index, quint8(value));
    if (changed)
        changed(c);
}
}
