#include "app/class_day_night_widget.h"
#include "app/day_night_editor.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QUndoCommand>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {

class ClassDayNightCommand final : public QUndoCommand {
  public:
    ClassDayNightCommand(Project *project, QVector<DayNightRule> before, QVector<DayNightRule> after,
                         const QString &label, std::function<void()> onApplied)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)), onApplied_(std::move(onApplied)) {}

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const QVector<DayNightRule> &rules) {
        DayNightTransforms next;
        next.setRules(rules, int(project_->records(Table::Classes).size()));
        project_->setDayNightTransforms(next);
        if (onApplied_)
            onApplied_();
    }

    Project *project_ = nullptr;
    QVector<DayNightRule> before_, after_;
    std::function<void()> onApplied_;
};

int findRuleForClass(const QVector<DayNightRule> &rules, int classId, bool *isDay = nullptr) {
    for (int i = 0; i < rules.size(); ++i) {
        if (rules[i].dayClass == classId) {
            if (isDay) *isDay = true;
            return i;
        }
        if (rules[i].nightClass == classId) {
            if (isDay) *isDay = false;
            return i;
        }
    }
    return -1;
}

} // namespace

ClassDayNightWidget::ClassDayNightWidget(Project *project, QUndoStack *undo,
                                         std::function<void()> changed,
                                         std::function<void(int)> jumpToClass, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)),
      jumpToClass_(std::move(jumpToClass)) {
    setObjectName("classDayNightWidget");
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 6, 0, 0);

    auto *group = new QGroupBox("Day / Night Transform");
    group->setObjectName("classDayNightGroup");
    auto *body = new QVBoxLayout(group);
    auto *form = new QFormLayout;

    role_ = new QComboBox;
    role_->setObjectName("classDayNightRole");
    role_->addItem("None (does not transform)", 0);
    role_->addItem("Day form (06:00 - 17:59)", 1);
    role_->addItem("Night form (18:00 - 05:59)", 2);
    form->addRow("Transform role", role_);

    auto *partnerRow = new QWidget;
    auto *partnerLayout = new QHBoxLayout(partnerRow);
    partnerLayout->setContentsMargins(0, 0, 0, 0);
    partner_ = new QComboBox;
    partner_->setObjectName("classDayNightPartner");
    partner_->setMinimumContentsLength(14);
    partner_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    jumpBtn_ = new QPushButton("Go to paired class");
    jumpBtn_->setObjectName("classDayNightJump");
    partnerLayout->addWidget(partner_, 1);
    partnerLayout->addWidget(jumpBtn_);
    form->addRow("Paired form", partnerRow);

    worldMapForm_ = new QComboBox;
    worldMapForm_->setObjectName("classDayNightWorldMap");
    worldMapForm_->addItem("Day form", 0);
    worldMapForm_->addItem("Night form", 1);
    form->addRow("World Map form", worldMapForm_);

    body->addLayout(form);

    daytimeSleep_ = new QCheckBox("Daytime sleep (halts squad & Legion at 06:00, like Vampire / Coffin)");
    daytimeSleep_->setObjectName("classDayNightSleep");
    daytimeSleep_->setToolTip(
        "Forces the unit's squad (and any Legion it belongs to) to halt and sleep from 06:00 to 17:59, "
        "even if the Day form's Movement Type can normally move.");
    body->addWidget(daytimeSleep_);

    swapPortrait_ = new QCheckBox("Swap generic portrait");
    swapPortrait_->setObjectName("classDayNightSwapPortrait");
    body->addWidget(swapPortrait_);

    lycanPresetBtn_ = new QPushButton("Enable Generic Lycanthrope (3 <-> 42)");
    lycanPresetBtn_->setObjectName("classDayNightLycanPreset");
    lycanPresetBtn_->hide();
    body->addWidget(lycanPresetBtn_, 0, Qt::AlignLeft);

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName("classDayNightStatus");
    statusLabel_->setWordWrap(true);
    statusLabel_->hide();
    body->addWidget(statusLabel_);

    auto *footer = new QHBoxLayout;
    manageAllBtn_ = new QPushButton("Manage all pairs (0/16)…");
    manageAllBtn_->setObjectName("classDayNightManageAll");
    footer->addWidget(manageAllBtn_);
    footer->addStretch();
    body->addLayout(footer);

    outer->addWidget(group);

    connect(role_, &QComboBox::currentIndexChanged, this, [this] {
        if (!updating_) onRoleChanged();
    });
    connect(partner_, &QComboBox::currentIndexChanged, this, [this] {
        if (!updating_) onFieldEdited();
    });
    connect(worldMapForm_, &QComboBox::currentIndexChanged, this, [this] {
        if (!updating_) onFieldEdited();
    });
    connect(daytimeSleep_, &QCheckBox::toggled, this, [this] {
        if (!updating_) onFieldEdited();
    });
    connect(swapPortrait_, &QCheckBox::toggled, this, [this] {
        if (!updating_) onFieldEdited();
    });
    connect(jumpBtn_, &QPushButton::clicked, this, [this] {
        const int target = partner_->currentData().toInt();
        if (target > 0 && jumpToClass_)
            jumpToClass_(target);
    });
    connect(lycanPresetBtn_, &QPushButton::clicked, this, [this] {
        auto rules = project_->dayNightTransforms().rules();
        const auto preset = DayNightTransforms::genericLycanthropePreset();
        if (project_->dayNightTransforms().hasRulePair(preset.dayClass, preset.nightClass))
            return;
        rules.append(preset);
        applyRules(rules, "Add Generic Lycanthrope day/night transformation");
    });
    connect(manageAllBtn_, &QPushButton::clicked, this, [this] { openManageDialog(); });
    connect(undo_, &QUndoStack::indexChanged, this, [this] { refresh(); });

    refresh();
}

void ClassDayNightWidget::selectClass(int classId) {
    classId_ = classId;
    refresh();
}

void ClassDayNightWidget::applyRules(const QVector<DayNightRule> &next,
                                     const QString &commandLabel) {
    statusLabel_->hide();
    try {
        DayNightTransforms check;
        check.setRules(next, int(project_->records(Table::Classes).size()));
        const auto before = project_->dayNightTransforms().rules();
        if (before == next)
            return;
        undo_->push(new ClassDayNightCommand(project_, before, next, commandLabel, [this] {
            refresh();
            if (changed_)
                changed_();
        }));
    } catch (const Error &e) {
        statusLabel_->setStyleSheet("color: #b42318;");
        statusLabel_->setText(QString::fromUtf8(e.what()));
        statusLabel_->show();
        refresh();
    }
}

void ClassDayNightWidget::onRoleChanged() {
    if (classId_ < 1 || classId_ >= 255)
        return;
    const int newRole = role_->currentData().toInt();
    auto rules = project_->dayNightTransforms().rules();
    bool wasDay = false;
    const int existingIdx = findRuleForClass(rules, classId_, &wasDay);

    if (newRole == 0) {
        if (existingIdx >= 0) {
            rules.removeAt(existingIdx);
            applyRules(rules, "Remove day/night transformation");
        }
        return;
    }

    if (existingIdx >= 0) {
        auto &r = rules[existingIdx];
        if ((newRole == 1 && !wasDay) || (newRole == 2 && wasDay)) {
            std::swap(r.dayClass, r.nightClass);
            applyRules(rules, "Swap day/night transformation forms");
        }
        return;
    }

    if (rules.size() >= DayNightTransforms::maxRules) {
        statusLabel_->setStyleSheet("color: #b42318;");
        statusLabel_->setText(QString("Day/night transforms support at most %1 pairs.")
                                  .arg(DayNightTransforms::maxRules));
        statusLabel_->show();
        refresh();
        return;
    }

    QSet<int> used;
    used.insert(classId_);
    for (const auto &r : rules) {
        used.insert(r.dayClass);
        used.insert(r.nightClass);
    }

    int defaultPartner = -1;
    if (classId_ == 3 && !used.contains(42))
        defaultPartner = 42;
    else if (classId_ == 42 && !used.contains(3))
        defaultPartner = 3;
    else {
        const int limit = qMin(int(project_->records(Table::Classes).size()), 255);
        for (int id = 1; id < limit; ++id) {
            if (!project_->contentDeleted("classes", id) && !used.contains(id)) {
                defaultPartner = id;
                break;
            }
        }
    }
    if (defaultPartner < 1) {
        statusLabel_->setStyleSheet("color: #b42318;");
        statusLabel_->setText("No unused class is available to pair with this class.");
        statusLabel_->show();
        refresh();
        return;
    }
    DayNightRule added;
    added.dayClass = (newRole == 1) ? classId_ : defaultPartner;
    added.nightClass = (newRole == 1) ? defaultPartner : classId_;
    added.worldMapNightForm = false;
    added.swapPortrait = true;
    added.daytimeSleep = false;
    rules.append(added);
    applyRules(rules, "Add day/night transformation");
}

void ClassDayNightWidget::onFieldEdited() {
    if (classId_ < 1 || classId_ >= 255)
        return;
    auto rules = project_->dayNightTransforms().rules();
    bool isDay = false;
    const int idx = findRuleForClass(rules, classId_, &isDay);
    if (idx < 0)
        return;
    auto &r = rules[idx];
    const int chosenPartner = partner_->currentData().toInt();
    if (chosenPartner > 0) {
        if (isDay)
            r.nightClass = chosenPartner;
        else
            r.dayClass = chosenPartner;
    }
    r.worldMapNightForm = (worldMapForm_->currentData().toInt() == 1);
    r.daytimeSleep = daytimeSleep_->isChecked();
    r.swapPortrait = swapPortrait_->isChecked();
    applyRules(rules, "Edit day/night transformation");
}

void ClassDayNightWidget::openManageDialog() {
    QDialog dialog(this);
    dialog.setObjectName("dayNightManageDialog");
    dialog.setWindowTitle("Day / Night Transforms");
    dialog.resize(860, 480);
    auto *layout = new QVBoxLayout(&dialog);
    auto *editor = new DayNightEditor(project_, undo_, [this] {
        refresh();
        if (changed_)
            changed_();
    }, &dialog);
    layout->addWidget(editor, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
    refresh();
}

void ClassDayNightWidget::refresh() {
    updating_ = true;
    const auto &model = project_->dayNightTransforms();
    const auto &rules = model.rules();
    manageAllBtn_->setText(
        QString("Manage all pairs (%1/%2)…").arg(rules.size()).arg(DayNightTransforms::maxRules));

    const bool rev0 = project_->capabilities().fullRebuild;
    const bool validClass = rev0 && classId_ >= 1 && classId_ < 255 &&
                            classId_ < project_->records(Table::Classes).size() &&
                            !project_->contentDeleted("classes", classId_);

    bool isDay = false;
    const int ruleIdx = validClass ? findRuleForClass(rules, classId_, &isDay) : -1;
    const bool paired = (ruleIdx >= 0);

    {
        const QSignalBlocker b(role_);
        role_->setEnabled(validClass);
        role_->setCurrentIndex(!paired ? 0 : isDay ? 1 : 2);
    }

    QSet<int> usedByOtherRules;
    for (int i = 0; i < rules.size(); ++i) {
        if (i == ruleIdx)
            continue;
        usedByOtherRules.insert(rules[i].dayClass);
        usedByOtherRules.insert(rules[i].nightClass);
    }

    {
        const QSignalBlocker b(partner_);
        partner_->clear();
        const int currentPartner =
            paired ? (isDay ? rules[ruleIdx].nightClass : rules[ruleIdx].dayClass) : -1;
        const auto &classes = project_->records(Table::Classes);
        const int limit = qMin(int(classes.size()), 255);
        for (int id = 1; id < limit; ++id) {
            if (id == classId_ || project_->contentDeleted("classes", id))
                continue;
            if (usedByOtherRules.contains(id) && id != currentPartner)
                continue;
            const QString label = QString("%1 · %2")
                                      .arg(id)
                                      .arg(QString(classes[id].name).simplified());
            partner_->addItem(label, id);
        }
        if (paired) {
            const int idx = partner_->findData(currentPartner);
            if (idx >= 0)
                partner_->setCurrentIndex(idx);
        }
        partner_->setEnabled(paired);
        jumpBtn_->setEnabled(paired && partner_->currentData().toInt() > 0);
    }

    {
        const QSignalBlocker b1(worldMapForm_);
        const QSignalBlocker b2(daytimeSleep_);
        const QSignalBlocker b3(swapPortrait_);
        worldMapForm_->setEnabled(paired);
        daytimeSleep_->setEnabled(paired);
        swapPortrait_->setEnabled(paired);
        if (paired) {
            const auto &r = rules[ruleIdx];
            worldMapForm_->setCurrentIndex(r.worldMapNightForm ? 1 : 0);
            daytimeSleep_->setChecked(r.daytimeSleep);
            swapPortrait_->setChecked(r.swapPortrait);
        } else {
            worldMapForm_->setCurrentIndex(0);
            daytimeSleep_->setChecked(false);
            swapPortrait_->setChecked(false);
        }
    }

    const bool showLycan = validClass && (classId_ == 3 || classId_ == 42) &&
                           !model.hasRulePair(3, 42) &&
                           rules.size() < DayNightTransforms::maxRules;
    lycanPresetBtn_->setVisible(showLycan);
    manageAllBtn_->setEnabled(rev0);

    if (!rev0) {
        statusLabel_->setStyleSheet({});
        statusLabel_->setText("Day / Night transform editing requires US revision zero.");
        statusLabel_->show();
    } else if (classId_ >= 255) {
        statusLabel_->setStyleSheet({});
        statusLabel_->setText("Day / Night transform pairs support class IDs 1 to 254.");
        statusLabel_->show();
    } else if (!paired) {
        statusLabel_->hide();
    } else if (rules[ruleIdx].daytimeSleep) {
        const int dayCls = rules[ruleIdx].dayClass;
        bool movableDayForm = false;
        QString dayClassName, moveName;
        if (dayCls >= 1 && dayCls < project_->records(Table::Classes).size()) {
            const auto &rec = project_->record(Table::Classes, dayCls);
            dayClassName = rec.name.simplified();
            const int moveType = u8(rec.bytes, 44);
            const auto &moves = project_->movementTypes().entries();
            if (moves.contains(moveType) && moves[moveType].rules.canMove) {
                movableDayForm = true;
                moveName = moves[moveType].name;
            }
        }
        if (movableDayForm) {
            statusLabel_->setStyleSheet("color: #8c5300; font-weight: 600;");
            statusLabel_->setText(
                QString("Warning: Daytime sleep is enabled while Day form (%1) uses movable Movement Type '%2'. "
                        "Daytime sleep overrides movement and halts the squad (and its Legion) from 06:00 to 17:59. "
                        "Uncheck Daytime sleep if you want the Day form to move.")
                    .arg(dayClassName, moveName));
            statusLabel_->show();
        } else {
            statusLabel_->hide();
        }
    } else {
        statusLabel_->hide();
    }
    updating_ = false;
}

} // namespace lordly
