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
#include <QStandardItem>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
void addGroupedTriggerChoices(QComboBox *combo, bool asCreateActions) {
    struct Group {
        const char *heading;
        std::initializer_list<int> kinds;
    };
    static const Group kGroups[] = {
        {"Area", {16, 1, 2, 8, 5, 23}},
        {"Town / Stronghold", {4, 12, 3, 7, 11, 27, 13, 15}},
        {"Watched Squad", {10, 19}},
        {"Mission & Self", {9, 6, 22, 21, 24, 25, 26}},
    };
    for (const auto &g : kGroups) {
        combo->addItem(QString("  [%1]").arg(g.heading), 0);
        if (auto *model = qobject_cast<QStandardItemModel *>(combo->model())) {
            if (auto *hdr = model->item(combo->count() - 1)) {
                hdr->setEnabled(false);
                QFont f = hdr->font();
                f.setBold(true);
                hdr->setFont(f);
            }
        }
        for (int k : g.kinds) {
            const QString label = asCreateActions
                                      ? QString("New: %1").arg(SquadRoute::conditionKindName(k))
                                      : SquadRoute::conditionKindName(k);
            combo->addItem(label, asCreateActions ? -k : k);
        }
    }
}
} // namespace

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

    hourRow_ = new QWidget;
    hourRow_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto hourForm = new QFormLayout(hourRow_);
    hourForm->setContentsMargins(0, 0, 0, 0);
    hourForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    hour_ = new QSpinBox;
    hour_->setRange(0, 23);
    hour_->setKeyboardTracking(false);
    hour_->setObjectName("squadTrigger" + suffix + "Hour");
    hour_->setSuffix(":00");
    hourForm->addRow("Mission hour", hour_);
    layout->addWidget(hourRow_);
    hourRow_->hide();

    targetRow_ = new QWidget;
    targetRow_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto targetForm = new QFormLayout(targetRow_);
    targetForm->setContentsMargins(0, 0, 0, 0);
    targetForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    targetLabel_ = new QLabel("Target");
    targetCombo_ = box("Target");
    targetForm->addRow(targetLabel_, targetCombo_);
    layout->addWidget(targetRow_);

    pairSiteRow_ = new QWidget;
    pairSiteRow_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto pairForm = new QFormLayout(pairSiteRow_);
    pairForm->setContentsMargins(0, 0, 0, 0);
    pairForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for (int s = 0; s < 2; ++s) {
        pairSites_[s] = box(QString("PairSite%1").arg(s));
        pairForm->addRow(s == 0 ? "Site A" : "Site B", pairSites_[s]);
        connect(pairSites_[s], &QComboBox::activated, this, [this, s] {
            if (loading_ || record_.size() != 10)
                return;
            auto c = record_;
            put8(c, 6 + s, quint8(pairSites_[s]->currentData().toInt()));
            if (changed)
                changed(c);
        });
    }
    layout->addWidget(pairSiteRow_);
    pairSiteRow_->hide();

    multiSiteRow_ = new QWidget;
    multiSiteRow_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto multiGrid = new QGridLayout(multiSiteRow_);
    multiGrid->setContentsMargins(0, 0, 0, 0);
    multiGrid->setHorizontalSpacing(6);
    multiGrid->setVerticalSpacing(4);
    for (int s = 0; s < 8; ++s) {
        multiSites_[s] = box(QString("MultiSite%1").arg(s));
        multiSites_[s]->setMinimumContentsLength(8);
        multiGrid->addWidget(new QLabel(QString("Slot %1").arg(s + 1)), (s / 2) * 2, s % 2);
        multiGrid->addWidget(multiSites_[s], (s / 2) * 2 + 1, s % 2);
        connect(multiSites_[s], &QComboBox::activated, this, [this, s] {
            if (loading_ || record_.size() != 10)
                return;
            auto c = record_;
            put8(c, 2 + s, quint8(multiSites_[s]->currentData().toInt()));
            if (changed)
                changed(c);
        });
    }
    layout->addWidget(multiSiteRow_);
    multiSiteRow_->hide();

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
    connect(hour_, &QSpinBox::valueChanged, this, [this] {
        if (loading_ || record_.size() != 10)
            return;
        auto c = record_;
        put8(c, 6, quint8(hour_->value()));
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
    return SquadRoute::conditionName(e, id, &sites_, &squads_);
}

void SquadTriggerEditor::populateSiteCombo(QComboBox *combo, int current, bool allowNone) const {
    combo->clear();
    if (allowNone)
        combo->addItem("Unused (none)", 0);
    for (auto it = sites_.cbegin(); it != sites_.cend(); ++it)
        combo->addItem(QString("%1 · %2").arg(it.key()).arg(it.value()), it.key());
    if (combo->findData(current) < 0)
        combo->addItem(QString("Scenario site %1").arg(current), current);
    combo->setCurrentIndex(combo->findData(current));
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
    addGroupedTriggerChoices(existing_, true);
    existing_->setCurrentIndex(existing_->findData(id));

    const int kind = record_.size() == 10 ? u8(record_, 1) : -1;
    const bool editableKind = SquadRoute::isEditableConditionKind(kind);
    type_->clear();
    addGroupedTriggerChoices(type_, false);
    if (!editableKind)
        type_->addItem("Preserve mission trigger", -1);
    type_->setCurrentIndex(type_->findData(editableKind ? kind : -1));

    const bool areaKind = SquadRoute::isAreaConditionKind(kind);
    const bool squadKind = SquadRoute::isSquadConditionKind(kind);
    const bool siteKind = SquadRoute::isSiteConditionKind(kind);
    const bool flagKind = (kind == 6);
    const bool hourKind = (kind == 22);
    const bool pairSiteKind = (kind == 13);
    const bool multiSiteKind = (kind == 15);
    area_->setVisible(areaKind);
    threshold_->setVisible(kind == 9);
    hourRow_->setVisible(hourKind);
    targetRow_->setVisible(squadKind || siteKind || flagKind);
    pairSiteRow_->setVisible(pairSiteKind);
    multiSiteRow_->setVisible(multiSiteKind);
    pick_->setVisible(bool(picking) && areaKind);
    if (areaKind)
        for (int i = 0; i < 4; ++i)
            bounds_[i]->setValue(u8(record_, i + 2));
    if (kind == 9)
        count_->setValue(std::clamp(int(u8(record_, 6)), 1, 30));
    if (hourKind)
        hour_->setValue(std::clamp(int(u8(record_, 6)), 0, 23));
    if (squadKind || siteKind || flagKind) {
        targetCombo_->clear();
        const int cur = u8(record_, 6);
        if (squadKind) {
            targetLabel_->setText("Watched squad");
            for (auto it = squads_.cbegin(); it != squads_.cend(); ++it)
                targetCombo_->addItem(it.value(), it.key());
            if (targetCombo_->findData(cur) < 0)
                targetCombo_->addItem(QString("Squad %1").arg(cur), cur);
        } else if (siteKind) {
            targetLabel_->setText("Town / stronghold");
            for (auto it = sites_.cbegin(); it != sites_.cend(); ++it)
                targetCombo_->addItem(QString("%1 · %2").arg(it.key()).arg(it.value()), it.key());
            if (targetCombo_->findData(cur) < 0)
                targetCombo_->addItem(QString("Scenario site %1").arg(cur), cur);
        } else if (flagKind) {
            targetLabel_->setText("Stage event flag");
            for (int f = 0; f <= 14; ++f) {
                const int sel = SquadRoute::selectorForStageFlag(f);
                targetCombo_->addItem(QString("Stage flag %1 (selector %2)").arg(f).arg(sel), sel);
            }
            if (targetCombo_->findData(cur) < 0)
                targetCombo_->addItem(QString("Preserved selector %1").arg(cur), cur);
        }
        targetCombo_->setCurrentIndex(targetCombo_->findData(cur));
    }
    if (pairSiteKind) {
        populateSiteCombo(pairSites_[0], u8(record_, 6), true);
        populateSiteCombo(pairSites_[1], u8(record_, 7), true);
    }
    if (multiSiteKind) {
        for (int s = 0; s < 8; ++s)
            populateSiteCombo(multiSites_[s], u8(record_, 2 + s), true);
    }
    help_->setText(
        editableKind
            ? SquadRoute::conditionDescription(kind)
            : "This existing mission event is preserved. Choose a trigger type above to replace it for this step.");
    scope_->setText(
        nativeScriptProtected
            ? "Used by Highland of Soathon's native camera script (D_801F0EBA bit 3). Editing creates a separate copy to protect that script."
        : privateTrigger
            ? "Used only by this step. Edits apply directly to this trigger; Undo restores the previous setting."
            : QString("Shared by %1 route steps. Editing creates a separate trigger for this step to protect the other steps. Squads sharing this step still share its trigger.")
                  .arg(std::max(2, referenceCount)));
    if (bugfixNote_) {
        const bool affects54 = (kind == 11 || kind == 15);
        if (affects54) {
            setBugfixNote(
                bugfixNote_, false, {},
                QString("Vanilla note: ESET conditions 11 and 15 have width/indexing bugs "
                        "unless %1 is enabled.")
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
} // namespace lordly
